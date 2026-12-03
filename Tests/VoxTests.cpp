// Headless tests for VOXSHIMMER: run the plug-in the way a host does and measure what
// comes out. Exit code = number of failed checks.
//
//   VOX_Tests                 everything
//   VOX_Tests --quick         without the long stability runs
//   VOX_Tests --only presets  one group (table, smoke, dry, reverb, shimmer, cloud, spectral,
//                             freeze, generators, presets, state, fuzz, bypass, speed, updates)
//   VOX_Tests --render <dir>  also writes WAV files to listen to
//
// The updates group asks a small web server of its own, on this computer. With
// VOX_LIVE_UPDATE_CHECK=1 in the environment it also asks the real website (Windows and macOS).

#include "TestSupport.h"
#include "Presets/FactoryPresets.h"
#include "Update/UpdateCheck.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <vector>

using namespace test;

namespace
{
    int failures = 0, checks = 0;
    bool quick = false;
    juce::File renderDir;

    void group (const char* name)       { std::printf ("\n== %s\n", name); std::fflush (stdout); }

    void check (bool ok, const juce::String& what)
    {
        ++checks;
        if (! ok) ++failures;
        std::printf ("  [%s] %s\n", ok ? " ok " : "FAIL", what.toRawUTF8());
        std::fflush (stdout);
    }

    void render (const juce::String& name, const Stereo& audio, double sampleRate)
    {
        if (renderDir != juce::File())
            writeWav (renderDir.getChildFile (name + ".wav"), audio, sampleRate);
    }

    juce::String db (float gain)        { return juce::String (toDb (gain), 1) + " dB"; }

    /** A plug-in with every parameter at its default, heard wet only. */
    void wetOnly (Host& h)
    {
        h.init();
        h.set ("wet_only", 1.0f);
    }
}

// =======================================================================================
static void testTable()
{
    group ("parameter table");

    const auto& table = vox::paramTable();
    check ((int) table.size() == vox::kNumParams, "table has " + juce::String ((int) table.size()) + " parameters");

    juce::StringArray ids;
    bool unique = true, inRange = true, findable = true;

    for (int i = 0; i < (int) table.size(); ++i)
    {
        const auto& p = table[(size_t) i];
        unique = unique && ! ids.contains (p.id);
        ids.add (p.id);
        inRange = inRange && p.def >= p.range.start && p.def <= p.range.end;
        findable = findable && vox::paramIndex (p.id) == i;
    }

    check (unique, "ids are unique");
    check (inRange, "defaults are inside their ranges");
    check (findable, "every id leads back to its index");

    Host h;
    check (h.processor.getParameters().size() == vox::kNumParams, "the host sees the same number of parameters");
}

// =======================================================================================
static void testSmoke()
{
    group ("every sample rate and block size");

    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (int block : { 64, 512, 777 })
        {
            if (quick && (fs > 50000.0 && block != 512))
                continue;

            Host h (fs, block);
            const auto out = h.run (joined (singer (fs, 2.5), silence (fs, 1.5)));
            const float tail = rmsOf (out.left, (size_t) (fs * 3.0), (size_t) (fs * 3.8));

            check (allFinite (out) && peakOf (out) < 1.5f && tail > 1.0e-5f,
                   juce::String ((int) fs) + " Hz, blocks of " + juce::String (block) + ": peak " + db (peakOf (out)) + ", tail " + db (tail));
        }
}

// =======================================================================================
static void testDryPath()
{
    group ("dry path and silence");

    {
        Host h;
        h.init();
        h.set ("mix", 0.0f);
        const auto in = singer (48000.0, 2.0);
        const auto out = h.run (in);

        float worst = 0.0f;
        for (size_t i = 0; i < in.size(); ++i)
            worst = std::max (worst, std::max (std::abs (out.left[i] - in.left[i]), std::abs (out.right[i] - in.right[i])));

        check (worst < 1.0e-6f, "MIX at 0 %: output is the input (largest difference " + juce::String (worst, 9) + ")");
    }

    {
        Host h;
        const auto out = h.run (silence (48000.0, 3.0));
        check (peakOf (out) < 1.0e-6f, "silence in, silence out (" + db (peakOf (out)) + ")");
    }
}

// =======================================================================================
static void testReverb()
{
    group ("reverb: decay time");

    for (float seconds : { 1.0f, 3.0f, 8.0f })
    {
        Host h;
        wetOnly (h);
        h.set ("shimmer", 0.0f);
        h.set ("rev_early", 0.0f);
        h.set ("rev_high_decay", 1.0f);
        h.set ("decay", seconds);

        const double length = seconds * 2.2 + 2.0;
        const auto out = h.run (impulse (48000.0, length));
        const float measured = measureT60 (out.left, (size_t) (48000.0 * 0.35), 48000.0);

        check (measured > seconds * 0.6f && measured < seconds * 1.5f,
               "DECAY " + juce::String (seconds, 1) + " s -> measured " + juce::String (measured, 2) + " s");
    }

    group ("reverb: smoothness of the tail, every algorithm");

    // what a perfectly smooth decaying noise scores with this measurement
    float reference = 0.0f;
    {
        juce::Random random (11);
        std::vector<float> noise (48000 * 4);
        for (size_t i = 0; i < noise.size(); ++i)
            noise[i] = (float) (random.nextDouble() * 2.0 - 1.0) * std::exp (-(float) i / 48000.0f * 1.7f);

        reference = ringiness (noise, 48000, 16, 48000.0);
        std::printf ("  (decaying noise scores %.2f)\n", (double) reference);
    }

    const auto& names = vox::reverbAlgorithmNames();

    for (int algo = 0; algo < names.size(); ++algo)
    {
        Host h;
        wetOnly (h);
        h.set ("shimmer", 0.0f);
        h.set ("rev_algo", (float) algo);
        h.set ("decay", 4.0f);

        const auto out = h.run (impulse (48000.0, 6.0));
        const float score = ringiness (out.left, 48000, 16, 48000.0);
        const float level = rmsOf (out.left, 48000, 96000);

        check (allFinite (out) && score < reference * 1.7f && level > 1.0e-5f,
               names[algo] + ": ringiness " + juce::String (score, 2) + ", level one second in " + db (level));

        if (algo == 0 || algo == 7)
            render ("reverb-impulse-" + names[algo].replaceCharacter (' ', '-'), out, 48000.0);
    }
}

// =======================================================================================
static void testLevels()
{
    group ("levels: every engine against the voice (wet only)");

    const auto voice = singer (48000.0, 7.0);
    const auto fs = (size_t) 48000;
    const float in = rmsOf (voice.left, fs, fs * 6);
    std::printf ("  (the voice: %.1f dB, peak %.1f dB)\n", (double) toDb (in), (double) toDb (peakOf (voice)));

    struct Case { const char* name; std::vector<std::pair<const char*, float>> settings; };

    const std::vector<Case> cases
    {
        { "reverb as it comes",        {} },
        { "reverb, 12 s",              { { "decay", 12.0f } } },
        { "reverb, plate 1.5 s",       { { "rev_algo", 7.0f }, { "decay", 1.5f }, { "shimmer", 0.0f } } },
        { "reverb, cathedral 6 s",     { { "rev_algo", 1.0f }, { "decay", 6.0f } } },
        { "octave cloud",              { { "rev_on", 0.0f }, { "cl_on", 1.0f }, { "cl_level", 100.0f } } },
        { "granular cloud",            { { "rev_on", 0.0f }, { "gr_on", 1.0f }, { "gr_level", 100.0f } } },
        { "reverse atmosphere",        { { "rev_on", 0.0f }, { "rv_on", 1.0f }, { "rv_level", 100.0f } } },
        { "spectral shimmer",          { { "rev_on", 0.0f }, { "sp_on", 1.0f }, { "sp_level", 100.0f } } },
        { "DREAM at full",             { { "dream", 100.0f } } },
        { "VOCAL TO PAD at full",      { { "pad", 100.0f } } },
        { "BLOOM at full",             { { "bloom", 100.0f } } }
    };

    for (const auto& c : cases)
    {
        Host h;
        wetOnly (h);

        for (const auto& s : c.settings)
            h.set (s.first, s.second);

        const auto out = h.run (voice);
        const float level = rmsOf (out.left, fs * 3, fs * 6);
        const float relative = toDb (level / in);

        check (allFinite (out) && relative > -10.0f && relative < 8.0f,
               juce::String (c.name) + ": " + juce::String (relative, 1) + " dB against the voice, peak " + db (peakOf (out)));
    }
}

// =======================================================================================
static void testShimmer()
{
    group ("shimmer: stays under control");

    {
        Host h;
        wetOnly (h);
        h.set ("shimmer", 100.0f);
        h.set ("sh_a_fb", 100.0f);
        h.set ("sh_b_fb", 100.0f);
        h.set ("sh_c_fb", 100.0f);
        h.set ("decay", 30.0f);

        const double sing = quick ? 8.0 : 20.0, wait = quick ? 12.0 : 25.0;
        const auto out = h.run (joined (singer (48000.0, sing), silence (48000.0, wait)));
        const auto fs = (size_t) 48000;
        const float early = rmsOf (out.left, (size_t) (sing + 1.0) * fs, (size_t) (sing + 4.0) * fs);
        const float late  = rmsOf (out.left, (size_t) (sing + wait - 4.0) * fs, (size_t) (sing + wait - 1.0) * fs);

        check (allFinite (out) && peakOf (out) <= 1.0f, "everything at full: peak " + db (peakOf (out)));
        check (late < early, "the tail falls once the voice stops (" + db (early) + " -> " + db (late) + ")");
        render ("shimmer-full", out, 48000.0);
    }

    {
        Host h;
        wetOnly (h);
        h.set ("shimmer", 100.0f);
        h.set ("bloom", 100.0f);
        h.set ("decay", 60.0f);

        const double length = quick ? 15.0 : 45.0;
        const auto out = h.run (singer (48000.0, length));
        const auto fs = (size_t) 48000;
        const float last = rmsOf (out.left, (size_t) (length - 4.0) * fs, (size_t) length * fs);

        check (allFinite (out) && peakOf (out) <= 1.0f && last < 0.75f,
               "endless decay with BLOOM at full: peak " + db (peakOf (out)) + ", level at the end " + db (last));
        render ("infinite-bloom", out, 48000.0);
    }
}

// =======================================================================================
static void testCloud()
{
    group ("octave cloud: pitch");

    struct Case { float semitones, expectedHz; };

    for (const auto c : { Case { 12.0f, 440.0f }, Case { -12.0f, 110.0f }, Case { 7.0f, 329.63f }, Case { 24.0f, 880.0f } })
    {
        Host h;
        wetOnly (h);
        h.set ("rev_on", 0.0f);
        h.set ("cl_on", 1.0f);
        h.set ("cl_level", 100.0f);
        h.set ("cl_send", 0.0f);
        h.set ("cl_density", 1.0f);
        h.set ("cl_random", 0.0f);
        h.set ("cl_mod", 0.0f);
        h.set ("cl1_fine", 0.0f);
        h.set ("cl1_pitch", c.semitones);
        h.set ("st_on", 0.0f);

        const auto out = h.run (sine (48000.0, 3.0, 220.0f));
        const float hz = strongestHz (out.left, 48000, 15, 48000.0, 60.0f, 2000.0f);

        // how steady the transposed tone is: its level in 20 ms steps
        std::vector<float> levels;
        for (size_t i = 48000; i + 960 < 120000; i += 960)
            levels.push_back (rmsOf (out.left, i, i + 960));

        double mean = 0.0, var = 0.0;
        for (float l : levels) mean += l;
        mean /= (double) levels.size();
        for (float l : levels) var += (l - mean) * (l - mean);
        const float wobble = (float) (std::sqrt (var / (double) levels.size()) / std::max (1.0e-9, mean));

        check (std::abs (hz - c.expectedHz) < c.expectedHz * 0.006f && wobble < 0.2f && mean > 0.05,
               juce::String (c.semitones, 0) + " st: " + juce::String (hz, 1) + " Hz (wanted " + juce::String (c.expectedHz, 1)
                 + "), level " + db ((float) mean) + ", unsteadiness " + juce::String (wobble * 100.0f, 1) + " %");
    }

    {
        Host h;
        wetOnly (h);
        h.set ("rev_on", 0.0f);
        h.set ("cl_on", 1.0f);
        h.set ("cl_level", 100.0f);
        h.set ("cl_density", 8.0f);
        const auto out = h.run (singer (48000.0, 5.0));
        check (allFinite (out) && peakOf (out) < 1.2f && rmsOf (out.left, 48000, 200000) > 0.01f,
               "eight layers on a sung phrase: peak " + db (peakOf (out)) + ", level " + db (rmsOf (out.left, 48000, 200000)));
        render ("cloud-eight-layers", out, 48000.0);
    }
}

// =======================================================================================
static void testSpectral()
{
    group ("spectral shimmer");

    {
        Host h;
        wetOnly (h);
        h.set ("rev_on", 0.0f);
        h.set ("st_on", 0.0f);
        h.set ("tn_on", 0.0f);
        h.set ("sp_on", 1.0f);
        h.set ("sp_level", 100.0f);
        h.set ("sp_send", 0.0f);
        h.set ("sp_sustain", 0.0f);
        h.set ("sp_smear", 0.0f);
        h.set ("sp_diffusion", 0.0f);
        h.set ("sp_motion", 0.0f);

        const auto in = singer (48000.0, 3.0);
        const auto out = h.run (in);
        const auto lag = (size_t) h.processor.engine.spectral.getLatencySamples();
        const float c = correlation (in.left, out.left, lag, 24000, 120000);
        check (c > 0.9f, "with everything at rest it gives the voice back (correlation " + juce::String (c, 3) + ")");
    }

    {
        Host h;
        wetOnly (h);
        h.set ("rev_on", 0.0f);
        h.set ("sp_on", 1.0f);
        h.set ("sp_level", 100.0f);

        const auto out = h.run (joined (singer (48000.0, 2.0), silence (48000.0, 4.0)),
                                [&h] (double t) { h.set ("sp_freeze", t > 1.5 ? 1.0f : 0.0f); });
        const float held = rmsOf (out.left, 48000 * 5, 48000 * 6);
        check (allFinite (out) && held > 1.0e-3f, "FREEZE holds the spectrum after the voice has stopped (" + db (held) + ")");
        render ("spectral-freeze", out, 48000.0);
    }

    {
        // the way a preset does it: frozen before there is anything to hold
        Host h;
        wetOnly (h);
        h.set ("rev_on", 0.0f);
        h.set ("st_on", 0.0f);
        h.set ("tn_on", 0.0f);
        h.set ("sp_on", 1.0f);
        h.set ("sp_level", 100.0f);
        h.set ("sp_motion", 0.0f);
        h.set ("sp_freeze", 1.0f);

        const auto voice = singer (48000.0, 2.0);
        const auto out = h.run (joined (silence (48000.0, 0.5), joined (voice, silence (48000.0, 4.0))));
        const float held = rmsOf (out.left, 48000 * 5, 48000 * 6);
        const float sung = rmsOf (voice.left, 0, voice.size());
        const float against = 20.0f * std::log10 (std::max (held, 1.0e-9f) / std::max (sung, 1.0e-9f));
        check (allFinite (out) && against > -12.0f && against < 9.0f,
               "a freeze that was on before the voice came holds a full sound (" + juce::String (against, 1) + " dB against the voice)");
        render ("spectral-freeze-waiting", out, 48000.0);
    }

    {
        Host h;
        wetOnly (h);
        h.set ("rev_on", 0.0f);
        h.set ("st_on", 0.0f);
        h.set ("sp_on", 1.0f);
        h.set ("sp_level", 100.0f);
        h.set ("sp_diffusion", 0.0f);
        h.set ("sp_motion", 0.0f);
        h.set ("sp_shift", 12.0f);

        const auto out = h.run (sine (48000.0, 3.0, 220.0f));
        const float hz = strongestHz (out.left, 72000, 15, 48000.0, 60.0f, 2000.0f);
        check (std::abs (hz - 440.0f) < 5.0f, "SHIFT +12 st moves 220 Hz to " + juce::String (hz, 1) + " Hz");
    }
}

// =======================================================================================
static void testFreeze()
{
    group ("frozen universe");

    Host h;
    wetOnly (h);

    const auto fs = (size_t) 48000;
    auto out = h.run (joined (singer (48000.0, 3.0), silence (48000.0, 12.0)),
                      [&h] (double t) { h.set ("freeze", (t > 2.2 && t < 9.0) ? 1.0f : 0.0f); });

    const float held = rmsOf (out.left, 7 * fs, 9 * fs);
    const float gone = rmsOf (out.left, 14 * fs, 15 * fs);

    check (allFinite (out) && held > 2.0e-3f, "the texture is still there six seconds after the voice (" + db (held) + ")");
    check (gone < held * 0.05f, "and fades once FREEZE is released (" + db (gone) + ")");
    render ("frozen-universe", out, 48000.0);
}

// =======================================================================================
static void testGenerators()
{
    group ("granular cloud: every mode");

    const auto& modes = vox::granularModeNames();

    for (int m = 0; m < modes.size(); ++m)
    {
        Host h;
        wetOnly (h);
        h.set ("rev_on", 0.0f);
        h.set ("gr_on", 1.0f);
        h.set ("gr_level", 100.0f);
        h.set ("gr_mode", (float) m);

        const auto out = h.run (singer (48000.0, 4.0));
        const float level = rmsOf (out.left, 48000, 180000);
        check (allFinite (out) && peakOf (out) < 1.2f && level > 3.0e-3f, modes[m] + ": peak " + db (peakOf (out)) + ", level " + db (level));

        if (m == 0 || m == 6)
            render ("granular-" + modes[m], out, 48000.0);
    }

    {
        Host h;
        wetOnly (h);
        h.set ("rev_on", 0.0f);
        h.set ("gr_on", 1.0f);
        h.set ("gr_level", 100.0f);
        h.set ("gr_feedback", 95.0f);
        h.set ("gr_pitch", 12.0f);
        h.set ("gr_density", 200.0f);
        h.set ("gr_size", 800.0f);

        const auto out = h.run (joined (singer (48000.0, 6.0), silence (48000.0, 6.0)));
        check (allFinite (out) && peakOf (out) <= 1.0f, "dense grains with feedback at full: peak " + db (peakOf (out)));
    }

    group ("reverse atmosphere");

    {
        Host h;
        wetOnly (h);
        h.set ("rev_on", 0.0f);
        h.set ("rv_on", 1.0f);
        h.set ("rv_level", 100.0f);

        const auto out = h.run (singer (48000.0, 5.0));
        const float level = rmsOf (out.left, 96000, 230000);
        check (allFinite (out) && peakOf (out) < 1.2f && level > 5.0e-3f, "reversed phrase: peak " + db (peakOf (out)) + ", level " + db (level));
        render ("reverse", out, 48000.0);
    }

    {
        Host h;
        wetOnly (h);
        h.set ("rev_on", 0.0f);
        h.set ("rv_on", 1.0f);
        h.set ("rv_level", 100.0f);
        h.set ("rv_feedback", 95.0f);
        h.set ("rv_shimmer", 100.0f);
        h.set ("rv_density", 6.0f);
        h.set ("rv_pitch", 12.0f);

        const auto out = h.run (joined (singer (48000.0, 6.0), silence (48000.0, 6.0)));
        check (allFinite (out) && peakOf (out) <= 1.0f, "six streams, feedback and shimmer at full: peak " + db (peakOf (out)));
    }
}

// =======================================================================================
static void testPresets()
{
    group ("factory presets");

    const auto& presets = vox::factoryPresets();
    check ((int) presets.size() >= 100, juce::String ((int) presets.size()) + " presets");

    juce::StringArray names, categories;
    for (const char* c : vox::presetCategories())
        categories.add (c);

    bool uniqueNames = true, knownCategories = true, validValues = true;

    const auto checkValues = [&validValues] (const char* preset, const std::vector<vox::PresetValue>& values)
    {
        for (const auto& v : values)
        {
            const int index = vox::paramIndex (v.id);

            if (index < 0)
            {
                std::printf ("      !! %s: unknown parameter '%s'\n", preset, v.id);
                validValues = false;
                continue;
            }

            const auto& p = vox::info (index);

            if (! std::isfinite (v.value) || v.value < p.range.start - 1.0e-4f || v.value > p.range.end + 1.0e-4f)
            {
                std::printf ("      !! %s: %s = %g is outside %g .. %g\n", preset, v.id, (double) v.value, (double) p.range.start, (double) p.range.end);
                validValues = false;
            }
        }
    };

    for (const auto& p : presets)
    {
        if (names.contains (p.name))
        {
            std::printf ("      !! the name '%s' is used twice\n", p.name);
            uniqueNames = false;
        }

        names.add (p.name);

        if (! categories.contains (p.category))
        {
            std::printf ("      !! %s: unknown category '%s'\n", p.name, p.category);
            knownCategories = false;
        }

        checkValues (p.name, p.values);
        checkValues (p.name, p.morphB);
        checkValues (p.name, p.morphC);
        checkValues (p.name, p.morphD);
    }

    check (uniqueNames, "names are unique");
    check (knownCategories, "every preset is in a known category");
    check (validValues, "every value names a real parameter and is inside its range");

    for (const char* c : vox::presetCategories())
    {
        int count = 0;
        for (const auto& p : presets)
            count += juce::String (p.category) == c ? 1 : 0;

        check (count >= 6, juce::String (c) + ": " + juce::String (count) + " presets");
    }

    // ---- every preset is run, and they have to differ from each other
    Host h;
    const auto& entries = h.processor.presets->getEntries();
    const auto voice = joined (singer (48000.0, quick ? 2.5 : 4.0), silence (48000.0, quick ? 1.5 : 3.0));
    const auto fs = (size_t) 48000;
    std::vector<std::vector<float>> vectors;
    int bad = 0;
    float quietest = 1.0f, loudest = 0.0f;
    juce::String quietName, loudName;
    int rendered = 0;

    for (int i = 0; i < (int) entries.size(); ++i)
    {
        if (! entries[(size_t) i].factory)
            continue;

        h.processor.presets->load (i);

        // the sound itself, and where its MORPH pad can take it
        std::vector<float> v;
        v.reserve ((size_t) vox::kNumParams * 4);

        for (int p = 0; p < vox::kNumParams; ++p)
            v.push_back (h.processor.getNorm (p));

        for (int corner = 1; corner < vox::MorphBank::kCorners; ++corner)
            for (int p = 0; p < vox::kNumParams; ++p)
                v.push_back (h.processor.engine.morph.get (corner, p));

        vectors.push_back (std::move (v));

        const auto out = h.run (voice);
        const float peak = peakOf (out);
        const float level = rmsOf (out.left, fs, fs * (quick ? 2 : 4));
        const bool ok = allFinite (out) && peak <= 1.3f && level > 1.0e-3f;

        if (! ok)
        {
            ++bad;
            std::printf ("      !! %-24s peak %6.1f dB, level %6.1f dB\n", entries[(size_t) i].name.toRawUTF8(), (double) toDb (peak), (double) toDb (level));
        }

        if (level < quietest)   { quietest = level; quietName = entries[(size_t) i].name; }
        if (level > loudest)    { loudest = level; loudName = entries[(size_t) i].name; }

        if (renderDir != juce::File() && rendered < 14 && (i % 8) == 0)
        {
            ++rendered;
            render ("preset-" + juce::File::createLegalFileName (entries[(size_t) i].name).replaceCharacter (' ', '-'), out, 48000.0);
        }
    }

    check (bad == 0, "all presets run clean (quietest: " + quietName + " " + db (quietest) + ", loudest: " + loudName + " " + db (loudest) + ")");
    check (loudest < quietest * 31.6f, "their levels are within 30 dB of each other");

    float closest = 1.0e9f;
    int a = 0, b = 0;

    for (size_t i = 0; i < vectors.size(); ++i)
        for (size_t j = i + 1; j < vectors.size(); ++j)
        {
            float d = 0.0f;
            for (size_t p = 0; p < vectors[i].size(); ++p)
                d += std::abs (vectors[i][p] - vectors[j][p]);

            if (d < closest)
            {
                closest = d;
                a = (int) i;
                b = (int) j;
            }
        }

    check (closest > 1.5f, "no two presets are near copies (closest pair: " + names[a] + " / " + names[b] + ", distance " + juce::String (closest, 2) + ")");
}

// =======================================================================================
static void testState()
{
    group ("session state");

    Host a;
    a.processor.presets->load (juce::jmin (3, (int) a.processor.presets->getEntries().size() - 1));
    a.set ("decay", 11.3f);
    a.set ("cl3_pitch", -7.0f);
    a.set ("mod_lfo2_width", 42.0f);
    a.processor.engine.evolve.set (10, 0.123f);
    a.processor.engine.mods.setCurvePoint (2, 5, -0.321f);
    a.processor.storeMorphCorner (2);
    a.set ("decay", 2.2f);

    juce::MemoryBlock block;
    a.processor.getStateInformation (block);

    Host b;
    b.processor.setStateInformation (block.getData(), (int) block.getSize());

    float worst = 0.0f;
    for (int i = 0; i < vox::kNumParams; ++i)
        worst = std::max (worst, std::abs (a.processor.getNorm (i) - b.processor.getNorm (i)));

    check (worst < 1.0e-5f, "parameters come back (largest difference " + juce::String (worst, 7) + ")");
    check (std::abs (b.processor.engine.evolve.get (10) - 0.123f) < 1.0e-3f, "the EVOLVE curve comes back");
    check (std::abs (b.processor.engine.mods.getCurvePoint (2, 5) + 0.321f) < 1.0e-3f, "custom LFO shapes come back");

    const int decayIndex = vox::paramIndex ("decay");
    check (std::abs (b.processor.engine.morph.get (2, decayIndex) - vox::info (decayIndex).toNorm (11.3f)) < 1.0e-4f,
           "MORPH corners come back");

    // rubbish must be refused without harm
    const char junk[] = "this is not a session";
    b.processor.setStateInformation (junk, (int) sizeof (junk));
    b.processor.setStateInformation (nullptr, 0);
    check (std::abs (b.get ("decay") - 2.2f) < 1.0e-3f, "a damaged state is ignored");
}

// =======================================================================================
static void testFuzz()
{
    group ("every parameter moving at once");

    Host h;
    juce::Random random (2026);
    const double length = quick ? 8.0 : 25.0;

    const auto out = h.run (singer (48000.0, length), [&] (double)
    {
        for (int k = 0; k < 14; ++k)
        {
            const int index = random.nextInt (vox::kNumParams);

            if (index != vox::bypass && index != vox::inGain && index != vox::outGain)
                h.processor.setNorm (index, random.nextFloat());
        }
    });

    check (allFinite (out), "the output stays finite");
    check (peakOf (out) <= 2.6f, "and bounded (peak " + db (peakOf (out)) + ")");
}

// =======================================================================================
static void testBypass()
{
    group ("bypass");

    Host h;
    h.set ("bypass", 1.0f);
    const auto in = singer (48000.0, 2.0);
    const auto out = h.run (in);

    float worst = 0.0f;
    for (size_t i = 9600; i < in.size(); ++i)
        worst = std::max (worst, std::abs (out.left[i] - in.left[i]));

    check (worst < 1.0e-6f, "bypassed: the input passes untouched");

    const auto back = h.run (in, [&h] (double t) { h.set ("bypass", t > 0.5 ? 0.0f : 1.0f); });
    check (allFinite (back) && rmsOf (back.left, 72000, 96000) > 1.0e-3f, "and the plug-in comes back when bypass is released");
}

// =======================================================================================
static void testClicks()
{
    group ("switching without clicks");

    // a steady chord: anything sudden in what comes out is a click
    const auto chordOf = [] (double fs, double seconds)
    {
        Stereo chord ((size_t) (fs * seconds));

        for (size_t i = 0; i < chord.size(); ++i)
        {
            const double t = (double) i / fs;
            // (it begins softly: a chord that started with a kink would have that kink played
            //  back by every engine that remembers, and be taken for a click of the plug-in)
            const double swell = t < 0.08 ? 0.5 - 0.5 * std::cos (3.14159265358979 * t / 0.08) : 1.0;
            const float v = 0.045f * (float) (swell * (std::sin (2.0 * 3.14159265358979 * 220.0 * t) + std::sin (2.0 * 3.14159265358979 * 330.0 * t)
                                                       + std::sin (2.0 * 3.14159265358979 * 440.0 * t)));
            chord.left[i] = chord.right[i] = v;
        }

        return chord;
    };

    // how sharply the signal bends from one sample to the next, in either channel
    const auto bendsOf = [] (const Stereo& out)
    {
        std::vector<float> bend (out.size(), 0.0f);

        for (size_t i = 2; i < out.size(); ++i)
            bend[i] = std::max (std::abs (out.left[i] - 2.0f * out.left[i - 1] + out.left[i - 2]),
                                std::abs (out.right[i] - 2.0f * out.right[i - 1] + out.right[i - 2]));

        return bend;
    };

    // ---- every switch of the structure, the mix and the engines, one after the other
    struct Step { double at; const char* id; float value; };

    static const std::vector<Step> steps
    {
        { 1.0, "cl_on", 1.0f }, { 1.4, "gr_on", 1.0f }, { 1.8, "sp_on", 1.0f }, { 2.2, "rv_on", 1.0f },
        { 2.6, "wet_only", 1.0f }, { 3.0, "wet_only", 0.0f }, { 3.4, "routing", 1.0f }, { 3.8, "routing", 2.0f },
        { 4.2, "order", 17.0f }, { 4.6, "routing", 0.0f }, { 5.0, "rev_on", 0.0f }, { 5.4, "rev_on", 1.0f },
        { 5.8, "st_on", 0.0f }, { 6.2, "st_on", 1.0f }, { 6.6, "tn_on", 0.0f }, { 7.0, "tn_on", 1.0f },
        { 7.4, "tone_pos", 1.0f }, { 7.8, "mix", 100.0f }, { 8.2, "mix", 0.0f }, { 8.6, "mix", 40.0f },
        { 9.0, "freeze", 1.0f }, { 9.4, "freeze", 0.0f }, { 9.8, "cl_on", 0.0f }, { 10.2, "gr_on", 0.0f },
        { 10.6, "bypass", 1.0f }, { 11.0, "bypass", 0.0f }, { 11.4, "rev_algo", 3.0f }
    };

    const auto switching = [&] (double fs, int block, bool keep)
    {
        const auto chord = chordOf (fs, 12.0);
        Host h (fs, block);
        h.set ("dry_hp", 180.0f);           // so that switching TONE also changes the dry voice
        h.set ("dry_air", 4.0f);
        size_t next = 0;

        const auto out = h.run (chord, [&] (double t)
        {
            while (next < steps.size() && t >= steps[next].at)
            {
                h.set (steps[next].id, steps[next].value);
                ++next;
            }
        });

        const auto bend = bendsOf (out);
        auto sorted = bend;
        std::sort (sorted.begin(), sorted.end());
        const float usual = sorted[(size_t) ((double) sorted.size() * 0.999)] + 1.0e-7f;
        float worst = 0.0f;
        size_t where = 0;

        for (size_t i = (size_t) (fs * 0.5); i < bend.size(); ++i)
            if (bend[i] > worst)
            {
                worst = bend[i];
                where = i;
            }

        check (allFinite (out) && worst < usual * 6.0f,
               "27 switches on a steady chord, " + juce::String (fs / 1000.0, 1) + " kHz in blocks of " + juce::String (block)
                 + ": sharpest bend " + juce::String (worst / usual, 1) + " times the usual, at " + juce::String ((double) where / fs, 2) + " s");

        // every moment that is too sharp, loudest first
        struct Spot { double at; float size; };
        std::vector<Spot> spots;

        for (size_t i = (size_t) (fs * 0.5); i < bend.size(); ++i)
            if (bend[i] > usual * 6.0f)
            {
                const double at = (double) i / fs;

                if (! spots.empty() && at - spots.back().at < 0.05)
                    spots.back().size = std::max (spots.back().size, bend[i] / usual);
                else
                    spots.push_back ({ at, bend[i] / usual });
            }

        std::sort (spots.begin(), spots.end(), [] (const Spot& a, const Spot& b) { return a.size > b.size; });

        for (size_t i = 0; i < std::min<size_t> (spots.size(), 12); ++i)
            std::printf ("         %.3f s: %.1f times\n", spots[i].at, (double) spots[i].size);

        if (keep)
            render ("switching", out, fs);
    };

    switching (48000.0, 256, true);
    switching (44100.0, 64, false);
    switching (96000.0, 1024, false);

    // ---- stepping through the library while the chord sounds. Each change is held against
    //      the two sounds it lies between: it may not bend the signal more sharply than
    //      they do when they are left alone.
    {
        const double fs = 48000.0, every = 1.5;
        Host h (fs, 256);
        const auto& entries = h.processor.presets->getEntries();
        const int count = quick ? 10 : (int) entries.size();         // (11 steps at a time reaches every one of 128)
        const auto chord = chordOf (fs, every * (double) (count + 1));
        std::vector<int> order;
        int loaded = 0;

        const auto out = h.run (chord, [&] (double t)
        {
            if (loaded < count && t >= every * (double) (loaded + 1))
            {
                int index = (loaded * 11 + 5) % (int) entries.size();

                // (not the ones that crush the signal into steps on purpose: steps are what this looks for)
                for (int tries = 0; tries < 12; ++tries)
                {
                    h.processor.presets->load (index);

                    if (h.get ("tn_bits") > 23.5f && h.get ("tn_rate") < 1.01f)
                        break;

                    index = (index + 1) % (int) entries.size();
                }

                order.push_back (index);
                ++loaded;
            }
        });

        const auto bend = bendsOf (out);

        const auto sharpest = [&bend, fs] (double from, double to)
        {
            float m = 0.0f;
            const size_t end = std::min (bend.size(), (size_t) (to * fs));

            for (size_t i = (size_t) (std::max (0.0, from) * fs); i < end; ++i)
                m = std::max (m, bend[i]);

            return m;
        };

        struct Change { float ratio; int index; double at, after; };
        std::vector<Change> changes;

        for (int k = 0; k < loaded; ++k)
        {
            const double at = every * (double) (k + 1);
            const float own = std::max (sharpest (at - 0.9, at - 0.02), sharpest (at + 0.6, at + every - 0.02)) + 1.0e-7f;
            const float here = sharpest (at - 0.02, at + 0.6);
            double after = 0.0;

            for (size_t i = (size_t) ((at - 0.02) * fs); i < std::min (bend.size(), (size_t) ((at + 0.6) * fs)); ++i)
                if (bend[i] >= here)
                {
                    after = (double) i / fs - at;
                    break;
                }

            changes.push_back ({ here / own, order[(size_t) k], at, after });
        }

        std::sort (changes.begin(), changes.end(), [] (const Change& a, const Change& b) { return a.ratio > b.ratio; });
        const float worst = changes.empty() ? 0.0f : changes.front().ratio;

        check (allFinite (out) && loaded == count && worst < 3.0f,
               juce::String (loaded) + " preset changes on a steady chord: the sharpest bend at a change is " + juce::String (worst, 1)
                 + " times what the two sounds have on their own"
                 + (changes.empty() ? juce::String() : " (into " + entries[(size_t) changes.front().index].name + ")"));

        for (size_t i = 0; i < std::min<size_t> (changes.size(), 6); ++i)
            if (changes[i].ratio > 2.0f)
                std::printf ("         %.2f s, into %s: %.1f times, %.1f ms after the change\n", changes[i].at,
                             entries[(size_t) changes[i].index].name.toRawUTF8(), (double) changes[i].ratio, changes[i].after * 1000.0);

        render ("preset-changes", out, fs);
    }
}
// =======================================================================================
/** A steady chord: anything sudden in what comes out of it is a click. */
static Stereo steadyChord (double fs, double seconds)
{
    Stereo chord ((size_t) (fs * seconds));

    for (size_t i = 0; i < chord.size(); ++i)
    {
        const double t = (double) i / fs;
        // (it begins softly: a chord that started with a kink would have that kink played back
        //  by every engine that remembers, and be taken for a click of the plug-in)
        const double swell = t < 0.08 ? 0.5 - 0.5 * std::cos (3.14159265358979 * t / 0.08) : 1.0;
        const float v = 0.045f * (float) (swell * (std::sin (2.0 * 3.14159265358979 * 220.0 * t) + std::sin (2.0 * 3.14159265358979 * 330.0 * t)
                                                   + std::sin (2.0 * 3.14159265358979 * 440.0 * t)));
        chord.left[i] = chord.right[i] = v;
    }

    return chord;
}

/** How sharply a signal bends from one sample to the next, in either channel. */
static std::vector<float> sharpnessOf (const Stereo& out)
{
    std::vector<float> bend (out.size(), 0.0f);

    for (size_t i = 2; i < out.size(); ++i)
        bend[i] = std::max (std::abs (out.left[i] - 2.0f * out.left[i - 1] + out.left[i - 2]),
                            std::abs (out.right[i] - 2.0f * out.right[i - 1] + out.right[i - 2]));

    return bend;
}

static juce::String jumpFilter;         // --jump <text>: only parameters whose id contains it
static bool jumpTrace = false;          // --trace: with --jump, how sharp the signal is in every 50 ms

static void testJumps()
{
    group ("every parameter jumping in the middle of a sound");

    // All engines on, a chord sounding, and one parameter leaps from where it is to the far
    // end of its range - and, a little later, back again. What comes out may change as much
    // as it likes, but it may not bend more sharply at a leap than the sound before it and
    // the sound after it do anyway.
    const double fs = 48000.0, there = 1.2, back = 3.0, length = 4.8;
    const auto chord = steadyChord (fs, length);

    struct Result { float ratio; int index; double after; float from, to; bool wayBack; };
    std::vector<Result> results;
    bool finite = true;
    float leftAlone = 0.0f;

    for (int p = -1; p < vox::kNumParams; ++p)
    {
        if (p >= 0 && jumpFilter.isNotEmpty() && ! vox::info (p).id.contains (jumpFilter))
            continue;

        if (p >= 0 && jumpFilter.isEmpty() && quick && (p % 7) != 0)
            continue;

        Host h (fs, 256);

        for (const char* id : { "cl_on", "gr_on", "rv_on", "sp_on" })
            h.set (id, 1.0f);

        h.set ("mix", 50.0f);
        h.set ("tn_drive", 20.0f);
        h.set ("dry_hp", 120.0f);
        h.set ("dry_air", 3.0f);
        h.set ("dry_drive", 15.0f);

        float from = 0.0f, to = 0.0f;

        if (p >= 0)
        {
            const auto& info = vox::info (p);
            from = h.processor.getReal (p);

            if (info.kind == vox::Kind::toggle)         to = from >= 0.5f ? 0.0f : 1.0f;
            else if (info.kind == vox::Kind::choice)    to = from < info.range.end - 0.5f ? info.range.end : info.range.start;
            else                                        to = info.toNorm (from) < 0.5f ? info.range.end : info.range.start;
        }

        double jumpAt[2] { -1.0, -1.0 };

        const auto out = h.run (chord, [&] (double t)
        {
            if (jumpAt[0] < 0.0 && t >= there)
            {
                jumpAt[0] = t;

                if (p >= 0)
                    h.processor.setReal (p, to);
            }

            if (jumpAt[1] < 0.0 && t >= back)
            {
                jumpAt[1] = t;

                if (p >= 0)
                    h.processor.setReal (p, from);
            }
        });

        finite = finite && allFinite (out);
        const auto bend = sharpnessOf (out);

        const auto sharpest = [&bend, fs] (double a, double b, double* where = nullptr)
        {
            float m = 0.0f;
            const size_t end = std::min (bend.size(), (size_t) (b * fs));

            for (size_t i = (size_t) (std::max (0.0, a) * fs); i < end; ++i)
                if (bend[i] > m)
                {
                    m = bend[i];

                    if (where != nullptr)
                        *where = (double) i / fs;
                }

            return m;
        };

        // the sound on its own: before the first leap, between the two, after the second
        const float calm[3] { sharpest (0.4, jumpAt[0] - 0.01), sharpest (jumpAt[0] + 0.6, jumpAt[1] - 0.01), sharpest (jumpAt[1] + 0.6, length - 0.01) };
        Result worst { 0.0f, p, 0.0, from, to, false };

        for (int k = 0; k < 2; ++k)
        {
            double where = jumpAt[k];
            const float here = sharpest (jumpAt[k] - 0.005, jumpAt[k] + 0.35, &where);
            const float ratio = here / (std::max (calm[k], calm[k + 1]) + 1.0e-7f);

            if (ratio > worst.ratio)
            {
                worst.ratio = ratio;
                worst.after = where - jumpAt[k];
                worst.wayBack = k == 1;
            }
        }

        if (p < 0)  leftAlone = worst.ratio;
        else        results.push_back (worst);

        if (p >= 0 && jumpTrace)
        {
            const float base = std::max (calm[0], std::max (calm[1], calm[2])) + 1.0e-7f;
            std::printf ("         %s, every 50 ms from 1.0 s (leaps at %.3f and %.3f s), against the calm stretches (%.2g %.2g %.2g):\n",
                         vox::info (p).id.toRawUTF8(), jumpAt[0], jumpAt[1], (double) calm[0], (double) calm[1], (double) calm[2]);

            for (double t = 1.0; t < length - 0.05; t += 0.05)
                std::printf ("%s%4.1f", std::fmod (t - 1.0 + 1.0e-6, 1.0) < 0.05 ? "\n           " : " ", (double) (sharpest (t, t + 0.05) / base));

            std::printf ("\n");
        }
    }

    std::sort (results.begin(), results.end(), [] (const Result& a, const Result& b) { return a.ratio > b.ratio; });
    int tooSharp = 0;

    for (const auto& r : results)
        if (r.ratio > 3.0f)
            ++tooSharp;

    check (finite && tooSharp == 0,
           juce::String ((int) results.size()) + " parameters leapt there and back, one by one: " + juce::String (tooSharp)
             + " made the signal bend more than 3 times as sharply as the sound itself does"
             + (results.empty() ? juce::String() : " (the sharpest: " + vox::info (results.front().index).id + ", " + juce::String (results.front().ratio, 1) + " times)")
             + "; left alone: " + juce::String (leftAlone, 1) + " times");

    std::printf ("         the sharpest:");

    for (size_t i = 0; i < std::min<size_t> (results.size(), 6); ++i)
        std::printf ("  %s %.1f", vox::info (results[i].index).id.toRawUTF8(), (double) results[i].ratio);

    std::printf ("\n");

    for (size_t i = 0; i < std::min<size_t> (results.size(), 60); ++i)
        if (results[i].ratio > 3.0f)
            std::printf ("         %-22s %6.1f times, %6.1f ms after   (%g -> %g)\n", vox::info (results[i].index).id.toRawUTF8(),
                         (double) results[i].ratio, results[i].after * 1000.0,
                         (double) (results[i].wayBack ? results[i].to : results[i].from), (double) (results[i].wayBack ? results[i].from : results[i].to));
}
// =======================================================================================
/** --change <from> <to>: one preset change on the steady chord, looked at millisecond by
    millisecond - as it is, with only the wet signal, and with only the dry voice. */
static void traceChange (int from, int to)
{
    const double fs = 48000.0, at = 1.5;
    const auto chord = steadyChord (fs, 3.0);

    for (int pass = 0; pass < 3; ++pass)
    {
        Host h (fs, 256);
        const auto& entries = h.processor.presets->getEntries();

        if (from < 0 || to < 0 || from >= (int) entries.size() || to >= (int) entries.size())
            return;

        const auto only = [&h, pass]
        {
            if (pass == 1)  h.set ("wet_only", 1.0f);
            if (pass == 2)  h.set ("mix", 0.0f);
        };

        h.processor.presets->load (from);
        only();
        double changedAt = -1.0;

        const auto out = h.run (chord, [&] (double t)
        {
            if (changedAt < 0.0 && t >= at)
            {
                changedAt = t;
                h.processor.presets->load (to);
                only();
            }
        });

        const auto bend = sharpnessOf (out);
        float calm = 1.0e-7f;

        for (size_t i = (size_t) (0.6 * fs); i < (size_t) ((changedAt - 0.02) * fs); ++i)
            calm = std::max (calm, bend[i]);

        std::printf ("%s: %s -> %s, change at %.4f s; sharpest bend per millisecond, against the sound before (%.2g):\n",
                     pass == 0 ? "as it is" : pass == 1 ? "wet only" : "dry only",
                     entries[(size_t) from].name.toRawUTF8(), entries[(size_t) to].name.toRawUTF8(), changedAt, (double) calm);

        for (int ms = -2; ms < 118; ++ms)
        {
            float m = 0.0f;
            const size_t a = (size_t) ((changedAt + ms * 0.001) * fs), e = (size_t) ((changedAt + (ms + 1) * 0.001) * fs);

            for (size_t i = a; i < e && i < bend.size(); ++i)
                m = std::max (m, bend[i]);

            std::printf ("%s%5.1f", (ms + 2) % 20 == 0 ? "\n   " : " ", (double) (m / calm));
        }

        std::printf ("\n");
    }
}
// =======================================================================================
static void testSpeed()
{
    group ("processor load (one core, 48 kHz, blocks of 512)");

    Host h;
    const auto voice = singer (48000.0, 10.0);
    const auto& entries = h.processor.presets->getEntries();
    double worst = 0.0;
    juce::String worstName;

    for (int i = 0; i < (int) entries.size(); i += quick ? 9 : 1)
    {
        if (! entries[(size_t) i].factory)
            continue;

        h.processor.presets->load (i);
        const auto start = std::chrono::steady_clock::now();
        const auto out = h.run (voice);
        const double seconds = std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count();
        const double load = 100.0 * seconds / 10.0;
        juce::ignoreUnused (out);

        if (load > worst)
        {
            worst = load;
            worstName = entries[(size_t) i].name;
        }
    }

    // A shared build machine is slower than a studio computer and busy with other work. There
    // the figure is reported, and only a load beyond real time counts as a failure.
    const bool sharedMachine = juce::SystemStats::getEnvironmentVariable ("CI", {}).isNotEmpty();

    check (worst < (sharedMachine ? 100.0 : 45.0), "heaviest preset: " + worstName + " at " + juce::String (worst, 1) + " % of one core"
                                                     + (sharedMachine ? " (a shared build machine)" : ""));

    // everything switched on at once
    h.init();
    for (const char* id : { "cl_on", "gr_on", "rv_on", "sp_on", "freeze" })
        h.set (id, 1.0f);
    h.set ("cl_density", 8.0f);
    h.set ("gr_density", 120.0f);
    h.set ("gr_pitch", 7.0f);
    h.set ("sh_b_fb", 60.0f);
    h.set ("sh_c_fb", 60.0f);
    h.set ("tn_drive", 40.0f);
    h.set ("oversampling", 2.0f);

    const auto start = std::chrono::steady_clock::now();
    const auto out = h.run (voice);
    const double seconds = std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count();
    check (allFinite (out) && seconds < (sharedMachine ? 10.0 : 6.0), "every engine at once: " + juce::String (100.0 * seconds / 10.0, 1) + " % of one core");
}


// =======================================================================================
//  updates: asking the website for the newest version, and what the window then shows
// =======================================================================================
namespace
{
    /** A web server on this computer for the update tests. Answers every request with what it
        was told to, or holds it without an answer. */
    class TinyServer : private juce::Thread
    {
    public:
        TinyServer() : juce::Thread ("update test server")
        {
            listening = listener.createListener (0, "127.0.0.1");
            startThread();
        }

        ~TinyServer() override
        {
            signalThreadShouldExit();
            listener.close();
            release.signal();
            stopThread (5000);
        }

        bool ok() const                     { return listening && listener.getBoundPort() > 0; }
        juce::String address() const        { return "http://127.0.0.1:" + juce::String (listener.getBoundPort()) + "/api/plugins/voxshimmer/latest"; }

        void answer (int status, const juce::String& body)
        {
            const juce::ScopedLock sl (lock);
            code = status;
            text = body;
            hold = false;
        }

        /** Requests from now on get no answer, until the server is told what to answer. */
        void holdRequests()                 { const juce::ScopedLock sl (lock); hold = true; }
        void letGo()                        { release.signal(); }

        int requests() const                { const juce::ScopedLock sl (lock); return count; }
        juce::String lastRequest() const    { const juce::ScopedLock sl (lock); return request; }

    private:
        void run() override
        {
            while (! threadShouldExit())
            {
                std::unique_ptr<juce::StreamingSocket> client (listener.waitForNextConnection());

                if (client == nullptr || threadShouldExit())
                    return;

                juce::String head;
                char buffer[1024];

                while (! head.contains ("\r\n\r\n") && client->waitUntilReady (true, 3000) == 1)
                {
                    const int n = client->read (buffer, (int) sizeof (buffer), false);

                    if (n <= 0)
                        break;

                    head += juce::String::fromUTF8 (buffer, n);
                }

                int status = 200;
                juce::String body;
                bool holding = false;

                {
                    const juce::ScopedLock sl (lock);
                    ++count;
                    request = head;
                    status = code;
                    body = text;
                    holding = hold;
                }

                if (holding)
                {
                    release.wait (30000);
                    continue;
                }

                const juce::String response = "HTTP/1.1 " + juce::String (status) + (status == 200 ? " OK" : " Error")
                                            + "\r\nContent-Type: application/json\r\nContent-Length: " + juce::String ((int) body.getNumBytesAsUTF8())
                                            + "\r\nConnection: close\r\n\r\n" + body;
                client->write (response.toRawUTF8(), (int) response.getNumBytesAsUTF8());
                client->close();
            }
        }

        juce::StreamingSocket listener;
        bool listening = false;
        juce::WaitableEvent release;
        juce::CriticalSection lock;
        int count = 0, code = 200;
        juce::String text, request;
        bool hold = false;
    };

    void setEnvironment (const char* name, const char* value)
    {
       #if JUCE_WINDOWS
        _putenv_s (name, value != nullptr ? value : "");
       #else
        if (value != nullptr) setenv (name, value, 1);
        else                  unsetenv (name);
       #endif
    }

    const char* const kAnswer = R"({"plugin":"voxshimmer","name":"VOXSHIMMER","version":"1.2.0",)"
                                R"("versions":{"windows":"1.1.0","macos":"1.2.0"},"page":"https://example.com/plugins/voxshimmer"})";
}

static void testUpdates()
{
    using namespace vox::update;
    group ("updates: versions");

    for (const char* v : { "1", "1.2", "1.2.0", "10.20.30.40", "9999.0" })
        check (isVersion (v), juce::String ("a version: ") + v);

    for (const char* v : { "", ".", "1.", ".1", "1..2", "1.2.3.4.5", "12345", "1.2a", "v1.2", " 1.2", "1,2", "-1", "1.2.0\"><b>" })
        check (! isVersion (v), juce::String ("not a version: \"") + v + "\"");

    check (compareVersions ("1.10.0", "1.9.0") > 0, "1.10.0 is newer than 1.9.0 (numbers, not letters)");
    check (compareVersions ("1.2", "1.2.0") == 0, "1.2 and 1.2.0 are the same");
    check (compareVersions ("2.0", "1.99.99") > 0, "2.0 is newer than 1.99.99");
    check (compareVersions ("1.0.1", "1.0") > 0 && compareVersions ("1.0", "1.0.1") < 0, "1.0.1 is newer than 1.0");
    check (compareVersions ("0.9", "1") < 0, "0.9 is older than 1");

    group ("updates: the website's answer");
    {
        const auto windows = readReply (kAnswer, "windows"), mac = readReply (kAnswer, "macos"), none = readReply (kAnswer, "");
        check (windows.valid && windows.newest == "1.1.0", "Windows reads the Windows version: " + windows.newest);
        check (mac.valid && mac.newest == "1.2.0", "a Mac reads the Mac version: " + mac.newest);
        check (none.valid && none.newest.isEmpty(), "a system without installers reads nothing");

        const auto onlyMac = readReply (R"({"plugin":"voxshimmer","version":"1.2.0","versions":{"macos":"1.2.0"}})", "windows");
        check (onlyMac.valid && onlyMac.newest.isEmpty(), "an update only for Macs is not announced on Windows");
        check (readReply (R"({"plugin":"voxshimmer","version":null,"versions":{}})", "windows").valid, "no installers yet: an answer, with nothing new");
        check (! readReply (R"({"plugin":"dlay","versions":{"windows":"9.0.0"}})", "windows").valid, "an answer about another plug-in is not taken");
        check (! readReply ("<html><body>Sign in to the hotel's wifi</body></html>", "windows").valid, "a web page is not an answer");
        check (! readReply ("", "windows").valid && ! readReply ("[1,2]", "windows").valid && ! readReply ("{", "windows").valid, "nothing, a list or a broken text is not an answer");
        check (readReply (R"({"plugin":"voxshimmer","versions":{"windows":1.1}})", "windows").newest.isEmpty(), "a version that is not text is ignored");
        check (readReply (R"({"plugin":"voxshimmer","versions":{"windows":"1.1.0\"><script>"}})", "windows").newest.isEmpty(), "a version with anything else in it is ignored");
    }

    {
        const auto page = updatePage ("1.2.0").toString (true);
        check (page == juce::String (VOX_SITE_URL) + "/plugins/voxshimmer?update=1.2.0#download", "Update opens " + page);
        check (latestAddress() == juce::String (VOX_SITE_URL) + "/api/plugins/voxshimmer/latest", "the plug-in asks " + latestAddress());
    }

    group ("updates: when to ask, when to tell");
    {
        const juce::int64 now = juce::Time::currentTimeMillis(), hour = 60 * 60 * 1000;
        Memory m;
        check (shouldAsk (m, now), "never asked: ask");
        m.checkedAt = now - hour;
        check (! shouldAsk (m, now), "asked an hour ago: not again");
        m.checkedAt = now - 6 * hour;
        check (shouldAsk (m, now), "asked six hours ago: again");
        m.checkedAt = now + 2 * hour;
        check (shouldAsk (m, now), "an answer from the future (the clock was set back): ask again");

        m.newest = "1.1.0";
        check (toAnnounce (m, "1.0.0", now) == "1.1.0", "1.1.0 is out and 1.0.0 runs: tell");
        check (toAnnounce (m, "1.1.0", now).isEmpty(), "the newest runs: nothing to tell");
        check (toAnnounce (m, "1.2.0", now).isEmpty(), "a newer one than the website's runs: nothing to tell");
        m.remindAfter = now + 23 * hour;
        check (toAnnounce (m, "1.0.0", now).isEmpty(), "Later an hour ago: quiet");
        check (toAnnounce (m, "1.0.0", now + 24 * hour) == "1.1.0", "Later a day ago: tell again");
        m.remindAfter = now + 30 * 24 * hour;
        check (toAnnounce (m, "1.0.0", now) == "1.1.0", "Later from a clock that was set back is not quiet forever");
        m.remindAfter = 0;
        m.newest = "nonsense";
        check (toAnnounce (m, "1.0.0", now).isEmpty(), "a remembered answer that is not a version: nothing to tell");
    }

    group ("updates: asking a web server");

    TinyServer server;
    check (server.ok(), "a web server of the test's own: " + server.address());

    if (! server.ok())
        return;

    const auto memoryFile = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("VOXSHIMMER-update-test.settings");
    memoryFile.deleteFile();

    Checker::offline = false;
    Checker::addressForTests = server.address();
    Checker::memoryFileForTests = memoryFile;
    Checker::runningForTests = "1.0.0";
    Checker::systemForTests = "windows";
    Checker::forgetThisSession();
    setEnvironment ("VOXSHIMMER_NO_UPDATE_CHECK", nullptr);
    server.answer (200, kAnswer);

    {
        Checker c;
        int heard = 0;
        struct Ear : juce::ChangeListener { int& n; explicit Ear (int& x) : n (x) {} void changeListenerCallback (juce::ChangeBroadcaster*) override { ++n; } } ear (heard);
        c.addChangeListener (&ear);

        c.windowOpened();
        check (c.asking(), "a window opens: the plug-in asks");
        check (c.waitForAnswer (15000), "the answer comes");
        check (c.announce() == "1.1.0", "the window is told about 1.1.0: \"" + c.announce() + "\"");
        check (heard >= 1, "the windows hear of it");
        check (c.memory().checkedAt > 0 && c.memory().newest == "1.1.0", "the answer is remembered");
        check (memoryFile.existsAsFile(), "in a settings file of its own: " + memoryFile.getFileName());

        const auto req = server.lastRequest();
        check (req.startsWith ("GET /api/plugins/voxshimmer/latest "), "it asks for the newest version: " + req.upToFirstOccurrenceOf ("\r\n", false, false));
        check (req.contains ("User-Agent: VOXSHIMMER\r\n") && ! req.contains ("JUCE"), "and names itself VOXSHIMMER, nothing more");
        check (! req.containsIgnoreCase ("cookie") && ! req.containsIgnoreCase ("authorization"), "with no cookies and no sign-in");

        c.windowOpened();
        check (! c.asking() && server.requests() == 1, "another window within six hours: not asked again");

        c.later();
        check (c.announce().isEmpty(), "Later: the notice goes");
        c.removeChangeListener (&ear);
    }

    {
        Checker c;
        c.windowOpened();
        check (! c.asking() && server.requests() == 1, "the next session remembers the answer: not asked again");
        check (c.announce().isEmpty(), "and remembers Later");

        // a day later
        juce::PropertiesFile file (memoryFile, {});
        file.setValue ("remindAfter", juce::String (juce::Time::currentTimeMillis() - 1000));
        file.saveIfNeeded();
        c.windowOpened();
        check (c.announce() == "1.1.0", "a day after Later: the notice comes back");

        c.updateChosen();
        check (c.announce().isEmpty(), "Update: the notice goes for the rest of the session");
    }

    {
        Checker c;
        c.windowOpened();
        check (c.announce().isEmpty(), "Update holds while the plug-in stays loaded (a window closed and opened again)");
        Checker::forgetThisSession();
        check (c.announce() == "1.1.0", "the DAW started again without updating: the notice comes back");

        Checker::runningForTests = "1.1.0";
        check (c.announce().isEmpty(), "after updating to 1.1.0: no notice");
        Checker::runningForTests = "1.0.0";
    }

    // answers that are not answers
    for (const auto& [status, body, what] : { std::tuple<int, juce::String, juce::String> { 200, "<html>Sign in to the wifi</html>", "a web page" },
                                              { 500, "{\"error\":\"oops\"}", "an error" },
                                              { 404, "{\"error\":\"Not found\"}", "not found" } })
    {
        memoryFile.deleteFile();
        Checker::forgetThisSession();
        server.answer (status, body);
        const int before = server.requests();

        Checker c;
        c.windowOpened();
        c.waitForAnswer (15000);
        check (server.requests() == before + 1 && c.memory().checkedAt == 0 && c.announce().isEmpty(),
               what + ": nothing remembered, nothing shown");

        c.windowOpened();
        check (! c.asking() && server.requests() == before + 1, what + ": not asked again with every window that opens");
    }

    {
        memoryFile.deleteFile();
        Checker::forgetThisSession();
        server.answer (200, kAnswer);
        const int before = server.requests();

        Checker::offline = true;
        { Checker c; c.windowOpened(); check (! c.asking(), "offline (the tools): never asks"); }
        Checker::offline = false;

        setEnvironment ("VOXSHIMMER_NO_UPDATE_CHECK", "1");
        { Checker c; c.windowOpened(); check (! c.asking(), "VOXSHIMMER_NO_UPDATE_CHECK set: never asks"); }
        setEnvironment ("VOXSHIMMER_NO_UPDATE_CHECK", nullptr);

        if (thisSystem().isEmpty())
        {
            Checker::systemForTests = {};
            { Checker c; c.windowOpened(); check (! c.asking(), "a system the website has no installers for: never asks"); }
            Checker::systemForTests = "windows";
        }

        check (server.requests() == before, "no question reached the server");
    }

    {
        // the website does not answer, and the last window is closed meanwhile
        memoryFile.deleteFile();
        Checker::forgetThisSession();
        server.holdRequests();
        const int before = server.requests();

        auto c = std::make_unique<Checker>();
        c->windowOpened();

        for (int i = 0; i < 100 && server.requests() == before; ++i)
            juce::Thread::sleep (20);

        check (c->asking() && server.requests() == before + 1, "a question the server holds");
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        c.reset();
        const auto took = juce::Time::getMillisecondCounterHiRes() - t0;
        check (took < 1500.0, "closing the last window calls the question off at once (" + juce::String (juce::roundToInt (took)) + " ms)");

        server.answer (200, kAnswer);
        server.letGo();
    }

    if (juce::SystemStats::getEnvironmentVariable ("VOX_LIVE_UPDATE_CHECK", {}).isNotEmpty() && thisSystem().isNotEmpty())
    {
        // Reported, not counted: the website being down for a moment must not fail a build.
        group ("updates: asking the real website (reported, not counted)");
        memoryFile.deleteFile();
        Checker::forgetThisSession();
        Checker::addressForTests = {};
        Checker::systemForTests = {};
        Checker::runningForTests = {};

        Checker c;
        c.windowOpened();
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        const bool answered = c.waitForAnswer (30000) && c.memory().checkedAt > 0;
        const auto took = juce::roundToInt (juce::Time::getMillisecondCounterHiRes() - t0);

        if (answered)
            std::printf ("  [live] %s answered in %d ms: the newest for %s is %s; this is %s, so the notice %s\n",
                         latestAddress().toRawUTF8(), took, thisSystem().toRawUTF8(),
                         c.memory().newest.isNotEmpty() ? c.memory().newest.toRawUTF8() : "(none yet)",
                         Checker::running().toRawUTF8(), c.announce().isNotEmpty() ? "would show" : "stays away");
        else
            std::printf ("  [warn] %s gave no answer within %d ms\n", latestAddress().toRawUTF8(), took);
    }

    Checker::addressForTests = {};
    Checker::memoryFileForTests = juce::File();
    Checker::runningForTests = {};
    Checker::systemForTests = {};
    Checker::offline = true;
    Checker::forgetThisSession();
    memoryFile.deleteFile();
}

// =======================================================================================
int main (int argc, char** argv)
{
    vox::PresetManager::factoryOnly = true;     // what is measured must not depend on what this computer's user has saved
    vox::update::Checker::offline = true;       // nor ask the website (except in the updates group, which asks its own server)

    juce::ScopedJuceInitialiser_GUI juce;
    juce::String only;

    for (int i = 1; i < argc; ++i)
    {
        const juce::String arg (argv[i]);

        if (arg == "--quick")                           quick = true;
        else if (arg == "--only" && i + 1 < argc)       only = argv[++i];
        else if (arg == "--jump" && i + 1 < argc)       jumpFilter = argv[++i];
        else if (arg == "--trace")                      jumpTrace = true;
        else if (arg == "--change" && i + 2 < argc)     { traceChange (juce::String (argv[i + 1]).getIntValue(), juce::String (argv[i + 2]).getIntValue()); return 0; }
        else if (arg == "--render" && i + 1 < argc)     renderDir = juce::File::getCurrentWorkingDirectory().getChildFile (argv[++i]);
    }

    struct Group { const char* name; void (*run)(); };

    const Group groups[] { { "table", testTable }, { "smoke", testSmoke }, { "dry", testDryPath }, { "reverb", testReverb }, { "levels", testLevels },
                           { "shimmer", testShimmer }, { "cloud", testCloud }, { "spectral", testSpectral },
                           { "freeze", testFreeze }, { "generators", testGenerators }, { "presets", testPresets },
                           { "state", testState }, { "fuzz", testFuzz }, { "bypass", testBypass }, { "clicks", testClicks }, { "jumps", testJumps }, { "speed", testSpeed },
                           { "updates", testUpdates } };

    for (const auto& g : groups)
        if (only.isEmpty() || only == g.name)
            g.run();

    std::printf ("\n%d checks, %d failed\n", checks, failures);
    return failures;
}
