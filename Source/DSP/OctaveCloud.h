#pragma once

#include "Spectral.h"

namespace vox::dsp
{

/** Engine 3: octave cloud - up to eight transposed copies of the voice.

    One analysis of the input serves all eight layers. Each layer moves the spectral peaks
    of the voice, lobe by lobe, to their new pitch and keeps the phase relations inside
    every lobe (a phase-locked vocoder), which is what keeps a transposed voice from
    sounding hollow. The formants are measured as the envelope of the spectrum and put back
    where they belong, so a layer an octave up is the same singer an octave up, not a
    smaller one - unless FORMANT says otherwise.

    Works on anything: one voice, a choir, whispers, chords. */
class OctaveCloud
{
public:
    static constexpr int kVoices = 8;

    struct Layer
    {
        float pitch = 0.0f;         // semitones
        float fine = 0.0f;          // cents
        float level = 1.0f;         // 0 .. 1
        float pan = 0.0f;           // -1 .. 1
        float delayMs = 0.0f;
        float formant = 0.0f;       // semitones
        float cutoffHz = 20000.0f;
    };

    struct Settings
    {
        Layer layers[kVoices];
        float upper = 1.0f, lower = 1.0f, fifth = 1.0f;     // 0 .. 2
        float density = 4.0f;                               // 1 .. 8 layers
        float spread = 0.75f, random = 0.15f, mod = 0.2f, modRateHz = 0.5f;
        float pitchOffset = 0.0f;                           // semitones, on every layer
    };

    void prepare (double sampleRate)
    {
        fs = (float) sampleRate;
        ctx.prepare (fftOrderFor (sampleRate, 11));
        binHz = fs / (float) ctx.size;
        hopSeconds = (float) ctx.hop / fs;

        analyser.prepare (ctx);
        pv.prepare (ctx);
        inSpec.assign ((size_t) ctx.size * 2, 0.0f);
        work.assign ((size_t) ctx.size * 2, 0.0f);
        envRaw.assign ((size_t) ctx.bins, 0.0f);
        envSum.assign ((size_t) ctx.bins + 1, 0.0f);
        env.assign ((size_t) ctx.bins, 1.0e-6f);

        Rng seed (0x0C7A7E5u);

        for (int i = 0; i < kVoices; ++i)
        {
            auto& v = voices[i];
            v.adder.prepare (ctx);
            v.rotPrev.assign ((size_t) ctx.bins, 0.0f);
            v.rotNow.assign ((size_t) ctx.bins, 0.0f);
            v.delay.prepare ((int) (0.62f * fs) + 64);
            v.rng = Rng (seed.nextInt());
            v.lfoPhase = kTwoPi * v.rng.uni();
            v.lfoRate = 0.8f + 0.4f * v.rng.uni();
            v.gainL.setTime (0.03f, fs);
            v.gainR.setTime (0.03f, fs);
        }

        slew = 1.0f - std::exp (-1.0f / (0.03f * fs));
        delaySlew = 1.0f - std::exp (-1.0f / (0.15f * fs));
        reset();
    }

    void reset() noexcept
    {
        analyser.reset();
        pv.reset();
        std::fill (env.begin(), env.end(), 1.0e-6f);
        peaks.count = 0;

        for (int i = 0; i < kVoices; ++i)
        {
            auto& v = voices[i];
            v.adder.reset();
            v.delay.clear();
            v.lp1.reset();
            v.lp2.reset();
            std::fill (v.rotPrev.begin(), v.rotPrev.end(), 0.0f);
            v.gainL.snap (0.0f);
            v.gainR.snap (0.0f);
            v.lpNow = v.lpTarget;
            v.delaySamples = v.delayNow = clampf (settings.layers[i].delayMs, 0.0f, 600.0f) * 0.001f * fs;
            v.drift = v.driftTarget = 0.0f;
        }
    }

    int getLatencySamples() const noexcept      { return ctx.size; }

    /** How loud each layer is right now (0 .. 1), for the display. */
    float getLayerActivity (int i) const noexcept   { return voices[std::clamp (i, 0, kVoices - 1)].shown; }

    void setSettings (const Settings& s) noexcept
    {
        settings = s;
        float sumSquares = 0.0f;

        for (int i = 0; i < kVoices; ++i)
        {
            const auto& l = s.layers[i];
            const int semis = (int) std::lround (l.pitch);
            const int cls = std::abs (semis) % 12;

            float group = 1.0f;
            if (cls == 7 || cls == 5)   group = s.fifth;
            else if (semis > 0)         group = s.upper;
            else if (semis < 0)         group = s.lower;

            const float densityFade = clamp01 (s.density - (float) i);
            const float g = clamp01 (l.level) * clampf (group, 0.0f, 2.0f) * densityFade;

            voices[i].targetGain = g;
            sumSquares += g * g;

            // the filter of a layer is always in its path: fully open it passes the sound
            // exactly, and it is moved, never switched
            voices[i].lpTarget = l.cutoffHz > 19000.0f ? 1.0f
                                                       : 1.0f - std::exp (-kTwoPi * clampf (l.cutoffHz, 20.0f, fs * 0.49f) / fs);
        }

        norm = 1.0f / std::sqrt (std::max (1.0f, sumSquares));
    }

    void process (const float* inL, const float* inR, float* outL, float* outR, int numSamples) noexcept
    {
        for (int n = 0; n < numSamples; ++n)
        {
            if (analyser.push (0.5f * (inL[n] + inR[n])))
                frame();

            float l = 0.0f, r = 0.0f;

            for (int i = 0; i < kVoices; ++i)
            {
                auto& v = voices[i];
                float x = v.adder.pop();

                // A delay time that changes is travelled to like a tape head: never faster than
                // half the speed of the sound, so a leap bends the pitch for a moment and does
                // not tear through the recording.
                v.delay.write (x);
                v.delayNow += clampf (delaySlew * (v.delaySamples - v.delayNow), -0.5f, 0.5f);
                x = v.delay.readLinear (v.delayNow + 1.0f);

                v.lpNow += slew * (v.lpTarget - v.lpNow);
                v.lp1.a = v.lp2.a = v.lpNow;
                x = v.lp2.lp (v.lp1.lp (x));

                l += x * v.gainL.next (v.targetL);
                r += x * v.gainR.next (v.targetR);
            }

            outL[n] = l;
            outR[n] = r;
        }
    }

private:
    struct Voice
    {
        OverlapAdder adder;
        std::vector<float> rotPrev, rotNow;
        DelayBuffer delay;
        OnePole lp1, lp2;
        Glide gainL, gainR;
        Rng rng;
        float targetGain = 0.0f, targetL = 0.0f, targetR = 0.0f, delaySamples = 0.0f, delayNow = 0.0f;
        float lfoPhase = 0.0f, lfoRate = 1.0f, drift = 0.0f, driftTarget = 0.0f, shown = 0.0f;
        float lpTarget = 1.0f, lpNow = 1.0f;
        bool sounding = false;
    };

    float envelopeAt (float bin) const noexcept
    {
        const float b = clampf (bin, 0.0f, (float) (ctx.bins - 2));
        const int i = (int) b;
        return lerp (env[(size_t) i], env[(size_t) i + 1], b - (float) i) + 1.0e-9f;
    }

    void frame() noexcept
    {
        analyser.spectrum (inSpec.data(), ctx);
        pv.run (inSpec.data(), ctx);

        const int bins = ctx.bins;
        const float* mag = pv.mag.data();

        // ---- the peaks of the voice and the stretch of spectrum that belongs to each
        peaks.find (mag, bins);

        // ---- the formants: the envelope over the peaks, smoothed in frequency and in time
        const int w = std::clamp ((int) std::lround (280.0f / binHz), 2, 96);

        for (int k = 0; k < bins; ++k)
        {
            const int a = std::max (0, k - w), b = std::min (bins - 1, k + w);
            float m = 0.0f;

            for (int i = a; i <= b; ++i)
                m = std::max (m, mag[i]);

            envRaw[(size_t) k] = m;
        }

        envSum[0] = 0.0f;
        for (int k = 0; k < bins; ++k)
            envSum[(size_t) k + 1] = envSum[(size_t) k] + envRaw[(size_t) k];

        for (int k = 0; k < bins; ++k)
        {
            const int a = std::max (0, k - w), b = std::min (bins - 1, k + w);
            const float smooth = (envSum[(size_t) b + 1] - envSum[(size_t) a]) / (float) (b - a + 1);
            env[(size_t) k] += 0.5f * (smooth - env[(size_t) k]);
        }

        // ---- the layers
        const auto& s = settings;
        const float random = clamp01 (s.random), mod = clamp01 (s.mod);

        for (int i = 0; i < kVoices; ++i)
        {
            auto& v = voices[i];
            const auto& l = s.layers[i];

            // slow wander, different for every layer
            if (v.rng.uni() < hopSeconds * 0.9f)
                v.driftTarget = v.rng.bi();

            v.drift += 0.06f * (v.driftTarget - v.drift);

            v.lfoPhase += kTwoPi * clampf (s.modRateHz, 0.02f, 12.0f) * v.lfoRate * hopSeconds;
            if (v.lfoPhase > kTwoPi) v.lfoPhase -= kTwoPi;

            const float cents = l.fine + mod * 18.0f * std::sin (v.lfoPhase) + random * 24.0f * v.drift;
            const float semis = clampf (l.pitch + cents * 0.01f + s.pitchOffset, -36.0f, 36.0f);

            const float gain = v.targetGain * norm * (1.0f + random * 0.3f * v.drift);
            float gl, gr;
            panGains (clampf (l.pan * clamp01 (s.spread), -1.0f, 1.0f), gl, gr);
            v.targetL = gain * gl * 1.4142f;
            v.targetR = gain * gr * 1.4142f;
            v.delaySamples = clampf (l.delayMs * (1.0f + random * 0.08f * v.drift), 0.0f, 600.0f) * 0.001f * fs;
            v.shown = clamp01 (gain);

            const bool wanted = v.targetGain > 1.0e-4f;

            if (wanted || v.sounding)
                synthesise (v, semitonesToRatio (semis), semitonesToRatio (clampf (l.formant, -24.0f, 24.0f)));

            v.sounding = wanted;
        }
    }

    void synthesise (Voice& v, float ratio, float formantRatio) noexcept
    {
        const int bins = ctx.bins;
        float* out = work.data();
        std::fill (out, out + 2 * bins, 0.0f);

        moveLobes (inSpec.data(), out, peaks, pv.freq.data(), ctx, v.rotPrev, v.rotNow,
                   [this, ratio, formantRatio] (int, float fp, float& r, float& gain)
                   {
                       // the partial moves, the formant it sat under does not (unless asked to)
                       r = ratio;
                       gain = clampf (envelopeAt (fp * ratio / formantRatio) / envelopeAt (fp), 0.125f, 8.0f);
                   });

        out[0] = out[1] = 0.0f;
        out[2 * (bins - 1) + 1] = 0.0f;
        v.adder.add (out, ctx, 1.0f);
    }
    float fs = 48000.0f, binHz = 23.4f, hopSeconds = 0.0107f, norm = 1.0f, slew = 0.001f, delaySlew = 0.0001f;
    FftContext ctx;
    FrameAnalyser analyser;
    PvAnalysis pv;
    Settings settings;
    Voice voices[kVoices];
    std::vector<float> inSpec, work, envRaw, envSum, env;
    PeakMap peaks;
};

} // namespace vox::dsp
