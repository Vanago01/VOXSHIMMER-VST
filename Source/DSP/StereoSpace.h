#pragma once

#include "Common.h"

namespace vox::dsp
{

/** Engine 7: stereo space.

    Width is done in mid/side, separately below and above a crossover, so the low end can
    stay narrow while the air opens up. Extra width comes from decorrelated copies of the
    mid signal put into the side channel only - they vanish when the mix is summed to mono.
    A guard keeps the side from ever outweighing the mid, which is what makes a very wide
    setting still hold together on a phone speaker.

    On top of that: independent chorus-like movement of the two channels, asymmetric early
    reflections, auto-pan, rotation of the whole image, distance and position.

    Every amount is followed sample by sample, and the delay lines are always fed, so a
    setting that leaps - or a section that comes in from nothing - never steps. */
class StereoSpace
{
public:
    struct Settings
    {
        float width = 1.2f, lowWidth = 0.7f;        // 0 .. 2
        float crossoverHz = 200.0f;
        float midDb = 0.0f, sideDb = 0.0f;
        float diffusion = 0.15f, asymmetry = 0.0f;
        float panRateHz = 0.25f, panDepth = 0.0f;
        float rotationRateHz = 0.1f, rotationDepth = 0.0f;
        float depth = 0.0f;
        float position = 0.0f;                      // -1 .. 1
        float modLeft = 0.0f, modRight = 0.0f, modRateHz = 0.4f;
    };

    void prepare (double sampleRate)
    {
        fs = (float) sampleRate;

        for (auto& d : modDelay)        d.prepare ((int) (0.030f * fs) + 16);
        for (auto& d : reflection)      d.prepare ((int) (0.080f * fs) + 16);

        static constexpr float apMs[kAllpasses] { 3.1f, 5.3f, 7.9f };

        for (int i = 0; i < kAllpasses; ++i)
        {
            apLen[i] = std::max (2, (int) (apMs[i] * 0.001f * fs));
            allpass[i].prepare (apLen[i] + 8);
        }

        energyCoeff = 1.0f - std::exp (-1.0f / (0.08f * fs));
        slew = 1.0f - std::exp (-1.0f / (0.03f * fs));
        meterCoeff = 1.0f - std::exp (-1.0f / (0.15f * fs));
        reset();
    }

    void reset() noexcept
    {
        for (auto& d : modDelay)    d.clear();
        for (auto& d : reflection)  d.clear();
        for (auto& d : allpass)     d.clear();

        xover.reset();
        decorrHp.reset();
        for (auto& f : distance) f.reset();

        started = false;            // the next settings are taken as they are
        eMid = eSide = 1.0e-9f;
        guard = 1.0f;
        mLL = mRR = 1.0e-9f;
        mLR = 0.0f;
    }

    void setSettings (const Settings& s) noexcept
    {
        settings = s;
        xover.setCutoff (s.crossoverHz, fs);
        decorrHp.setCutoff (300.0f, fs);

        const float d = clamp01 (s.depth);
        tWidth = clampf (s.width, 0.0f, 2.0f);
        tLowWidth = clampf (s.lowWidth, 0.0f, 2.0f);
        tMid = dbToGain (s.midDb);
        tSide = dbToGain (s.sideDb);
        tFar = 1.0f - 0.35f * d;

        if (! started)
        {
            started = true;
            width = tWidth;
            lowWidth = tLowWidth;
            midGain = tMid;
            sideGain = tSide;
            farGain = tFar;
            depthNow = d;
            diffNow = clamp01 (s.diffusion) * 0.7f;
            asymNow = clamp01 (s.asymmetry);
            depthL = clamp01 (s.modLeft);
            depthR = clamp01 (s.modRight);
            modMix = depthL + depthR > 1.0e-4f ? 1.0f : 0.0f;
            panDepth = clamp01 (s.panDepth);
            rotDepth = clamp01 (s.rotationDepth);
            position = clampf (s.position, -1.0f, 1.0f);
        }

        // (a one-pole low-pass keeps its output when its cutoff moves: no step from here)
        const float open = 1.0f - depthNow;
        const float cutoff = 2500.0f + 17500.0f * open * open * open;
        for (auto& f : distance) f.setCutoff (cutoff, fs);
    }

    /** -1 (out of phase) .. +1 (mono) of what leaves the engine, for the display. */
    float getCorrelation() const noexcept
    {
        return clampf (mLR / std::sqrt (std::max (1.0e-12f, mLL * mRR)), -1.0f, 1.0f);
    }

    void process (float* left, float* right, int numSamples) noexcept
    {
        const auto& s = settings;
        const bool moving = s.modLeft > 0.0f || s.modRight > 0.0f || modMix > 1.0e-4f;
        const float diffusion = clamp01 (s.diffusion) * 0.7f;
        const float asymmetry = clamp01 (s.asymmetry);
        const float depth = clamp01 (s.depth);
        const float modInc = kTwoPi * clampf (s.modRateHz, 0.01f, 20.0f) / fs;
        const float panInc = kTwoPi * clampf (s.panRateHz, 0.005f, 20.0f) / fs;
        const float rotInc = kTwoPi * clampf (s.rotationRateHz, 0.005f, 20.0f) / fs;
        const float maxDepth = 0.0035f * fs;
        const float base = 0.004f * fs;

        static constexpr float tapsL[3] { 11.3f, 23.9f, 41.7f }, tapsR[3] { 17.1f, 31.3f, 53.9f };
        static constexpr float tapGain[3] { 0.5f, -0.36f, 0.26f };

        for (int n = 0; n < numSamples; ++n)
        {
            float l = left[n], r = right[n];

            // ---- the two channels drift apart in time, each at its own rate
            //      (the lines are always fed: what comes out of them is never old sound)
            modDelay[0].write (l);
            modDelay[1].write (r);

            if (moving)
            {
                modPhaseL += modInc;
                modPhaseR += modInc * 1.31f;
                if (modPhaseL > kTwoPi) modPhaseL -= kTwoPi;
                if (modPhaseR > kTwoPi) modPhaseR -= kTwoPi;

                depthL += slew * (clamp01 (s.modLeft) - depthL);
                depthR += slew * (clamp01 (s.modRight) - depthR);
                modMix += slew * ((depthL + depthR > 1.0e-4f ? 1.0f : 0.0f) - modMix);

                const float dl = base + depthL * maxDepth * (0.5f + 0.5f * std::sin (modPhaseL));
                const float dr = base + depthR * maxDepth * (0.5f + 0.5f * std::sin (modPhaseR));
                const float wl = modDelay[0].readHermite (dl + 1.0f);
                const float wr = modDelay[1].readHermite (dr + 1.0f);

                // half of each moving copy on top of the still one: an ensemble, not a vibrato
                l = lerp (l, 0.62f * l + 0.62f * wl, modMix * std::min (1.0f, depthL * 4.0f));
                r = lerp (r, 0.62f * r + 0.62f * wr, modMix * std::min (1.0f, depthR * 4.0f));
            }

            // ---- mid / side
            float m = 0.5f * (l + r), sd = 0.5f * (l - r);

            {
                float d = decorrHp.hp (m);

                for (int i = 0; i < kAllpasses; ++i)
                {
                    const float z = allpass[i].readInt (apLen[i]);
                    const float w = d - 0.6f * z;
                    allpass[i].write (w);
                    d = z + 0.6f * w;
                }

                diffNow += slew * (diffusion - diffNow);
                sd += diffNow * d;
            }

            width += slew * (tWidth - width);
            lowWidth += slew * (tLowWidth - lowWidth);
            midGain += slew * (tMid - midGain);
            sideGain += slew * (tSide - sideGain);

            const float low = xover.lp (sd);
            sd = low * lowWidth + (sd - low) * width;

            m *= midGain;
            sd *= sideGain;

            // ---- mono guard: the side never outweighs the mid for long
            eMid += energyCoeff * (m * m - eMid);
            eSide += energyCoeff * (sd * sd - eSide);

            const float allowed = 1.7f * eMid + 1.0e-9f;
            const float target = eSide > allowed ? std::sqrt (allowed / eSide) : 1.0f;
            guard += 0.002f * (target - guard);
            sd *= guard;

            l = m + sd;
            r = m - sd;

            // ---- asymmetric reflections: the room is not the same on both sides
            reflection[0].write (m);
            asymNow += slew * (asymmetry - asymNow);

            if (asymNow > 1.0e-6f)
            {
                for (int k = 0; k < 3; ++k)
                {
                    l += asymNow * tapGain[k] * reflection[0].readInt ((int) (tapsL[k] * 0.001f * fs) + 1);
                    r += asymNow * tapGain[k] * reflection[0].readInt ((int) (tapsR[k] * 0.001f * fs) + 1);
                }
            }

            // ---- rotation of the image
            rotDepth += slew * (clamp01 (s.rotationDepth) - rotDepth);

            if (rotDepth > 1.0e-4f)
            {
                rotPhase += rotInc;
                if (rotPhase > kTwoPi) rotPhase -= kTwoPi;

                const float angle = rotDepth * (kPi / 3.0f) * std::sin (rotPhase);
                const float c = std::cos (angle), sn = std::sin (angle);
                const float nl = l * c - r * sn;
                r = l * sn + r * c;
                l = nl;
            }

            // ---- auto-pan and position
            panDepth += slew * (clamp01 (s.panDepth) - panDepth);
            position += slew * (clampf (s.position, -1.0f, 1.0f) - position);

            float p = position;

            if (panDepth > 1.0e-4f)
            {
                panPhase += panInc;
                if (panPhase > kTwoPi) panPhase -= kTwoPi;
                p += panDepth * std::sin (panPhase);
            }

            if (std::abs (p) > 1.0e-4f)
            {
                float gl, gr;
                panGains (p, gl, gr);
                l *= gl * 1.4142f;
                r *= gr * 1.4142f;
            }

            // ---- distance
            //      (the filters always run, so they are never behind; how much of them is
            //       heard comes in over the first few percent of DEPTH)
            farGain += slew * (tFar - farGain);
            depthNow += slew * (depth - depthNow);

            const float farMix = std::min (1.0f, depthNow * 50.0f);
            const float fl = distance[0].lp (l), fr = distance[1].lp (r);
            l += farMix * (fl - l);
            r += farMix * (fr - r);

            l *= farGain;
            r *= farGain;

            mLL += meterCoeff * (l * l - mLL);
            mRR += meterCoeff * (r * r - mRR);
            mLR += meterCoeff * (l * r - mLR);

            left[n] = l;
            right[n] = r;
        }
    }

private:
    static constexpr int kAllpasses = 3;

    float fs = 48000.0f;
    Settings settings;
    DelayBuffer modDelay[2], reflection[1], allpass[kAllpasses];
    int apLen[kAllpasses] {};
    OnePole xover, decorrHp, distance[2];

    float width = 1.0f, lowWidth = 1.0f, midGain = 1.0f, sideGain = 1.0f, farGain = 1.0f;
    float tWidth = 1.0f, tLowWidth = 1.0f, tMid = 1.0f, tSide = 1.0f, tFar = 1.0f;
    float depthL = 0.0f, depthR = 0.0f, modMix = 0.0f, modPhaseL = 0.0f, modPhaseR = 1.3f;
    float panPhase = 0.0f, rotPhase = 0.0f, panDepth = 0.0f, rotDepth = 0.0f, position = 0.0f;
    float eMid = 1.0e-9f, eSide = 1.0e-9f, guard = 1.0f, energyCoeff = 0.001f, slew = 0.001f;
    float diffNow = 0.0f, asymNow = 0.0f, depthNow = 0.0f;
    bool started = false;
    float mLL = 1.0e-9f, mRR = 1.0e-9f, mLR = 0.0f, meterCoeff = 0.001f;
};

} // namespace vox::dsp
