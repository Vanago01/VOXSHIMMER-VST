#pragma once

#include "ReverseAtmosphere.h"

namespace vox::dsp
{

/** Engine 5: granular cloud.

    The last eleven seconds of the voice are kept in memory and played back as grains:
    short windowed pieces, each with its own place, pitch, direction and position in the
    stereo field. SPEED decides how the reading point travels through the memory (at 100 %
    it keeps up with the singer, at 0 % it stands still, below zero it walks backwards),
    FREEZE stops the recording, and the grains go on for ever.

    Seven modes change how grains are scheduled and shaped, not just a few numbers. */
class GranularCloud
{
public:
    static constexpr int kMaxGrains = 64, kDots = 24;

    enum Mode { smooth, scattered, frozen, reverse, rhythmic, randomised, atmospheric };

    struct Settings
    {
        int   mode = smooth;
        float sizeMs = 120.0f;
        float density = 30.0f;              // grains per second
        float position = 0.1f;              // 0 .. 1: how far back in the memory
        float random = 0.25f;
        float pitchSemitones = 0.0f;
        float speed = 1.0f;                 // -2 .. 2
        float overlap = 0.7f;
        float direction = 0.0f;             // chance of a grain running backwards
        float feedback = 0.0f;
        float spread = 0.7f;
        bool  freeze = false;
        double bpm = 120.0;
        double ppq = 0.0;
        bool  playing = false;
    };

    void prepare (double sampleRate)
    {
        fs = (float) sampleRate;

        for (auto& b : buffer)
            b.prepare ((int) (kTextureSeconds * fs));

        usable = (float) buffer[0].capacity() - 512.0f;

        for (auto& d : dc)
            d.prepare (fs);

        normGlide.setTime (0.08f, fs);
        reset();
    }

    void reset() noexcept
    {
        for (auto& b : buffer)  b.clear();
        for (auto& d : dc)      d.reset();
        for (auto& g : grains)  g.active = false;

        scan = 0.0;
        countdown = 0.0f;
        fbL = fbR = 0.0f;
        lastStep = -1;
        recordedSeconds = 0.0f;
        inputLevel = 0.0f;
        recGain = 1.0f;
        feedbackNow = -1.0f;        // (taken as it is the next time round)
        clock = 0.0;
        numActive = 0;

        for (auto& d : dots)
            d.amp.store (0.0f, std::memory_order_relaxed);
    }

    void setSettings (const Settings& s) noexcept   { settings = s; }
    int getNumActive() const noexcept               { return numActive; }

    /** A few of the grains that are sounding, for the display. */
    bool getDot (int i, float& position, float& pan, float& amp) const noexcept
    {
        const auto& d = dots[(size_t) std::clamp (i, 0, kDots - 1)];
        position = d.pos.load (std::memory_order_relaxed);
        pan = d.pan.load (std::memory_order_relaxed);
        amp = d.amp.load (std::memory_order_relaxed);
        return amp > 0.001f;
    }

    void process (const float* inL, const float* inR, float* outL, float* outR, int numSamples) noexcept
    {
        const auto& s = settings;
        const int mode = std::clamp (s.mode, 0, (int) atmospheric);
        // ---- how loud the input is, and how much of it has been recorded
        float blockPeak = 0.0f;
        for (int n = 0; n < numSamples; ++n)
            blockPeak = std::max (blockPeak, std::max (std::abs (inL[n]), std::abs (inR[n])));

        const float blockSeconds = (float) numSamples / fs;
        inputLevel = blockPeak > inputLevel ? blockPeak : inputLevel * std::exp (-blockSeconds / 0.25f);

        // FROZEN mode records while there is a voice and holds the moment it stops. Either way
        // a freeze only takes hold once there is something in the memory to keep.
        const bool wantsHold = s.freeze || (mode == frozen && inputLevel < 0.004f);
        const bool holding = wantsHold && recordedSeconds > 0.25f;

        if (! holding && blockPeak > 0.002f)
            recordedSeconds += blockSeconds;
        const float random = clamp01 (s.random);

        // ---- what the mode makes of the controls
        float sizeSec = clampf (s.sizeMs, 2.0f, 4000.0f) * 0.001f;
        float density = clampf (s.density, 0.2f, 400.0f);
        float speed = clampf (s.speed, -2.0f, 2.0f);

        if (mode == atmospheric)
        {
            sizeSec = std::min (2.5f, sizeSec * 3.0f);
            density = std::max (density * 0.5f, 5.0f / sizeSec);     // long grains, always several at once
            speed *= 0.5f;
        }

        const float taper = mode == atmospheric ? 1.0f : 0.1f + 0.9f * clamp01 (s.overlap);
        const float sizeSamples = sizeSec * fs;
        const float feedback = clampf (s.feedback, 0.0f, 0.95f);
        const float lookback = clamp01 (s.position) * 6.0f * fs;
        const double window = 3.0 * (double) fs;
        const float slew = 1.0f - std::exp (-1.0f / (0.03f * fs));
        const float recStep = 1.0f / (0.010f * fs);

        if (feedbackNow < 0.0f)
            feedbackNow = feedback;

        const float expected = density * sizeSec * (1.0f - 0.5f * taper) * (mode == rhythmic ? 0.35f : 1.0f);
        const float norm = 1.0f / std::sqrt (std::max (1.0f, expected));

        // ---- rhythmic mode: grains fall on a grid of the host tempo
        const double bpm = s.bpm > 20.0 && s.bpm < 999.0 ? s.bpm : 120.0;
        double stepBeats = 1.0;
        {
            const double perBeat = (double) density * 60.0 / bpm;        // wanted grains per beat
            static constexpr double grid[] { 0.25, 0.5, 1.0, 2.0, 3.0, 4.0, 6.0, 8.0 };
            double best = grid[0];

            for (double g : grid)
                if (std::abs (std::log (g / perBeat)) < std::abs (std::log (best / perBeat)))
                    best = g;

            stepBeats = 1.0 / best;
        }

        if (s.playing)
            clock = s.ppq;

        const double beatsPerSample = bpm / (60.0 * (double) fs);

        for (int n = 0; n < numSamples; ++n)
        {
            // the recording fades out and in again around a hold, so the memory never has a cut in it
            recGain = holding ? std::max (0.0f, recGain - recStep) : std::min (1.0f, recGain + recStep);
            const bool stopped = recGain <= 0.0f;

            if (! stopped)
            {
                buffer[0].write ((inL[n] + fbL) * recGain);
                buffer[1].write ((inR[n] + fbR) * recGain);
            }

            scan += (stopped ? 0.0 : 1.0) - (double) speed;
            if (scan >= window) scan -= window;
            if (scan < 0.0)     scan += window;

            // ---- schedule
            if (mode == rhythmic)
            {
                clock += beatsPerSample;
                const int step = (int) std::floor (clock / stepBeats);

                if (step != lastStep)
                {
                    lastStep = step;
                    spawn (s, mode, sizeSamples, lookback, taper, random, stopped);

                    if (rng.uni() < 0.35f * random)
                        spawn (s, mode, sizeSamples * 0.5f, lookback, taper, random, stopped);
                }
            }
            else
            {
                countdown -= 1.0f;

                if (countdown <= 0.0f)
                {
                    const float jitter = mode == scattered ? 1.0f
                                       : mode == randomised ? 0.8f
                                       : mode == atmospheric ? 0.6f
                                       : 0.1f + 0.5f * random;

                    // (scattered grains arrive like raindrops: exponentially spaced)
                    const float gap = mode == scattered ? -std::log (std::max (1.0e-4f, rng.uni()))
                                                        : 1.0f + jitter * rng.bi();
                    countdown += std::max (1.0f, fs / density * std::max (0.05f, gap));
                    spawn (s, mode, sizeSamples, lookback, taper, random, stopped);
                }
            }

            // ---- play
            float l = 0.0f, r = 0.0f;

            for (auto& g : grains)
            {
                if (! g.active)
                    continue;

                const float env = envelope (g);
                float sl, sr;

                if (g.whole)
                {
                    const int a = (int) g.address;
                    sl = buffer[0].at (a);
                    sr = buffer[1].at (a);
                }
                else
                {
                    sl = buffer[0].atHermite (g.address);
                    sr = buffer[1].atHermite (g.address);
                }

                l += sl * env * g.gainL;
                r += sr * env * g.gainR;

                g.address += g.rate;
                g.phase += g.phaseInc;

                if (g.phase >= 1.0f)
                    g.active = false;
            }

            const float gn = normGlide.next (norm);
            l *= gn;
            r *= gn;

            feedbackNow += slew * (feedback - feedbackNow);
            fbL = softSat (dc[0].process (l) * feedbackNow);
            fbR = softSat (dc[1].process (r) * feedbackNow);

            outL[n] = l;
            outR[n] = r;
        }

        publishDots (lookback);
    }

private:
    struct Grain
    {
        double address = 0.0, rate = 1.0;
        float phase = 0.0f, phaseInc = 0.0f, gainL = 0.0f, gainR = 0.0f, taper = 1.0f, pan = 0.0f;
        bool active = false, whole = true, percussive = false;
    };

    struct Dot
    {
        std::atomic<float> pos { 0.0f }, pan { 0.0f }, amp { 0.0f };
    };

    static float envelope (const Grain& g) noexcept
    {
        const float ph = g.phase;

        if (g.percussive)
        {
            const float body = ph < 0.02f ? ph * 50.0f : std::exp (-5.5f * (ph - 0.02f));
            const float tail = ph > 0.9f ? (1.0f - ph) * 10.0f : 1.0f;
            return body * tail;
        }

        const float edge = 0.5f * g.taper;

        if (ph < edge)          return hann (0.5f * ph / edge);
        if (ph > 1.0f - edge)   return hann (0.5f * (1.0f - ph) / edge);
        return 1.0f;
    }

    void spawn (const Settings& s, int mode, float sizeSamples, float lookback, float taper, float random, bool holding) noexcept
    {
        Grain* g = nullptr;

        for (auto& candidate : grains)
            if (! candidate.active)
            {
                g = &candidate;
                break;
            }

        if (g == nullptr)
            return;                 // the cloud is full: this grain is not born

        // ---- pitch
        float semis = clampf (s.pitchSemitones, -36.0f, 36.0f);

        if (mode == randomised || mode == atmospheric)
        {
            static constexpr float choices[] { 12.0f, -12.0f, 7.0f, 19.0f, -5.0f, 24.0f };
            const float chance = mode == randomised ? 0.25f + 0.6f * random : 0.5f * random;

            if (rng.uni() < chance)
                semis += choices[rng.nextInt() % (mode == randomised ? 6u : 3u)];
        }
        else if (mode == scattered)
        {
            semis += 0.35f * random * rng.bi();
        }

        const float ratio = semitonesToRatio (clampf (semis, -36.0f, 36.0f));

        // ---- direction
        bool backwards = mode == reverse;

        if (mode == randomised)         backwards = rng.uni() < 0.5f;
        else if (mode != reverse)       backwards = rng.uni() < clamp01 (s.direction);

        // ---- length
        float sizeJitter = mode == scattered ? 0.5f * random
                         : mode == randomised ? 0.7f
                         : 0.15f * random;
        float size = std::max (32.0f, sizeSamples * (1.0f + sizeJitter * rng.bi()));
        size = std::min (size, 0.3f * usable / std::max (1.0f, ratio));

        // ---- place: behind the write head, never where the head will pass while the grain sounds
        const float spray = fs * (mode == scattered ? 0.3f + 2.0f * random
                                : mode == randomised ? 3.0f * random
                                : mode == atmospheric ? 0.1f + 1.5f * random
                                : mode == frozen ? 0.02f + 0.3f * random
                                : 0.06f * random);

        const float read = size * ratio;                // how much memory the grain covers
        float distance = lookback + (float) scan + spray * rng.uni();
        const float nearest = (backwards || holding) ? 64.0f : std::max (64.0f, (ratio - 1.0f) * size + 64.0f);
        const float furthest = usable - (backwards ? read : 0.0f) - 64.0f;

        distance = clampf (distance, nearest, std::max (nearest, furthest));

        if (holding && ! backwards)
            distance = std::max (distance, read + 64.0f);       // stay inside what was recorded

        const int head = buffer[0].writeIndex();
        g->address = (double) head - (double) distance;
        g->rate = backwards ? -(double) ratio : (double) ratio;
        g->whole = std::abs (ratio - 1.0f) < 1.0e-4f;

        if (g->whole)
            g->address = std::floor (g->address);

        g->phase = 0.0f;
        g->phaseInc = 1.0f / size;
        g->taper = taper;
        g->percussive = mode == rhythmic;

        const float width = clamp01 (s.spread) * (mode == smooth ? 0.7f : 1.0f);
        g->pan = rng.bi() * width;
        float gl, gr;
        panGains (g->pan, gl, gr);

        const float level = 1.0f - (mode == scattered || mode == randomised ? 0.5f : 0.2f) * random * rng.uni();
        g->gainL = gl * level * 1.4142f;
        g->gainR = gr * level * 1.4142f;
        g->active = true;
    }

    void publishDots (float lookback) noexcept
    {
        const int head = buffer[0].writeIndex();
        const int mask = buffer[0].sizeMask();
        int shown = 0, count = 0;

        for (const auto& g : grains)
        {
            if (! g.active)
                continue;

            ++count;

            if (shown < kDots)
            {
                const int behind = (head - (int) g.address) & mask;
                auto& d = dots[(size_t) shown++];
                d.pos.store (clamp01 ((float) behind / std::max (1.0f, usable)), std::memory_order_relaxed);
                d.pan.store (g.pan, std::memory_order_relaxed);
                d.amp.store (envelope (g), std::memory_order_relaxed);
            }
        }

        for (int i = shown; i < kDots; ++i)
            dots[(size_t) i].amp.store (0.0f, std::memory_order_relaxed);

        numActive = count;
        (void) lookback;
    }

    float fs = 48000.0f, usable = 0.0f, countdown = 0.0f, fbL = 0.0f, fbR = 0.0f, recordedSeconds = 0.0f, inputLevel = 0.0f;
    float recGain = 1.0f, feedbackNow = -1.0f;
    double scan = 0.0, clock = 0.0;
    int lastStep = -1, numActive = 0;
    Settings settings;
    DelayBuffer buffer[2];
    DcBlocker dc[2];
    Glide normGlide;
    Rng rng { 0x6A09E667u };
    Grain grains[kMaxGrains];
    std::array<Dot, kDots> dots;
};

} // namespace vox::dsp
