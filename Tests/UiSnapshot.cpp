// Draws the editor into PNG files without opening a window: every page of the detail card,
// every view of the display and the preset library, with audio running through the plug-in
// so that meters and displays show something.
//
//   VOX_UiSnapshot <folder> [scale] [only]
//
//   scale   size of the window: 1 = 1280 x 820 (default), 1.5, 2 ...
//   only    a word that must be in the name of a picture for it to be made

#include "TestSupport.h"
#include "PluginEditor.h"
#include "Update/UpdateCheck.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juce;
    vox::PresetManager::factoryOnly = true;     // the pictures show the plug-in as it comes, not this computer's presets
    vox::update::Checker::offline = true;       // and do not ask the website about updates

    const auto folder = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "snapshots");
    const double scale = argc > 2 ? juce::jlimit (0.5, 3.0, juce::String (argv[2]).getDoubleValue()) : 1.0;
    const juce::String only (argc > 3 ? argv[3] : "");
    folder.createDirectory();

    if (const auto* screen = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        std::printf ("screen: usable %s, whole %s, scale %.2f\n", screen->userBounds.toString().toRawUTF8(),
                     screen->logicalBounds.toString().toRawUTF8(), screen->scale);

    test::Host host (48000.0, 512);
    const auto voice = test::singer (48000.0, 6.0);
    size_t played = 0;

    auto* editor = dynamic_cast<VoxShimmerEditor*> (host.processor.createEditorAndMakeActive());

    if (editor == nullptr)
    {
        std::printf ("no editor\n");
        return 1;
    }

    std::printf ("the editor opened at %d x %d\n", editor->getWidth(), editor->getHeight());
    editor->setSize (juce::roundToInt (1280.0 * scale), juce::roundToInt (820.0 * scale));
    editor->setVisible (true);          // (a host does this; without it nothing in the editor counts as showing)

    // audio runs, and the editor's clock ticks, as they would in a host
    const auto run = [&] (int ticks)
    {
        for (int i = 0; i < ticks; ++i)
        {
            test::Stereo slice (1600);

            for (size_t n = 0; n < slice.size(); ++n)
            {
                slice.left[n] = voice.left[(played + n) % voice.size()];
                slice.right[n] = voice.right[(played + n) % voice.size()];
            }

            played += slice.size();
            host.run (slice);
            editor->refreshNow();
        }
    };

    int written = 0;

    const auto shoot = [&] (const juce::String& name)
    {
        if (only.isNotEmpty() && ! name.contains (only))
            return;

        run (40);
        const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
        const auto file = folder.getChildFile (name + ".png");
        file.deleteFile();
        juce::FileOutputStream out (file);

        if (out.openedOk() && juce::PNGImageFormat().writeImageToStream (image, out))
        {
            ++written;
            std::printf ("wrote %s (%d x %d)\n", file.getFullPathName().toRawUTF8(), image.getWidth(), image.getHeight());
        }
        else
        {
            std::printf ("could not write %s\n", file.getFullPathName().toRawUTF8());
        }
    };

    run (60);

    static const char* const pages[] { "shimmer", "spectral", "cloud", "reverse", "granular", "mod", "space", "tone", "evolve", "routing" };

    // ---- a lively state: several engines on, so every page has something to show
    for (const char* id : { "cl_on", "gr_on", "rv_on", "sp_on", "ev_on" })
        host.set (id, 1.0f);

    host.set ("mod_lfo1_width", 40.0f);
    host.set ("mod_env_shimmer", 30.0f);
    host.set ("mod_lfo2_cutoff", -25.0f);
    host.set ("eq2_gain", -4.0f);
    host.set ("eq4_gain", 5.0f);
    host.set ("ev_shimmer", 60.0f);
    host.set ("ev_width", 40.0f);
    host.set ("ev_sync", 0.0f);
    host.set ("ev_time", 6.0f);

    for (int i = 0; i < 10; ++i)
    {
        editor->showPanel (i);
        editor->showView (i % 4);
        shoot (juce::String ("page-") + juce::String (i + 1).paddedLeft ('0', 2) + "-" + pages[i]);
    }

    // ---- freeze and morph lit
    editor->showPanel (0);
    editor->showView (0);
    host.set ("freeze", 1.0f);
    host.set ("morph_on", 1.0f);
    host.set ("morph_x", 72.0f);
    host.set ("morph_y", 64.0f);
    shoot ("state-freeze-morph");
    host.set ("freeze", 0.0f);
    host.set ("morph_on", 0.0f);

    editor->showPresets (true);
    shoot ("presets");
    editor->showPresets (false);

    // ---- the notice of a newer version on the website
    editor->showUpdateNotice ("1.1.0");
    shoot ("update-notice");
    editor->showUpdateNotice ({});

    delete editor;
    std::printf ("%d pictures\n", written);
    return written > 0 ? 0 : 1;
}
