#pragma once

#include "Widgets.h"

namespace vox::ui
{

/** One page of the detail card at the bottom of the instrument. The card is 1252 x 246
    and never changes size, so a page places its controls once, in its constructor. */
class Panel : public juce::Component
{
public:
    static constexpr int kPanelWidth = 1252, kPanelHeight = 246, kNumPanels = 10;

    Panel (Shared&, const juce::String& index, const juce::String& title);

    /** Thirty times a second while the page is showing: for the live pictures. */
    virtual void tick() {}

    void paint (juce::Graphics&) override;

protected:
    /** What the page draws on its screens and around its controls. */
    virtual void paintPanel (juce::Graphics&) {}

    Knob& knob (int param, const juce::String& label, float x, float y, Knob::Style style = Knob::Style::medium);
    ValueBox& box (int param, const juce::String& label, juce::Rectangle<int> area);
    Key& key (int param, const juce::String& text, juce::Rectangle<int> area, juce::Colour lit = col::magenta);
    Chooser& chooser (int param, const juce::String& label, juce::Rectangle<int> area);
    juce::TextButton& button (const juce::String& text, juce::Rectangle<int> area, std::function<void()> onClick);
    void caption (const juce::String& text, juce::Rectangle<int> area, juce::Justification = juce::Justification::centredLeft);

    /** The value a parameter has right now, after MORPH, EVOLVE and modulation (real units). */
    float sounding (int param) const;

    Shared& shared;
    VoxShimmerProcessor& proc;

private:
    struct Caption
    {
        juce::String text;
        juce::Rectangle<int> area;
        juce::Justification justification;
    };

    juce::String index, title;
    juce::OwnedArray<juce::Component> parts;
    std::vector<Caption> captions;
};

/** The names on the ten tabs. */
const juce::StringArray& panelNames();

/** Page 0 .. 9: the eight engines, EVOLVE and ROUTING. */
std::unique_ptr<Panel> makePanel (int index, Shared&);

} // namespace vox::ui
