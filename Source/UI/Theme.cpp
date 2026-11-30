#include "Theme.h"
#include "VoxAssets.h"

namespace vox::ui
{

// =======================================================================================
//  shared assets
// =======================================================================================
namespace
{
    struct SharedAssets
    {
        juce::Typeface::Ptr medium, semiBold, bold, heavy, mono;
        Art art;

        SharedAssets()
        {
            medium   = juce::Typeface::createSystemTypefaceFor (VoxAssets::GeistMedium_ttf,     (size_t) VoxAssets::GeistMedium_ttfSize);
            semiBold = juce::Typeface::createSystemTypefaceFor (VoxAssets::GeistSemiBold_ttf,   (size_t) VoxAssets::GeistSemiBold_ttfSize);
            bold     = juce::Typeface::createSystemTypefaceFor (VoxAssets::GeistBold_ttf,       (size_t) VoxAssets::GeistBold_ttfSize);
            heavy    = juce::Typeface::createSystemTypefaceFor (VoxAssets::GeistExtraBold_ttf,  (size_t) VoxAssets::GeistExtraBold_ttfSize);
            mono     = juce::Typeface::createSystemTypefaceFor (VoxAssets::GeistMonoMedium_ttf, (size_t) VoxAssets::GeistMonoMedium_ttfSize);

            const auto load = [] (const char* data, int size) { return juce::ImageFileFormat::loadFrom (data, (size_t) size); };

            art.faceplate   = load (VoxAssets::faceplate_jpg,    VoxAssets::faceplate_jpgSize);
            art.knobM       = load (VoxAssets::knob_m_png,       VoxAssets::knob_m_pngSize);
            art.knobS       = load (VoxAssets::knob_s_png,       VoxAssets::knob_s_pngSize);
            art.freezeOff   = load (VoxAssets::freeze_off_png,   VoxAssets::freeze_off_pngSize);
            art.freezeOn    = load (VoxAssets::freeze_on_png,    VoxAssets::freeze_on_pngSize);
            art.puck        = load (VoxAssets::puck_png,         VoxAssets::puck_pngSize);
            art.glassMain   = load (VoxAssets::glass_main_png,   VoxAssets::glass_main_pngSize);
            art.glassMorph  = load (VoxAssets::glass_morph_png,  VoxAssets::glass_morph_pngSize);
            art.glassPreset = load (VoxAssets::glass_preset_png, VoxAssets::glass_preset_pngSize);
            art.nebula      = load (VoxAssets::nebula_jpg,       VoxAssets::nebula_jpgSize);
        }
    };

    using Assets = juce::SharedResourcePointer<SharedAssets>;

    constexpr float kPiF = juce::MathConstants<float>::pi;
}

juce::Font font (FontKind kind, float px, float tracking)
{
    Assets assets;
    juce::Typeface::Ptr tf = assets->medium;

    switch (kind)
    {
        case FontKind::semiBold: tf = assets->semiBold; break;
        case FontKind::bold:     tf = assets->bold;     break;
        case FontKind::heavy:    tf = assets->heavy;    break;
        case FontKind::mono:     tf = assets->mono;     break;
        case FontKind::medium:
        default:                 break;
    }

    return juce::Font (juce::FontOptions (tf).withPointHeight (px).withKerningFactor (tracking));
}

float textWidth (const juce::Font& f, const juce::String& text)
{
    return juce::GlyphArrangement::getStringWidth (f, text);
}

const Art& art()
{
    Assets assets;
    return assets->art;
}

struct AssetLifetime::Holder
{
    Assets assets;
};

AssetLifetime::AssetLifetime() : holder (std::make_unique<Holder>()) {}
AssetLifetime::~AssetLifetime() = default;

// =======================================================================================
//  colour
// =======================================================================================
juce::Colour col::spectrum (float position)
{
    const float t = juce::jlimit (0.0f, 1.0f, position);
    const juce::Colour last (0xff6fb6ff);

    if (t < 0.34f)  return pink.interpolatedWith (magenta, t / 0.34f);
    if (t < 0.66f)  return magenta.interpolatedWith (purple, (t - 0.34f) / 0.32f);
    return purple.interpolatedWith (last, (t - 0.66f) / 0.34f);
}

juce::ColourGradient accentGradient (juce::Point<float> from, juce::Point<float> to, float alpha)
{
    juce::ColourGradient grad (col::pink.withAlpha (alpha), from.x, from.y, col::purple.withAlpha (alpha), to.x, to.y, false);
    grad.addColour (0.5, col::magenta.withAlpha (alpha));
    return grad;
}

juce::ColourGradient accentGradient (juce::Rectangle<float> across, float alpha)
{
    return accentGradient ({ across.getX(), across.getCentreY() }, { across.getRight(), across.getCentreY() }, alpha);
}

// =======================================================================================
//  drawing helpers
// =======================================================================================
namespace
{
    /** The shadow a rounded rectangle would cast if it were blurred by `reach` and moved down
        by `drop`, drawn as concentric outlines whose opacity follows the blur's falloff. */
    void softShadow (juce::Graphics& g, juce::Rectangle<float> b, float corner, float drop, float reach,
                     juce::Colour colour, float strength)
    {
        const auto cast = b.translated (0.0f, drop);
        constexpr float step = 0.8f, width = 1.15f;
        const float gain = strength * step / width;

        for (float x = reach; x >= -drop - 1.0f; x -= step)
        {
            const float t = juce::jlimit (0.0f, 1.0f, (reach - x) / (2.0f * reach));
            const float alpha = gain * t * t * (3.0f - 2.0f * t);

            if (alpha < 0.002f)
                continue;

            g.setColour (colour.withAlpha (alpha));
            g.drawRoundedRectangle (cast.expanded (x), juce::jmax (1.0f, corner + x), width);
        }
    }
}

void drawCard (juce::Graphics& g, juce::Rectangle<float> b, float corner, bool withShadow)
{
    juce::Path shape;
    shape.addRoundedRectangle (b, corner);

    if (withShadow)
    {
        softShadow (g, b, corner, 10.0f, 26.0f, juce::Colour (0xff3c3760), 0.20f);
        softShadow (g, b, corner, 1.0f, 4.0f, juce::Colour (0xff231f3a), 0.12f);
    }

    g.setGradientFill (juce::ColourGradient (juce::Colours::white, 0.0f, b.getY(), col::card, 0.0f, b.getY() + juce::jmin (120.0f, b.getHeight()), false));
    g.fillPath (shape);

    g.setColour (juce::Colours::white);
    g.drawRoundedRectangle (b.reduced (0.6f), corner - 0.6f, 1.0f);
    g.setColour (juce::Colour (0x12141020));
    g.drawRoundedRectangle (b, corner, 0.8f);
}

void drawSectionHeader (juce::Graphics& g, juce::Rectangle<float> b, const juce::String& index, const juce::String& title)
{
    const auto f = capsFont (10.5f);
    float x = b.getX();

    if (index.isNotEmpty())
    {
        const float iw = textWidth (f, index);
        drawAccentText (g, index, juce::Rectangle<float> (x, b.getY(), iw + 2.0f, b.getHeight()), juce::Justification::centredLeft, f);
        x += iw + 8.0f;
    }

    g.setFont (f);
    g.setColour (col::inkDim);
    g.drawText (title, juce::Rectangle<float> (x, b.getY(), b.getRight() - x, b.getHeight()), juce::Justification::centredLeft, false);
}

void drawLed (juce::Graphics& g, juce::Point<float> c, float r, juce::Colour colour, float brightness)
{
    brightness = juce::jlimit (0.0f, 1.0f, brightness);

    if (brightness > 0.02f)
    {
        const float halo = r * 3.0f;
        g.setGradientFill (juce::ColourGradient (colour.withAlpha (0.38f * brightness), c.x, c.y,
                                                 colour.withAlpha (0.0f), c.x + halo, c.y, true));
        g.fillEllipse (c.x - halo, c.y - halo, 2.0f * halo, 2.0f * halo);
    }

    g.setColour (col::track.interpolatedWith (colour, brightness));
    g.fillEllipse (c.x - r, c.y - r, 2.0f * r, 2.0f * r);

    if (brightness > 0.3f)
    {
        g.setColour (juce::Colours::white.withAlpha (0.55f * brightness));
        g.fillEllipse (c.x - r * 0.45f, c.y - r * 0.55f, r * 0.6f, r * 0.45f);
    }
}

void drawScreen (juce::Graphics& g, juce::Rectangle<float> b, float corner, float haze)
{
    juce::Path shape;
    shape.addRoundedRectangle (b, corner);

    // lip of the cut-out in the card
    g.setColour (juce::Colours::white.withAlpha (0.9f));
    g.drawRoundedRectangle (b.expanded (0.9f), corner + 0.9f, 1.4f);
    g.setColour (juce::Colour (0x22201c38));
    g.drawRoundedRectangle (b.expanded (1.8f), corner + 1.8f, 1.0f);

    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff0d0916), 0.0f, b.getY(), col::space, 0.0f, b.getBottom(), false));
    g.fillPath (shape);

    if (haze > 0.01f)
    {
        juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (shape);

        const float reach = juce::jmax (b.getWidth(), b.getHeight() * 1.6f);

        {
            const juce::Point<float> c (b.getX() + b.getWidth() * 0.42f, b.getY() - b.getHeight() * 0.35f);
            g.setGradientFill (juce::ColourGradient (col::haze.withAlpha (0.95f * haze), c.x, c.y,
                                                     col::haze.withAlpha (0.0f), c.x, c.y + reach * 0.78f, true));
            g.fillRect (b);
        }
        {
            const juce::Point<float> c (b.getRight() + b.getWidth() * 0.05f, b.getBottom() + b.getHeight() * 0.3f);
            g.setGradientFill (juce::ColourGradient (col::hazeViolet.withAlpha (0.85f * haze), c.x, c.y,
                                                     col::hazeViolet.withAlpha (0.0f), c.x - reach * 0.62f, c.y, true));
            g.fillRect (b);
        }

        // the glass: a little light caught along the upper edge
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.07f), 0.0f, b.getY(),
                                                 juce::Colours::transparentWhite, 0.0f, b.getY() + juce::jmin (26.0f, b.getHeight() * 0.4f), false));
        g.fillRect (b);
    }

    g.setColour (juce::Colours::white.withAlpha (0.09f));
    g.drawRoundedRectangle (b.reduced (0.6f), corner - 0.6f, 1.0f);
}

void drawStars (juce::Graphics& g, juce::Rectangle<float> b, juce::uint32 seed, int count, float brightness)
{
    juce::Random random ((juce::int64) seed);

    for (int i = 0; i < count; ++i)
    {
        const float x = b.getX() + random.nextFloat() * b.getWidth();
        const float y = b.getY() + random.nextFloat() * b.getHeight();
        const float depth = random.nextFloat();
        const float size = 0.45f + 1.0f * depth * depth;
        const float alpha = (0.10f + 0.6f * depth * depth) * brightness;

        if ((i % 11) == 0)
        {
            const auto tint = (i % 22) == 0 ? col::pink : col::purple;
            const float halo = 3.0f + 4.0f * depth;
            g.setGradientFill (juce::ColourGradient (tint.withAlpha (0.30f * brightness), x, y, tint.withAlpha (0.0f), x + halo, y, true));
            g.fillEllipse (x - halo, y - halo, 2.0f * halo, 2.0f * halo);
        }

        g.setColour (col::star.withAlpha (juce::jlimit (0.0f, 1.0f, alpha)));
        g.fillEllipse (x - size, y - size, 2.0f * size, 2.0f * size);
    }
}

void drawGlowText (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> b,
                   juce::Justification just, const juce::Font& f, juce::Colour colour)
{
    g.setFont (f);
    g.setColour (colour.withAlpha (0.14f));
    g.drawText (text, b.translated (0.0f, 1.0f), just, false);
    g.drawText (text, b.translated (1.0f, 0.0f), just, false);
    g.drawText (text, b.translated (-1.0f, 0.0f), just, false);
    g.setColour (colour);
    g.drawText (text, b, just, false);
}

void drawAccentText (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> b,
                     juce::Justification just, const juce::Font& f)
{
    const float w = juce::jmin (b.getWidth(), textWidth (f, text));
    float x = b.getX();

    if (just.testFlags (juce::Justification::horizontallyCentred))  x = b.getCentreX() - 0.5f * w;
    else if (just.testFlags (juce::Justification::right))           x = b.getRight() - w;

    g.setFont (f);
    g.setGradientFill (accentGradient ({ x, b.getCentreY() }, { x + juce::jmax (1.0f, w), b.getCentreY() }));
    g.drawText (text, b, just, false);
}

void drawField (juce::Graphics& g, juce::Rectangle<float> b, float corner)
{
    g.setColour (col::cardLow);
    g.fillRoundedRectangle (b, corner);

    {
        juce::Graphics::ScopedSaveState state (g);
        juce::Path clip;
        clip.addRoundedRectangle (b, corner);
        g.reduceClipRegion (clip);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0x16201c38), 0.0f, b.getY(), juce::Colours::transparentBlack, 0.0f, b.getY() + 5.0f, false));
        g.fillRect (b.withHeight (6.0f));
    }

    g.setColour (col::line);
    g.drawRoundedRectangle (b.reduced (0.5f), corner - 0.5f, 1.0f);
}

void drawPrinted (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> b,
                  juce::Justification just, const juce::Font& f, juce::Colour colour)
{
    g.setFont (f);
    g.setColour (juce::Colours::white.withAlpha (0.8f));
    g.drawText (text, b.translated (0.0f, 0.8f), just, false);
    g.setColour (colour);
    g.drawText (text, b, just, false);
}

void drawLitArc (juce::Graphics& g, juce::Point<float> c, float radius, float thickness,
                 float from, float to, juce::Colour start, juce::Colour end, float glow)
{
    const float a0 = arcAngle (juce::jmin (from, to)), a1 = arcAngle (juce::jmax (from, to));

    if (a1 - a0 < 0.004f)
        return;

    juce::Path arc;
    arc.addCentredArc (c.x, c.y, radius, radius, 0.0f, a0, a1, true);

    const juce::ColourGradient grad (start, c.x - radius, c.y, end, c.x + radius, c.y, false);
    const auto stroke = [&] (float width, float alpha)
    {
        auto gr = grad;
        gr.multiplyOpacity (alpha);
        g.setGradientFill (gr);
        g.strokePath (arc, juce::PathStrokeType (width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };

    if (glow > 0.01f)
    {
        stroke (thickness + 9.0f, 0.10f * glow);
        stroke (thickness + 4.5f, 0.22f * glow);
    }

    stroke (thickness, 1.0f);

    // the hot core of the light
    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.strokePath (arc, juce::PathStrokeType (juce::jmax (0.8f, thickness * 0.28f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void drawPointer (juce::Graphics& g, juce::Point<float> c, float radius, float proportion, float alpha)
{
    const float angle = arcAngle (proportion);
    const float sx = std::sin (angle), cy = -std::cos (angle);
    const float rd = juce::jmax (1.6f, radius * 0.085f);
    const juce::Point<float> p (c.x + sx * radius * 0.60f, c.y + cy * radius * 0.60f);

    // pressed into the cap: lit from the upper left, so the lower right edge catches light
    g.setColour (juce::Colours::white.withAlpha (0.9f * alpha));
    g.fillEllipse (p.x - rd + 0.7f, p.y - rd + 0.8f, 2.0f * rd, 2.0f * rd);
    g.setColour (col::ink.withAlpha (alpha));
    g.fillEllipse (p.x - rd, p.y - rd, 2.0f * rd, 2.0f * rd);
}

void drawSprite (juce::Graphics& g, const juce::Image& image, juce::Point<float> c, float size, float alpha)
{
    if (! image.isValid())
        return;

    juce::Graphics::ScopedSaveState state (g);
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.setOpacity (alpha);
    g.drawImage (image, juce::Rectangle<float> (c.x - size * 0.5f, c.y - size * 0.5f, size, size));
}

void clipToGlass (juce::Graphics& g, const juce::Component& pane, float corner)
{
    const auto b = pane.getLocalBounds().toFloat();

    if (const auto& plate = art().faceplate; plate.isValid())
    {
        juce::Path corners;
        corners.addRectangle (b.getX(), b.getY(), corner, corner);
        corners.addRectangle (b.getRight() - corner, b.getY(), corner, corner);
        corners.addRectangle (b.getX(), b.getBottom() - corner, corner, corner);
        corners.addRectangle (b.getRight() - corner, b.getBottom() - corner, corner, corner);

        juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (corners);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (plate, juce::Rectangle<float> ((float) -pane.getX(), (float) -pane.getY(), 1280.0f, 820.0f));
    }

    juce::Path glass;
    glass.addRoundedRectangle (b, corner);
    g.reduceClipRegion (glass);
}

// =======================================================================================
//  look and feel
// =======================================================================================
VoxLookAndFeel::VoxLookAndFeel()
{
    setColour (juce::PopupMenu::backgroundColourId, juce::Colours::white);
    setColour (juce::PopupMenu::textColourId, col::ink);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, col::cardLow);
    setColour (juce::PopupMenu::highlightedTextColourId, col::ink);
    setColour (juce::PopupMenu::headerTextColourId, col::inkFaint);

    setColour (juce::TextEditor::backgroundColourId, col::cardLow);
    setColour (juce::TextEditor::textColourId, col::ink);
    setColour (juce::TextEditor::highlightColourId, col::purple.withAlpha (0.28f));
    setColour (juce::TextEditor::highlightedTextColourId, col::ink);
    setColour (juce::TextEditor::outlineColourId, col::line);
    setColour (juce::TextEditor::focusedOutlineColourId, col::violet);
    setColour (juce::CaretComponent::caretColourId, col::violet);

    setColour (juce::TextButton::buttonColourId, juce::Colours::white);
    setColour (juce::TextButton::buttonOnColourId, col::dark);
    setColour (juce::TextButton::textColourOffId, col::ink);
    setColour (juce::TextButton::textColourOnId, juce::Colours::white);

    setColour (juce::ScrollBar::thumbColourId, col::track);
    setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::TooltipWindow::backgroundColourId, col::dark);
    setColour (juce::TooltipWindow::textColourId, col::star);
    setColour (juce::Label::textColourId, col::ink);
}

juce::Font VoxLookAndFeel::getPopupMenuFont()
{
    return font (FontKind::medium, 14.0f * uiScale, 0.0f);
}

void VoxLookAndFeel::getIdealPopupMenuItemSize (const juce::String& text, bool isSeparator, int,
                                                int& idealWidth, int& idealHeight)
{
    if (isSeparator)
    {
        idealWidth = 50;
        idealHeight = juce::roundToInt (11.0f * uiScale);
        return;
    }

    const auto f = getPopupMenuFont();
    idealHeight = juce::roundToInt (30.0f * uiScale);
    idealWidth  = juce::roundToInt (textWidth (f, text) + 70.0f * uiScale);
}

void VoxLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int width, int height)
{
    g.fillAll (juce::Colours::white);
    g.setColour (col::line);
    g.drawRect (0, 0, width, height, 1);
    g.setGradientFill (accentGradient (juce::Rectangle<float> (0.0f, 0.0f, (float) width, 2.0f)));
    g.fillRect (0, 0, width, juce::jmax (2, juce::roundToInt (2.5f * uiScale)));
}

void VoxLookAndFeel::drawPopupMenuSectionHeader (juce::Graphics& g, const juce::Rectangle<int>& area, const juce::String& sectionName)
{
    g.setFont (capsFont (10.5f * uiScale));
    g.setColour (col::inkFaint);
    g.drawText (sectionName.toUpperCase(), area.reduced (juce::roundToInt (14.0f * uiScale), 0), juce::Justification::centredLeft, true);
}

void VoxLookAndFeel::drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                                        bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& text,
                                        const juce::String& shortcutKeyText, const juce::Drawable*, const juce::Colour*)
{
    if (isSeparator)
    {
        g.setColour (col::line);
        g.fillRect (area.reduced (juce::roundToInt (12.0f * uiScale), 0).withSizeKeepingCentre (area.getWidth() - 24, 1));
        return;
    }

    auto r = area.toFloat();
    const bool lit = isHighlighted && isActive;

    if (lit)
    {
        g.setColour (col::cardLow);
        g.fillRoundedRectangle (r.reduced (5.0f * uiScale, 1.5f * uiScale), 7.0f * uiScale);
    }

    const float pad = 14.0f * uiScale;

    if (isTicked)
    {
        const float rd = 4.0f * uiScale;
        const juce::Point<float> c (r.getX() + pad + rd, r.getCentreY());
        g.setGradientFill (accentGradient ({ c.x - rd, c.y }, { c.x + rd, c.y }));
        g.fillEllipse (c.x - rd, c.y - rd, 2.0f * rd, 2.0f * rd);
    }

    g.setFont (isTicked ? font (FontKind::semiBold, 14.0f * uiScale, 0.0f) : getPopupMenuFont());
    g.setColour (isActive ? col::ink : col::inkFaint);
    g.drawText (text, r.withTrimmedLeft (pad + 18.0f * uiScale).withTrimmedRight (pad), juce::Justification::centredLeft, true);

    if (shortcutKeyText.isNotEmpty())
    {
        g.setFont (monoFont (11.5f * uiScale));
        g.setColour (col::inkFaint);
        g.drawText (shortcutKeyText, r.withTrimmedRight (pad), juce::Justification::centredRight, true);
    }

    if (hasSubMenu)
    {
        juce::Path arrow;
        const float h = 4.5f * uiScale;
        const float x = r.getRight() - pad;
        arrow.startNewSubPath (x - h, r.getCentreY() - h);
        arrow.lineTo (x, r.getCentreY());
        arrow.lineTo (x - h, r.getCentreY() + h);
        g.setColour (col::inkDim);
        g.strokePath (arrow, juce::PathStrokeType (1.6f * uiScale, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}

juce::TextLayout VoxLookAndFeel::layoutTooltip (const juce::String& text) const
{
    juce::AttributedString s;
    s.setJustification (juce::Justification::centredLeft);
    s.append (text, font (FontKind::medium, 13.0f * uiScale, 0.0f), col::star);

    juce::TextLayout layout;
    layout.createLayoutWithBalancedLineLengths (s, 340.0f * uiScale);
    return layout;
}

juce::Rectangle<int> VoxLookAndFeel::getTooltipBounds (const juce::String& tipText, juce::Point<int> screenPos,
                                                       juce::Rectangle<int> parentArea)
{
    const auto layout = layoutTooltip (tipText);
    const int w = (int) std::ceil (layout.getWidth() + 28.0f * uiScale);
    const int h = (int) std::ceil (layout.getHeight() + 18.0f * uiScale);

    return juce::Rectangle<int> (screenPos.x > parentArea.getCentreX() ? screenPos.x - (w + 12) : screenPos.x + 24,
                                 screenPos.y > parentArea.getCentreY() ? screenPos.y - (h + 6) : screenPos.y + 6,
                                 w, h)
             .constrainedWithin (parentArea);
}

void VoxLookAndFeel::drawTooltip (juce::Graphics& g, const juce::String& text, int width, int height)
{
    const auto b = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height);
    const float corner = 9.0f * uiScale;

    g.setColour (col::dark.withAlpha (0.97f));
    g.fillRoundedRectangle (b, corner);
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.drawRoundedRectangle (b.reduced (0.5f), corner, 1.0f);

    layoutTooltip (text).draw (g, b.reduced (14.0f * uiScale, 9.0f * uiScale));
}

void VoxLookAndFeel::drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int width, int height,
                                    bool isScrollbarVertical, int thumbStartPosition, int thumbSize, bool isMouseOver, bool isMouseDown)
{
    juce::ignoreUnused (height);

    if (thumbSize > 0)
    {
        const auto thumb = isScrollbarVertical ? juce::Rectangle<float> ((float) x + 2.5f, (float) thumbStartPosition, (float) width - 5.0f, (float) thumbSize)
                                               : juce::Rectangle<float> ((float) thumbStartPosition, (float) y + 2.5f, (float) thumbSize, (float) height - 5.0f);
        g.setColour ((isMouseOver || isMouseDown) ? col::inkFaint : col::track);
        g.fillRoundedRectangle (thumb, juce::jmin (thumb.getWidth(), thumb.getHeight()) * 0.5f);
    }
}

void VoxLookAndFeel::fillTextEditorBackground (juce::Graphics& g, int width, int height, juce::TextEditor&)
{
    drawField (g, juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height).reduced (1.0f), 7.0f);
}

void VoxLookAndFeel::drawTextEditorOutline (juce::Graphics& g, int width, int height, juce::TextEditor& editor)
{
    if (editor.hasKeyboardFocus (true))
    {
        const auto b = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height).reduced (1.0f);
        g.setGradientFill (accentGradient (b));
        g.drawRoundedRectangle (b, 7.0f, 1.6f);
    }
}

juce::Font VoxLookAndFeel::getTextButtonFont (juce::TextButton&, int buttonHeight)
{
    return font (FontKind::semiBold, juce::jmin (12.5f, (float) buttonHeight * 0.42f), 0.03f);
}

void VoxLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour&,
                                           bool highlighted, bool down)
{
    const auto b = button.getLocalBounds().toFloat().reduced (1.5f);
    const float corner = b.getHeight() * 0.5f;
    const bool on = button.getToggleState();

    g.setColour (juce::Colour (0x1c201c38));
    g.fillRoundedRectangle (b.translated (0.0f, 1.5f), corner);

    if (on || down)
    {
        g.setColour (col::dark);
        g.fillRoundedRectangle (b, corner);
    }
    else
    {
        g.setGradientFill (juce::ColourGradient (juce::Colours::white, 0.0f, b.getY(),
                                                 highlighted ? col::cardLow : juce::Colour (0xfff3f3f8), 0.0f, b.getBottom(), false));
        g.fillRoundedRectangle (b, corner);
        g.setColour (col::line);
        g.drawRoundedRectangle (b.reduced (0.5f), corner, 1.0f);
    }
}

void VoxLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& button, bool, bool down)
{
    const bool on = button.getToggleState();
    g.setFont (getTextButtonFont (button, button.getHeight()));
    g.setColour ((on || down ? juce::Colours::white : col::ink).withMultipliedAlpha (button.isEnabled() ? 1.0f : 0.4f));
    g.drawText (button.getButtonText(), button.getLocalBounds(), juce::Justification::centred, false);
}

void VoxLookAndFeel::drawCornerResizer (juce::Graphics& g, int w, int h, bool isMouseOver, bool isMouseDragging)
{
    const float step = (float) juce::jmin (w, h) * 0.26f, r = step * 0.24f;
    g.setColour ((isMouseOver || isMouseDragging) ? col::inkDim : col::inkFaint.withAlpha (0.75f));

    for (int row = 0; row < 3; ++row)
        for (int column = 2 - row; column < 3; ++column)
            g.fillEllipse ((float) w - step * (float) (3 - column) - r + step * 0.3f,
                           (float) h - step * (float) (3 - row) - r + step * 0.3f, 2.0f * r, 2.0f * r);
}

} // namespace vox::ui
