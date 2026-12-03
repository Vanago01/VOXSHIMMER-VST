#pragma once

#include "PluginProcessor.h"
#include "UI/Theme.h"

/** The interface of VOXSHIMMER.

    A white instrument, rendered in Blender, with windows onto deep space: a preset window
    in the top bar, the large display with the mix controls to its left and the MORPH pad to
    its right, the row of ten main controls, and ten tabs that each open a detailed page.

    Everything is laid out for 1280 x 820 and scaled as a whole when the window is resized. */
class VoxShimmerEditor : public juce::AudioProcessorEditor,
                         private juce::Timer
{
public:
    explicit VoxShimmerEditor (VoxShimmerProcessor&);
    ~VoxShimmerEditor() override;

    void resized() override;
    void paint (juce::Graphics&) override;
    bool keyPressed (const juce::KeyPress&) override;

    // ---- for the snapshot tool and for tests ----------------------------------------------
    /** One step of the editor's clock: meters, displays and everything that follows the engine. */
    void refreshNow();
    /** Page 0 .. 9 of the detail card. */
    void showPanel (int index);
    /** The view of the large display, 0 .. 3. */
    void showView (int index);
    void showPresets (bool shouldShow);
    /** The notice of a newer version, as if the website had this one (empty: as it really is). */
    void showUpdateNotice (const juce::String& version);

private:
    void timerCallback() override;
    void applyScale (double newScale);

    class Canvas;

    VoxShimmerProcessor& processor;
    vox::ui::AssetLifetime assets;
    vox::ui::VoxLookAndFeel lnf;
    std::unique_ptr<Canvas> canvas;
    juce::TooltipWindow tooltips { this, 650 };
    bool opening = true;                // sizes set while the editor is being built are not the user's choice
    bool chosenFromMenu = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoxShimmerEditor)
};
