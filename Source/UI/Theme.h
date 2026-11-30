#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

/** VOXSHIMMER's visual language, shared with DLAY: a white instrument with windows onto
    deep space.

    The body is rendered in Blender (Assets/Blender) - lacquered cards, dials with anodised
    skirts, dark glass in a rim - and everything that moves is drawn on top of it here.
    Screens are near-black with a magenta and violet haze and a few stars. One accent runs
    through all of it, and across the instrument from left to right: pink, magenta, purple,
    and at the far end the ice blue of FREEZE. */
namespace vox::ui
{

namespace col
{
    // ---- the body: light, cool, almost white ----------------------------------------
    inline const juce::Colour page        { 0xffe9e9f0 };
    inline const juce::Colour card        { 0xfffafafd };
    inline const juce::Colour cardLow     { 0xffefeff5 };       // fields and switch tracks
    inline const juce::Colour line        { 0xffdddde7 };       // hairlines
    inline const juce::Colour track       { 0xffd6d6e1 };       // empty dial arcs and meters
    inline const juce::Colour ink         { 0xff15131c };       // text
    inline const juce::Colour inkDim      { 0xff5c596a };
    inline const juce::Colour inkFaint    { 0xff9593a4 };
    inline const juce::Colour dark        { 0xff1b1924 };       // pressed keys

    // ---- the screens: deep space ------------------------------------------------------
    inline const juce::Colour space       { 0xff07050c };
    inline const juce::Colour spaceHi     { 0xff16121f };
    inline const juce::Colour haze        { 0xff4c1d38 };
    inline const juce::Colour hazeViolet  { 0xff2a1758 };
    inline const juce::Colour star        { 0xfff6f3ff };
    inline const juce::Colour starDim     { 0xffaaa5bb };
    inline const juce::Colour starFaint   { 0xff6f6a80 };

    // ---- the accent ---------------------------------------------------------------------
    inline const juce::Colour pink        { 0xffff5fa8 };
    inline const juce::Colour magenta     { 0xffe662c7 };
    inline const juce::Colour purple      { 0xffb068f8 };
    inline const juce::Colour violet      { 0xff7a3ff2 };       // the accent where it has to read as text on white
    inline const juce::Colour ice         { 0xff8fd8ff };       // FREEZE
    inline const juce::Colour iceDeep     { 0xff4aa8f0 };
    inline const juce::Colour hot         { 0xffff3d6e };       // clipping, errors

    /** The accent at a place across the instrument: 0 = far left (pink), 1 = far right (ice). */
    juce::Colour spectrum (float position);
}

enum class FontKind { medium, semiBold, bold, heavy, mono };

/** Embedded typefaces: Geist for everything you read, Geist Mono for labels and numbers.
    Sizes are em sizes in design pixels. */
juce::Font font (FontKind kind, float px, float tracking = 0.0f);

inline juce::Font labelFont (float px = 13.0f)         { return font (FontKind::semiBold, px, 0.01f); }
inline juce::Font monoFont (float px = 12.0f)          { return font (FontKind::mono, px, 0.0f); }
inline juce::Font capsFont (float px = 10.5f)          { return font (FontKind::mono, px, 0.1f); }

float textWidth (const juce::Font& f, const juce::String& text);

/** The pictures rendered in Blender, decoded once and shared by every open editor. */
struct Art
{
    juce::Image faceplate, knobM, knobS, freezeOff, freezeOn, puck, glassMain, glassMorph, glassPreset, nebula;
};

const Art& art();

/** Keeps the typefaces and the art loaded. The editor owns one for its lifetime. */
class AssetLifetime
{
public:
    AssetLifetime();
    ~AssetLifetime();

private:
    struct Holder;
    std::unique_ptr<Holder> holder;
};

// ---- drawing helpers ----------------------------------------------------------------------
juce::ColourGradient accentGradient (juce::Point<float> from, juce::Point<float> to, float alpha = 1.0f);
juce::ColourGradient accentGradient (juce::Rectangle<float> across, float alpha = 1.0f);

/** A module card drawn in code (the preset browser and other things that float above the faceplate). */
void drawCard (juce::Graphics&, juce::Rectangle<float> bounds, float corner = 18.0f, bool withShadow = true);

/** Section legend: a coloured index and the name in spaced capitals, e.g. "01  SHIMMER". */
void drawSectionHeader (juce::Graphics&, juce::Rectangle<float> bounds, const juce::String& index, const juce::String& title);

/** Indicator dot with a soft halo. brightness 0..1. */
void drawLed (juce::Graphics&, juce::Point<float> centre, float radius, juce::Colour colour, float brightness);

/** A window onto space, drawn in code: dark glass with a magenta and violet haze. */
void drawScreen (juce::Graphics&, juce::Rectangle<float> bounds, float corner = 10.0f, float haze = 1.0f);

/** Scatters a repeatable field of faint stars over an area. */
void drawStars (juce::Graphics&, juce::Rectangle<float> bounds, juce::uint32 seed, int count, float brightness = 1.0f);

/** Text on a screen, with a faint halo. */
void drawGlowText (juce::Graphics&, const juce::String& text, juce::Rectangle<float> bounds,
                   juce::Justification justification, const juce::Font& f, juce::Colour colour);

/** Text filled with the accent gradient. */
void drawAccentText (juce::Graphics&, const juce::String& text, juce::Rectangle<float> bounds,
                     juce::Justification justification, const juce::Font& f);

/** A recessed field on a card (value boxes, text fields, switch tracks). */
void drawField (juce::Graphics&, juce::Rectangle<float> bounds, float corner);

/** Text printed on the body: ink with the faintest light edge below it, like a silk screen. */
void drawPrinted (juce::Graphics&, const juce::String& text, juce::Rectangle<float> bounds,
                  juce::Justification justification, const juce::Font& f, juce::Colour colour);

/** Angles of the dials: 270 degrees, from seven to five o'clock. */
constexpr float kArcStart = -2.35619449f, kArcEnd = 2.35619449f;

inline float arcAngle (float proportion)        { return kArcStart + juce::jlimit (0.0f, 1.0f, proportion) * (kArcEnd - kArcStart); }

/** An arc around a dial between two proportions (0..1), as light: a soft halo and a bright core. */
void drawLitArc (juce::Graphics&, juce::Point<float> centre, float radius, float thickness,
                 float from, float to, juce::Colour start, juce::Colour end, float glow);

/** The pointer of a dial: a dot pressed into the cap. */
void drawPointer (juce::Graphics&, juce::Point<float> centre, float radius, float proportion, float alpha = 1.0f);

/** A picture centred on a point, drawn at a size in logical pixels (the art is rendered at twice that). */
void drawSprite (juce::Graphics&, const juce::Image&, juce::Point<float> centre, float size, float alpha = 1.0f);

/** For a component that fills a pane of glass in the faceplate: paints the rendered rim back
    under its corners (the pane's corners are round, the component's are not) and limits
    everything drawn afterwards to the pane. The component's parent must be the faceplate. */
void clipToGlass (juce::Graphics&, const juce::Component& pane, float corner);

// ---- look and feel ------------------------------------------------------------------------
class VoxLookAndFeel : public juce::LookAndFeel_V4
{
public:
    VoxLookAndFeel();

    float uiScale = 1.0f;

    void drawPopupMenuBackground (juce::Graphics&, int width, int height) override;
    void drawPopupMenuItem (juce::Graphics&, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                            bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& text,
                            const juce::String& shortcutKeyText, const juce::Drawable* icon,
                            const juce::Colour* textColour) override;
    juce::Font getPopupMenuFont() override;
    void drawPopupMenuSectionHeader (juce::Graphics&, const juce::Rectangle<int>& area, const juce::String& sectionName) override;
    void getIdealPopupMenuItemSize (const juce::String& text, bool isSeparator, int standardMenuItemHeight,
                                    int& idealWidth, int& idealHeight) override;

    juce::Rectangle<int> getTooltipBounds (const juce::String& tipText, juce::Point<int> screenPos,
                                           juce::Rectangle<int> parentArea) override;
    void drawTooltip (juce::Graphics&, const juce::String& text, int width, int height) override;

    void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int x, int y, int width, int height, bool isScrollbarVertical,
                        int thumbStartPosition, int thumbSize, bool isMouseOver, bool isMouseDown) override;

    void fillTextEditorBackground (juce::Graphics&, int width, int height, juce::TextEditor&) override;
    void drawTextEditorOutline (juce::Graphics&, int width, int height, juce::TextEditor&) override;

    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& backgroundColour,
                               bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;

    void drawCornerResizer (juce::Graphics&, int w, int h, bool isMouseOver, bool isMouseDragging) override;

private:
    juce::TextLayout layoutTooltip (const juce::String& text) const;
};

} // namespace vox::ui
