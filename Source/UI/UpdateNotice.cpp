#include "UpdateNotice.h"

namespace vox::ui
{

/** UPDATE: a dark key, like a pressed one, with an arrow of the accent that points out of the
    plug-in - it opens the website. */
class UpdateNotice::GoButton : public juce::Button
{
public:
    GoButton() : juce::Button ("UPDATE") {}

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override
    {
        const auto b = getLocalBounds().toFloat().reduced (1.5f);
        const float corner = b.getHeight() * 0.5f;

        g.setColour (juce::Colour (0x2a201c38));
        g.fillRoundedRectangle (b.translated (0.0f, 1.8f), corner);

        const auto top = down ? col::dark : (highlighted ? juce::Colour (0xff3b3749) : juce::Colour (0xff2c2937));
        g.setGradientFill (juce::ColourGradient (top, 0.0f, b.getY(), col::dark, 0.0f, b.getBottom(), false));
        g.fillRoundedRectangle (b, corner);
        g.setGradientFill (accentGradient (b, highlighted ? 0.85f : 0.45f));
        g.drawRoundedRectangle (b.reduced (0.5f), corner - 0.5f, 1.0f);

        const auto f = font (FontKind::semiBold, 12.5f, 0.03f);
        const float arrow = 8.0f, gap = 8.0f, words = textWidth (f, getName());
        float x = b.getCentreX() - (words + gap + arrow) * 0.5f;

        g.setFont (f);
        g.setColour (juce::Colours::white);
        g.drawText (getName(), juce::Rectangle<float> (x, b.getY(), words + 4.0f, b.getHeight()), juce::Justification::centredLeft, false);
        x += words + gap;

        const float cy = b.getCentreY() + 0.5f;
        juce::Path p;
        p.startNewSubPath (x, cy + arrow * 0.5f);
        p.lineTo (x + arrow, cy - arrow * 0.5f);
        p.startNewSubPath (x + arrow * 0.2f, cy - arrow * 0.5f);
        p.lineTo (x + arrow, cy - arrow * 0.5f);
        p.lineTo (x + arrow, cy + arrow * 0.3f);
        g.setGradientFill (accentGradient (juce::Rectangle<float> (x - 1.0f, cy - arrow, arrow + 2.0f, 2.0f * arrow)));
        g.strokePath (p, juce::PathStrokeType (1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
};

// =======================================================================================
UpdateNotice::UpdateNotice() : updateButton (std::make_unique<GoButton>())
{
    setTitle ("A new version of VOXSHIMMER");

    laterButton.setTooltip ("Remind me tomorrow.");
    laterButton.onClick = [this] { if (onLater != nullptr) onLater(); };
    addAndMakeVisible (laterButton);

    updateButton->onClick = [this] { if (onUpdate != nullptr) onUpdate(); };
    addAndMakeVisible (*updateButton);

    setSize (kWidth, kHeight);
}

UpdateNotice::~UpdateNotice() = default;

juce::Rectangle<float> UpdateNotice::card() const
{
    // the shadow falls downwards: the card sits a little above the middle of its room
    return getLocalBounds().toFloat().reduced ((float) kMargin).translated (0.0f, -6.0f);
}

void UpdateNotice::show (const juce::String& newerVersion, const juce::String& runningVersion)
{
    if (newerVersion != newer || runningVersion != running)
    {
        newer = newerVersion;
        running = runningVersion;
        setDescription ("VOXSHIMMER " + newer + " is out. You have " + running + ".");
        updateButton->setTooltip ("Opens the VOXSHIMMER page on VBEATS in your browser, at the download of " + newer + ".");
        repaint();
    }

    if (! isVisible())
    {
        appear = 0.0f;
        setAlpha (0.0f);
        setTransform (juce::AffineTransform::translation (0.0f, -10.0f));
        setVisible (true);
    }
}

void UpdateNotice::hide()
{
    setVisible (false);
}

void UpdateNotice::tick()
{
    if (appear >= 1.0f || ! isVisible())
        return;

    appear = juce::jmin (1.0f, appear + 0.1f);
    const float eased = 1.0f - std::pow (1.0f - appear, 3.0f);
    setAlpha (eased);
    setTransform (appear >= 1.0f ? juce::AffineTransform() : juce::AffineTransform::translation (0.0f, (1.0f - eased) * -10.0f));
}

void UpdateNotice::paint (juce::Graphics& g)
{
    const auto b = card();
    drawCard (g, b, 18.0f, true);

    const float x = b.getX() + 24.0f;
    const float textRight = (float) laterButton.getX() - 16.0f;

    drawLed (g, { x + 3.0f, b.getY() + 26.0f }, 3.2f, col::magenta, 1.0f);
    drawAccentText (g, "NEW VERSION", juce::Rectangle<float> (x + 13.0f, b.getY() + 19.0f, 200.0f, 14.0f),
                    juce::Justification::centredLeft, capsFont (9.6f));

    g.setColour (col::ink);
    g.setFont (font (FontKind::bold, 18.0f, -0.01f));
    g.drawFittedText ("VOXSHIMMER " + newer + " is here", juce::Rectangle<float> (x, b.getY() + 37.0f, textRight - x, 26.0f).toNearestInt(),
                      juce::Justification::centredLeft, 1, 0.85f);

    g.setColour (col::inkDim);
    g.setFont (font (FontKind::medium, 12.5f));
    g.drawFittedText ("You have " + running + ". It's free, and your presets stay.",
                      juce::Rectangle<float> (x, b.getY() + 64.0f, textRight - x, 18.0f).toNearestInt(),
                      juce::Justification::centredLeft, 1, 0.85f);
}

void UpdateNotice::resized()
{
    const auto b = card().toNearestInt();
    const int h = 34, y = b.getCentreY() - h / 2;

    updateButton->setBounds (b.getRight() - 22 - 132, y, 132, h);
    laterButton.setBounds (updateButton->getX() - 10 - 86, y, 86, h);
}

bool UpdateNotice::hitTest (int x, int y)
{
    // the room around the card is only for its shadow: clicks there reach what is underneath
    return card().contains ((float) x, (float) y);
}

} // namespace vox::ui
