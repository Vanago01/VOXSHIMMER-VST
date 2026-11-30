#pragma once

#include <juce_dsp/juce_dsp.h>
#include "Widgets.h"

namespace vox::ui
{

/** The large window in the middle of the instrument. Four views of the same sound:

    NEBULA    the wet signal as light: its spectrum rising like an aurora over the sky behind
              the glass, the voice as a fine line through it, and anything FREEZE holds in ice blue
    WAVE      the incoming voice above, the tail it leaves below, the last seconds scrolling by
    SPECTRUM  voice against effect on a frequency axis
    STEREO    where the sound sits between the speakers, and how well it survives mono */
class Display : public juce::Component
{
public:
    enum View { nebula, wave, spectrum, stereo, kNumViews };

    explicit Display (Shared&);

    void setView (int v);
    int getView() const noexcept        { return view; }

    /** Thirty times a second: takes in what the engine reports and repaints. */
    void tick();

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    static constexpr int kFftOrder = 11, kFftSize = 1 << kFftOrder, kBands = 96, kHistory = 240, kDots = 512, kSparks = 70;

    struct Spark { float x, y, speed, phase, size; };

    void drawSky (juce::Graphics&, juce::Rectangle<float>);
    void drawNebula (juce::Graphics&, juce::Rectangle<float>);
    void drawWave (juce::Graphics&, juce::Rectangle<float>);
    void drawSpectrum (juce::Graphics&, juce::Rectangle<float>);
    void drawStereo (juce::Graphics&, juce::Rectangle<float>);
    void drawHeader (juce::Graphics&, juce::Rectangle<float>);
    juce::Path bandCurve (const float* values, juce::Rectangle<float> area, float gain, bool closed) const;
    juce::Rectangle<float> tabArea (int index) const;

    Shared& shared;
    VoxShimmerProcessor& proc;
    int view = nebula, hoverTab = -1;

    juce::dsp::FFT fft { kFftOrder };
    std::array<float, kFftSize * 2> work {};
    std::array<float, kFftSize> window {};
    std::array<float, kBands> inBands {}, wetBands {}, frozenBands {};
    std::array<float, kHistory> inHistory {}, wetHistory {};
    std::array<juce::Point<float>, kDots> dots {};
    std::array<Spark, kSparks> sparks {};
    int historyPos = 0, lastScopePos = 0, quietTicks = 0;
    juce::uint32 lastHeartbeat = 0;
    float wetLevel = 0.0f, inLevel = 0.0f, frozenGate = 0.0f, correlation = 1.0f, drift = 0.0f, shimmerNow = 0.0f, tank = 0.0f;
    bool alive = false;
};

} // namespace vox::ui
