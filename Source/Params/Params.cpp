#include "Params.h"

namespace vox
{

// =======================================================================================
//  names
// =======================================================================================
const juce::StringArray& reverbAlgorithmNames()
{
    static const juce::StringArray names { "Large Hall", "Cathedral", "Infinite Space", "Cloud", "Bloom",
                                           "Shimmer Chamber", "Dark Ambient", "Vintage Plate", "Frozen Atmosphere" };
    return names;
}

const juce::StringArray& granularModeNames()
{
    static const juce::StringArray names { "Smooth", "Scattered", "Frozen", "Reverse", "Rhythmic", "Random", "Atmospheric" };
    return names;
}

const juce::StringArray& modSourceNames()
{
    static const juce::StringArray names { "LFO 1", "LFO 2", "LFO 3", "LFO 4", "Envelope", "Random" };
    return names;
}

const juce::StringArray& modDestNames()
{
    static const juce::StringArray names { "Pitch", "Reverb Size", "Decay", "Diffusion", "Spectral Shift", "Grain Size",
                                           "Grain Position", "Stereo Width", "Pan", "Filter Cutoff", "Feedback",
                                           "Shimmer", "Mod Depth" };
    return names;
}

const juce::StringArray& evolveDestNames()
{
    static const juce::StringArray names { "Reverb", "Shimmer", "Pitch", "Width", "Brightness", "Grain Density", "Bloom", "Mix" };
    return names;
}

const juce::StringArray& generatorNames()
{
    static const juce::StringArray names { "Cloud", "Granular", "Reverse", "Spectral" };
    return names;
}

std::array<int, kNumGenerators> generatorOrder (int orderIndex) noexcept
{
    std::array<int, kNumGenerators> order { 0, 1, 2, 3 };
    orderIndex = juce::jlimit (0, kNumOrders - 1, orderIndex);

    for (int i = 0; i < orderIndex; ++i)
        std::next_permutation (order.begin(), order.end());

    return order;
}

float lfoDivisionBeats (int index) noexcept
{
    static constexpr float beats[] { 32.0f, 16.0f, 8.0f, 4.0f, 2.0f, 1.0f, 0.5f, 0.25f, 2.0f / 3.0f, 1.0f / 3.0f, 1.5f, 0.75f };
    return beats[juce::jlimit (0, (int) std::size (beats) - 1, index)];
}

float reverseDivisionBeats (int index) noexcept
{
    static constexpr float beats[] { 0.25f, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f, 4.0f, 8.0f };
    return beats[juce::jlimit (0, (int) std::size (beats) - 1, index)];
}

// =======================================================================================
//  the table
// =======================================================================================
namespace
{
    struct Builder
    {
        std::vector<ParamInfo> table;

        void number (int index, const juce::String& id, const juce::String& name, float lo, float hi, float def,
                     float centre, float step, const char* unit, int flags = flagMorph)
        {
            jassert ((int) table.size() == index);
            juce::ignoreUnused (index);

            ParamInfo p;
            p.id = id;  p.name = name;  p.unit = unit;  p.kind = Kind::number;
            p.range = juce::NormalisableRange<float> (lo, hi, step);

            if (centre > lo && centre < hi)
                p.range.setSkewForCentre (centre);

            p.def = def;  p.flags = flags;
            table.push_back (std::move (p));
        }

        void toggle (int index, const juce::String& id, const juce::String& name, bool def, int flags = flagMorph)
        {
            jassert ((int) table.size() == index);
            juce::ignoreUnused (index);

            ParamInfo p;
            p.id = id;  p.name = name;  p.kind = Kind::toggle;
            p.range = juce::NormalisableRange<float> (0.0f, 1.0f, 1.0f);
            p.def = def ? 1.0f : 0.0f;  p.flags = flags;
            table.push_back (std::move (p));
        }

        void choice (int index, const juce::String& id, const juce::String& name, const juce::StringArray& choices,
                     int def, int flags = flagMorph)
        {
            jassert ((int) table.size() == index);
            juce::ignoreUnused (index);

            ParamInfo p;
            p.id = id;  p.name = name;  p.kind = Kind::choice;  p.choices = choices;
            p.range = juce::NormalisableRange<float> (0.0f, (float) juce::jmax (1, choices.size() - 1), 1.0f);
            p.def = (float) def;  p.flags = flags;
            table.push_back (std::move (p));
        }
    };

    juce::StringArray list (const char* text)   { return juce::StringArray::fromTokens (text, "|", ""); }

    std::vector<ParamInfo> buildTable()
    {
        Builder b;
        const int none = 0;

        // ---- mix and routing ----------------------------------------------------------
        b.number (inGain,   "in_gain",   "Input Gain",   -24.0f, 24.0f, 0.0f, 0.0f, 0.1f, "dB", flagNoPreset);
        b.number (outGain,  "out_gain",  "Output Gain",  -24.0f, 24.0f, 0.0f, 0.0f, 0.1f, "dB", flagNoPreset);
        b.number (mix,      "mix",       "Mix",            0.0f, 100.0f, 35.0f, 0.0f, 0.1f, "%");
        b.number (dryLevel, "dry_level", "Dry Level",    -60.0f, 6.0f, 0.0f, -12.0f, 0.1f, "dB");
        b.number (wetLevel, "wet_level", "Wet Level",    -60.0f, 6.0f, 0.0f, -12.0f, 0.1f, "dB");
        b.toggle (wetOnly,  "wet_only",  "Wet Only", false, none);

        {
            juce::StringArray orders;
            const auto& g = generatorNames();

            for (int i = 0; i < kNumOrders; ++i)
            {
                const auto o = generatorOrder (i);
                orders.add (g[o[0]] + " > " + g[o[1]] + " > " + g[o[2]] + " > " + g[o[3]]);
            }

            b.choice (routing, "routing", "Routing", list ("Parallel|Cascade|Post-Reverb"), 0, none);
            b.choice (order,   "order",   "Module Order", orders, 0, none);
        }

        b.choice (tonePos,      "tone_pos",     "Tone Position", list ("Post|Pre"), 0, none);
        b.choice (oversampling, "oversampling", "Oversampling", list ("Off|2x|4x"), 1, flagNoPreset);
        b.number (duck,         "duck",         "Ducking", 0.0f, 100.0f, 0.0f, 0.0f, 0.1f, "%");
        b.choice (duckSource,   "duck_source",  "Duck Source", list ("Input|Sidechain"), 0, none);
        b.number (duckRelease,  "duck_release", "Duck Release", 30.0f, 1500.0f, 250.0f, 250.0f, 1.0f, "ms");
        b.toggle (bypass,       "bypass",       "Bypass", false, flagNoPreset);

        // ---- main controls ------------------------------------------------------------
        b.number (shimmer,    "shimmer",    "Shimmer",    0.0f, 100.0f, 40.0f, 0.0f, 0.1f, "%");
        b.number (space,      "space",      "Space",      0.0f, 100.0f, 55.0f, 0.0f, 0.1f, "%");
        b.number (decay,      "decay",      "Decay",      0.2f, 60.0f, 4.5f, 4.0f, 0.01f, "s");
        b.number (pitch,      "pitch",      "Pitch",    -24.0f, 24.0f, 12.0f, 0.0f, 1.0f, "st");
        b.number (diffusion,  "diffusion",  "Diffusion",  0.0f, 100.0f, 75.0f, 0.0f, 0.1f, "%");
        b.number (bloom,      "bloom",      "Bloom",      0.0f, 100.0f, 0.0f, 0.0f, 0.1f, "%");
        b.number (width,      "width",      "Width",      0.0f, 200.0f, 120.0f, 0.0f, 0.1f, "%");
        b.number (modulation, "modulation", "Modulation", 0.0f, 100.0f, 30.0f, 0.0f, 0.1f, "%");
        b.toggle (freeze,     "freeze",     "Freeze", false, none);
        b.number (dream,      "dream",      "Dream",      0.0f, 100.0f, 0.0f, 0.0f, 0.1f, "%");
        b.number (pad,        "pad",        "Vocal To Pad", 0.0f, 100.0f, 0.0f, 0.0f, 0.1f, "%");

        // ---- 01 shimmer reverb --------------------------------------------------------
        b.toggle (revOn,        "rev_on",         "Reverb On", true, none);
        b.choice (revAlgo,      "rev_algo",       "Reverb Algorithm", reverbAlgorithmNames(), 0);
        b.number (revPredelay,  "rev_predelay",   "Pre-Delay",       0.0f, 500.0f, 20.0f, 60.0f, 0.1f, "ms");
        b.number (revDensity,   "rev_density",    "Density",         0.0f, 100.0f, 70.0f, 0.0f, 0.1f, "%");
        b.number (revDamping,   "rev_damping",    "Damping",       500.0f, 20000.0f, 8000.0f, 5000.0f, 1.0f, "Hz");
        b.number (revLowXover,  "rev_low_xover",  "Low Crossover",  50.0f, 1000.0f, 250.0f, 250.0f, 1.0f, "Hz");
        b.number (revLowDecay,  "rev_low_decay",  "Low Decay",      0.25f, 2.5f, 1.0f, 1.0f, 0.01f, "x");
        b.number (revHighDecay, "rev_high_decay", "High Decay",      0.1f, 1.5f, 0.6f, 0.0f, 0.01f, "x");
        b.number (revEarly,     "rev_early",      "Early Reflections", 0.0f, 100.0f, 30.0f, 0.0f, 0.1f, "%");
        b.number (revLate,      "rev_late",       "Late Reflections",  0.0f, 100.0f, 100.0f, 0.0f, 0.1f, "%");
        b.number (revModRate,   "rev_mod_rate",   "Tail Mod Rate",  0.02f, 10.0f, 0.6f, 0.8f, 0.01f, "Hz");
        b.number (revInput,     "rev_input",      "Reverb Input",    0.0f, 100.0f, 100.0f, 0.0f, 0.1f, "%");
        b.number (revLevel,     "rev_level",      "Reverb Level",    0.0f, 100.0f, 100.0f, 0.0f, 0.1f, "%");
        b.number (shAFb,        "sh_a_fb",        "Shimmer A Feedback", 0.0f, 100.0f, 70.0f, 0.0f, 0.1f, "%");
        b.number (shBPitch,     "sh_b_pitch",     "Shimmer B Pitch", -24.0f, 24.0f, 7.0f, 0.0f, 1.0f, "st");
        b.number (shBFb,        "sh_b_fb",        "Shimmer B Feedback", 0.0f, 100.0f, 0.0f, 0.0f, 0.1f, "%");
        b.number (shCPitch,     "sh_c_pitch",     "Shimmer C Pitch", -24.0f, 24.0f, -12.0f, 0.0f, 1.0f, "st");
        b.number (shCFb,        "sh_c_fb",        "Shimmer C Feedback", 0.0f, 100.0f, 0.0f, 0.0f, 0.1f, "%");
        b.number (shTone,       "sh_tone",        "Shimmer Tone",  1000.0f, 18000.0f, 8000.0f, 6000.0f, 1.0f, "Hz");
        b.number (shLowCut,     "sh_low_cut",     "Shimmer Low Cut", 20.0f, 1000.0f, 160.0f, 200.0f, 1.0f, "Hz");
        b.number (shGrain,      "sh_grain",       "Shimmer Smooth",  30.0f, 200.0f, 90.0f, 0.0f, 0.1f, "ms");

        // ---- 02 spectral shimmer ------------------------------------------------------
        b.toggle (spOn,         "sp_on",          "Spectral On", false, none);
        b.number (spLevel,      "sp_level",       "Spectral Level", 0.0f, 100.0f, 60.0f, 0.0f, 0.1f, "%");
        b.number (spSend,       "sp_send",        "Spectral To Reverb", 0.0f, 100.0f, 40.0f, 0.0f, 0.1f, "%");
        b.toggle (spFreeze,     "sp_freeze",      "Spectral Freeze", false, none);
        b.toggle (spFrzLow,     "sp_frz_low",     "Freeze Low Band", false, none);
        b.toggle (spFrzLoMid,   "sp_frz_lomid",   "Freeze Low-Mid Band", false, none);
        b.toggle (spFrzHiMid,   "sp_frz_himid",   "Freeze High-Mid Band", false, none);
        b.toggle (spFrzHigh,    "sp_frz_high",    "Freeze High Band", false, none);
        b.number (spSustain,    "sp_sustain",     "Harmonic Sustain", 0.0f, 100.0f, 30.0f, 0.0f, 0.1f, "%");
        b.number (spSmear,      "sp_smear",       "Spectral Smear",   0.0f, 100.0f, 10.0f, 0.0f, 0.1f, "%");
        b.number (spShift,      "sp_shift",       "Spectral Shift", -24.0f, 24.0f, 0.0f, 0.0f, 0.01f, "st");
        b.number (spStretch,    "sp_stretch",     "Frequency Stretch", -100.0f, 100.0f, 0.0f, 0.0f, 0.1f, "%");
        b.number (spScatter,    "sp_scatter",     "Redistribute",     0.0f, 100.0f, 0.0f, 0.0f, 0.1f, "%");
        b.number (spHarm,       "sp_harm",        "Spectral Harmonics", 0.0f, 100.0f, 0.0f, 0.0f, 0.1f, "%");
        b.number (spDiffusion,  "sp_diffusion",   "Spectral Diffusion", 0.0f, 100.0f, 25.0f, 0.0f, 0.1f, "%");
        b.number (spMotion,     "sp_motion",      "Spectral Motion",  0.0f, 100.0f, 25.0f, 0.0f, 0.1f, "%");
        b.number (spMotionRate, "sp_motion_rate", "Motion Rate",     0.02f, 5.0f, 0.3f, 0.4f, 0.01f, "Hz");
        b.number (spBright,     "sp_bright",      "Spectral Brightness", -100.0f, 100.0f, 0.0f, 0.0f, 0.1f, "%");

        // ---- 03 octave cloud ----------------------------------------------------------
        b.toggle (clOn,      "cl_on",       "Cloud On", false, none);
        b.number (clLevel,   "cl_level",    "Cloud Level",      0.0f, 100.0f, 60.0f, 0.0f, 0.1f, "%");
        b.number (clSend,    "cl_send",     "Cloud To Reverb",  0.0f, 100.0f, 60.0f, 0.0f, 0.1f, "%");
        b.number (clUpper,   "cl_upper",    "Upper Octaves",    0.0f, 200.0f, 100.0f, 0.0f, 0.1f, "%");
        b.number (clLower,   "cl_lower",    "Lower Octaves",    0.0f, 200.0f, 100.0f, 0.0f, 0.1f, "%");
        b.number (clFifth,   "cl_fifth",    "Fifth Harmonics",  0.0f, 200.0f, 100.0f, 0.0f, 0.1f, "%");
        b.number (clDensity, "cl_density",  "Octave Density",   1.0f, 8.0f, 4.0f, 0.0f, 0.01f, "layers");
        b.number (clSpread,  "cl_spread",   "Cloud Spread",     0.0f, 100.0f, 75.0f, 0.0f, 0.1f, "%");
        b.number (clRandom,  "cl_random",   "Layer Randomness", 0.0f, 100.0f, 15.0f, 0.0f, 0.1f, "%");
        b.number (clMod,     "cl_mod",      "Cloud Modulation", 0.0f, 100.0f, 20.0f, 0.0f, 0.1f, "%");
        b.number (clModRate, "cl_mod_rate", "Cloud Mod Rate",  0.05f, 8.0f, 0.5f, 1.0f, 0.01f, "Hz");

        // ---- 04 reverse atmosphere ----------------------------------------------------
        b.toggle (rvOn,       "rv_on",       "Reverse On", false, none);
        b.number (rvLevel,    "rv_level",    "Reverse Level",     0.0f, 100.0f, 60.0f, 0.0f, 0.1f, "%");
        b.number (rvSend,     "rv_send",     "Reverse To Reverb", 0.0f, 100.0f, 50.0f, 0.0f, 0.1f, "%");
        b.number (rvLength,   "rv_length",   "Reverse Length",   50.0f, 4000.0f, 800.0f, 600.0f, 1.0f, "ms");
        b.toggle (rvSync,     "rv_sync",     "Reverse Sync", false, none);
        b.choice (rvDiv,      "rv_div",      "Reverse Division", list ("1/16|1/8|1/8.|1/4|1/4.|1/2|1/1|2/1"), 3, none);
        b.number (rvDensity,  "rv_density",  "Reverse Density",   1.0f, 6.0f, 2.0f, 0.0f, 0.01f, "x");
        b.number (rvPitch,    "rv_pitch",    "Reverse Pitch",   -24.0f, 24.0f, 0.0f, 0.0f, 1.0f, "st");
        b.number (rvAttack,   "rv_attack",   "Reverse Attack",    0.0f, 100.0f, 85.0f, 0.0f, 0.1f, "%");
        b.number (rvRelease,  "rv_release",  "Reverse Release",   0.0f, 100.0f, 8.0f, 0.0f, 0.1f, "%");
        b.number (rvFeedback, "rv_feedback", "Reverse Feedback",  0.0f, 95.0f, 0.0f, 0.0f, 0.1f, "%");
        b.number (rvSmear,    "rv_smear",    "Reverse Texture",   0.0f, 100.0f, 40.0f, 0.0f, 0.1f, "%");
        b.toggle (rvFreeze,   "rv_freeze",   "Reverse Freeze", false, none);
        b.number (rvShimmer,  "rv_shimmer",  "Reverse Shimmer",   0.0f, 100.0f, 0.0f, 0.0f, 0.1f, "%");

        // ---- 05 granular cloud --------------------------------------------------------
        b.toggle (grOn,        "gr_on",        "Granular On", false, none);
        b.number (grLevel,     "gr_level",     "Granular Level",     0.0f, 100.0f, 60.0f, 0.0f, 0.1f, "%");
        b.number (grSend,      "gr_send",      "Granular To Reverb", 0.0f, 100.0f, 50.0f, 0.0f, 0.1f, "%");
        b.choice (grMode,      "gr_mode",      "Grain Mode", granularModeNames(), 0);
        b.number (grSize,      "gr_size",      "Grain Size",      5.0f, 2000.0f, 120.0f, 150.0f, 0.1f, "ms");
        b.number (grDensity,   "gr_density",   "Grain Density",   1.0f, 200.0f, 30.0f, 25.0f, 0.1f, "/s");
        b.number (grPosition,  "gr_position",  "Grain Position",  0.0f, 100.0f, 10.0f, 0.0f, 0.1f, "%");
        b.number (grRandom,    "gr_random",    "Grain Randomness", 0.0f, 100.0f, 25.0f, 0.0f, 0.1f, "%");
        b.number (grPitch,     "gr_pitch",     "Grain Pitch",   -24.0f, 24.0f, 0.0f, 0.0f, 0.01f, "st");
        b.number (grSpeed,     "gr_speed",     "Grain Speed",  -200.0f, 200.0f, 100.0f, 0.0f, 0.1f, "%");
        b.number (grOverlap,   "gr_overlap",   "Grain Overlap",   0.0f, 100.0f, 70.0f, 0.0f, 0.1f, "%");
        b.number (grDirection, "gr_direction", "Grain Direction", 0.0f, 100.0f, 0.0f, 0.0f, 0.1f, "%");
        b.number (grFeedback,  "gr_feedback",  "Grain Feedback",  0.0f, 95.0f, 0.0f, 0.0f, 0.1f, "%");
        b.number (grSpread,    "gr_spread",    "Grain Stereo Spread", 0.0f, 100.0f, 70.0f, 0.0f, 0.1f, "%");
        b.toggle (grFreeze,    "gr_freeze",    "Grain Freeze", false, none);

        // ---- 06 modulation ------------------------------------------------------------
        b.number (envAttack,  "env_attack",  "Envelope Attack",   1.0f, 500.0f, 15.0f, 30.0f, 0.1f, "ms", none);
        b.number (envRelease, "env_release", "Envelope Release", 10.0f, 3000.0f, 300.0f, 300.0f, 1.0f, "ms", none);
        b.number (envSens,    "env_sens",    "Envelope Sensitivity", 0.0f, 100.0f, 50.0f, 0.0f, 0.1f, "%", none);
        b.choice (envSource,  "env_source",  "Envelope Source", list ("Input|Sidechain|Wet"), 0, none);
        b.number (rndRate,    "rnd_rate",    "Random Rate",   0.02f, 10.0f, 0.3f, 0.5f, 0.01f, "Hz", none);
        b.number (rndSmooth,  "rnd_smooth",  "Random Smoothing", 0.0f, 100.0f, 70.0f, 0.0f, 0.1f, "%", none);

        // ---- 07 stereo space ----------------------------------------------------------
        b.toggle (stOn,        "st_on",         "Stereo Space On", true, none);
        b.number (stMid,       "st_mid",        "Mid Gain",      -12.0f, 12.0f, 0.0f, 0.0f, 0.1f, "dB");
        b.number (stSide,      "st_side",       "Side Gain",     -12.0f, 12.0f, 0.0f, 0.0f, 0.1f, "dB");
        b.number (stLowWidth,  "st_low_width",  "Low Width",       0.0f, 200.0f, 70.0f, 0.0f, 0.1f, "%");
        b.number (stXover,     "st_xover",      "Width Crossover", 60.0f, 1000.0f, 200.0f, 220.0f, 1.0f, "Hz");
        b.number (stDiffusion, "st_diffusion",  "Stereo Diffusion", 0.0f, 100.0f, 15.0f, 0.0f, 0.1f, "%");
        b.number (stAsym,      "st_asym",       "Asymmetric Reflections", 0.0f, 100.0f, 0.0f, 0.0f, 0.1f, "%");
        b.number (stPanRate,   "st_pan_rate",   "Auto-Pan Rate",  0.02f, 10.0f, 0.25f, 0.5f, 0.01f, "Hz");
        b.number (stPanDepth,  "st_pan_depth",  "Auto-Pan Depth",  0.0f, 100.0f, 0.0f, 0.0f, 0.1f, "%");
        b.number (stRotRate,   "st_rot_rate",   "Rotation Rate",  0.01f, 5.0f, 0.1f, 0.3f, 0.01f, "Hz");
        b.number (stRotDepth,  "st_rot_depth",  "Rotation Depth",  0.0f, 100.0f, 0.0f, 0.0f, 0.1f, "%");
        b.number (stDepth,     "st_depth",      "Depth",           0.0f, 100.0f, 0.0f, 0.0f, 0.1f, "%");
        b.number (stPos,       "st_pos",        "Position",     -100.0f, 100.0f, 0.0f, 0.0f, 0.1f, "%");
        b.number (stModL,      "st_mod_l",      "Left Modulation",  0.0f, 100.0f, 0.0f, 0.0f, 0.1f, "%");
        b.number (stModR,      "st_mod_r",      "Right Modulation", 0.0f, 100.0f, 0.0f, 0.0f, 0.1f, "%");
        b.number (stModRate,   "st_mod_rate",   "Stereo Mod Rate", 0.05f, 8.0f, 0.4f, 0.8f, 0.01f, "Hz");

        // ---- 08 tone and texture ------------------------------------------------------
        b.toggle (tnOn,      "tn_on",       "Tone On", true, none);
        b.number (tnHP,      "tn_hp",       "Wet High-Pass",   20.0f, 2000.0f, 90.0f, 200.0f, 1.0f, "Hz");
        b.number (tnLP,      "tn_lp",       "Wet Low-Pass",   500.0f, 20000.0f, 17000.0f, 5000.0f, 1.0f, "Hz");
        b.number (tnRes,     "tn_res",      "Filter Resonance", 0.0f, 100.0f, 10.0f, 0.0f, 0.1f, "%");
        b.number (tnDrive,   "tn_drive",    "Saturation",       0.0f, 100.0f, 0.0f, 0.0f, 0.1f, "%");
        b.choice (tnSatType, "tn_sat_type", "Saturation Type", list ("Warm|Tape|Soft Clip"), 0);
        b.number (tnTape,    "tn_tape",     "Tape Colour",      0.0f, 100.0f, 0.0f, 0.0f, 0.1f, "%");
        b.number (tnExciter, "tn_exciter",  "Harmonic Enhance", 0.0f, 100.0f, 0.0f, 0.0f, 0.1f, "%");
        b.number (tnBits,    "tn_bits",     "Bit Depth",        4.0f, 24.0f, 24.0f, 0.0f, 0.1f, "bit");
        b.number (tnRate,    "tn_rate",     "Rate Reduce",      1.0f, 50.0f, 1.0f, 8.0f, 0.01f, "x");
        b.number (tnNoise,   "tn_noise",    "Noise Texture",    0.0f, 100.0f, 0.0f, 0.0f, 0.1f, "%");
        b.number (dryHP,     "dry_hp",      "Dry High-Pass",   20.0f, 1000.0f, 20.0f, 150.0f, 1.0f, "Hz");
        b.number (dryLP,     "dry_lp",      "Dry Low-Pass",  1000.0f, 20000.0f, 20000.0f, 6000.0f, 1.0f, "Hz");
        b.number (dryDrive,  "dry_drive",   "Dry Warmth",       0.0f, 100.0f, 0.0f, 0.0f, 0.1f, "%");
        b.number (dryAir,    "dry_air",     "Dry Air",        -12.0f, 12.0f, 0.0f, 0.0f, 0.1f, "dB");

        // ---- frozen universe ----------------------------------------------------------
        b.choice (fzMode,    "fz_mode",    "Freeze Mode", list ("Snapshot|Gather"), 0, none);
        b.number (fzSustain, "fz_sustain", "Freeze Sustain",  0.0f, 100.0f, 100.0f, 0.0f, 0.1f, "%", none);
        b.number (fzRelease, "fz_release", "Freeze Release", 0.05f, 20.0f, 2.0f, 2.0f, 0.01f, "s", none);
        b.number (fzPitch,   "fz_pitch",   "Frozen Pitch",  -24.0f, 24.0f, 0.0f, 0.0f, 1.0f, "st", none);
        b.number (fzMotion,  "fz_motion",  "Frozen Motion",   0.0f, 100.0f, 30.0f, 0.0f, 0.1f, "%", none);
        b.number (fzLevel,   "fz_level",   "Frozen Level",  -24.0f, 6.0f, 0.0f, 0.0f, 0.1f, "dB", none);

        // ---- evolve -------------------------------------------------------------------
        b.toggle (evOn,      "ev_on",      "Evolve On", false, none);
        b.toggle (evSync,    "ev_sync",    "Evolve Sync", true, none);
        b.choice (evBars,    "ev_bars",    "Evolve Length", list ("1 Bar|2 Bars|4 Bars|8 Bars|16 Bars|32 Bars|64 Bars"), 3, none);
        b.number (evTime,    "ev_time",    "Evolve Time",    1.0f, 300.0f, 30.0f, 30.0f, 0.1f, "s", none);
        b.choice (evMode,    "ev_mode",    "Evolve Mode", list ("Loop|One-Shot|Ping-Pong"), 0, none);
        b.number (evDepth,   "ev_depth",   "Evolve Depth",   0.0f, 100.0f, 100.0f, 0.0f, 0.1f, "%", none);
        b.number (evReverb,  "ev_reverb",  "Evolve > Reverb",     -100.0f, 100.0f, 0.0f, 0.0f, 0.1f, "%", none);
        b.number (evShimmer, "ev_shimmer", "Evolve > Shimmer",    -100.0f, 100.0f, 0.0f, 0.0f, 0.1f, "%", none);
        b.number (evPitch,   "ev_pitch",   "Evolve > Pitch",      -100.0f, 100.0f, 0.0f, 0.0f, 0.1f, "%", none);
        b.number (evWidth,   "ev_width",   "Evolve > Width",      -100.0f, 100.0f, 0.0f, 0.0f, 0.1f, "%", none);
        b.number (evBright,  "ev_bright",  "Evolve > Brightness", -100.0f, 100.0f, 0.0f, 0.0f, 0.1f, "%", none);
        b.number (evGrain,   "ev_grain",   "Evolve > Grain Density", -100.0f, 100.0f, 0.0f, 0.0f, 0.1f, "%", none);
        b.number (evBloom,   "ev_bloom",   "Evolve > Bloom",      -100.0f, 100.0f, 0.0f, 0.0f, 0.1f, "%", none);
        b.number (evMix,     "ev_mix",     "Evolve > Mix",        -100.0f, 100.0f, 0.0f, 0.0f, 0.1f, "%", none);

        // ---- morph --------------------------------------------------------------------
        b.toggle (morphOn, "morph_on", "Morph On", false, none);
        b.number (morphX,  "morph_x",  "Morph X", 0.0f, 100.0f, 50.0f, 0.0f, 0.01f, "%", none);
        b.number (morphY,  "morph_y",  "Morph Y", 0.0f, 100.0f, 50.0f, 0.0f, 0.01f, "%", none);

        jassert ((int) b.table.size() == kNumSingles);

        // ---- octave cloud layers ------------------------------------------------------
        {
            static constexpr float pitches[] {  12.0f, -12.0f,   7.0f,  19.0f,  24.0f,  -5.0f,  12.0f,   0.0f };
            static constexpr float fines[]   {   4.0f,  -5.0f,   7.0f,  -8.0f,  10.0f,  -6.0f, -12.0f,  14.0f };
            static constexpr float levels[]  { 100.0f,  80.0f,  60.0f,  45.0f,  35.0f,  40.0f,  50.0f,  40.0f };
            static constexpr float pans[]    { -35.0f,  35.0f, -70.0f,  70.0f, -15.0f,  15.0f,  90.0f, -90.0f };
            static constexpr float delays[]  {   0.0f,  15.0f,  30.0f,  45.0f,  60.0f,  20.0f,  75.0f,  35.0f };

            for (int i = 0; i < kNumCloudLayers; ++i)
            {
                const juce::String n (i + 1), pre = "cl" + n + "_", title = "Cloud " + n + " ";

                b.number (clParam (i, clfPitch),   pre + "pitch",   title + "Pitch",   -24.0f, 24.0f, pitches[i], 0.0f, 1.0f, "st");
                b.number (clParam (i, clfFine),    pre + "fine",    title + "Fine",    -50.0f, 50.0f, fines[i], 0.0f, 0.1f, "ct");
                b.number (clParam (i, clfLevel),   pre + "level",   title + "Level",     0.0f, 100.0f, levels[i], 0.0f, 0.1f, "%");
                b.number (clParam (i, clfPan),     pre + "pan",     title + "Pan",    -100.0f, 100.0f, pans[i], 0.0f, 0.1f, "%");
                b.number (clParam (i, clfDelay),   pre + "delay",   title + "Delay",     0.0f, 500.0f, delays[i], 80.0f, 0.1f, "ms");
                b.number (clParam (i, clfFormant), pre + "formant", title + "Formant", -12.0f, 12.0f, 0.0f, 0.0f, 0.01f, "st");
                b.number (clParam (i, clfCutoff),  pre + "cutoff",  title + "Filter",  200.0f, 20000.0f, 20000.0f, 3000.0f, 1.0f, "Hz");
            }
        }

        // ---- tone EQ ------------------------------------------------------------------
        {
            static constexpr float freqs[] { 120.0f, 500.0f, 2500.0f, 9000.0f };
            static constexpr float qs[]    { 0.7f, 1.0f, 1.0f, 0.7f };

            for (int i = 0; i < kNumEqBands; ++i)
            {
                const juce::String n (i + 1), pre = "eq" + n + "_", title = "EQ " + n + " ";

                b.number (eqParam (i, eqfFreq), pre + "freq", title + "Frequency", 20.0f, 20000.0f, freqs[i], 1000.0f, 1.0f, "Hz");
                b.number (eqParam (i, eqfGain), pre + "gain", title + "Gain",     -18.0f, 18.0f, 0.0f, 0.0f, 0.1f, "dB");
                b.number (eqParam (i, eqfQ),    pre + "q",    title + "Q",          0.3f, 8.0f, qs[i], 1.0f, 0.01f, "");
            }
        }

        // ---- LFOs ---------------------------------------------------------------------
        {
            static constexpr int   shapes[] { 0, 1, 4, 3 };
            static constexpr float rates[]  { 0.10f, 0.25f, 0.5f, 1.0f };
            const auto shapeNames = list ("Sine|Triangle|Square|Saw|Random|Stepped|Custom");
            const auto divNames   = list ("8 Bars|4 Bars|2 Bars|1 Bar|1/2|1/4|1/8|1/16|1/4T|1/8T|1/4.|1/8.");

            for (int i = 0; i < kNumLfos; ++i)
            {
                const juce::String n (i + 1), pre = "lfo" + n + "_", title = "LFO " + n + " ";

                b.choice (lfoParam (i, lfShape),  pre + "shape",  title + "Shape", shapeNames, shapes[i], none);
                b.toggle (lfoParam (i, lfSync),   pre + "sync",   title + "Sync", false, none);
                b.number (lfoParam (i, lfRate),   pre + "rate",   title + "Rate",  0.01f, 20.0f, rates[i], 1.0f, 0.01f, "Hz", none);
                b.choice (lfoParam (i, lfDiv),    pre + "div",    title + "Division", divNames, 3, none);
                b.number (lfoParam (i, lfPhase),  pre + "phase",  title + "Phase",  0.0f, 360.0f, 0.0f, 0.0f, 1.0f, "deg", none);
                b.number (lfoParam (i, lfDepth),  pre + "depth",  title + "Depth",  0.0f, 100.0f, 100.0f, 0.0f, 0.1f, "%", none);
                b.number (lfoParam (i, lfSmooth), pre + "smooth", title + "Smoothing", 0.0f, 100.0f, 0.0f, 0.0f, 0.1f, "%", none);
            }
        }

        // ---- modulation matrix --------------------------------------------------------
        {
            static const char* const sourceIds[] { "lfo1", "lfo2", "lfo3", "lfo4", "env", "rnd" };
            static const char* const destIds[]   { "pitch", "size", "decay", "diff", "spshift", "grsize", "grpos",
                                                   "width", "pan", "cutoff", "fb", "shimmer", "moddepth" };

            for (int s = 0; s < kNumModSources; ++s)
                for (int d = 0; d < kNumModDests; ++d)
                    b.number (matrixParam (s, d),
                              juce::String ("mod_") + sourceIds[s] + "_" + destIds[d],
                              modSourceNames()[s] + " > " + modDestNames()[d],
                              -100.0f, 100.0f, 0.0f, 0.0f, 0.1f, "%", none);
        }

        jassert ((int) b.table.size() == kNumParams);
        return std::move (b.table);
    }
}

const std::vector<ParamInfo>& paramTable()
{
    static const std::vector<ParamInfo> table = buildTable();
    return table;
}

int paramIndex (const juce::String& id)
{
    static const auto lookup = []
    {
        std::unordered_map<std::string, int> m;
        const auto& t = paramTable();

        for (int i = 0; i < (int) t.size(); ++i)
            m[t[(size_t) i].id.toStdString()] = i;

        return m;
    }();

    const auto it = lookup.find (id.toStdString());
    return it != lookup.end() ? it->second : -1;
}

// =======================================================================================
//  text
// =======================================================================================
juce::String formatValue (int index, float v)
{
    const auto& p = info (index);

    if (p.kind == Kind::toggle)
        return v >= 0.5f ? "On" : "Off";

    if (p.kind == Kind::choice)
        return p.choices[juce::jlimit (0, p.choices.size() - 1, juce::roundToInt (v))];

    const auto& u = p.unit;

    if (u == "dB")
    {
        if ((index == dryLevel || index == wetLevel) && v <= -59.9f)
            return "-inf dB";

        return (v > 0.04f ? "+" : "") + juce::String (v, 1) + " dB";
    }

    if (u == "%")
    {
        const bool bipolar = p.range.start < 0.0f;
        return (bipolar && v > 0.04f ? "+" : "") + juce::String (juce::roundToInt (v)) + " %";
    }

    if (u == "ms")
        return v >= 1000.0f ? juce::String (v * 0.001f, 2) + " s"
                            : juce::String (v, v < 10.0f ? 1 : 0) + " ms";

    if (u == "s")
    {
        if (index == decay && v >= kDecayInfinite)
            return "INF";

        return juce::String (v, v < 10.0f ? 2 : 1) + " s";
    }

    if (u == "Hz")
        return v >= 1000.0f ? juce::String (v * 0.001f, v >= 10000.0f ? 1 : 2) + " kHz"
                            : juce::String (v, v < 10.0f ? 2 : 0) + " Hz";

    if (u == "st")
    {
        const bool whole = p.range.interval >= 0.99f;
        return (v > 0.004f ? "+" : "") + (whole ? juce::String (juce::roundToInt (v)) : juce::String (v, 2)) + " st";
    }

    if (u == "ct")      return (v > 0.04f ? "+" : "") + juce::String (juce::roundToInt (v)) + " ct";
    if (u == "x")       return juce::String (v, 2) + "x";
    if (u == "/s")      return juce::String (v, v < 10.0f ? 1 : 0) + " /s";
    if (u == "deg")     return juce::String (juce::roundToInt (v)) + " deg";
    if (u == "layers")  return juce::String (v, 1);

    if (u == "bit")
        return v >= 23.95f ? juce::String ("Off") : juce::String (v, 1) + " bit";

    return juce::String (v, 2);
}

float parseValue (int index, const juce::String& text)
{
    const auto& p = info (index);
    const auto t = text.trim().toLowerCase();

    if (p.kind == Kind::toggle)
        return (t == "on" || t == "1" || t == "true" || t == "yes") ? 1.0f : 0.0f;

    if (p.kind == Kind::choice)
    {
        for (int i = 0; i < p.choices.size(); ++i)
            if (p.choices[i].toLowerCase() == t)
                return (float) i;

        return juce::jlimit (0.0f, p.range.end, (float) t.getIntValue());
    }

    if (t.startsWith ("inf") || t.startsWith ("+inf"))   return p.range.end;
    if (t.startsWith ("-inf"))                           return p.range.start;
    if (t == "off" && p.unit == "bit")                   return p.range.end;

    float v = t.retainCharacters ("+-0123456789.,").replaceCharacter (',', '.').getFloatValue();

    if (p.unit == "Hz" && t.contains ("k"))                              v *= 1000.0f;
    if (p.unit == "ms" && t.endsWithChar ('s') && ! t.endsWith ("ms"))   v *= 1000.0f;
    if (p.unit == "s" && t.endsWith ("ms"))                              v *= 0.001f;

    return juce::jlimit (p.range.start, p.range.end, v);
}

// =======================================================================================
//  host layout
// =======================================================================================
juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    const auto& table = paramTable();

    for (int i = 0; i < (int) table.size(); ++i)
    {
        const auto& p = table[(size_t) i];
        const juce::ParameterID pid { p.id, 1 };

        switch (p.kind)
        {
            case Kind::toggle:
                layout.add (std::make_unique<juce::AudioParameterBool> (pid, p.name, p.def >= 0.5f));
                break;

            case Kind::choice:
                layout.add (std::make_unique<juce::AudioParameterChoice> (pid, p.name, p.choices, juce::roundToInt (p.def)));
                break;

            case Kind::number:
            default:
                layout.add (std::make_unique<juce::AudioParameterFloat> (
                    pid, p.name, p.range, p.def,
                    juce::AudioParameterFloatAttributes()
                        .withStringFromValueFunction ([i] (float v, int) { return formatValue (i, v); })
                        .withValueFromStringFunction ([i] (const juce::String& s) { return parseValue (i, s); })));
                break;
        }
    }

    return layout;
}

} // namespace vox
