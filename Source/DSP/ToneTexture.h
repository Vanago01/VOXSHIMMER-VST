#pragma once

#include <juce_dsp/juce_dsp.h>
#include "Common.h"

namespace vox::dsp
{

/** Engine 8: tone and texture.

    The wet signal: high-pass and low-pass with resonance, a four-band EQ (shelves on the
    outside, bells in the middle), saturation in three flavours, tape colour (wow, flutter,
    head bump, soft highs), a harmonic enhancer for air, bit and rate reduction, and a noise
    layer that breathes with the sound and is silent when the sound is.

    The dry voice has a smaller chain of its own. With everything at rest it is not touched
    at all: what goes in comes out, bit for bit.

    Everything that bends the waveform runs oversampled (2x or 4x) when asked to.

    Nothing here ever steps. A setting that leaps (a preset, a click on a dial, a square LFO)
    is followed over a few hundredths of a second: filters move their coefficients sample by
    sample, amounts are ramped, and a section that comes into the path or leaves it - a
    filter switched in at the end of its range, the saturation stage, the oversampler behind
    it - is cross-faded in and out. */
class ToneTexture
{
public:
    static constexpr int kBands = 4, kMaxBlock = 256;

    enum Saturation { warm, tape, softClip };

    struct Settings
    {
        float hpHz = 90.0f, lpHz = 17000.0f, resonance = 0.1f;
        float eqFreq[kBands] { 120.0f, 500.0f, 2500.0f, 9000.0f };
        float eqGain[kBands] { 0.0f, 0.0f, 0.0f, 0.0f };
        float eqQ[kBands] { 0.7f, 1.0f, 1.0f, 0.7f };
        float drive = 0.0f;
        int   saturation = warm;
        float tapeAmount = 0.0f, exciter = 0.0f;
        float bits = 24.0f, rateReduce = 1.0f, noise = 0.0f;
        float dryHpHz = 20.0f, dryLpHz = 20000.0f, dryDrive = 0.0f, dryAirDb = 0.0f;
        int   oversampling = 1;             // 0 = off, 1 = 2x, 2 = 4x
    };

    void prepare (double sampleRate)
    {
        fs = (float) sampleRate;
        using Os = juce::dsp::Oversampling<float>;

        for (int i = 0; i < 2; ++i)
        {
            wetOs[i] = std::make_unique<Os> ((size_t) 2, (size_t) (i + 1), Os::filterHalfBandPolyphaseIIR, true, false);
            dryOs[i] = std::make_unique<Os> ((size_t) 2, (size_t) (i + 1), Os::filterHalfBandPolyphaseIIR, true, false);
            wetOs[i]->initProcessing ((size_t) kMaxBlock);
            dryOs[i]->initProcessing ((size_t) kMaxBlock);
        }

        for (auto& d : tapeDelay)   d.prepare ((int) (0.020f * fs) + 16);
        for (auto& d : wetDc)       d.prepare (fs);
        for (auto& d : dryDc)       d.prepare (fs);
        for (auto& f : noiseLp)     f.setCutoff (2500.0f, fs);

        for (auto* s : { &hpStage, &lpStage, &bendStage, &tapeStage, &dryHpStage, &dryLpStage, &dryDriveStage })
            s->setTime (0.012f, fs);

        noiseEnv.setTimes (5.0f, 400.0f, fs);
        perSample = 1.0f - std::exp (-1.0f / (0.02f * fs));
        reset();
    }

    void reset() noexcept
    {
        resetWet();

        for (auto& f : dryHp)       f.reset();
        for (auto& f : dryLp)       f.reset();
        for (auto& f : dryAir)      f.reset();
        for (auto& d : dryDc)       d.reset();
        for (auto& o : dryOs)       if (o) o->reset();

        dryStarted = false;         // the next settings are taken as they are, without a glide
    }

    /** Clears the memory of the wet chain only: for when it is moved to another place in the
        signal path, or restarted in the middle of a sound. The dry voice never stops, so its
        filters, and the glides they are on, are left alone. */
    void resetWet() noexcept
    {
        for (auto& f : hp)          f.reset();
        for (auto& f : lp)          f.reset();
        for (auto& ch : eq)         for (auto& b : ch) b.reset();
        for (auto& f : bump)        f.reset();
        for (auto& f : tapeLp)      f.reset();
        for (auto& f : exHp)        f.reset();
        for (auto& f : noiseLp)     f.reset();
        for (auto& d : tapeDelay)   d.clear();
        for (auto& d : wetDc)       d.reset();
        for (auto& o : wetOs)       if (o) o->reset();

        held[0] = held[1] = 0.0f;
        holdPhase = 1.0f;
        noiseEnv.env = 0.0f;
        noiseNow = 0.0f;
        wetStarted = false;
    }

    /** Called once for every stretch of audio; 'samples' is how long that stretch is. */
    void setSettings (const Settings& s, int samples) noexcept
    {
        settings = s;
        samples = std::max (1, samples);
        const float pace = 1.0f - std::exp (-(float) samples / (0.03f * fs));

        // ---- the wet chain
        {
            Wet to;
            to.hpLog = std::log (clampf (s.hpHz, 10.0f, 20000.0f));
            to.lpLog = std::log (clampf (s.lpHz, 100.0f, 22000.0f));
            to.resonance = clamp01 (s.resonance);
            to.tape = clamp01 (s.tapeAmount);
            to.drive = clamp01 (s.drive);
            to.exciter = clamp01 (s.exciter);

            for (int b = 0; b < kBands; ++b)
            {
                to.eqLog[b] = std::log (clampf (s.eqFreq[b], 10.0f, 22000.0f));
                to.eqGain[b] = s.eqGain[b];
                to.eqQ[b] = s.eqQ[b];
            }

            const bool first = ! wetStarted;
            bool moved = first;

            if (first)
            {
                wet = to;
                wetStarted = true;
                wetOversampling = std::clamp (s.oversampling, 0, 2);
                wetSaturation = s.saturation;
                exciterRate = 0.0f;

                hpStage.snap (s.hpHz > 21.0f);
                lpStage.snap (s.lpHz < 19900.0f);
                bendStage.snap (bendWanted (s));
                tapeStage.snap (s.tapeAmount > 0.001f);
                tapeDepth = to.tape;
                wetShape = shapeFor (to.drive, to.exciter, to.tape);

                for (auto& a : eqAsleep)
                    a = false;
            }
            else
            {
                moved = approach (wet.hpLog, to.hpLog, pace, 1.0e-4f) | approach (wet.lpLog, to.lpLog, pace, 1.0e-4f)
                      | approach (wet.resonance, to.resonance, pace, 1.0e-4f) | approach (wet.tape, to.tape, pace, 1.0e-4f);

                approach (wet.drive, to.drive, pace, 1.0e-5f);
                approach (wet.exciter, to.exciter, pace, 1.0e-5f);

                for (int b = 0; b < kBands; ++b)
                    moved |= approach (wet.eqLog[b], to.eqLog[b], pace, 1.0e-4f) | approach (wet.eqGain[b], to.eqGain[b], pace, 2.0e-3f)
                           | approach (wet.eqQ[b], to.eqQ[b], pace, 1.0e-4f);
            }

            if (moved)
            {
                const int over = first ? 0 : samples;
                const float q = 0.7071f * std::pow (12.0f, wet.resonance);
                const float tapeHz = 19000.0f * std::pow (7000.0f / 19000.0f, wet.tape);
                Biquad shape;

                for (int ch = 0; ch < 2; ++ch)
                {
                    hp[ch].glideTo (std::exp (wet.hpLog), q, fs, over);
                    lp[ch].glideTo (std::exp (wet.lpLog), q, fs, over);

                    shape.setLowShelf (std::exp (wet.eqLog[0]), wet.eqQ[0], wet.eqGain[0], fs);
                    eq[ch][0].glideTo (shape, over);
                    shape.setPeak (std::exp (wet.eqLog[1]), wet.eqQ[1], wet.eqGain[1], fs);
                    eq[ch][1].glideTo (shape, over);
                    shape.setPeak (std::exp (wet.eqLog[2]), wet.eqQ[2], wet.eqGain[2], fs);
                    eq[ch][2].glideTo (shape, over);
                    shape.setHighShelf (std::exp (wet.eqLog[3]), wet.eqQ[3], wet.eqGain[3], fs);
                    eq[ch][3].glideTo (shape, over);

                    shape.setLowShelf (90.0f, 0.7071f, 2.5f * wet.tape, fs);
                    bump[ch].glideTo (shape, over);
                    tapeLp[ch].setCutoff (tapeHz, fs);
                    tapeLp[ch + 2].setCutoff (tapeHz, fs);
                }
            }
        }

        // ---- the dry voice's own chain
        {
            Dry to;
            to.hpLog = std::log (clampf (s.dryHpHz, 10.0f, 20000.0f));
            to.lpLog = std::log (clampf (s.dryLpHz, 100.0f, 22000.0f));
            to.airDb = s.dryAirDb;
            to.drive = clamp01 (s.dryDrive);

            const bool first = ! dryStarted;
            bool moved = first;

            if (first)
            {
                dry = to;
                dryStarted = true;
                dryOversampling = std::clamp (s.oversampling, 0, 2);
                dryHpStage.snap (s.dryHpHz > 21.0f);
                dryLpStage.snap (s.dryLpHz < 19900.0f);
                dryDriveStage.snap (s.dryDrive > 0.001f);
                dryShape = dryShapeFor (to.drive);
                dryAirAsleep = false;
            }
            else
            {
                moved = approach (dry.hpLog, to.hpLog, pace, 1.0e-4f) | approach (dry.lpLog, to.lpLog, pace, 1.0e-4f)
                      | approach (dry.airDb, to.airDb, pace, 2.0e-3f);

                approach (dry.drive, to.drive, pace, 1.0e-5f);
            }

            if (moved)
            {
                const int over = first ? 0 : samples;
                Biquad shape;
                shape.setHighShelf (9000.0f, 0.7071f, dry.airDb, fs);

                for (int ch = 0; ch < 2; ++ch)
                {
                    dryHp[ch].glideTo (std::exp (dry.hpLog), 0.7071f, fs, over);
                    dryLp[ch].glideTo (std::exp (dry.lpLog), 0.7071f, fs, over);
                    dryAir[ch].glideTo (shape, over);
                }
            }
        }
    }

    // ------------------------------------------------------------------------------------
    void processWet (float* left, float* right, int numSamples) noexcept
    {
        const auto& s = settings;
        float* io[2] { left, right };
        numSamples = std::min (numSamples, kMaxBlock);
        float blend[kMaxBlock];

        // ---- high-pass and low-pass: at the end of their range they leave the path
        hpStage.aim (s.hpHz > 21.0f);
        lpStage.aim (s.lpHz < 19900.0f);
        filterStage (hpStage, hp, io, numSamples, true, blend);
        filterStage (lpStage, lp, io, numSamples, false, blend);

        // ---- EQ: a band at 0 dB is exactly nothing, so a band simply runs while it has any gain
        for (int b = 0; b < kBands; ++b)
        {
            if (wet.eqGain[b] == 0.0f && eq[0][b].moving == 0 && eq[1][b].moving == 0)
            {
                eqAsleep[b] = true;
                continue;
            }

            if (eqAsleep[b])
            {
                eqAsleep[b] = false;
                eq[0][b].reset();
                eq[1][b].reset();
            }

            for (int ch = 0; ch < 2; ++ch)
            {
                float* x = io[ch];
                auto& band = eq[ch][b];

                for (int n = 0; n < numSamples; ++n)
                    x[n] = band.process (x[n]);
            }
        }

        // ---- everything that bends the waveform. A change of oversampling or of the kind of
        //      saturation waits until the stage has faded out of the path.
        {
            const int stageWanted = std::clamp (s.oversampling, 0, 2);
            const bool same = stageWanted == wetOversampling && s.saturation == wetSaturation;
            bendStage.aim (same && bendWanted (s));

            if (bendStage.resting())
            {
                bendStage.asleep = true;
                wetOversampling = stageWanted;
                wetSaturation = s.saturation;
            }
            else
            {
                if (bendStage.asleep)
                {
                    bendStage.asleep = false;

                    for (auto& f : exHp)    f.reset();
                    for (auto& d : wetDc)   d.reset();
                    for (auto& o : wetOs)   if (o) o->reset();
                }

                const float rate = fs * (float) (1 << wetOversampling);

                if (rate != exciterRate)
                {
                    exciterRate = rate;

                    for (auto& f : exHp)
                        f.setCutoff (3500.0f, rate);
                }

                const Shape to = shapeFor (wet.drive, wet.exciter, wet.tape);
                const bool fully = bendStage.fill (blend, numSamples);
                float keep[2][kMaxBlock];

                if (! fully)
                {
                    std::copy (left, left + numSamples, keep[0]);
                    std::copy (right, right + numSamples, keep[1]);
                }

                if (wetOversampling > 0)
                {
                    juce::dsp::AudioBlock<float> block (io, (size_t) 2, (size_t) numSamples);
                    auto up = wetOs[wetOversampling - 1]->processSamplesUp (block);
                    bend (up.getChannelPointer (0), up.getChannelPointer (1), (int) up.getNumSamples(), wetShape, to, wetSaturation);
                    wetOs[wetOversampling - 1]->processSamplesDown (block);
                }
                else
                {
                    bend (left, right, numSamples, wetShape, to, wetSaturation);
                }

                for (int n = 0; n < numSamples; ++n)
                {
                    left[n] = wetDc[0].process (left[n]);
                    right[n] = wetDc[1].process (right[n]);
                }

                if (! fully)
                    for (int n = 0; n < numSamples; ++n)
                    {
                        left[n] = keep[0][n] + blend[n] * (left[n] - keep[0][n]);
                        right[n] = keep[1][n] + blend[n] * (right[n] - keep[1][n]);
                    }
            }

            wetShape = shapeFor (wet.drive, wet.exciter, wet.tape);
        }

        // ---- tape: the transport is never quite steady, the head has its bump, the highs go soft
        tapeStage.aim (s.tapeAmount > 0.001f);

        if (tapeStage.resting())
        {
            tapeStage.asleep = true;

            // (the line is fed all the time: when the tape comes in, the last few milliseconds
            //  are already on it, and nothing begins with a step)
            for (int n = 0; n < numSamples; ++n)
            {
                tapeDelay[0].write (left[n]);
                tapeDelay[1].write (right[n]);
            }
        }
        else
        {
            if (tapeStage.asleep)
            {
                tapeStage.asleep = false;
                tapeDepth = 0.0f;

                for (auto& f : bump)        f.reset();
                for (auto& f : tapeLp)      f.reset();
            }

            const bool fully = tapeStage.fill (blend, numSamples);
            const float wowInc = kTwoPi * 0.55f / fs, flutterInc = kTwoPi * 6.3f / fs;
            const float base = 0.004f * fs + 2.0f;

            for (int n = 0; n < numSamples; ++n)
            {
                wowPhase += wowInc;
                flutterPhase += flutterInc;
                if (wowPhase > kTwoPi) wowPhase -= kTwoPi;
                if (flutterPhase > kTwoPi) flutterPhase -= kTwoPi;

                tapeDepth += perSample * (wet.tape - tapeDepth);
                const float wobble = 0.0006f * std::sin (wowPhase) + 0.00011f * std::sin (flutterPhase);
                const float delay = base + tapeDepth * wobble * fs;

                tapeDelay[0].write (left[n]);
                tapeDelay[1].write (right[n]);

                float l = tapeDelay[0].readHermite (delay + 1.0f);
                float r = tapeDelay[1].readHermite (delay * 1.003f + 1.0f);

                l = tapeLp[2].lp (tapeLp[0].lp (bump[0].process (l)));
                r = tapeLp[3].lp (tapeLp[1].lp (bump[1].process (r)));

                if (fully)
                {
                    left[n] = l;
                    right[n] = r;
                }
                else
                {
                    left[n] += blend[n] * (l - left[n]);
                    right[n] += blend[n] * (r - right[n]);
                }
            }
        }

        // ---- bit and rate reduction
        if (s.bits < 23.9f || s.rateReduce > 1.01f)
        {
            const float levels = std::exp2 (clampf (s.bits, 2.0f, 24.0f) - 1.0f);
            const float step = 1.0f / std::max (1.0f, s.rateReduce);
            const bool crush = s.bits < 23.9f;

            for (int n = 0; n < numSamples; ++n)
            {
                holdPhase += step;

                if (holdPhase >= 1.0f)
                {
                    holdPhase -= 1.0f;
                    held[0] = crush ? std::round (left[n] * levels) / levels : left[n];
                    held[1] = crush ? std::round (right[n] * levels) / levels : right[n];
                }

                left[n] = held[0];
                right[n] = held[1];
            }
        }

        // ---- noise that follows the sound
        const float noiseWanted = clamp01 (s.noise) * 0.09f;

        if (noiseWanted > 1.0e-5f || noiseNow > 1.0e-6f)
        {
            for (int n = 0; n < numSamples; ++n)
            {
                noiseNow += perSample * (noiseWanted - noiseNow);
                const float env = std::min (1.0f, noiseEnv.process (std::max (std::abs (left[n]), std::abs (right[n])) * 4.0f));
                const float nl = rng.bi(), nr = rng.bi();
                left[n]  += noiseNow * env * (noiseLp[0].lp (nl) * 1.6f + 0.25f * nl);
                right[n] += noiseNow * env * (noiseLp[1].lp (nr) * 1.6f + 0.25f * nr);
            }
        }
        else
        {
            noiseNow = 0.0f;
        }
    }

    // ------------------------------------------------------------------------------------
    void processDry (float* left, float* right, int numSamples) noexcept
    {
        const auto& s = settings;
        float* io[2] { left, right };
        numSamples = std::min (numSamples, kMaxBlock);
        float blend[kMaxBlock];

        dryHpStage.aim (s.dryHpHz > 21.0f);
        dryLpStage.aim (s.dryLpHz < 19900.0f);
        filterStage (dryHpStage, dryHp, io, numSamples, true, blend);
        filterStage (dryLpStage, dryLp, io, numSamples, false, blend);

        // air: a shelf at 0 dB is exactly nothing
        if (dry.airDb == 0.0f && dryAir[0].moving == 0 && dryAir[1].moving == 0)
        {
            dryAirAsleep = true;
        }
        else
        {
            if (dryAirAsleep)
            {
                dryAirAsleep = false;
                dryAir[0].reset();
                dryAir[1].reset();
            }

            for (int ch = 0; ch < 2; ++ch)
            {
                float* x = io[ch];

                for (int n = 0; n < numSamples; ++n)
                    x[n] = dryAir[ch].process (x[n]);
            }
        }

        // warmth. A change of oversampling waits until the stage has faded out of the path.
        const int stageWanted = std::clamp (s.oversampling, 0, 2);
        dryDriveStage.aim (stageWanted == dryOversampling && s.dryDrive > 0.001f);

        if (dryDriveStage.resting())
        {
            dryDriveStage.asleep = true;
            dryOversampling = stageWanted;
        }
        else
        {
            if (dryDriveStage.asleep)
            {
                dryDriveStage.asleep = false;

                for (auto& d : dryDc)   d.reset();
                for (auto& o : dryOs)   if (o) o->reset();
            }

            const DryShape to = dryShapeFor (dry.drive);
            const bool fully = dryDriveStage.fill (blend, numSamples);
            float keep[2][kMaxBlock];

            if (! fully)
            {
                std::copy (left, left + numSamples, keep[0]);
                std::copy (right, right + numSamples, keep[1]);
            }

            const auto warmth = [] (float* x, int count, const DryShape& from, const DryShape& until)
            {
                const float inv = 1.0f / (float) std::max (1, count);
                float pre = from.pre, post = from.post, mix = from.blend;
                const float dPre = (until.pre - from.pre) * inv, dPost = (until.post - from.post) * inv, dMix = (until.blend - from.blend) * inv;

                for (int n = 0; n < count; ++n)
                {
                    pre += dPre;
                    post += dPost;
                    mix += dMix;

                    const float in = x[n] * pre;
                    x[n] = lerp (x[n], softSat (in + 0.14f * in * in) * post, mix);
                }
            };

            if (dryOversampling > 0)
            {
                juce::dsp::AudioBlock<float> block (io, (size_t) 2, (size_t) numSamples);
                auto up = dryOs[dryOversampling - 1]->processSamplesUp (block);
                warmth (up.getChannelPointer (0), (int) up.getNumSamples(), dryShape, to);
                warmth (up.getChannelPointer (1), (int) up.getNumSamples(), dryShape, to);
                dryOs[dryOversampling - 1]->processSamplesDown (block);
            }
            else
            {
                warmth (left, numSamples, dryShape, to);
                warmth (right, numSamples, dryShape, to);
            }

            for (int n = 0; n < numSamples; ++n)
            {
                left[n] = dryDc[0].process (left[n]);
                right[n] = dryDc[1].process (right[n]);
            }

            if (! fully)
                for (int n = 0; n < numSamples; ++n)
                {
                    left[n] = keep[0][n] + blend[n] * (left[n] - keep[0][n]);
                    right[n] = keep[1][n] + blend[n] * (right[n] - keep[1][n]);
                }
        }

        dryShape = dryShapeFor (dry.drive);
    }

private:
    // where every continuous setting is at this moment, on its way to where it has been set
    struct Wet
    {
        float hpLog = 4.5f, lpLog = 9.7f, resonance = 0.1f, tape = 0.0f, drive = 0.0f, exciter = 0.0f;
        float eqLog[kBands] {}, eqGain[kBands] {}, eqQ[kBands] { 0.7f, 1.0f, 1.0f, 0.7f };
    };

    struct Dry
    {
        float hpLog = 3.0f, lpLog = 9.9f, airDb = 0.0f, drive = 0.0f;
    };

    // what the bending stages work with, ramped from one stretch of audio to the next
    struct Shape
    {
        float pre = 1.0f, post = 1.0f, blend = 0.0f, tapePre = 1.0f, tapePost = 1.0f, tapeAmt = 0.0f, exciter = 0.0f, exGain = 3.0f;
    };

    struct DryShape
    {
        float pre = 1.0f, post = 1.0f, blend = 0.0f;
    };

    static Shape shapeFor (float drive, float exciter, float tapeAmt) noexcept
    {
        Shape s;
        s.pre = 1.0f + 15.0f * drive * drive;
        s.post = 1.0f / (1.0f + 3.4f * drive * drive);
        s.blend = std::min (1.0f, drive * 12.0f);
        s.tapePre = 1.0f + 1.6f * tapeAmt;
        s.tapePost = 1.0f / (1.0f + 0.55f * tapeAmt);
        s.tapeAmt = tapeAmt;
        s.exciter = exciter;
        s.exGain = 3.0f + 12.0f * exciter;
        return s;
    }

    static DryShape dryShapeFor (float drive) noexcept
    {
        return { 1.0f + 9.0f * drive * drive, 1.0f / (1.0f + 2.2f * drive * drive), std::min (1.0f, drive * 12.0f) };
    }

    static bool bendWanted (const Settings& s) noexcept
    {
        return s.drive > 0.001f || s.exciter > 0.001f || s.tapeAmount > 0.001f;
    }

    /** Moves a value a part of the way to where it should be. Says whether it moved. */
    static bool approach (float& value, float target, float pace, float near) noexcept
    {
        if (value == target)
            return false;

        value += pace * (target - value);

        if (std::abs (target - value) < near)
            value = target;

        return true;
    }

    /** A high-pass or low-pass that is cross-faded into the path and out of it. */
    void filterStage (StageBlend& stage, Svf* pair, float* const* io, int numSamples, bool high, float* blend) noexcept
    {
        if (stage.resting())
        {
            stage.asleep = true;
            return;
        }

        if (stage.asleep)
        {
            stage.asleep = false;
            pair[0].reset();
            pair[1].reset();
        }

        const bool fully = stage.fill (blend, numSamples);

        for (int ch = 0; ch < 2; ++ch)
        {
            float* x = io[ch];
            auto& f = pair[ch];

            if (fully)
            {
                if (high)   for (int n = 0; n < numSamples; ++n) x[n] = f.highpass (x[n]);
                else        for (int n = 0; n < numSamples; ++n) x[n] = f.lowpass (x[n]);
            }
            else
            {
                for (int n = 0; n < numSamples; ++n)
                {
                    const float y = high ? f.highpass (x[n]) : f.lowpass (x[n]);
                    x[n] += blend[n] * (y - x[n]);
                }
            }
        }
    }

    void bend (float* left, float* right, int count, const Shape& from, const Shape& to, int type) noexcept
    {
        float* io[2] { left, right };
        const float inv = 1.0f / (float) std::max (1, count);
        const bool useDrive = from.blend > 0.0f || to.blend > 0.0f;
        const bool useTape = from.tapeAmt > 0.0f || to.tapeAmt > 0.0f;
        const bool useExciter = from.exciter > 0.0f || to.exciter > 0.0f;

        for (int ch = 0; ch < 2; ++ch)
        {
            float* x = io[ch];
            auto& h1 = exHp[ch * 3], & h2 = exHp[ch * 3 + 1], & h3 = exHp[ch * 3 + 2];

            float pre = from.pre, post = from.post, mix = from.blend, tapePre = from.tapePre, tapePost = from.tapePost,
                  tapeAmt = from.tapeAmt, exciter = from.exciter, exGain = from.exGain;
            const float dPre = (to.pre - from.pre) * inv, dPost = (to.post - from.post) * inv, dMix = (to.blend - from.blend) * inv,
                        dTapePre = (to.tapePre - from.tapePre) * inv, dTapePost = (to.tapePost - from.tapePost) * inv,
                        dTapeAmt = (to.tapeAmt - from.tapeAmt) * inv, dExciter = (to.exciter - from.exciter) * inv,
                        dExGain = (to.exGain - from.exGain) * inv;

            for (int n = 0; n < count; ++n)
            {
                float v = x[n];

                if (useDrive)
                {
                    pre += dPre;
                    post += dPost;
                    mix += dMix;

                    const float in = v * pre;
                    float y;

                    switch (type)
                    {
                        case tape:      y = in / std::sqrt (1.0f + in * in); break;
                        case softClip:  { const float c = clampf (in, -1.0f, 1.0f); y = 1.5f * c - 0.5f * c * c * c; break; }
                        case warm:
                        default:        y = softSat (in + 0.18f * in * in); break;
                    }

                    v = lerp (v, y * post, mix);
                }

                if (useTape)
                {
                    tapePre += dTapePre;
                    tapePost += dTapePost;
                    tapeAmt += dTapeAmt;

                    const float in = v * tapePre;
                    v = lerp (v, in / std::sqrt (1.0f + in * in) * tapePost, tapeAmt);
                }

                if (useExciter)
                {
                    exciter += dExciter;
                    exGain += dExGain;

                    const float high = h2.hp (h1.hp (v));
                    v += exciter * 0.4f * h3.hp (softSat (high * exGain));
                }

                x[n] = v;
            }
        }
    }

    float fs = 48000.0f, perSample = 0.001f;
    Settings settings;
    Wet wet;
    Dry dry;
    Shape wetShape;
    DryShape dryShape;
    bool wetStarted = false, dryStarted = false;
    int wetOversampling = 1, wetSaturation = warm, dryOversampling = 1;
    float exciterRate = 0.0f;

    StageBlend hpStage, lpStage, bendStage, tapeStage, dryHpStage, dryLpStage, dryDriveStage;
    bool eqAsleep[kBands] {}, dryAirAsleep = false;

    Svf hp[2], lp[2], dryHp[2], dryLp[2];
    Biquad eq[2][kBands], dryAir[2], bump[2];
    OnePole tapeLp[4], exHp[6], noiseLp[2];
    DelayBuffer tapeDelay[2];
    DcBlocker wetDc[2], dryDc[2];
    EnvelopeFollower noiseEnv;
    Rng rng { 0x1F83D9ABu };
    std::unique_ptr<juce::dsp::Oversampling<float>> wetOs[2], dryOs[2];

    float tapeDepth = 0.0f, wowPhase = 0.0f, flutterPhase = 0.0f, noiseNow = 0.0f;
    float held[2] {}, holdPhase = 1.0f;
};

} // namespace vox::dsp
