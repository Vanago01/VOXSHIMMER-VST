#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "../Params/Params.h"
#include "ShimmerReverb.h"
#include "Spectral.h"
#include "OctaveCloud.h"
#include "ReverseAtmosphere.h"
#include "GranularCloud.h"
#include "Modulation.h"
#include "StereoSpace.h"
#include "ToneTexture.h"

namespace vox
{

struct TransportInfo
{
    double bpm = 120.0, ppq = 0.0, beatsPerBar = 4.0;
    bool playing = false, ppqValid = false;
};

// =======================================================================================
/** MORPH: four stored states of the plug-in, as normalised parameter values.
    Written by the editor, read by the audio thread. */
class MorphBank
{
public:
    static constexpr int kCorners = 4;

    MorphBank()
    {
        const auto& table = paramTable();

        for (auto& corner : values)
            for (int i = 0; i < kNumParams; ++i)
                corner[(size_t) i].store (table[(size_t) i].toNorm (table[(size_t) i].def), std::memory_order_relaxed);
    }

    float get (int corner, int param) const noexcept    { return values[(size_t) corner][(size_t) param].load (std::memory_order_relaxed); }

    void set (int corner, int param, float norm) noexcept
    {
        values[(size_t) corner][(size_t) param].store (juce::jlimit (0.0f, 1.0f, norm), std::memory_order_relaxed);
    }

    /** Tells the audio thread that corners have changed. */
    void changed() noexcept                     { version.fetch_add (1, std::memory_order_relaxed); }
    uint32_t getVersion() const noexcept        { return version.load (std::memory_order_relaxed); }

    /** Bilinear weights of the corners A (top left), B (top right), C (bottom left), D (bottom right). */
    static void weights (float x, float y, float w[kCorners]) noexcept
    {
        w[0] = (1.0f - x) * y;
        w[1] = x * y;
        w[2] = (1.0f - x) * (1.0f - y);
        w[3] = x * (1.0f - y);
    }

private:
    std::array<std::array<std::atomic<float>, kNumParams>, kCorners> values;
    std::atomic<uint32_t> version { 1 };
};

// =======================================================================================
/** EVOLVE: one drawn curve (0 .. 1 over the length of a cycle) that several parameters follow. */
class EvolveCurve
{
public:
    static constexpr int kPoints = 64;

    EvolveCurve()
    {
        for (int i = 0; i < kPoints; ++i)       // a slow rise that eases in and out
        {
            const float t = (float) i / (float) (kPoints - 1);
            points[(size_t) i].store (t * t * (3.0f - 2.0f * t), std::memory_order_relaxed);
        }
    }

    float get (int i) const noexcept        { return points[(size_t) juce::jlimit (0, kPoints - 1, i)].load (std::memory_order_relaxed); }
    void set (int i, float v) noexcept      { points[(size_t) juce::jlimit (0, kPoints - 1, i)].store (juce::jlimit (0.0f, 1.0f, v), std::memory_order_relaxed); }

    float at (float phase) const noexcept
    {
        const float x = juce::jlimit (0.0f, 1.0f, phase) * (float) (kPoints - 1);
        const int i = juce::jmin (kPoints - 2, (int) x);
        const float f = x - (float) i;
        return get (i) + f * (get (i + 1) - get (i));
    }

private:
    std::array<std::atomic<float>, kPoints> points;
};

// =======================================================================================
/** What the editor may look at while audio runs. Every member is written by the audio
    thread and only read elsewhere. */
struct Telemetry
{
    static constexpr int kScope = 4096;

    std::array<std::atomic<float>, kScope> input, wet, outLeft, outRight;
    std::atomic<int> scopePos { 0 };
    std::atomic<uint32_t> heartbeat { 0 };          // counts while the engine runs: tells the editor its data is current

    std::atomic<float> inPeak[2], outPeak[2], wetPeak { 0.0f };
    std::atomic<float> duckGain { 1.0f }, tankLevel { 0.0f }, bloomLevel { 0.0f }, frozenGate { 0.0f };
    std::atomic<float> evolvePhase { 0.0f }, evolveValue { 0.0f }, correlation { 1.0f };
    std::atomic<float> morphX { 0.5f }, morphY { 0.5f };
    std::atomic<float> reversePhase { 0.0f };
    std::atomic<float> genLevel[kNumGenerators];
    std::atomic<bool> limiting { false };

    /** Parameter values as they sound right now, after MORPH, EVOLVE, the macros and the
        modulation matrix: normalised, in P order. */
    std::array<std::atomic<float>, kNumParams> shown;

    Telemetry()
    {
        for (auto& v : input)    v.store (0.0f, std::memory_order_relaxed);
        for (auto& v : wet)      v.store (0.0f, std::memory_order_relaxed);
        for (auto& v : outLeft)  v.store (0.0f, std::memory_order_relaxed);
        for (auto& v : outRight) v.store (0.0f, std::memory_order_relaxed);
        for (auto& v : shown)    v.store (0.0f, std::memory_order_relaxed);
        for (auto& v : genLevel) v.store (0.0f, std::memory_order_relaxed);

        for (int i = 0; i < 2; ++i)
        {
            inPeak[i].store (0.0f, std::memory_order_relaxed);
            outPeak[i].store (0.0f, std::memory_order_relaxed);
        }
    }

    /** Peak meters: the audio thread raises them, the editor lets them fall. */
    static void raise (std::atomic<float>& meter, float level) noexcept
    {
        if (level > meter.load (std::memory_order_relaxed))
            meter.store (level, std::memory_order_relaxed);
    }
};

// =======================================================================================
/** The whole of VOXSHIMMER: the eight engines, the routing between them, the macros,
    MORPH, EVOLVE, the modulation matrix and the safety net at the output. */
class VoxEngine
{
public:
    VoxEngine();

    /** Caches the parameter values of the host-facing parameter tree. Once, before audio. */
    void attach (juce::AudioProcessorValueTreeState& state);

    void prepare (double sampleRate);

    /** Clears every tail. Safe from any thread: carried out at the start of the next block. */
    void requestReset() noexcept            { resetRequested.store (true, std::memory_order_release); }

    /** In place. scLeft / scRight may be null (no side-chain connected). */
    void process (float* left, float* right, const float* scLeft, const float* scRight,
                  int numSamples, TransportInfo transport) noexcept;

    double getSampleRate() const noexcept   { return (double) fs; }
    bool isAsleep() const noexcept          { return asleep; }

    /** The value a parameter has in the host's eyes (real units). Any thread. */
    float base (int param) const noexcept   { return raw[(size_t) param] != nullptr ? raw[(size_t) param]->load (std::memory_order_relaxed) : 0.0f; }

    // ---- shared with the editor ---------------------------------------------------------
    MorphBank morph;
    EvolveCurve evolve;
    dsp::ModSources mods;
    Telemetry telemetry;
    std::atomic<bool> evolveRestart { false };

    dsp::ShimmerReverb reverb;
    dsp::SpectralShimmer spectral;
    dsp::OctaveCloud cloud;
    dsp::ReverseAtmosphere reverse;
    dsp::GranularCloud granular;
    dsp::StereoSpace stereo;
    dsp::ToneTexture tone;
    dsp::FrozenUniverse frozen;

private:
    static constexpr int kMaxTick = 128;

    struct Gains
    {
        float in = 1.0f, out = 1.0f, dry = 1.0f, wet = 1.0f, reverbIn = 1.0f, reverbLevel = 1.0f, duck = 1.0f, bypass = 0.0f;
        float dryTone = 1.0f, feedTone = 0.0f;
        float genLevel[kNumGenerators] {}, genSend[kNumGenerators] {};
    };

    /** Everything that is a switch rather than an amount: changing one would cut the signal
        over from one path to another, so it is done while the wet signal is dipped to nothing. */
    struct Structure
    {
        int routing = 0, tonePos = 0, order = 0;
        bool reverbOn = true, stereoOn = true, toneOn = true;

        bool operator== (const Structure& o) const noexcept
        {
            return routing == o.routing && tonePos == o.tonePos && order == o.order
                && reverbOn == o.reverbOn && stereoOn == o.stereoOn && toneOn == o.toneOn;
        }
    };

    void applyStructure() noexcept;

    void hardReset (bool whileSounding = false) noexcept;
    void control (int numSamples, const TransportInfo&, float inputPeak, float sidechainPeak) noexcept;
    void applyMorph() noexcept;
    float advanceEvolve (int numSamples, const TransportInfo&) noexcept;
    void audio (float* left, float* right, int numSamples) noexcept;
    void runGenerator (int which, const float* inL, const float* inR, float* outL, float* outR, int numSamples) noexcept;

    float norm (int p) const noexcept               { return table[(size_t) p].toNorm (eff[(size_t) p]); }
    void addNorm (int p, float delta) noexcept      { if (delta != 0.0f) eff[(size_t) p] = table[(size_t) p].fromNorm (norm (p) + delta); }
    float pct (int p) const noexcept                { return eff[(size_t) p] * 0.01f; }
    bool on (int p) const noexcept                  { return eff[(size_t) p] >= 0.5f; }

    // ---- parameters
    const ParamInfo* table = nullptr;
    std::array<std::atomic<float>*, kNumParams> raw {};
    std::array<float, kNumParams> eff {};
    std::array<float, kNumParams> morphed {};

    // ---- timing
    float fs = 48000.0f;
    int tick = 32, shownCounter = 0;
    std::atomic<bool> resetRequested { false };
    bool asleep = false, wakeWithReset = false;

    // ---- control state
    dsp::Glide morphXGlide, morphYGlide, evolveGlide;
    float lastMorphX = -1.0f, lastMorphY = -1.0f;
    uint32_t lastMorphVersion = 0;
    bool morphValid = false, wasEvolving = false;
    double evolveClock = 0.0;
    float bloomNow = 0.0f, pitchOffset = 0.0f, wetPeakHeld = 0.0f;
    dsp::EnvelopeFollower duckFollower;
    float lastDuckRelease = -1.0f;

    // ---- routing state
    Gains target, eased;                // what the controls ask for, and that eased over a few milliseconds
    float easing = 0.06f;
    float resetGain = 1.0f, resetStep = 0.002f;
    int resetState = 0;                 // 0 = running, 1 = fading the wet signal out before a reset, 2 = fading it back in
    Structure wanted, applied;
    float dipGain = 1.0f, dipStep = 0.004f;

    // what the engines are fed is gated as well: an engine that remembers (the spectral one
    // answers 85 ms late) would otherwise replay a jump in its input long after the dip is over
    float inGate = 1.0f;
    float genGate[kNumGenerators] { 1.0f, 1.0f, 1.0f, 1.0f };
    bool startUngated = true;
    bool wetRestart = false;            // the wet side was cleared in the middle of a sound: its levels follow at once
    int dipState = 0;                   // the same, around a change of structure
    dsp::Ramp gIn, gOut, gDry, gWet, gReverbIn, gReverbLevel, gDuck, gBypass, gDryTone, gFeedTone;
    dsp::Ramp gLevel[kNumGenerators], gSend[kNumGenerators];
    int routingMode = 0, tonePosition = 0;
    std::array<int, kNumGenerators> genOrder { 0, 1, 2, 3 };
    bool reverbOn = true, stereoOn = true, toneOn = true;
    bool genAsleep[kNumGenerators] { true, true, true, true }, reverbAsleep = false;
    bool firstBlock = true;

    // ---- scratch
    float dryL[kMaxTick] {}, dryR[kMaxTick] {}, feedL[kMaxTick] {}, feedR[kMaxTick] {};
    float genL[kNumGenerators][kMaxTick] {}, genR[kNumGenerators][kMaxTick] {};
    float srcL[kMaxTick] {}, srcR[kMaxTick] {}, revInL[kMaxTick] {}, revInR[kMaxTick] {};
    float revL[kMaxTick] {}, revR[kMaxTick] {}, wetL[kMaxTick] {}, wetR[kMaxTick] {}, fzL[kMaxTick] {}, fzR[kMaxTick] {};
    float rawL[kMaxTick] {}, rawR[kMaxTick] {}, plainL[kMaxTick] {}, plainR[kMaxTick] {};
    float dipG[kMaxTick] {}, inG[kMaxTick] {}, gateL[kMaxTick] {}, gateR[kMaxTick] {};
};

} // namespace vox
