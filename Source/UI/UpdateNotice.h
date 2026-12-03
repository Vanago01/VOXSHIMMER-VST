#pragma once

#include "Theme.h"

namespace vox::ui
{

/** "A new VOXSHIMMER is out": a card that comes down over the top of the display when the
    website has a newer version, with two choices: LATER and UPDATE. */
class UpdateNotice : public juce::Component
{
public:
    UpdateNotice();
    ~UpdateNotice() override;

    std::function<void()> onLater, onUpdate;

    /** Shows the notice for a version (it slides in the first time), or keeps showing it. */
    void show (const juce::String& newerVersion, const juce::String& runningVersion);
    void hide();

    const juce::String& version() const         { return newer; }

    /** One step of the editor's clock: the slide in. */
    void tick();

    /** The card: the component around it leaves room for its shadow. */
    juce::Rectangle<float> card() const;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool hitTest (int x, int y) override;

    static constexpr int kCardWidth = 600, kCardHeight = 104, kMargin = 30;
    static constexpr int kWidth = kCardWidth + 2 * kMargin, kHeight = kCardHeight + 2 * kMargin;

private:
    class GoButton;

    juce::String newer, running;
    juce::TextButton laterButton { "LATER" };
    std::unique_ptr<juce::Button> updateButton;
    float appear = 1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UpdateNotice)
};

} // namespace vox::ui
