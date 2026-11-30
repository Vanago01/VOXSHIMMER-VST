#include "Extras.h"

namespace vox::ui
{

// =======================================================================================
//  MorphPad
// =======================================================================================
MorphPad::MorphPad (Shared& s) : shared (s), proc (s.processor)
{
    setTooltip ("MORPH. Drag the puck between four stored sounds. A to D below recall a corner; "
                "with STORE lit, the next of them you press keeps the current sound.");
    shownX = proc.getReal (vox::morphX) * 0.01f;
    shownY = proc.getReal (vox::morphY) * 0.01f;
}

void MorphPad::tick()
{
    const bool nowOn = proc.getReal (vox::morphOn) >= 0.5f;
    float x = proc.getReal (vox::morphX) * 0.01f, y = proc.getReal (vox::morphY) * 0.01f;

    if (nowOn && shared.audioAlive && ! dragging)
    {
        // where the engine has got to: it glides behind the puck
        x = proc.engine.telemetry.morphX.load (std::memory_order_relaxed);
        y = proc.engine.telemetry.morphY.load (std::memory_order_relaxed);
    }

    const float target = nowOn ? 1.0f : 0.0f;

    if (nowOn != on || std::abs (x - shownX) > 0.0005f || std::abs (y - shownY) > 0.0005f || std::abs (target - glow) > 0.003f)
    {
        on = nowOn;
        shownX += 0.6f * (x - shownX);
        shownY += 0.6f * (y - shownY);
        glow += 0.25f * (target - glow);
        repaint();
    }
}

void MorphPad::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    clipToGlass (g, *this, 6.0f);

    g.fillAll (col::space);

    if (const auto& sky = art().nebula; sky.isValid())
    {
        g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
        g.setOpacity (0.85f);
        g.drawImage (sky, juce::Rectangle<float> (b.getCentreX() - 330.0f, b.getCentreY() - 110.0f, 512.0f, 192.0f));
        g.setOpacity (1.0f);
    }

    // ---- the four sounds, each glowing in its corner as far as it is heard
    float w[MorphBank::kCorners];
    MorphBank::weights (shownX, shownY, w);

    const juce::Point<float> corners[] { b.getTopLeft(), b.getTopRight(), b.getBottomLeft(), b.getBottomRight() };
    const juce::Colour tints[] { col::pink, col::magenta, col::purple, col::ice };
    static const char* const letters[] { "A", "B", "C", "D" };
    const float strength = 0.25f + 0.75f * glow;

    for (int i = 0; i < MorphBank::kCorners; ++i)
    {
        const float reach = b.getWidth() * 0.62f;
        g.setGradientFill (juce::ColourGradient (tints[i].withAlpha (0.62f * w[i] * strength), corners[i].x, corners[i].y,
                                                 tints[i].withAlpha (0.0f), corners[i].x + reach, corners[i].y, true));
        g.fillRect (b);
    }

    const juce::Point<float> p (b.getX() + shownX * b.getWidth(), b.getBottom() - shownY * b.getHeight());

    g.setColour (col::star.withAlpha (0.10f + 0.10f * glow));
    g.fillRect (juce::Rectangle<float> (b.getX(), p.y, b.getWidth(), 1.0f));
    g.fillRect (juce::Rectangle<float> (p.x, b.getY(), 1.0f, b.getHeight()));

    for (int i = 0; i < MorphBank::kCorners; ++i)
    {
        const bool right = (i & 1) != 0, low = i >= 2;
        const auto box = juce::Rectangle<float> (right ? b.getRight() - 22.0f : b.getX() + 6.0f, low ? b.getBottom() - 20.0f : b.getY() + 5.0f, 16.0f, 14.0f);
        g.setFont (font (FontKind::bold, 11.5f, 0.0f));
        g.setColour (col::star.withAlpha (0.35f + 0.65f * w[i] * strength));
        g.drawText (letters[i], box, juce::Justification::centred, false);
    }

    // ---- the puck
    {
        const float halo = 20.0f;
        const auto tint = tints[0].interpolatedWith (tints[3], shownX).interpolatedWith (col::purple, 0.3f);
        g.setGradientFill (juce::ColourGradient (tint.withAlpha (0.55f * strength), p.x, p.y, tint.withAlpha (0.0f), p.x + halo, p.y, true));
        g.fillEllipse (p.x - halo, p.y - halo, 2.0f * halo, 2.0f * halo);
        drawSprite (g, art().puck, p + juce::Point<float> (2.0f, 2.0f), (float) layout::kPuckCanvas, 0.6f + 0.4f * glow);
    }

    if (! on)
    {
        g.setFont (capsFont (8.6f));
        g.setColour (col::starFaint);
        g.drawText ("OFF", b.withTrimmedTop (b.getHeight() - 16.0f), juce::Justification::centred, false);
    }

    if (const auto& pane = art().glassMorph; pane.isValid())
    {
        g.setOpacity (1.0f);
        g.drawImage (pane, b);
    }
}

void MorphPad::moveTo (juce::Point<float> position)
{
    const auto b = getLocalBounds().toFloat();
    proc.setReal (vox::morphX, juce::jlimit (0.0f, 100.0f, position.x / b.getWidth() * 100.0f));
    proc.setReal (vox::morphY, juce::jlimit (0.0f, 100.0f, (1.0f - position.y / b.getHeight()) * 100.0f));
}

void MorphPad::mouseDown (const juce::MouseEvent& e)
{
    proc.undoManager.beginNewTransaction ("Morph");

    if (proc.getReal (vox::morphOn) < 0.5f)
        proc.setReal (vox::morphOn, 1.0f);              // touching the puck switches MORPH on

    dragging = true;
    proc.param (vox::morphX)->beginChangeGesture();
    proc.param (vox::morphY)->beginChangeGesture();
    moveTo (e.position);
}

void MorphPad::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging)
        moveTo (e.position);
}

void MorphPad::mouseUp (const juce::MouseEvent&)
{
    if (dragging)
    {
        dragging = false;
        proc.param (vox::morphX)->endChangeGesture();
        proc.param (vox::morphY)->endChangeGesture();
    }
}

void MorphPad::mouseDoubleClick (const juce::MouseEvent&)
{
    proc.setReal (vox::morphX, 50.0f);
    proc.setReal (vox::morphY, 50.0f);
}

// =======================================================================================
//  IconButton
// =======================================================================================
IconButton::IconButton (const juce::String& name, Icon i) : juce::Button (name), icon (i)
{
}

void IconButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    const auto b = getLocalBounds().toFloat().reduced (2.0f);
    const float size = juce::jmin (b.getWidth(), b.getHeight());
    const auto circle = b.withSizeKeepingCentre (size, size);
    const auto c = circle.getCentre();
    const bool pressed = down || (icon == Icon::power && getToggleState());

    g.setColour (juce::Colour (0x22201c38));
    g.fillEllipse (circle.translated (0.0f, 1.6f));

    if (pressed)
    {
        g.setColour (col::dark);
        g.fillEllipse (circle);
    }
    else
    {
        g.setGradientFill (juce::ColourGradient (juce::Colours::white, 0.0f, circle.getY(),
                                                 highlighted ? col::cardLow : juce::Colour (0xfff1f1f6), 0.0f, circle.getBottom(), false));
        g.fillEllipse (circle);
        g.setColour (col::line);
        g.drawEllipse (circle.reduced (0.5f), 1.0f);
    }

    juce::Path p;
    const float u = size * 0.16f;

    switch (icon)
    {
        case Icon::previous:
            p.startNewSubPath (c.x + u * 0.55f, c.y - u);
            p.lineTo (c.x - u * 0.55f, c.y);
            p.lineTo (c.x + u * 0.55f, c.y + u);
            break;

        case Icon::next:
            p.startNewSubPath (c.x - u * 0.55f, c.y - u);
            p.lineTo (c.x + u * 0.55f, c.y);
            p.lineTo (c.x - u * 0.55f, c.y + u);
            break;

        case Icon::undo:
        case Icon::redo:
        {
            const float s = icon == Icon::undo ? 1.0f : -1.0f;
            p.addCentredArc (c.x, c.y + u * 0.25f, u * 1.15f, u * 1.15f, 0.0f, -s * 2.2f, s * 1.9f, true);
            const juce::Point<float> tip (c.x - s * u * 1.15f * std::sin (2.2f), c.y + u * 0.25f - u * 1.15f * std::cos (2.2f));
            p.startNewSubPath (tip.x, tip.y - u * 1.05f);
            p.lineTo (tip);
            p.lineTo (tip.x + s * u * 1.05f, tip.y);
            break;
        }

        case Icon::heart:
            p.startNewSubPath (c.x, c.y + u * 1.25f);
            p.cubicTo (c.x - u * 2.4f, c.y - u * 0.2f, c.x - u * 1.25f, c.y - u * 1.75f, c.x, c.y - u * 0.55f);
            p.cubicTo (c.x + u * 1.25f, c.y - u * 1.75f, c.x + u * 2.4f, c.y - u * 0.2f, c.x, c.y + u * 1.25f);
            p.closeSubPath();
            break;

        case Icon::power:
            p.addCentredArc (c.x, c.y + u * 0.15f, u * 1.2f, u * 1.2f, 0.0f, 0.7f, juce::MathConstants<float>::twoPi - 0.7f, true);
            p.startNewSubPath (c.x, c.y - u * 1.45f);
            p.lineTo (c.x, c.y - u * 0.1f);
            break;

        case Icon::close:
        default:
            p.startNewSubPath (c.x - u * 0.85f, c.y - u * 0.85f);
            p.lineTo (c.x + u * 0.85f, c.y + u * 0.85f);
            p.startNewSubPath (c.x + u * 0.85f, c.y - u * 0.85f);
            p.lineTo (c.x - u * 0.85f, c.y + u * 0.85f);
            break;
    }

    const juce::PathStrokeType stroke (juce::jmax (1.5f, size * 0.062f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    const float alpha = isEnabled() ? 1.0f : 0.3f;

    if (lit)
    {
        g.setGradientFill (accentGradient (circle, alpha));

        if (icon == Icon::heart)
            g.fillPath (p);

        g.strokePath (p, stroke);
    }
    else
    {
        g.setColour ((pressed ? juce::Colours::white : col::ink).withAlpha (alpha));
        g.strokePath (p, stroke);
    }
}

// =======================================================================================
//  PresetWindow
// =======================================================================================
PresetWindow::PresetWindow (Shared& s) : shared (s)
{
    setTooltip ("The sound that is loaded. Click for the library; the arrows beside it step through it.");
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void PresetWindow::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    clipToGlass (g, *this, b.getHeight() * 0.5f);

    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff120c1c), 0.0f, b.getY(), col::space, 0.0f, b.getBottom(), false));
    g.fillRect (b);
    g.setGradientFill (juce::ColourGradient (col::haze.withAlpha (hovered ? 1.0f : 0.8f), b.getX() + b.getWidth() * 0.3f, b.getY() - 30.0f,
                                             col::haze.withAlpha (0.0f), b.getX() + b.getWidth() * 0.3f, b.getBottom() + 36.0f, true));
    g.fillRect (b);
    g.setGradientFill (juce::ColourGradient (col::hazeViolet.withAlpha (0.9f), b.getRight(), b.getBottom() + 10.0f,
                                             col::hazeViolet.withAlpha (0.0f), b.getRight() - 230.0f, b.getBottom(), true));
    g.fillRect (b);
    drawStars (g, b, 9091u, 26, 0.7f);

    const auto& presets = *shared.processor.presets;
    auto text = b.reduced (20.0f, 0.0f).withTrimmedRight (18.0f);
    const auto category = presets.getCurrentCategory().toUpperCase();

    if (category.isNotEmpty())
        drawAccentText (g, category, text.withHeight (13.0f).translated (0.0f, 3.5f), juce::Justification::centredLeft, capsFont (8.4f));

    const auto name = presets.getCurrentName() + (presets.isModified() ? "  *" : "");
    drawGlowText (g, name, text.withTrimmedTop (category.isNotEmpty() ? 12.5f : 0.0f).withTrimmedBottom (1.5f), juce::Justification::centredLeft,
                  font (FontKind::semiBold, 13.5f, 0.01f), col::star);

    juce::Path arrow;
    const float x = b.getRight() - 20.0f, y = b.getCentreY();
    arrow.startNewSubPath (x - 4.0f, y - 2.0f);
    arrow.lineTo (x, y + 2.0f);
    arrow.lineTo (x + 4.0f, y - 2.0f);
    g.setColour (col::starDim);
    g.strokePath (arrow, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    if (const auto& pane = art().glassPreset; pane.isValid())
    {
        g.setOpacity (1.0f);
        g.drawImage (pane, b);
    }
}

// =======================================================================================
//  PresetBrowser
// =======================================================================================
PresetBrowser::PresetBrowser (Shared& s) : shared (s), proc (s.processor)
{
    setWantsKeyboardFocus (true);

    list.setModel (this);
    list.setRowHeight (30);
    list.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    addAndMakeVisible (list);

    search.setFont (font (FontKind::medium, 13.0f));
    search.setTextToShowWhenEmpty ("Search", col::inkFaint);
    search.setIndents (10, 5);
    search.onTextChange = [this] { rebuild(); };
    search.onEscapeKey = [this] { if (onClose != nullptr) onClose(); };
    addAndMakeVisible (search);

    nameField.setFont (font (FontKind::medium, 13.0f));
    nameField.setTextToShowWhenEmpty ("Name for your own preset", col::inkFaint);
    nameField.setIndents (10, 5);
    nameField.onReturnKey = [this] { saveCurrent(); };
    addAndMakeVisible (nameField);

    saveButton.onClick = [this] { saveCurrent(); };
    addAndMakeVisible (saveButton);

    deleteButton.onClick = [this]
    {
        auto& presets = *proc.presets;
        const int current = presets.getCurrentIndex();

        if (current >= 0 && ! presets.getEntries()[(size_t) current].factory)
        {
            message = presets.removeUser (current) ? "Moved to the bin." : "That preset could not be removed.";
            refresh();
        }
    };

    addAndMakeVisible (deleteButton);

    folderButton.onClick = []
    {
        const auto folder = PresetManager::userFolder();
        folder.createDirectory();
        folder.revealToUser();
    };

    addAndMakeVisible (folderButton);

    closeButton.onClick = [this] { if (onClose != nullptr) onClose(); };
    addAndMakeVisible (closeButton);

    refresh();
}

PresetBrowser::~PresetBrowser()
{
    list.setModel (nullptr);
}

void PresetBrowser::opened()
{
    message.clear();
    refresh();

    const int current = proc.presets->getCurrentIndex();

    for (int i = 0; i < (int) rows.size(); ++i)
        if (rows[(size_t) i] == current)
            list.scrollToEnsureRowIsOnscreen (i);

    search.grabKeyboardFocus();
}

void PresetBrowser::refresh()
{
    // ---- categories, as the library has them
    juce::StringArray wanted { "All", "Favourites" };
    wanted.addArray (proc.presets->getCategories());

    if (wanted != categories)
    {
        categories = wanted;
        categoryButtons.clear();

        for (int i = 0; i < categories.size(); ++i)
        {
            auto* b = categoryButtons.add (new juce::TextButton (categories[i].toUpperCase()));
            b->setClickingTogglesState (false);
            b->onClick = [this, i] { chooseCategory (i); };
            addAndMakeVisible (b);
        }

        category = juce::jlimit (0, categories.size() - 1, category);
        resized();
    }

    for (int i = 0; i < categoryButtons.size(); ++i)
        categoryButtons[i]->setToggleState (i == category, juce::dontSendNotification);

    const int current = proc.presets->getCurrentIndex();
    deleteButton.setEnabled (current >= 0 && ! proc.presets->getEntries()[(size_t) current].factory);

    if (! nameField.hasKeyboardFocus (true))
        nameField.setText (proc.presets->getCurrentName(), false);

    rebuild();
}

void PresetBrowser::chooseCategory (int index)
{
    category = index;

    for (int i = 0; i < categoryButtons.size(); ++i)
        categoryButtons[i]->setToggleState (i == category, juce::dontSendNotification);

    rebuild();
}

void PresetBrowser::rebuild()
{
    rows.clear();
    const auto& entries = proc.presets->getEntries();
    const auto needle = search.getText().trim().toLowerCase();
    const auto wantedCategory = category >= 2 && category < categories.size() ? categories[category] : juce::String();

    for (int i = 0; i < (int) entries.size(); ++i)
    {
        const auto& e = entries[(size_t) i];

        if (category == 1 && ! proc.presets->isFavourite (e.name))                  continue;
        if (wantedCategory.isNotEmpty() && e.category != wantedCategory)            continue;

        if (needle.isNotEmpty() && ! e.name.toLowerCase().contains (needle) && ! e.description.toLowerCase().contains (needle)
              && ! e.category.toLowerCase().contains (needle))
            continue;

        rows.push_back (i);
    }

    list.updateContent();
    list.repaint();
    repaint();
}

void PresetBrowser::saveCurrent()
{
    message = proc.presets->saveUser (nameField.getText());

    if (message.isEmpty())
        message = "Saved.";

    refresh();
}

int PresetBrowser::getNumRows()
{
    return (int) rows.size();
}

void PresetBrowser::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool)
{
    if (row < 0 || row >= (int) rows.size())
        return;

    const int index = rows[(size_t) row];
    const auto& e = proc.presets->getEntries()[(size_t) index];
    const bool current = index == proc.presets->getCurrentIndex();
    const auto b = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height).reduced (2.0f, 1.5f);

    if (current)
    {
        g.setColour (col::cardLow);
        g.fillRoundedRectangle (b, 8.0f);
        g.setGradientFill (accentGradient (juce::Rectangle<float> (b.getX() + 3.0f, b.getY() + 6.0f, 3.0f, b.getHeight() - 12.0f)));
        g.fillRoundedRectangle (juce::Rectangle<float> (b.getX() + 4.0f, b.getY() + 6.0f, 3.0f, b.getHeight() - 12.0f), 1.5f);
    }

    const auto nameFont = font (current ? FontKind::bold : FontKind::semiBold, 13.0f, 0.0f);
    const float nameWidth = juce::jmin ((float) width * 0.42f, textWidth (nameFont, e.name) + 6.0f);

    g.setFont (nameFont);
    g.setColour (col::ink);
    g.drawText (e.name, juce::Rectangle<float> (b.getX() + 16.0f, b.getY(), nameWidth, b.getHeight()), juce::Justification::centredLeft, true);

    g.setFont (font (FontKind::medium, 11.6f, 0.0f));
    g.setColour (col::inkDim);
    g.drawText (e.factory ? e.description : juce::String ("Your own"),
                juce::Rectangle<float> (b.getX() + 16.0f + nameWidth + 12.0f, b.getY(), b.getWidth() - nameWidth - 72.0f, b.getHeight()),
                juce::Justification::centredLeft, true);

    // the heart
    const bool favourite = proc.presets->isFavourite (e.name);
    const juce::Point<float> c (b.getRight() - 18.0f, b.getCentreY() + 0.5f);
    const float u = 3.6f;
    juce::Path heart;
    heart.startNewSubPath (c.x, c.y + u * 1.25f);
    heart.cubicTo (c.x - u * 2.4f, c.y - u * 0.2f, c.x - u * 1.25f, c.y - u * 1.75f, c.x, c.y - u * 0.55f);
    heart.cubicTo (c.x + u * 1.25f, c.y - u * 1.75f, c.x + u * 2.4f, c.y - u * 0.2f, c.x, c.y + u * 1.25f);
    heart.closeSubPath();

    if (favourite)
    {
        g.setGradientFill (accentGradient (juce::Rectangle<float> (c.x - 8.0f, c.y - 8.0f, 16.0f, 16.0f)));
        g.fillPath (heart);
    }
    else
    {
        g.setColour (col::track);
        g.strokePath (heart, juce::PathStrokeType (1.3f));
    }
}

void PresetBrowser::listBoxItemClicked (int row, const juce::MouseEvent& e)
{
    if (row < 0 || row >= (int) rows.size())
        return;

    const int index = rows[(size_t) row];

    if (e.x > list.getVisibleRowWidth() - 38)
    {
        proc.presets->toggleFavourite (proc.presets->getEntries()[(size_t) index].name);
        return;
    }

    message.clear();
    proc.presets->load (index);
}

void PresetBrowser::listBoxItemDoubleClicked (int row, const juce::MouseEvent& e)
{
    if (row >= 0 && row < (int) rows.size() && e.x <= list.getVisibleRowWidth() - 38 && onClose != nullptr)
        onClose();
}

void PresetBrowser::returnKeyPressed (int row)
{
    if (row >= 0 && row < (int) rows.size())
    {
        proc.presets->load (rows[(size_t) row]);

        if (onClose != nullptr)
            onClose();
    }
}

bool PresetBrowser::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey)
    {
        if (onClose != nullptr)
            onClose();

        return true;
    }

    return false;
}

void PresetBrowser::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced (30.0f, 26.0f).translated (0.0f, -6.0f);
    drawCard (g, b, 20.0f, true);

    drawSectionHeader (g, juce::Rectangle<float> (b.getX() + 24.0f, b.getY() + 18.0f, 300.0f, 18.0f), {}, "PRESETS");

    g.setFont (monoFont (10.5f));
    g.setColour (col::inkFaint);
    g.drawText (juce::String ((int) rows.size()) + " of " + juce::String ((int) proc.presets->getEntries().size()),
                juce::Rectangle<float> (b.getX() + 110.0f, b.getY() + 18.0f, 160.0f, 18.0f), juce::Justification::centredLeft, false);

    g.setColour (col::line);
    g.fillRect (juce::Rectangle<float> (b.getX() + 186.0f, b.getY() + 58.0f, 1.0f, b.getHeight() - 120.0f));
    g.fillRect (juce::Rectangle<float> (b.getX() + 20.0f, b.getBottom() - 56.0f, b.getWidth() - 40.0f, 1.0f));

    if (message.isNotEmpty())
    {
        g.setFont (font (FontKind::medium, 11.5f));
        g.setColour (col::violet);
        g.drawText (message, juce::Rectangle<float> (b.getX() + 24.0f, b.getBottom() - 76.0f, b.getWidth() - 48.0f, 16.0f), juce::Justification::centredRight, true);
    }
}

void PresetBrowser::resized()
{
    const auto b = getLocalBounds().reduced (30, 26).translated (0, -6);

    closeButton.setBounds (b.getRight() - 46, b.getY() + 12, 30, 30);
    search.setBounds (b.getRight() - 300, b.getY() + 13, 244, 28);

    int y = b.getY() + 60;

    for (auto* button : categoryButtons)
    {
        button->setBounds (b.getX() + 20, y, 154, 27);
        y += 31;
    }

    list.setBounds (b.getX() + 198, b.getY() + 56, b.getWidth() - 214, b.getHeight() - 136);

    const int bottom = b.getBottom() - 44;
    nameField.setBounds (b.getX() + 24, bottom, 280, 28);
    saveButton.setBounds (b.getX() + 314, bottom, 92, 28);
    deleteButton.setBounds (b.getRight() - 198, bottom, 84, 28);
    folderButton.setBounds (b.getRight() - 106, bottom, 84, 28);
}

} // namespace vox::ui
