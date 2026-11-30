#include "VoxEngine.h"

namespace vox
{

using namespace dsp;

VoxEngine::VoxEngine()
{
    table = paramTable().data();

    for (int i = 0; i < kNumParams; ++i)
    {
        eff[(size_t) i] = table[i].def;
        morphed[(size_t) i] = table[i].def;
    }
}

void VoxEngine::attach (juce::AudioProcessorValueTreeState& state)
{
    for (int i = 0; i < kNumParams; ++i)
    {
        raw[(size_t) i] = state.getRawParameterValue (table[i].id);
        jassert (raw[(size_t) i] != nullptr);
    }
}

void VoxEngine::prepare (double sampleRate)
{
    fs = (float) sampleRate;
    tick = sampleRate > 100000.0 ? 128 : (sampleRate > 50000.0 ? 64 : 32);

    reverb.prepare (sampleRate);
    spectral.prepare (sampleRate);
    cloud.prepare (sampleRate);
    reverse.prepare (sampleRate);
    granular.prepare (sampleRate);
    stereo.prepare (sampleRate);
    tone.prepare (sampleRate);
    frozen.prepare (sampleRate);
    mods.prepare (sampleRate);

    const float controlRate = fs / (float) tick;
    easing = 1.0f - std::exp (-1.0f / (0.008f * controlRate));
    resetStep = 1.0f / (0.012f * fs);
    resetGain = 1.0f;
    resetState = 0;
    dipStep = 1.0f / (0.006f * fs);
    dipGain = 1.0f;
    dipState = 0;
    inGate = 1.0f;
    morphXGlide.setTime (0.04f, controlRate);
    morphYGlide.setTime (0.04f, controlRate);
    evolveGlide.setTime (0.05f, controlRate);
    lastDuckRelease = -1.0f;

    hardReset();
}

void VoxEngine::hardReset (bool whileSounding) noexcept
{
    reverb.reset();
    spectral.reset();
    cloud.reset();
    reverse.reset();
    granular.reset();
    stereo.reset();
    frozen.reset();
    mods.reset();

    // In the middle of a sound the dry voice is being heard: its own chain is left as it is,
    // and so are the levels of what is heard. Only the wet side, silent at that moment, starts anew.
    if (whileSounding)  tone.resetWet();
    else                tone.reset();

    for (auto& a : genAsleep)
        a = true;

    for (auto& g : genGate)
        g = 1.0f;

    startUngated = true;                // a fresh start takes the very first sample as it is
    reverbAsleep = false;
    bloomNow = 0.0f;
    evolveClock = 0.0;
    wetPeakHeld = 0.0f;
    duckFollower.env = 0.0f;
    morphValid = false;
    firstBlock = ! whileSounding;
    wetRestart = whileSounding;
    inGate = whileSounding ? 0.0f : 1.0f;
    asleep = false;
    wakeWithReset = false;
}

// =======================================================================================
void VoxEngine::process (float* left, float* right, const float* scLeft, const float* scRight,
                         int numSamples, TransportInfo transport) noexcept
{
    if (resetRequested.exchange (false, std::memory_order_acq_rel))
    {
        if (firstBlock || asleep)       hardReset();            // nothing is sounding: at once
        else if (resetState == 0)       resetState = 1;         // otherwise the tail is faded out first
    }

    const double ppqPerSample = transport.bpm / (60.0 * (double) fs);
    int offset = 0;

    while (offset < numSamples)
    {
        const int n = std::min (tick, numSamples - offset);
        float* l = left + offset;
        float* r = right + offset;

        float inputPeak = 0.0f, sidechainPeak = -1.0f;

        for (int i = 0; i < n; ++i)
            inputPeak = std::max (inputPeak, std::max (std::abs (l[i]), std::abs (r[i])));

        if (scLeft != nullptr)
        {
            sidechainPeak = 0.0f;

            for (int i = 0; i < n; ++i)
            {
                sidechainPeak = std::max (sidechainPeak, std::abs (scLeft[offset + i]));

                if (scRight != nullptr)
                    sidechainPeak = std::max (sidechainPeak, std::abs (scRight[offset + i]));
            }
        }

        control (n, transport, inputPeak, sidechainPeak);
        audio (l, r, n);

        transport.ppq += ppqPerSample * (double) n;
        offset += n;
    }
}

void VoxEngine::applyStructure() noexcept
{
    // (the wet signal is silent at this moment: whatever a section still remembers of the
    //  place it was in must not come back in the new one)
    if (wanted.toneOn != applied.toneOn || wanted.tonePos != applied.tonePos)
        tone.resetWet();

    if (wanted.stereoOn && ! applied.stereoOn)
        stereo.reset();

    applied = wanted;
    routingMode = applied.routing;
    tonePosition = applied.tonePos;
    genOrder = generatorOrder (applied.order);
    reverbOn = applied.reverbOn;
    stereoOn = applied.stereoOn;
    toneOn = applied.toneOn;
}

// =======================================================================================
void VoxEngine::applyMorph() noexcept
{
    const float x = morphXGlide.next (juce::jlimit (0.0f, 1.0f, raw[(size_t) morphX]->load (std::memory_order_relaxed) * 0.01f));
    const float y = morphYGlide.next (juce::jlimit (0.0f, 1.0f, raw[(size_t) morphY]->load (std::memory_order_relaxed) * 0.01f));
    const uint32_t version = morph.getVersion();

    if (! morphValid || version != lastMorphVersion || std::abs (x - lastMorphX) > 1.0e-5f || std::abs (y - lastMorphY) > 1.0e-5f)
    {
        float w[MorphBank::kCorners];
        MorphBank::weights (x, y, w);

        int nearest = 0;
        for (int c = 1; c < MorphBank::kCorners; ++c)
            if (w[c] > w[nearest])
                nearest = c;

        for (int i = 0; i < kNumParams; ++i)
        {
            const auto& p = table[i];

            if ((p.flags & flagMorph) == 0)
                continue;

            if (p.kind == Kind::number)
            {
                const float n = w[0] * morph.get (0, i) + w[1] * morph.get (1, i) + w[2] * morph.get (2, i) + w[3] * morph.get (3, i);
                morphed[(size_t) i] = p.fromNorm (n);
            }
            else
            {
                // keys and selectors cannot be blended: the nearest corner decides
                morphed[(size_t) i] = std::round (p.fromNorm (morph.get (nearest, i)));
            }
        }

        lastMorphX = x;
        lastMorphY = y;
        lastMorphVersion = version;
        morphValid = true;
    }

    for (int i = 0; i < kNumParams; ++i)
        if ((table[i].flags & flagMorph) != 0)
            eff[(size_t) i] = morphed[(size_t) i];

    telemetry.morphX.store (x, std::memory_order_relaxed);
    telemetry.morphY.store (y, std::memory_order_relaxed);
}

float VoxEngine::advanceEvolve (int numSamples, const TransportInfo& t) noexcept
{
    const bool active = on (evOn);

    if (! active)
    {
        wasEvolving = false;
        telemetry.evolveValue.store (0.0f, std::memory_order_relaxed);
        return evolveGlide.next (0.0f);
    }

    if (! wasEvolving || evolveRestart.exchange (false, std::memory_order_acq_rel))
        evolveClock = 0.0;

    wasEvolving = true;

    static constexpr double barCounts[] { 1.0, 2.0, 4.0, 8.0, 16.0, 32.0, 64.0 };
    const double bars = barCounts[juce::jlimit (0, 6, juce::roundToInt (eff[(size_t) evBars]))];
    const double bpm = t.bpm > 20.0 && t.bpm < 999.0 ? t.bpm : 120.0;
    const double beats = bars * juce::jlimit (1.0, 32.0, t.beatsPerBar);
    const bool synced = on (evSync);
    const double seconds = synced ? beats * 60.0 / bpm : (double) eff[(size_t) evTime];

    double position;

    if (synced && t.playing && t.ppqValid)
    {
        position = t.ppq / beats;
        evolveClock = position;             // carry on from here when the transport stops
    }
    else
    {
        evolveClock += (double) numSamples / ((double) fs * std::max (0.25, seconds));
        position = evolveClock;
    }

    float phase;

    switch (juce::roundToInt (eff[(size_t) evMode]))
    {
        case 1:     phase = (float) juce::jlimit (0.0, 1.0, position); break;                               // one-shot
        case 2:     { const double f = position * 0.5 - std::floor (position * 0.5);
                      phase = (float) (f < 0.5 ? f * 2.0 : 2.0 - f * 2.0); break; }                         // ping-pong
        default:    phase = (float) (position - std::floor (position)); break;                              // loop
    }

    const float value = evolveGlide.next (evolve.at (phase) * pct (evDepth));
    telemetry.evolvePhase.store (phase, std::memory_order_relaxed);
    telemetry.evolveValue.store (value, std::memory_order_relaxed);
    return value;
}

// =======================================================================================
void VoxEngine::control (int numSamples, const TransportInfo& t, float inputPeak, float sidechainPeak) noexcept
{
    // ---- 1. what the host says
    for (int i = 0; i < kNumParams; ++i)
        eff[(size_t) i] = raw[(size_t) i]->load (std::memory_order_relaxed);

    const float inputGain = dbToGain (eff[(size_t) inGain]);

    // ---- 2. morph
    if (on (morphOn))
        applyMorph();
    else
        morphValid = false;

    // ---- 3. modulation sources
    {
        ModSources::Settings ms;

        for (int i = 0; i < kNumLfos; ++i)
        {
            auto& l = ms.lfos[i];
            l.shape         = juce::roundToInt (eff[(size_t) lfoParam (i, lfShape)]);
            l.sync          = eff[(size_t) lfoParam (i, lfSync)] >= 0.5f;
            l.rateHz        = eff[(size_t) lfoParam (i, lfRate)];
            l.divisionBeats = lfoDivisionBeats (juce::roundToInt (eff[(size_t) lfoParam (i, lfDiv)]));
            l.phaseOffset   = eff[(size_t) lfoParam (i, lfPhase)] / 360.0f;
            l.depth         = eff[(size_t) lfoParam (i, lfDepth)] * 0.01f;
            l.smooth        = eff[(size_t) lfoParam (i, lfSmooth)] * 0.01f;
        }

        ms.envAttackMs = eff[(size_t) envAttack];
        ms.envReleaseMs = eff[(size_t) envRelease];
        ms.envSensitivity = pct (envSens);
        ms.randomRateHz = eff[(size_t) rndRate];
        ms.randomSmooth = pct (rndSmooth);
        ms.bpm = t.bpm;
        ms.ppq = t.ppq;
        ms.playing = t.playing && t.ppqValid;

        float level = inputPeak * inputGain;

        switch (juce::roundToInt (eff[(size_t) envSource]))
        {
            case 1:     if (sidechainPeak >= 0.0f) level = sidechainPeak; break;
            case 2:     level = wetPeakHeld; break;
            default:    break;
        }

        mods.advance (ms, numSamples, level);
    }

    pitchOffset = 0.0f;

    // ---- 4. evolve
    {
        const float e = advanceEvolve (numSamples, t);

        if (e != 0.0f)
        {
            addNorm (decay, 0.40f * pct (evReverb) * e);
            addNorm (space, 0.20f * pct (evReverb) * e);
            addNorm (shimmer, pct (evShimmer) * e);
            pitchOffset += 12.0f * pct (evPitch) * e;
            addNorm (width, 0.5f * pct (evWidth) * e);

            const float bright = pct (evBright) * e;
            addNorm (spBright, 0.5f * bright);
            addNorm (tnLP, 0.5f * bright);
            addNorm (revDamping, 0.3f * bright);

            addNorm (grDensity, 0.6f * pct (evGrain) * e);
            addNorm (bloom, pct (evBloom) * e);
            addNorm (mix, pct (evMix) * e);
        }
    }

    // ---- 5. the modulation matrix
    {
        float d[kNumModDests] {};

        for (int s = 0; s < kNumModSources; ++s)
        {
            const float v = mods.value (s);

            if (v == 0.0f)
                continue;

            for (int dd = 0; dd < kNumModDests; ++dd)
            {
                const float amount = eff[(size_t) matrixParam (s, dd)];

                if (amount != 0.0f)
                    d[dd] += amount * 0.01f * v;
            }
        }

        pitchOffset += 12.0f * d[dstPitch];
        addNorm (space, 0.5f * d[dstSize]);
        addNorm (decay, 0.5f * d[dstDecay]);
        addNorm (diffusion, d[dstDiffusion]);
        addNorm (spShift, 0.5f * d[dstSpecShift]);
        addNorm (grSize, 0.5f * d[dstGrainSize]);
        addNorm (grPosition, d[dstGrainPos]);
        addNorm (width, 0.5f * d[dstWidth]);
        addNorm (stPos, 0.5f * d[dstPan]);
        addNorm (tnLP, 0.5f * d[dstCutoff]);

        if (d[dstFeedback] != 0.0f)
        {
            const float f = 0.5f * d[dstFeedback];
            addNorm (shAFb, f);
            addNorm (shBFb, f);
            addNorm (shCFb, f);
            addNorm (grFeedback, f);
            addNorm (rvFeedback, f);
        }

        addNorm (shimmer, d[dstShimmer]);
        addNorm (modulation, d[dstModDepth]);
    }

    // ---- 6. the macros
    const float dt = (float) numSamples / fs;
    const float d = pct (dream), p = pct (pad);

    {
        // BLOOM builds: it follows the knob slowly on the way up, faster on the way down
        const float b = pct (bloom);
        const float coeff = 1.0f - std::exp (-dt / (b > bloomNow ? 1.2f : 0.4f));
        bloomNow += coeff * (b - bloomNow);
    }

    const float b = bloomNow;
    const float tank = clamp01 (reverb.getTankLevel() * 2.0f);

    // ---- the switches: taken over at once when nothing sounds yet, otherwise inside a short dip
    wanted.routing = juce::jlimit (0, 2, juce::roundToInt (eff[(size_t) routing]));
    wanted.tonePos = juce::jlimit (0, 1, juce::roundToInt (eff[(size_t) tonePos]));
    wanted.order = juce::jlimit (0, kNumOrders - 1, juce::roundToInt (eff[(size_t) order]));

    wanted.reverbOn = on (revOn);
    wanted.stereoOn = on (stOn);
    wanted.toneOn = on (tnOn);

    // TONE in front of the engines is blended in and out of their feed. On the way out the
    // blend goes first and the switch follows; on the way in it is the other way round.
    const bool feedToneNow = applied.toneOn && applied.tonePos == 1;
    const bool feedToneStays = feedToneNow && wanted.toneOn && wanted.tonePos == 1;
    target.feedTone = feedToneStays ? 1.0f : 0.0f;

    if (firstBlock || wetRestart)
    {
        applyStructure();
        target.feedTone = applied.toneOn && applied.tonePos == 1 ? 1.0f : 0.0f;
    }
    else if (! (wanted == applied) && dipState == 0 && (! feedToneNow || feedToneStays || eased.feedTone < 0.002f))
    {
        dipState = 1;
    }

    // ---- 7. settings of the engines
    {
        ShimmerReverb::Settings s;
        s.algorithm = juce::roundToInt (eff[(size_t) revAlgo]);
        s.size = clamp01 (pct (space) + 0.15f * d + 0.10f * b);

        float seconds = eff[(size_t) decay];
        s.infinite = seconds >= kDecayInfinite || b > 0.985f;
        s.decaySeconds = std::min (120.0f, seconds * (1.0f + 2.5f * d * d) * (1.0f + 3.0f * p) * (1.0f + 14.0f * b * b));

        const float diff = pct (diffusion);
        s.predelayMs = eff[(size_t) revPredelay];
        s.diffusion = diff + (1.0f - diff) * clamp01 (0.6f * b + 0.3f * p);
        s.density = pct (revDensity);

        // a blooming tank that gets loud is darkened a little, before it can turn harsh
        s.dampingHz = eff[(size_t) revDamping] * (1.0f - 0.45f * b * tank);
        s.lowXoverHz = eff[(size_t) revLowXover];
        s.lowDecay = eff[(size_t) revLowDecay];
        s.highDecay = eff[(size_t) revHighDecay] * (1.0f - 0.3f * b * tank);
        s.early = pct (revEarly);
        s.late = pct (revLate);
        s.modRateHz = eff[(size_t) revModRate];
        s.modDepth = clamp01 (pct (modulation) + 0.3f * b + 0.2f * d);

        const float sh = pct (shimmer);
        s.shimmer = clamp01 (sh + (1.0f - sh) * clamp01 (0.55f * d + 0.35f * b));
        s.pitch[0] = eff[(size_t) pitch] + pitchOffset;
        s.pitch[1] = eff[(size_t) shBPitch] + pitchOffset;
        s.pitch[2] = eff[(size_t) shCPitch] + pitchOffset;
        s.feedback[0] = std::max (pct (shAFb), 0.6f * std::max (d, b));
        s.feedback[1] = pct (shBFb);
        s.feedback[2] = pct (shCFb);
        s.shimmerToneHz = eff[(size_t) shTone] * (1.0f - 0.3f * b * tank);
        s.shimmerLowCutHz = eff[(size_t) shLowCut];
        s.shimmerGrainMs = eff[(size_t) shGrain];
        s.inputGain = 1.0f;
        reverb.setSettings (s);
    }

    {
        OctaveCloud::Settings s;

        for (int i = 0; i < kNumCloudLayers; ++i)
        {
            auto& l = s.layers[i];
            l.pitch    = eff[(size_t) clParam (i, clfPitch)];
            l.fine     = eff[(size_t) clParam (i, clfFine)];
            l.level    = eff[(size_t) clParam (i, clfLevel)] * 0.01f;
            l.pan      = eff[(size_t) clParam (i, clfPan)] * 0.01f;
            l.delayMs  = eff[(size_t) clParam (i, clfDelay)];
            l.formant  = eff[(size_t) clParam (i, clfFormant)];
            l.cutoffHz = eff[(size_t) clParam (i, clfCutoff)];
        }

        s.upper = pct (clUpper);
        s.lower = pct (clLower);
        s.fifth = pct (clFifth);
        s.density = eff[(size_t) clDensity];
        s.spread = pct (clSpread);
        s.random = pct (clRandom);
        s.mod = pct (clMod);
        s.modRateHz = eff[(size_t) clModRate];
        s.pitchOffset = pitchOffset;
        cloud.setSettings (s);
    }

    {
        GranularCloud::Settings s;
        const float toPad = 0.8f * p;
        s.mode = juce::roundToInt (eff[(size_t) grMode]);
        s.sizeMs = lerp (eff[(size_t) grSize], 420.0f, toPad);
        s.density = lerp (eff[(size_t) grDensity], 26.0f, toPad);
        s.position = pct (grPosition);
        s.random = pct (grRandom);
        s.pitchSemitones = eff[(size_t) grPitch] + pitchOffset;
        s.speed = lerp (pct (grSpeed), 0.3f, toPad);
        s.overlap = lerp (pct (grOverlap), 1.0f, p);
        s.direction = pct (grDirection);
        s.feedback = pct (grFeedback);
        s.spread = pct (grSpread);
        s.freeze = on (grFreeze);
        s.bpm = t.bpm;
        s.ppq = t.ppq;
        s.playing = t.playing && t.ppqValid;
        granular.setSettings (s);
    }

    {
        ReverseAtmosphere::Settings s;
        const bool synced = on (rvSync);
        const double bpm = t.bpm > 20.0 && t.bpm < 999.0 ? t.bpm : 120.0;
        const double beats = (double) reverseDivisionBeats (juce::roundToInt (eff[(size_t) rvDiv]));

        s.lengthMs = synced ? (float) (beats * 60000.0 / bpm) : eff[(size_t) rvLength];
        s.density = eff[(size_t) rvDensity];
        s.pitchSemitones = eff[(size_t) rvPitch] + pitchOffset;
        s.attack = pct (rvAttack);
        s.release = pct (rvRelease);
        s.feedback = pct (rvFeedback);
        s.smear = pct (rvSmear);
        s.shimmer = pct (rvShimmer);
        s.freeze = on (rvFreeze);

        if (synced && t.playing && t.ppqValid)
        {
            const double f = t.ppq / beats;
            s.syncPhase = (float) (f - std::floor (f));
        }

        reverse.setSettings (s);
    }

    {
        SpectralShimmer::Settings s;
        const float sus = pct (spSustain), sm = pct (spSmear), harm = pct (spHarm), diff = pct (spDiffusion);

        s.freeze = on (spFreeze);
        s.bandFreeze[0] = on (spFrzLow);
        s.bandFreeze[1] = on (spFrzLoMid);
        s.bandFreeze[2] = on (spFrzHiMid);
        s.bandFreeze[3] = on (spFrzHigh);
        s.sustain = sus + (1.0f - sus) * clamp01 (0.75f * p + 0.3f * b);
        s.smear = sm + (1.0f - sm) * 0.3f * p;
        s.shiftSemitones = eff[(size_t) spShift];
        s.stretch = pct (spStretch);
        s.scatter = pct (spScatter);
        s.harmonics = harm + (1.0f - harm) * clamp01 (0.3f * b + 0.25f * p);
        s.diffusion = diff + (1.0f - diff) * clamp01 (0.55f * d + 0.6f * p);
        s.motion = pct (spMotion);
        s.motionRateHz = eff[(size_t) spMotionRate];
        s.brightness = pct (spBright);
        spectral.setSettings (s);
    }

    {
        StereoSpace::Settings s;
        s.width = juce::jlimit (0.0f, 2.0f, pct (width) + 0.4f * d);
        s.lowWidth = pct (stLowWidth);
        s.crossoverHz = eff[(size_t) stXover];
        s.midDb = eff[(size_t) stMid];
        s.sideDb = eff[(size_t) stSide];
        s.diffusion = clamp01 (pct (stDiffusion) + 0.2f * d);
        s.asymmetry = pct (stAsym);
        s.panRateHz = eff[(size_t) stPanRate];
        s.panDepth = pct (stPanDepth);
        s.rotationRateHz = eff[(size_t) stRotRate];
        s.rotationDepth = clamp01 (pct (stRotDepth) + 0.35f * d);
        s.depth = pct (stDepth);
        s.position = pct (stPos);
        s.modLeft = clamp01 (pct (stModL) + 0.25f * d);
        s.modRight = clamp01 (pct (stModR) + 0.25f * d);
        s.modRateHz = eff[(size_t) stModRate];
        stereo.setSettings (s);
    }

    {
        ToneTexture::Settings s;
        s.hpHz = eff[(size_t) tnHP];
        s.lpHz = eff[(size_t) tnLP];
        s.resonance = pct (tnRes);

        for (int i = 0; i < kNumEqBands; ++i)
        {
            s.eqFreq[i] = eff[(size_t) eqParam (i, eqfFreq)];
            s.eqGain[i] = eff[(size_t) eqParam (i, eqfGain)];
            s.eqQ[i]    = eff[(size_t) eqParam (i, eqfQ)];
        }

        const float ex = pct (tnExciter);
        s.drive = pct (tnDrive);
        s.saturation = juce::jlimit (0, 2, juce::roundToInt (eff[(size_t) tnSatType]));     // (TONE changes these two over by itself)
        s.tapeAmount = pct (tnTape);
        s.exciter = ex + (1.0f - ex) * 0.3f * p;
        s.bits = eff[(size_t) tnBits];
        s.rateReduce = eff[(size_t) tnRate];
        s.noise = pct (tnNoise);
        s.dryHpHz = eff[(size_t) dryHP];
        s.dryLpHz = eff[(size_t) dryLP];
        s.dryDrive = pct (dryDrive);
        s.dryAirDb = eff[(size_t) dryAir];
        s.oversampling = juce::jlimit (0, 2, juce::roundToInt (eff[(size_t) oversampling]));
        tone.setSettings (s, numSamples);
    }

    {
        FrozenUniverse::Settings s;
        s.frozen = on (freeze);
        s.gather = juce::roundToInt (eff[(size_t) fzMode]) == 1;
        s.sustain = pct (fzSustain);
        s.releaseSeconds = eff[(size_t) fzRelease];
        s.pitchSemitones = eff[(size_t) fzPitch];
        s.motion = pct (fzMotion);
        s.level = dbToGain (eff[(size_t) fzLevel]);
        frozen.setSettings (s);
    }

    // ---- 8. levels
    target.genLevel[genCloud]    = juce::jlimit (0.0f, 1.5f, (on (clOn) ? pct (clLevel) : 0.0f) + 0.45f * d + 0.40f * p);
    target.genSend[genCloud]     = clamp01 ((on (clOn) ? pct (clSend) : 0.0f) + 0.5f * d + 0.5f * p);
    target.genLevel[genGranular] = juce::jlimit (0.0f, 1.5f, (on (grOn) ? pct (grLevel) : 0.0f) + 0.40f * d + 0.45f * p);
    target.genSend[genGranular]  = clamp01 ((on (grOn) ? pct (grSend) : 0.0f) + 0.4f * d + 0.5f * p);
    target.genLevel[genReverse]  = juce::jlimit (0.0f, 1.5f, (on (rvOn) ? pct (rvLevel) : 0.0f) + 0.40f * d);
    target.genSend[genReverse]   = clamp01 ((on (rvOn) ? pct (rvSend) : 0.0f) + 0.5f * d);
    target.genLevel[genSpectral] = juce::jlimit (0.0f, 1.5f, (on (spOn) ? pct (spLevel) : 0.0f) + 0.35f * d + 0.70f * p);
    target.genSend[genSpectral]  = clamp01 ((on (spOn) ? pct (spSend) : 0.0f) + 0.4f * d + 0.5f * p);

    target.reverbIn = pct (revInput);
    target.reverbLevel = reverbOn ? pct (revLevel) : 0.0f;
    target.in = inputGain;
    target.out = dbToGain (eff[(size_t) outGain]);

    {
        const float m0 = pct (mix);
        const float m = clamp01 (m0 + (1.0f - m0) * 0.8f * p);
        const float dryDb = eff[(size_t) dryLevel], wetDb = eff[(size_t) wetLevel];
        const float dryGain = dryDb <= -59.9f ? 0.0f : dbToGain (dryDb);
        const float wetGain = wetDb <= -59.9f ? 0.0f : dbToGain (wetDb);

        if (on (wetOnly))
        {
            target.dry = 0.0f;
            target.wet = wetGain;
        }
        else
        {
            target.dry = std::cos (m * kPi * 0.5f) * dryGain * (1.0f - 0.92f * p * p);
            target.wet = std::sin (m * kPi * 0.5f) * wetGain;
        }
    }

    // ---- ducking: the wet signal makes room for the voice (or for the side-chain)
    {
        const float release = eff[(size_t) duckRelease];

        if (release != lastDuckRelease)
        {
            lastDuckRelease = release;
            duckFollower.setTimes (3.0f, release, fs / (float) tick);
        }

        float level = inputPeak * inputGain;

        if (juce::roundToInt (eff[(size_t) duckSource]) == 1 && sidechainPeak >= 0.0f)
            level = sidechainPeak;

        const float env = clamp01 (duckFollower.process (level) * 3.5f);
        target.duck = 1.0f - 0.92f * pct (duck) * env;
    }

    target.bypass = on (bypass) ? 1.0f : 0.0f;
    target.dryTone = toneOn ? 1.0f : 0.0f;

    // ---- ramps for this tick: every level eases towards what is asked, so a key, a preset
    //      or a jump in automation never clicks
    if (firstBlock)
    {
        eased = target;

        gIn.snap (target.in);           gOut.snap (target.out);
        gDry.snap (target.dry);         gWet.snap (target.wet);
        gReverbIn.snap (target.reverbIn);
        gReverbLevel.snap (target.reverbLevel);
        gDuck.snap (target.duck);       gBypass.snap (target.bypass);
        gDryTone.snap (target.dryTone);
        gFeedTone.snap (target.feedTone);

        for (int g = 0; g < kNumGenerators; ++g)
        {
            gLevel[g].snap (target.genLevel[g]);
            gSend[g].snap (target.genSend[g]);
        }

        firstBlock = false;
        wetRestart = false;
    }
    else if (wetRestart)
    {
        // the wet side is silent and empty at this moment: its own levels take the new values
        // at once, while the dry voice, the input and the output keep gliding - they are heard
        eased.wet = target.wet;
        eased.reverbIn = target.reverbIn;
        eased.reverbLevel = target.reverbLevel;
        eased.feedTone = target.feedTone;

        gWet.snap (target.wet);
        gReverbIn.snap (target.reverbIn);
        gReverbLevel.snap (target.reverbLevel);
        gDuck.snap (target.duck);
        gFeedTone.snap (target.feedTone);

        for (int g = 0; g < kNumGenerators; ++g)
        {
            eased.genLevel[g] = target.genLevel[g];
            eased.genSend[g] = target.genSend[g];
            gLevel[g].snap (target.genLevel[g]);
            gSend[g].snap (target.genSend[g]);
        }

        wetRestart = false;
    }

    const auto ease = [this] (float& value, float wanted)
    {
        value += easing * (wanted - value);

        if (std::abs (wanted - value) < 1.0e-5f)
            value = wanted;
    };

    ease (eased.in, target.in);
    ease (eased.out, target.out);
    ease (eased.dry, target.dry);
    ease (eased.wet, target.wet);
    ease (eased.reverbIn, target.reverbIn);
    ease (eased.reverbLevel, target.reverbLevel);
    eased.duck = target.duck;                       // (already follows an envelope)
    ease (eased.dryTone, target.dryTone);
    ease (eased.feedTone, target.feedTone);
    gDryTone.aim (eased.dryTone, numSamples);
    gFeedTone.aim (eased.feedTone, numSamples);

    for (int g = 0; g < kNumGenerators; ++g)
    {
        ease (eased.genLevel[g], target.genLevel[g]);
        ease (eased.genSend[g], target.genSend[g]);
    }

    gIn.aim (eased.in, numSamples);
    gOut.aim (eased.out, numSamples);
    gDry.aim (eased.dry, numSamples);
    gWet.aim (eased.wet, numSamples);
    gReverbIn.aim (eased.reverbIn, numSamples);
    gReverbLevel.aim (eased.reverbLevel, numSamples);
    gDuck.aim (eased.duck, numSamples);

    // (the bypass crossfade takes a few ticks, so it never clicks)
    gBypass.aim (gBypass.value + juce::jlimit (-1.0f, 1.0f, target.bypass - gBypass.value) * 0.25f, numSamples);

    for (int g = 0; g < kNumGenerators; ++g)
    {
        gLevel[g].aim (eased.genLevel[g], numSamples);
        gSend[g].aim (eased.genSend[g], numSamples);
    }

    // ---- what the editor shows
    telemetry.heartbeat.fetch_add (1, std::memory_order_relaxed);
    telemetry.tankLevel.store (tank, std::memory_order_relaxed);
    telemetry.bloomLevel.store (b, std::memory_order_relaxed);
    telemetry.frozenGate.store (frozen.getGate(), std::memory_order_relaxed);
    telemetry.duckGain.store (target.duck, std::memory_order_relaxed);
    telemetry.correlation.store (stereo.getCorrelation(), std::memory_order_relaxed);
    telemetry.reversePhase.store (reverse.getPhase(), std::memory_order_relaxed);

    for (int g = 0; g < kNumGenerators; ++g)
        telemetry.genLevel[g].store (target.genLevel[g], std::memory_order_relaxed);

    if (++shownCounter >= 6)
    {
        shownCounter = 0;

        for (int i = 0; i < kNumParams; ++i)
            telemetry.shown[(size_t) i].store (norm (i), std::memory_order_relaxed);
    }
}

// =======================================================================================
void VoxEngine::runGenerator (int which, const float* inL, const float* inR, float* outL, float* outR, int numSamples) noexcept
{
    const bool needed = target.genLevel[which] > 1.0e-4f || target.genSend[which] > 1.0e-4f
                     || gLevel[which].value > 1.0e-4f || gSend[which].value > 1.0e-4f;

    if (! needed)
    {
        genAsleep[which] = true;
        std::fill (outL, outL + numSamples, 0.0f);
        std::fill (outR, outR + numSamples, 0.0f);
        return;
    }

    if (genAsleep[which])
    {
        genAsleep[which] = false;
        genGate[which] = startUngated ? 1.0f : 0.0f;       // woken in the middle of a sound: it comes in softly

        switch (which)              // nothing of the last time it ran may come back
        {
            case genCloud:      cloud.reset(); break;
            case genGranular:   granular.reset(); break;
            case genReverse:    reverse.reset(); break;
            case genSpectral:   spectral.reset(); break;
            default:            break;
        }
    }

    float gate = genGate[which];

    for (int i = 0; i < numSamples; ++i)
    {
        gate = std::min (1.0f, gate + dipStep);
        const float g = inG[i] * gate;
        gateL[i] = inL[i] * g;
        gateR[i] = inR[i] * g;
    }

    genGate[which] = gate;

    switch (which)
    {
        case genCloud:      cloud.process (gateL, gateR, outL, outR, numSamples); break;
        case genGranular:   granular.process (gateL, gateR, outL, outR, numSamples); break;
        case genReverse:    reverse.process (gateL, gateR, outL, outR, numSamples); break;
        case genSpectral:   spectral.process (gateL, gateR, outL, outR, numSamples); break;
        default:            break;
    }
}

void VoxEngine::audio (float* left, float* right, int n) noexcept
{
    // ---- bypassed and faded out: the engines rest
    if (target.bypass >= 1.0f && gBypass.value >= 0.999f)
    {
        asleep = true;
        wakeWithReset = true;
        gBypass.snap (1.0f);

        float peak = 0.0f;
        for (int i = 0; i < n; ++i)
            peak = std::max (peak, std::max (std::abs (left[i]), std::abs (right[i])));

        Telemetry::raise (telemetry.inPeak[0], peak);
        Telemetry::raise (telemetry.outPeak[0], peak);
        return;
    }

    if (asleep)
    {
        asleep = false;

        if (wakeWithReset)
        {
            const float bypassNow = gBypass.value;
            hardReset();
            firstBlock = false;
            inGate = 0.0f;              // the engines start in the middle of a sound: softly
            gBypass.snap (bypassNow);
        }
    }

    // ---- the gates of this tick: a dip around every change of structure, and a soft start
    //      for engines that begin in the middle of a sound
    for (int i = 0; i < n; ++i)
    {
        if (dipState == 1)          dipGain = std::max (0.0f, dipGain - dipStep);
        else if (dipState == 2)     dipGain = std::min (1.0f, dipGain + dipStep);

        inGate = std::min (1.0f, inGate + dipStep);
        dipG[i] = dipGain;
        inG[i] = dipGain * inGate;
    }

    // ---- per-sample gains of this tick
    float levelG[kNumGenerators][kMaxTick], sendG[kNumGenerators][kMaxTick], revInG[kMaxTick], revLevelG[kMaxTick];

    for (int g = 0; g < kNumGenerators; ++g)
        for (int i = 0; i < n; ++i)
        {
            levelG[g][i] = gLevel[g].next();
            sendG[g][i] = gSend[g].next();
        }

    for (int i = 0; i < n; ++i)
    {
        revInG[i] = gReverbIn.next();
        revLevelG[i] = gReverbLevel.next();
    }

    // ---- input
    float inPeakL = 0.0f, inPeakR = 0.0f;

    for (int i = 0; i < n; ++i)
    {
        rawL[i] = left[i];
        rawR[i] = right[i];

        const float g = gIn.next();
        dryL[i] = feedL[i] = left[i] * g;
        dryR[i] = feedR[i] = right[i] * g;
        inPeakL = std::max (inPeakL, std::abs (dryL[i]));
        inPeakR = std::max (inPeakR, std::abs (dryR[i]));
    }

    Telemetry::raise (telemetry.inPeak[0], inPeakL);
    Telemetry::raise (telemetry.inPeak[1], inPeakR);

    if (toneOn && tonePosition == 1)
    {
        std::copy (feedL, feedL + n, plainL);
        std::copy (feedR, feedR + n, plainR);
        tone.processWet (feedL, feedR, n);

        for (int i = 0; i < n; ++i)
        {
            const float amount = gFeedTone.next();
            feedL[i] = lerp (plainL[i], feedL[i], amount);
            feedR[i] = lerp (plainR[i], feedR[i], amount);
        }
    }
    else
    {
        gFeedTone.snap (eased.feedTone);
    }

    // ---- the generators and the reverb
    const bool postReverb = routingMode == 2;

    const auto runReverb = [this, n]
    {
        if (! reverbOn)
        {
            reverbAsleep = true;
            std::fill (revL, revL + n, 0.0f);
            std::fill (revR, revR + n, 0.0f);
            return;
        }

        if (reverbAsleep)
        {
            reverbAsleep = false;
            reverb.reset();
        }

        reverb.process (revInL, revInR, revL, revR, n);
    };

    if (! postReverb)
    {
        std::copy (feedL, feedL + n, srcL);
        std::copy (feedR, feedR + n, srcR);

        for (int k = 0; k < kNumGenerators; ++k)
        {
            const int g = genOrder[(size_t) k];
            const bool cascade = routingMode == 1;

            runGenerator (g, cascade ? srcL : feedL, cascade ? srcR : feedR, genL[g], genR[g], n);

            if (cascade)
                for (int i = 0; i < n; ++i)
                {
                    srcL[i] += genL[g][i] * levelG[g][i];
                    srcR[i] += genR[g][i] * levelG[g][i];
                }
        }

        for (int i = 0; i < n; ++i)
        {
            float l = feedL[i] * revInG[i], r = feedR[i] * revInG[i];

            for (int g = 0; g < kNumGenerators; ++g)
            {
                l += genL[g][i] * sendG[g][i];
                r += genR[g][i] * sendG[g][i];
            }

            revInL[i] = l * inG[i];
            revInR[i] = r * inG[i];
        }

        runReverb();
    }
    else
    {
        for (int i = 0; i < n; ++i)
        {
            revInL[i] = feedL[i] * revInG[i] * inG[i];
            revInR[i] = feedR[i] * revInG[i] * inG[i];
        }

        runReverb();

        // (with the reverb switched off the generators still get the voice)
        const float* inL = reverbOn ? revL : feedL;
        const float* inR = reverbOn ? revR : feedR;

        for (int k = 0; k < kNumGenerators; ++k)
        {
            const int g = genOrder[(size_t) k];
            runGenerator (g, inL, inR, genL[g], genR[g], n);
        }
    }

    for (int i = 0; i < n; ++i)
    {
        float l = revL[i] * revLevelG[i], r = revR[i] * revLevelG[i];

        for (int g = 0; g < kNumGenerators; ++g)
        {
            l += genL[g][i] * levelG[g][i];
            r += genR[g][i] * levelG[g][i];
        }

        wetL[i] = l * dipG[i];
        wetR[i] = r * dipG[i];
    }

    // ---- frozen universe: always listening, sounding while FREEZE is held
    frozen.process (wetL, wetR, fzL, fzR, n);

    float check = 0.0f;

    for (int i = 0; i < n; ++i)
    {
        wetL[i] += fzL[i];
        wetR[i] += fzR[i];
        check += std::abs (wetL[i]) + std::abs (wetR[i]);
    }

    if (isBad (check))          // an engine has gone wrong: silence, and a clean start
    {
        hardReset();
        firstBlock = false;
        inGate = 0.0f;
        std::fill (wetL, wetL + n, 0.0f);
        std::fill (wetR, wetR + n, 0.0f);
    }

    if (stereoOn)
        stereo.process (wetL, wetR, n);

    if (toneOn && tonePosition == 0)
        tone.processWet (wetL, wetR, n);

    // the dry voice's own chain is blended in and out, never switched
    if (toneOn || gDryTone.value > 1.0e-4f || eased.dryTone > 1.0e-4f)
    {
        std::copy (dryL, dryL + n, plainL);
        std::copy (dryR, dryR + n, plainR);
        tone.processDry (dryL, dryR, n);

        for (int i = 0; i < n; ++i)
        {
            const float amount = gDryTone.next();
            dryL[i] = lerp (plainL[i], dryL[i], amount);
            dryR[i] = lerp (plainR[i], dryR[i], amount);
        }
    }
    else
    {
        gDryTone.snap (0.0f);
    }

    // ---- mix and the safety net
    float outPeakL = 0.0f, outPeakR = 0.0f, wetPeak = 0.0f;
    int pos = telemetry.scopePos.load (std::memory_order_relaxed);
    bool limited = false;

    for (int i = 0; i < n; ++i)
    {
        const float wg = gWet.next() * gDuck.next();
        const float dg = gDry.next();
        const float og = gOut.next();
        const float bp = gBypass.next();

        if (resetState == 1)        resetGain = std::max (0.0f, resetGain - resetStep);
        else if (resetState == 2)   resetGain = std::min (1.0f, resetGain + resetStep);

        // the wet signal can never leave above full scale, whatever feeds back inside
        const float around = resetGain * dipG[i];
        float wl = wetL[i] * wg * around, wr = wetR[i] * wg * around;
        limited = limited || std::abs (wl) > 0.8f || std::abs (wr) > 0.8f;
        wl = softLimit (wl, 0.8f);
        wr = softLimit (wr, 0.8f);
        wetPeak = std::max (wetPeak, std::max (std::abs (wl), std::abs (wr)));

        float l = clampf ((dryL[i] * dg + wl) * og, -8.0f, 8.0f);
        float r = clampf ((dryR[i] * dg + wr) * og, -8.0f, 8.0f);

        if (bp > 0.0f)
        {
            l = lerp (l, rawL[i], bp);
            r = lerp (r, rawR[i], bp);
        }

        left[i] = l;
        right[i] = r;
        outPeakL = std::max (outPeakL, std::abs (l));
        outPeakR = std::max (outPeakR, std::abs (r));

        pos = (pos + 1) & (Telemetry::kScope - 1);
        telemetry.input[(size_t) pos].store (0.5f * (dryL[i] + dryR[i]), std::memory_order_relaxed);
        telemetry.wet[(size_t) pos].store (0.5f * (wl + wr), std::memory_order_relaxed);
        telemetry.outLeft[(size_t) pos].store (l, std::memory_order_relaxed);
        telemetry.outRight[(size_t) pos].store (r, std::memory_order_relaxed);
    }

    if (resetState == 1 && resetGain <= 0.0f)
    {
        hardReset (true);               // the wet side is silent now: clear every tail, take the new settings at once
        resetState = 2;
    }
    else if (resetState == 2 && resetGain >= 1.0f)
    {
        resetState = 0;
    }

    if (dipState == 1 && dipGain <= 0.0f)
    {
        applyStructure();               // silent now: the switches change over
        dipState = 2;
    }
    else if (dipState == 2 && dipGain >= 1.0f)
    {
        dipState = 0;
    }

    startUngated = false;
    telemetry.scopePos.store (pos, std::memory_order_relaxed);
    Telemetry::raise (telemetry.outPeak[0], outPeakL);
    Telemetry::raise (telemetry.outPeak[1], outPeakR);
    Telemetry::raise (telemetry.wetPeak, wetPeak);
    wetPeakHeld = wetPeak;

    if (limited)
        telemetry.limiting.store (true, std::memory_order_relaxed);
}

} // namespace vox
