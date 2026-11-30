#pragma once

#include "Common.h"

namespace vox::dsp
{

/** Engine 6, the sources: four LFOs, an envelope follower and a random wanderer.
    Runs at control rate (once per engine tick). The routing lives in the engine. */
class ModSources
{
public:
    static constexpr int kLfos = 4, kSources = 6, kCurvePoints = 32;

    enum Shape { sine, triangle, square, saw, random, stepped, custom };

    struct Lfo
    {
        int   shape = sine;
        bool  sync = false;
        float rateHz = 0.5f;
        float divisionBeats = 4.0f;
        float phaseOffset = 0.0f;       // 0 .. 1
        float depth = 1.0f;
        float smooth = 0.0f;
    };

    struct Settings
    {
        Lfo lfos[kLfos];
        float envAttackMs = 15.0f, envReleaseMs = 300.0f, envSensitivity = 0.5f;
        float randomRateHz = 0.3f, randomSmooth = 0.7f;
        double bpm = 120.0, ppq = 0.0;
        bool playing = false;
    };

    ModSources()
    {
        // a custom shape starts as a gentle double hump, so it does something before it is drawn
        for (auto& curve : curves)
            for (int i = 0; i < kCurvePoints; ++i)
                curve[(size_t) i].store (std::sin (kTwoPi * (float) i / (float) kCurvePoints)
                                           * (0.6f + 0.4f * std::cos (2.0f * kTwoPi * (float) i / (float) kCurvePoints)),
                                         std::memory_order_relaxed);

        for (auto& v : published)
            v.store (0.0f, std::memory_order_relaxed);
    }

    void prepare (double sampleRate) noexcept
    {
        fs = (float) sampleRate;
        reset();
    }

    void reset() noexcept
    {
        for (int i = 0; i < kLfos; ++i)
        {
            phase[i] = 0.0;
            lastPhase[i] = 2.0f;
            from[i] = to[i] = held[i] = 0.0f;
            smoothed[i] = 0.0f;
        }

        envelope = 0.0f;
        randomValue = randomTarget = randomSmoothed = 0.0f;
        randomClock = 1.0f;

        for (auto& v : values)
            v = 0.0f;
    }

    /** Advances all sources by numSamples. envLevel is the peak level of the signal the
        follower listens to, over those samples. */
    void advance (const Settings& s, int numSamples, float envLevel) noexcept
    {
        const float dt = (float) numSamples / fs;
        const double bpm = s.bpm > 20.0 && s.bpm < 999.0 ? s.bpm : 120.0;

        for (int i = 0; i < kLfos; ++i)
        {
            const auto& l = s.lfos[i];
            const double beats = std::max (0.03125, (double) l.divisionBeats);

            if (l.sync && s.playing)
                phase[i] = s.ppq / beats;
            else
                phase[i] += (double) dt * (l.sync ? bpm / (60.0 * beats) : (double) clampf (l.rateHz, 0.001f, 40.0f));

            phase[i] -= std::floor (phase[i]);

            float p = (float) phase[i] + l.phaseOffset;
            p -= std::floor (p);

            if (p < lastPhase[i])               // a new cycle: new random values
            {
                from[i] = to[i];
                to[i] = rng.bi();
                held[i] = rng.bi();
            }

            lastPhase[i] = p;
            float v = 0.0f;

            switch (l.shape)
            {
                case sine:      v = std::sin (kTwoPi * p); break;
                case triangle:  v = p < 0.5f ? 4.0f * p - 1.0f : 3.0f - 4.0f * p; break;
                case square:    v = p < 0.5f ? 1.0f : -1.0f; break;
                case saw:       v = 2.0f * p - 1.0f; break;
                case random:    v = lerp (from[i], to[i], 0.5f - 0.5f * std::cos (kPi * p)); break;
                case stepped:   v = held[i]; break;
                case custom:    v = curveAt (i, p); break;
                default:        break;
            }

            // smoothing: up to a second of glide
            const float glide = l.smooth * l.smooth;
            const float coeff = glide <= 0.0f ? 1.0f : 1.0f - std::exp (-dt / (0.002f + glide));
            smoothed[i] += coeff * (v - smoothed[i]);

            values[i] = smoothed[i] * clamp01 (l.depth);
        }

        // ---- envelope follower
        {
            const float attack  = 1.0f - std::exp (-dt / (std::max (0.5f, s.envAttackMs) * 0.001f));
            const float release = 1.0f - std::exp (-dt / (std::max (2.0f, s.envReleaseMs) * 0.001f));
            const float level = envLevel * dbToGain (36.0f * clamp01 (s.envSensitivity) - 6.0f);
            envelope += (level > envelope ? attack : release) * (level - envelope);
            values[4] = clamp01 (envelope);
        }

        // ---- random wanderer
        {
            randomClock += dt * clampf (s.randomRateHz, 0.005f, 30.0f);

            if (randomClock >= 1.0f)
            {
                randomClock -= std::floor (randomClock);
                randomValue = randomTarget;
                randomTarget = rng.bi();
            }

            const float stepped = lerp (randomValue, randomTarget, 0.5f - 0.5f * std::cos (kPi * clamp01 (randomClock)));
            const float raw = lerp (randomTarget, stepped, clamp01 (s.randomSmooth));
            const float coeff = 1.0f - std::exp (-dt / 0.004f);
            randomSmoothed += coeff * (raw - randomSmoothed);
            values[5] = randomSmoothed;
        }

        for (int i = 0; i < kSources; ++i)
            published[(size_t) i].store (values[i], std::memory_order_relaxed);
    }

    /** -1 .. 1 for the LFOs and the wanderer, 0 .. 1 for the envelope follower. */
    float value (int source) const noexcept         { return values[std::clamp (source, 0, kSources - 1)]; }

    // ---- shared with the editor --------------------------------------------------------
    float shownValue (int source) const noexcept    { return published[(size_t) std::clamp (source, 0, kSources - 1)].load (std::memory_order_relaxed); }

    float getCurvePoint (int lfo, int point) const noexcept
    {
        return curves[(size_t) std::clamp (lfo, 0, kLfos - 1)][(size_t) std::clamp (point, 0, kCurvePoints - 1)].load (std::memory_order_relaxed);
    }

    void setCurvePoint (int lfo, int point, float v) noexcept
    {
        curves[(size_t) std::clamp (lfo, 0, kLfos - 1)][(size_t) std::clamp (point, 0, kCurvePoints - 1)].store (clampf (v, -1.0f, 1.0f), std::memory_order_relaxed);
    }

    /** The value an LFO shape has at a phase, for drawing it. Random shapes are shown as sketches. */
    float preview (int lfo, int shape, float p) const noexcept
    {
        switch (shape)
        {
            case sine:      return std::sin (kTwoPi * p);
            case triangle:  return p < 0.5f ? 4.0f * p - 1.0f : 3.0f - 4.0f * p;
            case square:    return p < 0.5f ? 1.0f : -1.0f;
            case saw:       return 2.0f * p - 1.0f;
            case random:    return 0.7f * std::sin (kTwoPi * p * 1.0f + 1.0f) * std::cos (kTwoPi * p * 2.6f);
            case stepped:   { static constexpr float steps[] { 0.3f, -0.6f, 0.8f, -0.2f, 0.55f, -0.85f, 0.1f, 0.65f }; return steps[std::clamp ((int) (p * 8.0f), 0, 7)]; }
            case custom:    return curveAt (lfo, p);
            default:        return 0.0f;
        }
    }

private:
    float curveAt (int lfo, float p) const noexcept
    {
        const float x = clamp01 (p) * (float) kCurvePoints;
        const int i = (int) x % kCurvePoints;
        const int j = (i + 1) % kCurvePoints;
        const auto& c = curves[(size_t) std::clamp (lfo, 0, kLfos - 1)];
        return lerp (c[(size_t) i].load (std::memory_order_relaxed), c[(size_t) j].load (std::memory_order_relaxed), x - std::floor (x));
    }

    float fs = 48000.0f;
    double phase[kLfos] {};
    float lastPhase[kLfos] {}, from[kLfos] {}, to[kLfos] {}, held[kLfos] {}, smoothed[kLfos] {};
    float envelope = 0.0f, randomValue = 0.0f, randomTarget = 0.0f, randomSmoothed = 0.0f, randomClock = 1.0f;
    float values[kSources] {};
    Rng rng { 0xB5297A4Du };

    std::array<std::array<std::atomic<float>, kCurvePoints>, kLfos> curves;
    std::array<std::atomic<float>, kSources> published;
};

} // namespace vox::dsp
