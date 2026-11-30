#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

/** Every parameter of VOXSHIMMER, in one table.

    The table is the single source of truth: the host parameter layout, the engine's
    value cache, MORPH snapshots, presets and the editor's controls are all built from it.
    Parameters are addressed by index (the P enum); the string ids are what hosts and
    saved sessions see and must never change once released. */
namespace vox
{

// ---------------------------------------------------------------------------------------
//  sizes of the indexed families
// ---------------------------------------------------------------------------------------
constexpr int kNumCloudLayers = 8;
constexpr int kNumEqBands     = 4;
constexpr int kNumLfos        = 4;
constexpr int kNumModSources  = 6;      // LFO 1-4, envelope follower, random
constexpr int kNumModDests    = 13;
constexpr int kNumEvolveDests = 8;
constexpr int kNumGenerators  = 4;      // cloud, granular, reverse, spectral
constexpr int kNumOrders      = 24;     // permutations of the four generators

enum ClField  { clfPitch, clfFine, clfLevel, clfPan, clfDelay, clfFormant, clfCutoff, kClFields };
enum EqField  { eqfFreq, eqfGain, eqfQ, kEqFields };
enum LfoField { lfShape, lfSync, lfRate, lfDiv, lfPhase, lfDepth, lfSmooth, kLfoFields };

enum ModSource { srcLfo1, srcLfo2, srcLfo3, srcLfo4, srcEnv, srcRandom };

enum ModDest
{
    dstPitch, dstSize, dstDecay, dstDiffusion, dstSpecShift, dstGrainSize, dstGrainPos,
    dstWidth, dstPan, dstCutoff, dstFeedback, dstShimmer, dstModDepth
};

enum Generator { genCloud, genGranular, genReverse, genSpectral };

// ---------------------------------------------------------------------------------------
//  parameter indices
// ---------------------------------------------------------------------------------------
enum P : int
{
    // ---- mix and routing
    inGain, outGain, mix, dryLevel, wetLevel, wetOnly, routing, order, tonePos, oversampling,
    duck, duckSource, duckRelease, bypass,

    // ---- the ten main controls (FREEZE is a key) and the pad macro
    shimmer, space, decay, pitch, diffusion, bloom, width, modulation, freeze, dream, pad,

    // ---- 01 shimmer reverb
    revOn, revAlgo, revPredelay, revDensity, revDamping, revLowXover, revLowDecay, revHighDecay,
    revEarly, revLate, revModRate, revInput, revLevel,
    shAFb, shBPitch, shBFb, shCPitch, shCFb, shTone, shLowCut, shGrain,

    // ---- 02 spectral shimmer
    spOn, spLevel, spSend, spFreeze, spFrzLow, spFrzLoMid, spFrzHiMid, spFrzHigh,
    spSustain, spSmear, spShift, spStretch, spScatter, spHarm, spDiffusion, spMotion, spMotionRate, spBright,

    // ---- 03 octave cloud (the per-layer parameters follow further down)
    clOn, clLevel, clSend, clUpper, clLower, clFifth, clDensity, clSpread, clRandom, clMod, clModRate,

    // ---- 04 reverse atmosphere
    rvOn, rvLevel, rvSend, rvLength, rvSync, rvDiv, rvDensity, rvPitch, rvAttack, rvRelease,
    rvFeedback, rvSmear, rvFreeze, rvShimmer,

    // ---- 05 granular cloud
    grOn, grLevel, grSend, grMode, grSize, grDensity, grPosition, grRandom, grPitch, grSpeed,
    grOverlap, grDirection, grFeedback, grSpread, grFreeze,

    // ---- 06 modulation (LFOs and the matrix follow further down)
    envAttack, envRelease, envSens, envSource, rndRate, rndSmooth,

    // ---- 07 stereo space
    stOn, stMid, stSide, stLowWidth, stXover, stDiffusion, stAsym, stPanRate, stPanDepth,
    stRotRate, stRotDepth, stDepth, stPos, stModL, stModR, stModRate,

    // ---- 08 tone and texture (the EQ bands follow further down)
    tnOn, tnHP, tnLP, tnRes, tnDrive, tnSatType, tnTape, tnExciter, tnBits, tnRate, tnNoise,
    dryHP, dryLP, dryDrive, dryAir,

    // ---- frozen universe
    fzMode, fzSustain, fzRelease, fzPitch, fzMotion, fzLevel,

    // ---- evolve
    evOn, evSync, evBars, evTime, evMode, evDepth,
    evReverb, evShimmer, evPitch, evWidth, evBright, evGrain, evBloom, evMix,

    // ---- morph
    morphOn, morphX, morphY,

    kNumSingles,

    // ---- indexed families
    clLayerBase = kNumSingles,
    eqBase      = clLayerBase + kNumCloudLayers * kClFields,
    lfoBase     = eqBase + kNumEqBands * kEqFields,
    matrixBase  = lfoBase + kNumLfos * kLfoFields,
    kNumParams  = matrixBase + kNumModSources * kNumModDests
};

constexpr int clParam (int layer, ClField f)     { return clLayerBase + layer * kClFields + (int) f; }
constexpr int eqParam (int band, EqField f)      { return eqBase + band * kEqFields + (int) f; }
constexpr int lfoParam (int lfo, LfoField f)     { return lfoBase + lfo * kLfoFields + (int) f; }
constexpr int matrixParam (int source, int dest) { return matrixBase + source * kNumModDests + dest; }

// ---------------------------------------------------------------------------------------
//  description of one parameter
// ---------------------------------------------------------------------------------------
enum class Kind { number, toggle, choice };

enum ParamFlags
{
    flagMorph    = 1,      // takes part in MORPH
    flagNoPreset = 2       // presets leave it alone (gain staging, quality settings)
};

struct ParamInfo
{
    juce::String id, name, unit;
    Kind kind = Kind::number;
    juce::NormalisableRange<float> range;
    float def = 0.0f;
    juce::StringArray choices;
    int flags = 0;

    float toNorm (float real) const noexcept    { return range.convertTo0to1 (juce::jlimit (range.start, range.end, real)); }
    float fromNorm (float norm) const noexcept  { return range.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, norm)); }
};

/** The table, in P order. Built once, on first use. */
const std::vector<ParamInfo>& paramTable();

inline const ParamInfo& info (int index)    { return paramTable()[(size_t) index]; }

/** Index of a parameter id, or -1. */
int paramIndex (const juce::String& id);

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

/** A value the way the editor and the host show it: "1.2 kHz", "+12 st", "INF". */
juce::String formatValue (int index, float realValue);
float parseValue (int index, const juce::String& text);

const juce::StringArray& reverbAlgorithmNames();
const juce::StringArray& granularModeNames();
const juce::StringArray& modSourceNames();
const juce::StringArray& modDestNames();
const juce::StringArray& evolveDestNames();
const juce::StringArray& generatorNames();

/** The order of the four generators for a value of the "order" parameter. */
std::array<int, kNumGenerators> generatorOrder (int orderIndex) noexcept;

/** Beats (quarter notes) of the tempo divisions offered by the LFOs and by REVERSE. */
float lfoDivisionBeats (int index) noexcept;
float reverseDivisionBeats (int index) noexcept;

constexpr float kDecayInfinite = 59.5f;      // DECAY at or above this is an endless tail

} // namespace vox
