#pragma once

#include "Common.h"

namespace vox::dsp
{

/** The character of one reverb algorithm. Size, decay, damping and the rest stay with the
    user; these are the things that make a plate a plate and a cloud a cloud. */
struct ReverbAlgorithm
{
    float minMs, maxMs;         // tank line lengths at the middle size
    float diffuseMs;            // length of the input smear: long values make the tail bloom in slowly
    float apMs, apGain;         // allpass inside each tank line (echo density)
    float modMs;                // deepest tail modulation
    float randomMod;            // share of random (as opposed to sine) modulation
    float erScale, erLevel;     // early reflections: spacing and level
    float hfTrim, lfTrim;       // decay multipliers of the outer bands
    float inputLpHz;            // tone of what enters the tank
};

inline const ReverbAlgorithm& reverbAlgorithm (int index) noexcept
{
    static const ReverbAlgorithm table[] =
    {
        {  61.0f, 193.0f,  90.0f,  9.0f, 0.50f, 0.55f, 0.40f, 1.0f, 1.0f, 0.90f, 1.05f, 16000.0f },    // Large Hall
        { 113.0f, 331.0f, 150.0f, 14.0f, 0.55f, 0.70f, 0.50f, 1.5f, 0.8f, 0.75f, 1.25f, 12500.0f },    // Cathedral
        { 139.0f, 419.0f, 230.0f, 18.0f, 0.60f, 1.00f, 0.70f, 1.6f, 0.3f, 0.85f, 1.00f, 14000.0f },    // Infinite Space
        {  89.0f, 263.0f, 420.0f, 22.0f, 0.65f, 1.40f, 0.90f, 1.0f, 0.0f, 0.80f, 0.90f, 11000.0f },    // Cloud
        {  83.0f, 241.0f, 600.0f, 26.0f, 0.70f, 1.00f, 0.60f, 1.0f, 0.0f, 0.90f, 1.00f, 13000.0f },    // Bloom
        {  37.0f, 113.0f,  55.0f,  6.0f, 0.50f, 0.40f, 0.30f, 0.6f, 0.9f, 1.10f, 0.85f, 18000.0f },    // Shimmer Chamber
        { 101.0f, 307.0f, 210.0f, 20.0f, 0.60f, 0.90f, 0.80f, 1.3f, 0.2f, 0.45f, 1.30f,  6000.0f },    // Dark Ambient
        {  23.0f,  79.0f,  30.0f,  4.0f, 0.60f, 0.25f, 0.20f, 0.4f, 0.2f, 1.00f, 0.80f, 15000.0f },    // Vintage Plate
        { 127.0f, 383.0f, 520.0f, 24.0f, 0.70f, 1.60f, 1.00f, 1.0f, 0.0f, 0.70f, 1.00f, 10000.0f }     // Frozen Atmosphere
    };

    return table[std::clamp (index, 0, (int) std::size (table) - 1)];
}

/** Engine 1: the shimmer reverb.

    Signal path: pre-delay -> early reflection taps -> a four-step, eight-channel diffuser
    (delays, Hadamard mixing, polarity flips: dense without the metallic colour of allpass
    chains) -> a sixteen-line feedback delay network with three-band decay, an allpass in
    every line and gently modulated line lengths.

    The shimmer is three pitch-shifted copies of the tail fed back into the diffuser. Their
    gain is normalised against the energy the tank stores at the current decay time, so
    SHIMMER behaves the same at one second and at sixty: at full it keeps each new octave
    just below the level of the one before, and never runs away. With an endless decay a
    gain control inside the loop holds the level where the ear expects it. */
class ShimmerReverb
{
public:
    static constexpr int kLines = 16, kDiffChannels = 8, kDiffSteps = 4, kLayers = 3, kEarlyTaps = 6;

    struct Settings
    {
        int   algorithm = 0;
        float size = 0.55f;                 // 0 .. 1
        float decaySeconds = 4.5f;
        bool  infinite = false;
        float predelayMs = 20.0f;
        float diffusion = 0.75f, density = 0.7f;
        float dampingHz = 8000.0f, lowXoverHz = 250.0f, lowDecay = 1.0f, highDecay = 0.6f;
        float early = 0.3f, late = 1.0f;
        float modRateHz = 0.6f, modDepth = 0.3f;
        float shimmer = 0.4f;
        float pitch[kLayers] { 12.0f, 7.0f, -12.0f };
        float feedback[kLayers] { 0.7f, 0.0f, 0.0f };
        float shimmerToneHz = 8000.0f, shimmerLowCutHz = 160.0f, shimmerGrainMs = 90.0f;
        float inputGain = 1.0f;
    };

    void prepare (double sampleRate)
    {
        fs = (float) sampleRate;

        const int maxLine = (int) (0.80f * fs) + 256;
        for (auto& l : lines)       l.prepare (maxLine);
        for (auto& a : allpasses)   a.prepare ((int) (0.070f * fs) + 32);

        for (int s = 0; s < kDiffSteps; ++s)
            for (int c = 0; c < kDiffChannels; ++c)
                diff[s][c].prepare (std::max (64, (int) (0.46f * fs) >> s) + 32);

        for (auto& p : pre)
            p.prepare ((int) (0.70f * fs) + 64);

        for (int k = 0; k < kLayers; ++k)
            for (int ch = 0; ch < 2; ++ch)
                shifters[k][ch].prepare (sampleRate, 260.0f, 4.0f, (uint32_t) (11 + k * 7 + ch * 3));

        lenCoeff  = 1.0f - std::exp (-1.0f / (0.12f * fs));
        fadeStep  = 1.0f / (0.03f * fs);
        gainCoeff = 1.0f - std::exp (-1.0f / (0.02f * fs));
        energyCoeff = 1.0f - std::exp (-1.0f / (0.05f * fs));

        for (auto& f : shLp)    f.reset();
        for (auto& f : shHp)    f.reset();

        currentAlgorithm = -1;
        applyAlgorithm (settings.algorithm);
        computeTargets();
        snapToTargets();
        reset();
    }

    void reset() noexcept
    {
        for (auto& l : lines)       l.clear();
        for (auto& a : allpasses)   a.clear();
        for (auto& step : diff)     for (auto& d : step) d.clear();
        for (auto& p : pre)         p.clear();
        for (auto& layer : shifters) for (auto& s : layer) s.reset();
        for (auto& f : shLp)        f.reset();
        for (auto& f : shHp)        f.reset();
        for (auto& f : inLp)        f.reset();

        std::fill (std::begin (lo), std::end (lo), 0.0f);
        std::fill (std::begin (hi), std::end (hi), 0.0f);
        shFbL = shFbR = 0.0f;
        energy = 0.0f;
        agc = 1.0f;
        needSnap = true;
    }

    void setSettings (const Settings& s) noexcept
    {
        if (needSnap)
        {
            // after a reset nothing is sounding: take the new settings at once, without glides
            needSnap = false;
            settings = s;

            if (s.algorithm != currentAlgorithm)
                applyAlgorithm (s.algorithm);

            pendingAlgorithm = currentAlgorithm;
            computeTargets();
            snapToTargets();
            fade = fadeTarget = 1.0f;
            return;
        }

        const bool algorithmChanged = s.algorithm != settings.algorithm;
        settings = s;

        if (algorithmChanged && s.algorithm != pendingAlgorithm)
        {
            pendingAlgorithm = s.algorithm;
            fadeTarget = 0.0f;                  // fade the tail out, rebuild, fade back in
        }

        computeTargets();
    }

    /** Energy held in the tank, for the display (roughly 0 .. 1 at normal levels). */
    float getTankLevel() const noexcept     { return std::sqrt (std::max (0.0f, energy) / 16.0f) * outComp; }

    void process (const float* inL, const float* inR, float* outL, float* outR, int numSamples) noexcept
    {
        constexpr float kHadamard8 = 0.35355339f, kHadamard16 = 0.25f, kTap = 0.35355339f, kLate = 1.6f;

        for (int n = 0; n < numSamples; ++n)
        {
            if (modCounter == 0)
                updateModulation();

            modCounter = (modCounter + 1) & 15;

            // ---- an algorithm change waits for the fade-out
            if (fade != fadeTarget)
            {
                fade = fadeTarget > fade ? std::min (fadeTarget, fade + fadeStep) : std::max (fadeTarget, fade - fadeStep);

                if (fade <= 0.0f && pendingAlgorithm != currentAlgorithm)
                {
                    applyAlgorithm (pendingAlgorithm);
                    computeTargets();
                    snapToTargets();
                    reset();

                    // The new room is empty and already has its settings. What enters it comes
                    // in softly - a sound that began with a step would be heard as one in every
                    // reflection - and then nothing needs to be faded on the way out.
                    needSnap = false;
                    inGain = 0.0f;
                    fade = fadeTarget = 1.0f;
                }
            }

            inGain += gainCoeff * (inGainTarget - inGain);

            const float xL = inL[n] * inGain, xR = inR[n] * inGain;

            // ---- pre-delay and early reflections
            pre[0].write (xL);
            pre[1].write (xR);

            // (every length in here is travelled to like a tape head, never faster than half
            //  the speed of the sound: a leap of SPACE or of the pre-delay bends, it does not tear)
            preLen += clampf (lenCoeff * (preTarget - preLen), -0.5f, 0.5f);
            const float pL = pre[0].readLinear (preLen + 1.0f);
            const float pR = pre[1].readLinear (preLen + 1.0f);

            float eL = 0.0f, eR = 0.0f;
            erScaleNow += lenCoeff * (erScale - erScaleNow);

            if (earlyGain > 1.0e-4f || earlyNow > 1.0e-5f)
            {
                const float base = preLen + 1.0f;

                for (int k = 0; k < kEarlyTaps; ++k)
                {
                    const int cross = k & 1;        // every other reflection comes from the opposite wall
                    eL += erGain[k] * pre[cross].readLinear (base + erTapL[k] * erScaleNow);
                    eR += erGain[k] * pre[1 - cross].readLinear (base + erTapR[k] * erScaleNow);
                }
            }

            // ---- into the diffuser, with the shimmer joining in
            const float tL = inLp[0].lp (pL) + shFbL;
            const float tR = inLp[1].lp (pR) + shFbR;

            float v[kDiffChannels];

            for (int c = 0; c < kDiffChannels; ++c)
                v[c] = ((c & 1) ? tR : tL) * 0.5f;

            for (int s = 0; s < kDiffSteps; ++s)
            {
                for (int c = 0; c < kDiffChannels; ++c)
                {
                    diff[s][c].write (v[c]);
                    diffLen[s][c] += clampf (lenCoeff * (diffTarget[s][c] - diffLen[s][c]), -0.5f, 0.5f);
                    v[c] = diff[s][c].readLinear (diffLen[s][c] + 1.0f);
                }

                hadamard8 (v);

                for (int c = 0; c < kDiffChannels; ++c)
                    v[c] *= kHadamard8 * diffSign[s][c];
            }

            // ---- the tank
            float y[kLines];
            float e = 0.0f, lateL = 0.0f, lateR = 0.0f;
            apGainNow += gainCoeff * (apGain - apGainNow);

            for (int j = 0; j < kLines; ++j)
            {
                lineLen[j] += clampf (lenCoeff * (lineTarget[j] - lineLen[j]), -0.5f, 0.5f);
                modNow[j] += modStep[j];

                const float r = lines[j].readHermite (std::max (4.0f, lineLen[j] + modNow[j]));

                lo[j] += aLo * (r - lo[j]);
                hi[j] += aHi * (r - hi[j]);

                // (a leap of DECAY must not step the sound that is circulating)
                gMidNow[j] += gainCoeff * (gMid[j] - gMidNow[j]);
                gLowNow[j] += gainCoeff * (gLow[j] - gLowNow[j]);
                gHighNow[j] += gainCoeff * (gHigh[j] - gHighNow[j]);
                float d = gMidNow[j] * r + (gLowNow[j] - gMidNow[j]) * lo[j] + (gHighNow[j] - gMidNow[j]) * (r - hi[j]);

                const float z = allpasses[j].readInt (apLen[j]);
                const float w = d - apGainNow * z;
                allpasses[j].write (w);
                d = z + apGainNow * w;

                y[j] = d;
                e += d * d;

                if (j & 1)  lateR += outSign[j] * d;
                else        lateL += outSign[j] * d;
            }

            lateL *= kTap;
            lateR *= kTap;

            // ---- keep an endless tail at a sane level
            energy += energyCoeff * (e - energy);
            const float agcTarget = energy > energyLimit ? std::sqrt (energyLimit / energy) : 1.0f;
            agc += 0.002f * (agcTarget - agc);

            hadamard16 (y);

            for (int j = 0; j < kLines; ++j)
            {
                const float in = v[j & 7] * (j < 8 ? 0.70710678f : -0.70710678f);
                lines[j].write (clampf (y[j] * kHadamard16 * agc + in, -64.0f, 64.0f));
            }

            // ---- shimmer: the tail, transposed, on its way back in
            float sL = shLp[1].lp (shLp[0].lp (shHp[1].hp (shHp[0].hp (lateL))));
            float sR = shLp[3].lp (shLp[2].lp (shHp[3].hp (shHp[2].hp (lateR))));
            float fbL = 0.0f, fbR = 0.0f;

            for (int k = 0; k < kLayers; ++k)
            {
                shGain[k] += gainCoeff * (shGainTarget[k] - shGain[k]);
                shRatio[k] += gainCoeff * (shRatioTarget[k] - shRatio[k]);

                if (shGain[k] > 1.0e-5f)
                {
                    fbL += shGain[k] * shifters[k][0].process (sL, shRatio[k]);
                    fbR += shGain[k] * shifters[k][1].process (sR, shRatio[k]);
                }
                else
                {
                    shifters[k][0].feed (sL);
                    shifters[k][1].feed (sR);
                }
            }

            shFbL = 2.0f * softSat (fbL * 0.5f);
            shFbR = 2.0f * softSat (fbR * 0.5f);

            // ---- out
            earlyNow += gainCoeff * (earlyGain - earlyNow);
            lateNow += gainCoeff * (lateGain - lateNow);

            outL[n] = (eL * earlyNow + lateL * kLate * lateNow) * fade;
            outR[n] = (eR * earlyNow + lateR * kLate * lateNow) * fade;
        }

        if (isBad (energy))     // something upstream handed us garbage: start clean
            reset();
    }

private:
    static void hadamard8 (float* v) noexcept
    {
        for (int h = 1; h < 8; h <<= 1)
            for (int i = 0; i < 8; i += h << 1)
                for (int j = i; j < i + h; ++j)
                {
                    const float a = v[j], b = v[j + h];
                    v[j] = a + b;
                    v[j + h] = a - b;
                }
    }

    static void hadamard16 (float* v) noexcept
    {
        for (int h = 1; h < 16; h <<= 1)
            for (int i = 0; i < 16; i += h << 1)
                for (int j = i; j < i + h; ++j)
                {
                    const float a = v[j], b = v[j + h];
                    v[j] = a + b;
                    v[j + h] = a - b;
                }
    }

    void applyAlgorithm (int index) noexcept
    {
        currentAlgorithm = pendingAlgorithm = index;
        def = &reverbAlgorithm (index);

        Rng rng ((uint32_t) (7919 * (index + 3)));

        for (int j = 0; j < kLines; ++j)
        {
            lineJitter[j] = 1.0f + 0.035f * rng.bi();
            rateMul[j]    = 0.7f + 0.6f * rng.uni();
            modPhase[j]   = kTwoPi * rng.uni();
            noise[j]      = 0.0f;
            outSign[j]    = ((j >> 1) & 1) ? -1.0f : 1.0f;
            apLen[j]      = std::clamp ((int) (def->apMs * (0.6f + 0.8f * rng.uni()) * 0.001f * fs), 2, allpasses[j].capacity());
        }

        for (int s = 0; s < kDiffSteps; ++s)
            for (int c = 0; c < kDiffChannels; ++c)
            {
                diffFrac[s][c] = rng.uni();
                diffSign[s][c] = rng.uni() < 0.5f ? -1.0f : 1.0f;
            }
    }

    void computeTargets() noexcept
    {
        const auto& s = settings;
        const float size = clamp01 (s.size);
        const float sizeScale = 0.35f + 1.4f * size;

        // ---- tank lines and their decay
        float meanLoop = 0.0f;
        const float span = def->maxMs / def->minMs;

        for (int j = 0; j < kLines; ++j)
        {
            const float ms = def->minMs * std::pow (span, (float) j / (float) (kLines - 1)) * lineJitter[j] * sizeScale;
            lineTarget[j] = clampf (ms * 0.001f * fs, 32.0f, (float) lines[j].capacity() - 64.0f);
            meanLoop += (lineTarget[j] + (float) apLen[j]) / fs;
        }

        meanLoop /= (float) kLines;

        const float rtMid  = std::max (0.1f, s.decaySeconds);
        const float rtLow  = std::max (0.05f, rtMid * s.lowDecay * def->lfTrim);
        const float rtHigh = std::max (0.05f, rtMid * s.highDecay * def->hfTrim);

        for (int j = 0; j < kLines; ++j)
        {
            if (s.infinite)
            {
                gLow[j] = gMid[j] = gHigh[j] = 1.0f;
                continue;
            }

            const float t = (lineTarget[j] + (float) apLen[j]) / fs;
            gMid[j]  = std::pow (10.0f, -3.0f * t / rtMid);
            gLow[j]  = std::pow (10.0f, -3.0f * t / rtLow);
            gHigh[j] = std::pow (10.0f, -3.0f * t / rtHigh);
        }

        aLo = 1.0f - std::exp (-kTwoPi * clampf (s.lowXoverHz, 20.0f, 2000.0f) / fs);
        aHi = 1.0f - std::exp (-kTwoPi * clampf (s.dampingHz, 200.0f, fs * 0.45f) / fs);
        apGain = def->apGain * clamp01 (s.density);

        // ---- diffuser: each step half as long as the one before
        const float diffAmount = clamp01 (s.diffusion);
        const float diffMs = def->diffuseMs * (0.5f + size) * diffAmount * diffAmount;

        for (int st = 0; st < kDiffSteps; ++st)
        {
            const float range = diffMs * std::pow (0.5f, (float) (st + 1)) * 0.001f * fs;

            for (int c = 0; c < kDiffChannels; ++c)
                diffTarget[st][c] = clampf (std::round (range * ((float) c + diffFrac[st][c]) / (float) kDiffChannels),
                                            1.0f, (float) diff[st][c].capacity() - 8.0f);
        }

        // ---- pre-delay and early reflections
        preTarget = clampf (s.predelayMs * 0.001f * fs, 0.0f, 0.5f * fs);

        static constexpr float tapsL[kEarlyTaps] { 5.3f, 11.7f, 19.1f, 27.9f, 38.3f, 49.7f };
        static constexpr float tapsR[kEarlyTaps] { 7.1f, 13.9f, 21.7f, 31.3f, 41.9f, 55.1f };
        static constexpr float gains[kEarlyTaps] { 0.80f, -0.66f, 0.55f, -0.44f, 0.36f, -0.28f };
        erScale = def->erScale * (0.5f + size) * 0.001f * fs;

        for (int k = 0; k < kEarlyTaps; ++k)
        {
            erTapL[k] = tapsL[k];
            erTapR[k] = tapsR[k];
            erGain[k] = gains[k];
        }

        earlyGain = clamp01 (s.early) * def->erLevel * 0.6f;

        // ---- modulation
        const float minLine = lineTarget[0];
        modDepthSamples = std::min (clamp01 (s.modDepth) * def->modMs * 0.001f * fs, minLine * 0.2f);
        modRate = clampf (s.modRateHz, 0.01f, 20.0f);
        const float nc = 1.0f - std::exp (-kTwoPi * modRate * 1.5f * 16.0f / fs);
        noiseCoeff = nc;
        noiseGain = 0.55f / std::sqrt (std::max (1.0e-6f, (1.0f / 3.0f) * nc / (2.0f - nc)));

        // ---- how much energy the tank stores, and what follows from it
        float tankGain = 60.0f;

        if (! s.infinite)
        {
            const float g2 = std::pow (10.0f, -6.0f * meanLoop / rtMid);
            tankGain = std::min (60.0f, g2 / std::max (1.0e-4f, 1.0f - g2));
        }

        outComp = std::pow (1.0f + tankGain, -0.25f);
        lateGain = clamp01 (s.late) * outComp;
        energyLimit = 0.4f / (outComp * outComp);          // an endless tail settles around -12 dB

        float sumSquares = 0.0f;
        for (int k = 0; k < kLayers; ++k)
            sumSquares += s.feedback[k] * s.feedback[k];

        const float amount = clamp01 (s.shimmer);
        const float norm = amount * std::sqrt (6.8f / (clampf (tankGain, 0.25f, 60.0f) * std::max (1.0f, sumSquares)));

        for (int k = 0; k < kLayers; ++k)
        {
            shGainTarget[k] = norm * clamp01 (s.feedback[k]);
            shRatioTarget[k] = semitonesToRatio (clampf (s.pitch[k], -24.0f, 24.0f));

            for (int ch = 0; ch < 2; ++ch)
                shifters[k][ch].setGrainMs (s.shimmerGrainMs);
        }

        for (auto& f : shLp)    f.setCutoff (s.shimmerToneHz, fs);
        for (auto& f : shHp)    f.setCutoff (s.shimmerLowCutHz, fs);
        for (auto& f : inLp)    f.setCutoff (def->inputLpHz, fs);

        inGainTarget = clamp01 (s.inputGain);
    }

    void snapToTargets() noexcept
    {
        for (int j = 0; j < kLines; ++j)
        {
            lineLen[j] = lineTarget[j];
            modNow[j] = modStep[j] = 0.0f;
        }

        for (int s = 0; s < kDiffSteps; ++s)
            for (int c = 0; c < kDiffChannels; ++c)
                diffLen[s][c] = diffTarget[s][c];

        for (int j = 0; j < kLines; ++j)
        {
            gMidNow[j] = gMid[j];
            gLowNow[j] = gLow[j];
            gHighNow[j] = gHigh[j];
        }

        apGainNow = apGain;
        erScaleNow = erScale;
        modDepthNow = modDepthSamples;
        preLen = preTarget;
        inGain = inGainTarget;
        earlyNow = earlyGain;
        lateNow = lateGain;

        for (int k = 0; k < kLayers; ++k)
        {
            shGain[k] = shGainTarget[k];
            shRatio[k] = shRatioTarget[k];
        }
    }

    void updateModulation() noexcept
    {
        const float advance = kTwoPi * modRate * 16.0f / fs;
        const float randomShare = def->randomMod;
        modDepthNow += (1.0f - std::exp (-16.0f / (0.06f * fs))) * (modDepthSamples - modDepthNow);

        for (int j = 0; j < kLines; ++j)
        {
            modPhase[j] += advance * rateMul[j];
            if (modPhase[j] > kTwoPi) modPhase[j] -= kTwoPi;

            noise[j] += noiseCoeff * (modRng.bi() - noise[j]);
            const float wander = clampf (noise[j] * noiseGain, -1.0f, 1.0f);
            const float target = modDepthNow * ((1.0f - randomShare) * std::sin (modPhase[j]) + randomShare * wander);
            modStep[j] = (target - modNow[j]) * (1.0f / 16.0f);
        }
    }

    // ---- state
    float fs = 48000.0f;
    Settings settings;
    const ReverbAlgorithm* def = &reverbAlgorithm (0);
    int currentAlgorithm = -1, pendingAlgorithm = 0, modCounter = 0;

    DelayBuffer lines[kLines], allpasses[kLines], diff[kDiffSteps][kDiffChannels], pre[2];
    GrainShifter shifters[kLayers][2];
    OnePole shLp[4], shHp[4], inLp[2];
    Rng modRng { 0xC0FFEEu };

    float lineLen[kLines] {}, lineTarget[kLines] {}, lineJitter[kLines] {}, outSign[kLines] {};
    float gLow[kLines] {}, gMid[kLines] {}, gHigh[kLines] {}, lo[kLines] {}, hi[kLines] {};
    float modNow[kLines] {}, modStep[kLines] {}, modPhase[kLines] {}, rateMul[kLines] {}, noise[kLines] {};
    int   apLen[kLines] {};
    float diffLen[kDiffSteps][kDiffChannels] {}, diffTarget[kDiffSteps][kDiffChannels] {};
    float diffFrac[kDiffSteps][kDiffChannels] {}, diffSign[kDiffSteps][kDiffChannels] {};
    float erTapL[kEarlyTaps] {}, erTapR[kEarlyTaps] {};         // in milliseconds at scale 1
    float erGain[kEarlyTaps] {}, erScale = 48.0f, erScaleNow = 48.0f;
    float gLowNow[kLines] {}, gMidNow[kLines] {}, gHighNow[kLines] {};
    float apGainNow = 0.3f, modDepthNow = 0.0f;

    float aLo = 0.03f, aHi = 0.6f, apGain = 0.3f;
    float preLen = 0.0f, preTarget = 0.0f, lenCoeff = 0.001f, gainCoeff = 0.001f, energyCoeff = 0.001f;
    float modDepthSamples = 0.0f, modRate = 0.6f, noiseCoeff = 0.01f, noiseGain = 1.0f;
    float inGain = 1.0f, inGainTarget = 1.0f, earlyGain = 0.2f, lateGain = 1.0f, earlyNow = 0.2f, lateNow = 1.0f;
    float outComp = 1.0f, energyLimit = 8.0f, energy = 0.0f, agc = 1.0f;
    float shGain[kLayers] {}, shGainTarget[kLayers] {}, shRatio[kLayers] { 2.0f, 1.5f, 0.5f }, shRatioTarget[kLayers] { 2.0f, 1.5f, 0.5f };
    float shFbL = 0.0f, shFbR = 0.0f;
    float fade = 1.0f, fadeTarget = 1.0f, fadeStep = 0.001f;
    bool needSnap = true;
};

} // namespace vox::dsp
