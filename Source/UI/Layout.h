#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

/** Where everything on the faceplate sits, in logical pixels.

    The same numbers as Assets/Blender/layout.py: the faceplate is rendered from those, the
    controls are placed from these. Change one, change the other, and render again. */
namespace vox::ui::layout
{

constexpr int kWidth = 1280, kHeight = 820;

inline const juce::Rectangle<int> leftCard   { 14, 68, 232, 258 };
inline const juce::Rectangle<int> screen     { 258, 68, 764, 258 };      // outer edge of the display rim
constexpr int kScreenRim = 10;
inline const juce::Rectangle<int> rightCard  { 1034, 68, 232, 258 };
inline const juce::Rectangle<int> mainCard   { 14, 338, 1252, 164 };
inline const juce::Rectangle<int> detailCard { 14, 560, 1252, 246 };
inline const juce::Rectangle<int> preset     { 430, 10, 420, 40 };
constexpr int kPresetRim = 4;
inline const juce::Rectangle<int> morph      { 1050, 100, 200, 124 };
constexpr int kMorphRim = 6;

inline const juce::Rectangle<int> tabRow     { 14, 510, 1252, 42 };

// ---- the ten main controls
constexpr int kMainY = 404, kMainCount = 10, kFreezeIndex = 8;
constexpr float kMainKnobR = 33.0f, kMainRingOut = 50.0f, kMainRingIn = 38.0f, kFreezeR = 30.0f;

inline float mainX (int i)      { return (float) mainCard.getX() + (float) mainCard.getWidth() / (float) kMainCount * ((float) i + 0.5f); }

// ---- dials that are part of the faceplate: centre x, centre y, radius
struct Dial { float x, y, r; };

inline constexpr Dial leftDials[] { { 62.0f, 152.0f, 20.0f },      // INPUT
                                    { 130.0f, 148.0f, 27.0f },     // MIX
                                    { 198.0f, 152.0f, 20.0f },     // OUTPUT
                                    { 84.0f, 254.0f, 20.0f },      // DRY
                                    { 176.0f, 254.0f, 20.0f } };   // WET

inline constexpr Dial padDial { 1078.0f, 262.0f, 20.0f };          // VOCAL TO PAD

// ---- dials the panels place themselves
constexpr float kSpriteKnobM = 20.0f, kSpriteKnobS = 15.0f;
constexpr int kSpriteCanvasM = 60, kSpriteCanvasS = 46, kFreezeCanvas = 96, kPuckCanvas = 40;

inline juce::Rectangle<int> glassOf (juce::Rectangle<int> window, int rim)   { return window.reduced (rim); }

} // namespace vox::ui::layout
