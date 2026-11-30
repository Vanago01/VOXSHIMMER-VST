// VOXSHIMMER host-side validator.
//
// Loads the built VOXSHIMMER.vst3 through JUCE's VST3 hosting code - the same path a DAW
// takes - and checks what a host relies on: scanning, bus layouts (mono and stereo tracks,
// the side-chain), parameters, processing at several sample rates and block sizes, MIX at
// 0 % and the bypass parameter, state save / restore through the VST3 state stream, and
// opening the editor while audio runs on another thread.
//
//   VOX_HostCheck /path/to/VOXSHIMMER.vst3

#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <functional>
#include <thread>

#if JUCE_MAC
 // A command-line tool has no application object on macOS, and without one no window can
 // be opened. JUCE creates it in its own main(); this tool has to ask for it.
 namespace juce { extern void initialiseNSApplication(); }
#endif

namespace
{
    int failures = 0, checks = 0;

    void check (bool ok, const juce::String& what)
    {
        ++checks;
        if (! ok) { ++failures; std::printf ("  FAIL  %s\n", what.toRawUTF8()); }
    }

    double toDb (float gain)    { return 20.0 * std::log10 (juce::jmax (1.0e-10, (double) gain)); }

    // Four short notes, then nothing: what is heard after inputSeconds is the plug-in alone.
    constexpr double inputSeconds = 2.0;

    void fillTestSignal (juce::AudioBuffer<float>& buffer, int64_t position, double sampleRate)
    {
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            const double t = (double) (position + i) / sampleRate;
            const double beat = std::fmod (t, 0.5);
            const float v = t < inputSeconds ? (float) (0.5 * std::exp (-beat * 22.0) * std::sin (6.2831853 * 330.0 * t)) : 0.0f;

            for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
                buffer.setSample (ch, i, v);
        }
    }

    struct Stats
    {
        bool finite = true;
        float peak = 0.0f;

        // the largest difference between what came out and what went in, before and from 'watchFrom'
        float changedBefore = 0.0f, changedAfter = 0.0f;

        // the output from one second after the input has stopped
        double tailSquares = 0.0;
        int64_t tailSamples = 0;

        float tail() const      { return tailSamples > 0 ? (float) std::sqrt (tailSquares / (double) tailSamples) : 0.0f; }
    };

    /** Runs the test signal through the plug-in. beforeBlock (time in seconds) may move
        parameters while it runs, the way automation does. */
    Stats run (juce::AudioPluginInstance& plugin, double sampleRate, int blockSize, double seconds,
               double watchFrom = 0.0, const std::function<void (double)>& beforeBlock = nullptr)
    {
        plugin.setRateAndBufferSizeDetails (sampleRate, blockSize);
        plugin.prepareToPlay (sampleRate, blockSize);

        // (with the side-chain connected there are more inputs than outputs)
        const int channels = juce::jmax (plugin.getTotalNumInputChannels(), plugin.getTotalNumOutputChannels());
        juce::AudioBuffer<float> buffer (channels, blockSize), input (channels, blockSize);
        juce::MidiBuffer midi;
        Stats stats;

        const auto total = (int64_t) (seconds * sampleRate);
        for (int64_t pos = 0; pos < total; pos += blockSize)
        {
            if (beforeBlock != nullptr)
                beforeBlock ((double) pos / sampleRate);

            fillTestSignal (input, pos, sampleRate);
            fillTestSignal (buffer, pos, sampleRate);

            // the notes a keyboard on the same track sends along
            midi.clear();

            if (plugin.acceptsMidi())
            {
                const int note = 48 + (int) ((pos / blockSize) % 24);
                midi.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 96), 0);
                midi.addEvent (juce::MidiMessage::noteOff (1, note), blockSize - 1);
            }

            plugin.processBlock (buffer, midi);

            for (int ch = 0; ch < plugin.getTotalNumOutputChannels(); ++ch)
            {
                for (int i = 0; i < blockSize; ++i)
                {
                    const float v = buffer.getSample (ch, i);
                    const double t = (double) (pos + i) / sampleRate;
                    const float changed = std::abs (v - input.getSample (ch, i));

                    stats.finite = stats.finite && std::isfinite (v);
                    stats.peak = juce::jmax (stats.peak, std::abs (v));

                    if (t < watchFrom)  stats.changedBefore = juce::jmax (stats.changedBefore, changed);
                    else                stats.changedAfter = juce::jmax (stats.changedAfter, changed);

                    if (t >= inputSeconds + 1.0)
                    {
                        stats.tailSquares += (double) v * v;
                        ++stats.tailSamples;
                    }
                }
            }
        }

        plugin.releaseResources();
        return stats;
    }

    /** A parameter by the name a host shows for it. */
    juce::AudioProcessorParameter* findParameter (juce::AudioPluginInstance& plugin, const juce::String& name)
    {
        for (auto* p : plugin.getParameters())
            if (p->getName (64) == name)
                return p;

        return nullptr;
    }

    /** Opens the editor on the message thread while a second thread keeps processing and
        the message thread keeps moving parameters - the situation in every DAW. */
    struct EditorSession : private juce::Timer
    {
        EditorSession (juce::AudioPluginInstance& p) : plugin (p)
        {
            plugin.setRateAndBufferSizeDetails (48000.0, 256);
            plugin.prepareToPlay (48000.0, 256);

            const int outputs = plugin.getTotalNumOutputChannels();
            const int channels = juce::jmax (plugin.getTotalNumInputChannels(), outputs);

            audio = std::thread ([this, channels, outputs]
            {
                juce::AudioBuffer<float> buffer (channels, 256);
                juce::MidiBuffer midi;
                int64_t pos = 0;

                while (! stop.load())
                {
                    fillTestSignal (buffer, pos % 96000, 48000.0);
                    plugin.processBlock (buffer, midi);
                    pos += 256;

                    for (int ch = 0; ch < outputs; ++ch)
                        for (int i = 0; i < 256; ++i)
                            if (! std::isfinite (buffer.getSample (ch, i)))
                                finite = false;

                    std::this_thread::sleep_for (std::chrono::microseconds (1500));
                }
            });

            startTimerHz (40);
        }

        ~EditorSession() override
        {
            stopTimer();
            stop = true;
            if (audio.joinable()) audio.join();
            editor.reset();
            plugin.releaseResources();
        }

        std::atomic<bool> finite { true };
        bool editorOpened = false, finished = false;
        int editorWidth = 0, editorHeight = 0;

    private:
        void timerCallback() override
        {
            ++tick;

            if (tick == 4)
            {
                editor.reset (plugin.createEditorAndMakeActive());
                if (editor != nullptr)
                {
                    editor->setOpaque (true);
                    editor->addToDesktop (0);
                    editor->setVisible (true);
                    editorOpened = true;
                    editorWidth = editor->getWidth();
                    editorHeight = editor->getHeight();
                }
            }

            // keep twisting knobs from the message thread
            const auto& params = plugin.getParameters();
            for (int k = 0; k < 6; ++k)
            {
                auto* p = params[random.nextInt (params.size())];
                p->setValueNotifyingHost (random.nextFloat());
            }

            if (tick == 70)                     // close and reopen the editor once
                editor.reset();
            if (tick == 76)
            {
                editor.reset (plugin.createEditorAndMakeActive());
                if (editor != nullptr) { editor->addToDesktop (0); editor->setVisible (true); }
            }

            if (tick >= 130)
            {
                stopTimer();
                finished = true;
            }
        }

        juce::AudioPluginInstance& plugin;
        std::unique_ptr<juce::AudioProcessorEditor> editor;
        std::thread audio;
        std::atomic<bool> stop { false };
        juce::Random random { 42 };
        int tick = 0;
    };
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;

   #if JUCE_MAC
    juce::initialiseNSApplication();
   #endif

    if (argc < 2)
    {
        std::printf ("usage: VOX_HostCheck /path/to/VOXSHIMMER.vst3\n");
        return 2;
    }

    const juce::String path (juce::File::getCurrentWorkingDirectory().getChildFile (juce::String::fromUTF8 (argv[1])).getFullPathName());
    std::printf ("Hosting %s\n", path.toRawUTF8());

    juce::AudioPluginFormatManager formats;
    juce::addDefaultFormatsToManager (formats);

    // ---- scan --------------------------------------------------------------------
    juce::OwnedArray<juce::PluginDescription> found;
    for (auto* format : formats.getFormats())
        format->findAllTypesForFile (found, path);

    check (found.size() == 1, "the bundle exposes exactly one plugin (found " + juce::String (found.size()) + ")");
    if (found.isEmpty())
        return 1;

    const auto description = *found[0];
    std::printf ("  name '%s'  vendor '%s'  category '%s'  format %s\n",
                 description.name.toRawUTF8(), description.manufacturerName.toRawUTF8(), description.category.toRawUTF8(),
                 description.pluginFormatName.toRawUTF8());

    check (description.name == "VOXSHIMMER", "plugin name is VOXSHIMMER");
    check (description.manufacturerName == "VBEATS", "vendor is VBEATS");
    check (! description.isInstrument, "registered as an effect");
    check (description.category.containsIgnoreCase ("Reverb"), "categorised as a reverb");

    juce::String error;
    auto plugin = formats.createPluginInstance (description, 48000.0, 512, error);
    check (plugin != nullptr, "instantiates (" + error + ")");
    if (plugin == nullptr)
        return 1;

    // ---- parameters ----------------------------------------------------------------
    const auto& params = plugin->getParameters();
    std::printf ("  %d parameters, latency %d samples, tail %.1f s\n", params.size(), plugin->getLatencySamples(), plugin->getTailLengthSeconds());

    check (plugin->getTotalNumInputChannels() == 2 && plugin->getTotalNumOutputChannels() == 2, "stereo in / stereo out by default");
    check (plugin->getBusCount (true) == 2 && plugin->getBusCount (false) == 1, "a side-chain input next to the main input, and one output");

    if (const auto* sidechain = plugin->getBus (true, 1))
        check (! sidechain->isEnabled() && sidechain->getDefaultLayout() == juce::AudioChannelSet::stereo(),
               "the side-chain is stereo, and off until a host connects it");

    check (params.size() > 300, "all parameters are exposed to the host");
    check (plugin->getLatencySamples() == 0, "reports zero latency");
    check (plugin->getTailLengthSeconds() >= 59.9, "reports a tail as long as the longest DECAY, 60 s");
    check (plugin->acceptsMidi(), "accepts MIDI");

    {
        bool named = true, automatable = true;
        for (auto* p : params)
        {
            named = named && p->getName (64).isNotEmpty();
            automatable = automatable && p->isAutomatable();
        }
        check (named, "every parameter has a name");
        check (automatable, "every parameter is automatable");
        check (plugin->getBypassParameter() != nullptr, "exposes a bypass parameter to the host");
    }

    // the main controls, under the names a host shows for them
    for (const char* name : { "Mix", "Decay", "Shimmer", "Space", "Freeze", "Wet Only", "Bypass" })
        check (findParameter (*plugin, name) != nullptr, juce::String ("has a parameter called ") + name);

    auto* mix = findParameter (*plugin, "Mix");
    auto* bypass = findParameter (*plugin, "Bypass");

    {
        const auto* freeze = findParameter (*plugin, "Freeze");
        const auto* wetOnly = findParameter (*plugin, "Wet Only");

        check (freeze != nullptr && freeze->getNumSteps() == 2, "Freeze is a switch");
        check (wetOnly != nullptr && wetOnly->getNumSteps() == 2, "Wet Only is a switch");
        check (bypass != nullptr && bypass == plugin->getBypassParameter(), "Bypass is the parameter the host bypasses with");
    }

    // ---- processing ----------------------------------------------------------------
    // As a new instance opens: the tail has to outlast the input by more than a second.
    static const std::pair<double, int> configurations[] = { { 44100.0, 64 }, { 48000.0, 512 }, { 88200.0, 333 }, { 96000.0, 1024 }, { 192000.0, 2048 } };

    for (const auto& cfg : configurations)
    {
        const auto stats = run (*plugin, cfg.first, cfg.second, 4.0);
        std::printf ("  %6.0f Hz / %4d : peak %.3f  tail %.1f dB\n", cfg.first, cfg.second, stats.peak, toDb (stats.tail()));
        check (stats.finite, "finite output at " + juce::String (cfg.first) + " / " + juce::String (cfg.second));
        check (stats.peak <= 1.5f, "output stays in range at " + juce::String (cfg.first));
        check (stats.tail() > 1.0e-4f, "the tail is still audible a second after the input has stopped, at " + juce::String (cfg.first));
    }

    // ---- other bus layouts -----------------------------------------------------------------
    // A voice is a mono track as often as a stereo one, and a host may connect the side-chain.
    {
        const auto mono = juce::AudioChannelSet::mono(), stereo = juce::AudioChannelSet::stereo();
        const auto original = plugin->getBusesLayout();

        struct Arrangement { const char* name; juce::AudioChannelSet mainInput, mainOutput; bool sidechain; };
        const Arrangement arrangements[] = { { "mono -> mono", mono, mono, false },
                                             { "mono -> stereo", mono, stereo, false },
                                             { "stereo -> stereo with the side-chain connected", stereo, stereo, true } };

        if (original.inputBuses.size() == 2 && original.outputBuses.size() == 1)
        {
            for (const auto& a : arrangements)
            {
                auto layout = original;
                layout.getChannelSet (true, 0) = a.mainInput;
                layout.getChannelSet (false, 0) = a.mainOutput;

                if (a.sidechain)
                    layout.getChannelSet (true, 1) = stereo;

                const bool accepted = plugin->setBusesLayout (layout);
                check (accepted, juce::String (a.name) + ": the layout is accepted");

                if (accepted)
                {
                    const auto stats = run (*plugin, 48000.0, 512, 4.0);
                    std::printf ("  %s : peak %.3f  tail %.1f dB\n", a.name, stats.peak, toDb (stats.tail()));
                    check (stats.finite && stats.peak <= 1.5f && stats.tail() > 1.0e-4f, juce::String (a.name) + ": processes as it does in stereo");
                }
            }

            check (plugin->setBusesLayout (original), "back to the layout it opened with");
        }
    }

    // ---- MIX and BYPASS --------------------------------------------------------------------
    // With every control where the plug-in has it by default (not where the preset a new
    // instance opens with has put it), the dry path is a wire: bit for bit.
    if (mix != nullptr && bypass != nullptr)
    {
        for (auto* p : params)
            p->setValueNotifyingHost (p->getDefaultValue());

        {
            mix->setValueNotifyingHost (0.0f);

            const auto stats = run (*plugin, 48000.0, 512, 2.5);
            std::printf ("  MIX at 0 %% : largest difference to the input %.9f\n", stats.changedAfter);
            check (stats.finite && stats.changedAfter < 1.0e-6f, "with MIX at 0 % the output is the input");

            mix->setValueNotifyingHost (mix->getDefaultValue());
        }

        {
            // switched on half a second in, while audio runs, the way a host does it
            bool switched = false;

            const auto stats = run (*plugin, 48000.0, 256, 2.5, 0.75, [&] (double seconds)
            {
                if (seconds >= 0.5 && ! switched)
                {
                    switched = true;
                    bypass->setValueNotifyingHost (1.0f);
                }
            });

            std::printf ("  BYPASS : difference to the input %.4f before, %.9f after\n", stats.changedBefore, stats.changedAfter);
            check (stats.changedBefore > 0.01f, "the effect is heard until Bypass is switched on");
            check (stats.finite && stats.changedAfter < 1.0e-6f, "with Bypass on the output is the input, after a short fade");

            bypass->setValueNotifyingHost (0.0f);
        }
    }

    // every parameter at random, repeatedly, while processing
    {
        juce::Random random (7);
        bool finite = true;
        float peak = 0.0f;

        for (int round = 0; round < 40; ++round)
        {
            for (auto* p : params)
                if (p != plugin->getBypassParameter())
                    p->setValueNotifyingHost (random.nextFloat());

            const auto stats = run (*plugin, 48000.0, 256, 0.6);
            finite = finite && stats.finite;
            peak = juce::jmax (peak, stats.peak);
        }

        std::printf ("  40 random parameter sets: peak %.3f\n", peak);
        check (finite, "finite output for 40 random parameter sets");
        check (peak <= 8.001f, "bounded output for 40 random parameter sets (input and output gain are fuzzed too: the output stage holds at 8.0)");
    }

    // ---- state through the VST3 stream ---------------------------------------------------
    {
        // A host may hand the plug-in any normalised value; the plug-in snaps it to its own
        // legal steps. So: A (random values) -> state -> B, then B -> state -> C. B and C must
        // agree exactly, and B must be what was asked for.
        juce::Random random (11);
        for (auto* p : params)
            p->setValueNotifyingHost (random.nextFloat());

        juce::MessageManager::getInstance()->runDispatchLoopUntil (150);

        juce::Array<float> asked;
        for (auto* p : params)
            asked.add (p->getValue());

        juce::MemoryBlock stateA;
        plugin->getStateInformation (stateA);
        check (stateA.getSize() > 64, "state blob is produced (" + juce::String ((int) stateA.getSize()) + " bytes)");

        auto b = formats.createPluginInstance (description, 48000.0, 512, error);
        auto c = formats.createPluginInstance (description, 48000.0, 512, error);
        check (b != nullptr && c != nullptr, "further instances");

        if (b != nullptr && c != nullptr)
        {
            b->setStateInformation (stateA.getData(), (int) stateA.getSize());
            juce::MessageManager::getInstance()->runDispatchLoopUntil (150);

            juce::MemoryBlock stateB;
            b->getStateInformation (stateB);
            c->setStateInformation (stateB.getData(), (int) stateB.getSize());
            juce::MessageManager::getInstance()->runDispatchLoopUntil (150);

            int mismatches = 0, farOff = 0;
            const auto& pb = b->getParameters();
            const auto& pc = c->getParameters();

            for (int i = 0; i < juce::jmin (pb.size(), pc.size(), asked.size()); ++i)
            {
                if (std::abs (pb[i]->getValue() - pc[i]->getValue()) > 1.0e-5f)
                {
                    ++mismatches;
                    std::printf ("    %s: %f vs %f\n", pb[i]->getName (40).toRawUTF8(), (double) pb[i]->getValue(), (double) pc[i]->getValue());
                }

                // Most controls come back within a fiftieth of their range. A switch or a list
                // snaps to a position, and so does a control whose own steps are wide at one end
                // of a bent range (a rate in hundredths of a hertz, a time in milliseconds): for
                // those, the value that came back has to read the same as the one asked for.
                if (std::abs (pb[i]->getValue() - asked[i]) > 0.02f
                     && pb[i]->getText (pb[i]->getValue(), 64) != pb[i]->getText (asked[i], 64))
                {
                    ++farOff;
                    std::printf ("    %s: asked for %f, came back as %f\n", pb[i]->getName (40).toRawUTF8(), (double) asked[i], (double) pb[i]->getValue());
                }
            }

            check (mismatches == 0, "state survives save -> restore -> save -> restore exactly");
            check (farOff == 0, "restored values match what the host set");

            const auto stats = run (*c, 48000.0, 512, 2.0);
            check (stats.finite, "restored instance processes cleanly");
        }
    }

    // ---- editor + concurrent audio -----------------------------------------------------------
    {
        auto third = formats.createPluginInstance (description, 48000.0, 256, error);
        check (third != nullptr, "third instance");

        if (third != nullptr)
        {
            check (third->hasEditor(), "has an editor");

            {
                EditorSession session (*third);

                // Pumped in slices rather than with runDispatchLoop(): that one needs a running
                // application, which a command-line tool is not on every system.
                const auto deadline = juce::Time::getMillisecondCounter() + 60000u;
                while (! session.finished && juce::Time::getMillisecondCounter() < deadline)
                    juce::MessageManager::getInstance()->runDispatchLoopUntil (20);

                check (session.finished, "the editor session ran to its end");

                std::printf ("  editor %d x %d\n", session.editorWidth, session.editorHeight);
                check (session.editorOpened, "editor opens");
                check (session.editorWidth >= 600 && session.editorHeight >= 300, "editor has a sensible size");
                check (session.finite.load(), "audio thread stays healthy while the editor is open and parameters move");
            }
        }
    }

    plugin.reset();
    std::printf ("\n%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
