#include "Widgets.h"

namespace vox::ui
{

int modDestinationFor (int paramIndex) noexcept
{
    switch (paramIndex)
    {
        case vox::pitch:        return dstPitch;
        case vox::space:        return dstSize;
        case vox::decay:        return dstDecay;
        case vox::diffusion:    return dstDiffusion;
        case vox::spShift:      return dstSpecShift;
        case vox::grSize:       return dstGrainSize;
        case vox::grPosition:   return dstGrainPos;
        case vox::width:        return dstWidth;
        case vox::stPos:        return dstPan;
        case vox::tnLP:         return dstCutoff;
        case vox::shAFb:
        case vox::shBFb:
        case vox::shCFb:
        case vox::grFeedback:
        case vox::rvFeedback:   return dstFeedback;
        case vox::shimmer:      return dstShimmer;
        case vox::modulation:   return dstModDepth;
        default:                return -1;
    }
}

// =======================================================================================
//  Control
// =======================================================================================
Control::Control (Shared& s, int paramIndex)
    : shared (s), proc (s.processor), index (paramIndex), info (vox::info (paramIndex)),
      attachment (*s.processor.param (paramIndex), [this] (float v) { real = v; valueChanged(); }, &s.processor.undoManager)
{
    real = proc.getReal (index);
    shownNorm = info.toNorm (real);
    shared.controls.add (this);
    setTooltip (helpFor (index));
    attachment.sendInitialUpdate();
}

Control::~Control()
{
    shared.controls.removeFirstMatchingValue (this);
}

float Control::accentPosition (juce::Point<float> local) const
{
    if (shared.canvas == nullptr)
        return 0.5f;

    return shared.canvas->getLocalPoint (this, local).x / (float) layout::kWidth;
}

void Control::tick()
{
    const bool morphing = shared.audioAlive && proc.getReal (vox::morphOn) >= 0.5f && (info.flags & flagMorph) != 0;
    const bool learn = proc.getLearningParam() == index;
    const float n = norm();
    float sounding = n;

    if (shared.audioAlive)
    {
        const float reported = proc.engine.telemetry.shown[(size_t) index].load (std::memory_order_relaxed);

        if (morphing || std::abs (reported - n) > 0.004f)
            sounding = reported;
    }

    if (morphing != following || learn != learning || std::abs (sounding - shownNorm) > 0.0015f || learn)
    {
        following = morphing;
        learning = learn;
        shownNorm = sounding;
        repaint();
    }
}

void Control::beginGesture()
{
    if (! inGesture)
    {
        inGesture = true;
        attachment.beginGesture();
    }
}

void Control::setNormInGesture (float n)
{
    attachment.setValueAsPartOfGesture (info.range.snapToLegalValue (info.fromNorm (n)));
}

void Control::endGesture()
{
    if (inGesture)
    {
        inGesture = false;
        attachment.endGesture();
    }
}

void Control::setRealNow (float value)
{
    attachment.setValueAsCompleteGesture (info.range.snapToLegalValue (juce::jlimit (info.range.start, info.range.end, value)));
}

void Control::resetToDefault()
{
    setRealNow (info.def);
}

void Control::nudge (float steps)
{
    if (stepped())
        setRealNow (real + steps * juce::jmax (1.0f, info.range.interval));
    else
        setRealNow (info.fromNorm (norm() + steps * 0.01f));
}

void Control::showContextMenu()
{
    juce::PopupMenu menu;
    menu.setLookAndFeel (&shared.lnf);
    menu.addSectionHeader (info.name);

    if (info.kind == Kind::number)
        menu.addItem (1, "Type a value");

    menu.addItem (2, "Reset to " + formatValue (index, info.def));
    menu.addSeparator();

    const int cc = proc.getCcFor (index);
    menu.addItem (3, proc.getLearningParam() == index ? "Cancel MIDI learn" : "MIDI learn (then move a controller)");

    if (cc >= 0)
        menu.addItem (4, "Forget controller " + juce::String (cc));

    juce::Component::SafePointer<Control> safe (this);

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe] (int result)
    {
        if (safe == nullptr)
            return;

        switch (result)
        {
            case 1:     safe->startTyping (safe->typingBounds()); break;
            case 2:     safe->resetToDefault(); break;
            case 3:     if (safe->proc.getLearningParam() == safe->index) safe->proc.cancelMidiLearn();
                        else safe->proc.beginMidiLearn (safe->index);
                        break;
            case 4:     safe->proc.clearMidiMapping (safe->index); break;
            default:    break;
        }
    });
}

void Control::startTyping (juce::Rectangle<int> where)
{
    typing = std::make_unique<juce::TextEditor>();
    typing->setFont (monoFont (11.5f));
    typing->setJustification (juce::Justification::centred);
    typing->setIndents (2, 2);
    typing->setText (valueText(), false);
    typing->setBounds (where.withSizeKeepingCentre (juce::jmax (64, where.getWidth()), juce::jmax (20, where.getHeight())).constrainedWithin (getLocalBounds().expanded (20, 6)));
    addAndMakeVisible (*typing);
    typing->selectAll();
    typing->grabKeyboardFocus();

    typing->onReturnKey = [this]
    {
        const auto text = typing->getText();
        stopTyping();
        setRealNow (parseValue (index, text));
    };

    typing->onEscapeKey = [this] { stopTyping(); };
    typing->onFocusLost = [this] { stopTyping(); };
}

void Control::stopTyping()
{
    if (typing == nullptr || ! typing->isVisible())
        return;

    // (called from inside the text field: it is taken away once it has finished speaking)
    typing->setVisible (false);
    juce::Component::SafePointer<Control> safe (this);

    juce::MessageManager::callAsync ([safe]
    {
        if (safe != nullptr && safe->typing != nullptr && ! safe->typing->isVisible())
            safe->typing.reset();
    });
}

// =======================================================================================
//  Knob
// =======================================================================================
namespace
{
    struct KnobShape
    {
        float arcRadius, arcWidth;
        int halfWidth, top, labelY, valueY, bottom;
    };

    KnobShape shapeOf (Knob::Style style, float r)
    {
        switch (style)
        {
            case Knob::Style::main:     return { 44.0f, 5.0f, 62, 58, 59, 75, 92 };
            case Knob::Style::small:    return { r + 6.0f, 2.6f, 34, (int) r + 12, (int) r + 9, (int) r + 21, (int) r + 34 };
            case Knob::Style::baked:    return { r + 7.0f, 3.0f, juce::jmax (34, (int) r + 14), (int) r + 13, (int) r + 11, (int) r + 24, (int) r + 38 };
            case Knob::Style::medium:
            default:                    return { r + 7.0f, 3.0f, juce::jmax (40, (int) r + 20), (int) r + 13, (int) r + 11, (int) r + 24, (int) r + 38 };
        }
    }

    float defaultRadius (Knob::Style style)
    {
        switch (style)
        {
            case Knob::Style::main:     return layout::kMainKnobR;
            case Knob::Style::small:    return layout::kSpriteKnobS;
            case Knob::Style::baked:
            case Knob::Style::medium:
            default:                    return layout::kSpriteKnobM;
        }
    }
}

Knob::Knob (Shared& s, int paramIndex, Style st, const juce::String& text, float r)
    : Control (s, paramIndex), style (st), label (text.isNotEmpty() ? text : vox::info (paramIndex).name),
      radius (r > 0.0f ? r : defaultRadius (st))
{
    setRepaintsOnMouseActivity (false);
}

void Knob::setDialCentre (float x, float y)
{
    const auto shape = shapeOf (style, radius);
    setBounds (juce::roundToInt (x) - shape.halfWidth, juce::roundToInt (y) - shape.top, 2 * shape.halfWidth, shape.top + shape.bottom);
}

juce::Point<float> Knob::dial() const
{
    const auto shape = shapeOf (style, radius);
    return { (float) shape.halfWidth, (float) shape.top };
}

juce::Rectangle<int> Knob::valueArea() const
{
    const auto shape = shapeOf (style, radius);
    return { 0, shape.top + shape.valueY, getWidth(), shape.bottom - shape.valueY };
}

void Knob::paint (juce::Graphics& g)
{
    const auto shape = shapeOf (style, radius);
    const auto c = dial();
    const bool isMain = style == Style::main;
    const float n = norm();
    const float pointerAt = following ? shownNorm : n;
    const float t = accentPosition (c);
    const auto c0 = col::spectrum (t - 0.08f), c1 = col::spectrum (t + 0.08f);
    const bool active = hovered || inGesture || dropHover;

    if (style == Style::medium)     drawSprite (g, art().knobM, c, (float) layout::kSpriteCanvasM);
    else if (style == Style::small) drawSprite (g, art().knobS, c, (float) layout::kSpriteCanvasS);

    // ---- the ring of light around the dial
    if (! isMain)
    {
        juce::Path track;
        track.addCentredArc (c.x, c.y, shape.arcRadius, shape.arcRadius, 0.0f, kArcStart, kArcEnd, true);
        g.setColour (col::track);
        g.strokePath (track, juce::PathStrokeType (shape.arcWidth, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    const bool bipolar = info.range.start < 0.0f && info.range.end > 0.0f;
    const float origin = bipolar ? info.toNorm (0.0f) : 0.0f;

    if (std::abs (pointerAt - origin) > 0.003f)
    {
        drawLitArc (g, c, shape.arcRadius, shape.arcWidth, origin, pointerAt, c0, c1,
                    isMain ? (active ? 1.0f : 0.65f) : (active ? 0.7f : 0.0f));
    }
    else if (bipolar)
    {
        const float a = arcAngle (origin);
        const juce::Point<float> p (c.x + std::sin (a) * shape.arcRadius, c.y - std::cos (a) * shape.arcRadius);
        g.setColour (isMain ? col::starFaint : col::inkFaint);
        g.fillEllipse (p.x - shape.arcWidth * 0.5f, p.y - shape.arcWidth * 0.5f, shape.arcWidth, shape.arcWidth);
    }

    // ---- what EVOLVE and the modulation matrix are doing to it: a spark that travels the ring
    if (! following && std::abs (shownNorm - n) > 0.004f)
    {
        const float a = arcAngle (shownNorm);
        const juce::Point<float> p (c.x + std::sin (a) * shape.arcRadius, c.y - std::cos (a) * shape.arcRadius);
        const float r = shape.arcWidth * 0.75f;
        g.setGradientFill (juce::ColourGradient (c1.withAlpha (0.55f), p.x, p.y, c1.withAlpha (0.0f), p.x + r * 3.2f, p.y, true));
        g.fillEllipse (p.x - r * 3.2f, p.y - r * 3.2f, r * 6.4f, r * 6.4f);
        g.setColour (juce::Colours::white);
        g.fillEllipse (p.x - r, p.y - r, 2.0f * r, 2.0f * r);
    }

    if (learning || dropHover)
    {
        const float pulse = learning ? 0.45f + 0.35f * std::sin ((float) juce::Time::getMillisecondCounter() * 0.008f) : 0.8f;
        g.setColour (col::violet.withAlpha (pulse));
        g.drawEllipse (c.x - shape.arcRadius - 5.0f, c.y - shape.arcRadius - 5.0f,
                       2.0f * (shape.arcRadius + 5.0f), 2.0f * (shape.arcRadius + 5.0f), 1.6f);
    }

    drawPointer (g, c, radius, pointerAt, isEnabled() ? 1.0f : 0.4f);

    // ---- legend
    const auto labelBox = juce::Rectangle<float> (0.0f, c.y + (float) shape.labelY, (float) getWidth(), (float) (shape.valueY - shape.labelY));
    const auto valueBox = valueArea().toFloat();
    const auto shownText = learning ? juce::String ("MOVE A CONTROL")
                                    : formatValue (index, following ? info.fromNorm (shownNorm) : real);

    if (isMain)
    {
        drawPrinted (g, label.toUpperCase(), labelBox, juce::Justification::centred, capsFont (10.5f), active ? col::ink : col::inkDim);
        drawPrinted (g, shownText, valueBox, juce::Justification::centredTop, monoFont (11.0f), following ? col::violet : col::inkFaint.darker (0.25f));
    }
    else
    {
        drawPrinted (g, label, labelBox, juce::Justification::centred, font (FontKind::semiBold, 10.6f, 0.01f), active ? col::ink : col::inkDim);
        drawPrinted (g, shownText, valueBox, juce::Justification::centredTop, monoFont (9.8f), following ? col::violet : col::inkFaint);
    }
}

void Knob::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        showContextMenu();
        return;
    }

    if (following)
        return;                 // MORPH is moving it: switch MORPH off to edit

    if (e.mods.isAltDown() || e.mods.isCommandDown())
    {
        resetToDefault();
        return;
    }

    dragNorm = norm();
    lastDrag = e.position;
    beginGesture();
}

void Knob::mouseDrag (const juce::MouseEvent& e)
{
    if (! inGesture)
        return;

    const auto delta = e.position - lastDrag;
    lastDrag = e.position;
    const float span = e.mods.isShiftDown() ? 1800.0f : 200.0f;
    dragNorm = juce::jlimit (0.0f, 1.0f, dragNorm + (-delta.y + 0.5f * delta.x) / span);
    setNormInGesture (dragNorm);
}

void Knob::mouseUp (const juce::MouseEvent&)
{
    endGesture();
}

void Knob::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (following)
        return;

    if (info.kind == Kind::number && valueArea().contains (e.getPosition()))
        startTyping (valueArea());
    else
        resetToDefault();
}

void Knob::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (following || inGesture)
        return;

    if (stepped())
    {
        wheelRest += wheel.deltaY * 4.0f;

        if (std::abs (wheelRest) >= 1.0f)
        {
            nudge (wheelRest > 0.0f ? 1.0f : -1.0f);
            wheelRest = 0.0f;
        }
    }
    else
    {
        nudge (wheel.deltaY * (e.mods.isShiftDown() ? 1.2f : 12.0f));
    }
}

bool Knob::isInterestedInDragSource (const SourceDetails& details)
{
    return details.description.toString().startsWith ("modsrc:") && modDestinationFor (index) >= 0;
}

void Knob::itemDropped (const SourceDetails& details)
{
    dropHover = false;
    const int source = details.description.toString().fromFirstOccurrenceOf (":", false, false).getIntValue();
    const int dest = modDestinationFor (index);

    if (source >= 0 && source < kNumModSources && dest >= 0)
    {
        const int cell = matrixParam (source, dest);
        proc.undoManager.beginNewTransaction ("Assign modulation");

        if (std::abs (proc.getReal (cell)) < 0.5f)
            proc.setReal (cell, dest == dstPitch ? 2.0f : 35.0f);
    }

    repaint();
}

// =======================================================================================
//  ValueBox
// =======================================================================================
ValueBox::ValueBox (Shared& s, int paramIndex, const juce::String& text)
    : Control (s, paramIndex), label (text)
{
}

void ValueBox::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced (1.0f);
    const float corner = juce::jmin (6.0f, b.getHeight() * 0.36f);
    const bool active = hovered || inGesture;
    const float n = following ? shownNorm : norm();
    const bool bipolar = info.range.start < 0.0f && info.range.end > 0.0f;
    const float origin = bipolar ? info.toNorm (0.0f) : 0.0f;
    const float t = accentPosition (b.getCentre());

    drawField (g, b, corner);

    // ---- the amount, as a bar from zero
    if (info.kind == Kind::number && std::abs (n - origin) > 0.004f)
    {
        juce::Graphics::ScopedSaveState state (g);
        juce::Path clip;
        clip.addRoundedRectangle (b.reduced (1.0f), corner - 1.0f);
        g.reduceClipRegion (clip);

        const float x0 = b.getX() + b.getWidth() * juce::jmin (origin, n);
        const float x1 = b.getX() + b.getWidth() * juce::jmax (origin, n);
        const float alpha = active ? 0.55f : 0.36f;
        g.setGradientFill (juce::ColourGradient (col::spectrum (t - 0.05f).withAlpha (alpha), x0, 0.0f,
                                                 col::spectrum (t + 0.05f).withAlpha (alpha), juce::jmax (x0 + 1.0f, x1), 0.0f, false));
        g.fillRect (juce::Rectangle<float> (x0, b.getY(), x1 - x0, b.getHeight()));

        g.setColour (col::spectrum (t).withAlpha (0.9f));
        g.fillRect (juce::Rectangle<float> ((n >= origin ? x1 - 1.5f : x0), b.getY() + 2.0f, 1.5f, b.getHeight() - 4.0f));
    }

    if (! following && std::abs (shownNorm - norm()) > 0.004f)
    {
        const float x = b.getX() + b.getWidth() * shownNorm;
        g.setColour (juce::Colours::white);
        g.fillEllipse (x - 2.0f, b.getBottom() - 4.5f, 4.0f, 4.0f);
        g.setColour (col::violet);
        g.drawEllipse (x - 2.0f, b.getBottom() - 4.5f, 4.0f, 4.0f, 0.8f);
    }

    if (learning)
    {
        g.setColour (col::violet.withAlpha (0.45f + 0.35f * std::sin ((float) juce::Time::getMillisecondCounter() * 0.008f)));
        g.drawRoundedRectangle (b, corner, 1.6f);
    }

    // ---- text
    const auto value = formatValue (index, following ? info.fromNorm (shownNorm) : real);

    if (compact)
    {
        const bool empty = std::abs (real) < 0.05f;

        if (! empty || active)
        {
            g.setFont (monoFont (9.2f));
            g.setColour (empty ? col::inkFaint : col::ink);
            g.drawText (juce::String (juce::roundToInt (real)), b, juce::Justification::centred, false);
        }

        return;
    }

    auto text = b.reduced (6.0f, 0.0f);

    if (label.isNotEmpty())
    {
        g.setFont (capsFont (8.6f));
        g.setColour (col::inkFaint.darker (0.15f));
        g.drawText (label.toUpperCase(), text, juce::Justification::centredLeft, false);
        g.setFont (monoFont (10.0f));
        g.setColour (active ? col::ink : col::ink.withAlpha (0.85f));
        g.drawText (value, text, juce::Justification::centredRight, false);
    }
    else
    {
        g.setFont (monoFont (9.8f));
        g.setColour (active ? col::ink : col::ink.withAlpha (0.85f));
        g.drawText (value, text.expanded (4.0f, 0.0f), juce::Justification::centred, false);
    }
}

void ValueBox::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        showContextMenu();
        return;
    }

    if (following)
        return;

    if (e.mods.isAltDown() || e.mods.isCommandDown())
    {
        resetToDefault();
        return;
    }

    dragNorm = norm();
    lastDrag = e.position;
    beginGesture();
}

void ValueBox::mouseDrag (const juce::MouseEvent& e)
{
    if (! inGesture)
        return;

    const auto delta = e.position - lastDrag;
    lastDrag = e.position;
    const float span = e.mods.isShiftDown() ? 1500.0f : 170.0f;
    dragNorm = juce::jlimit (0.0f, 1.0f, dragNorm + (delta.x - delta.y) / span);
    setNormInGesture (dragNorm);
}

void ValueBox::mouseUp (const juce::MouseEvent&)
{
    endGesture();
}

void ValueBox::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (following)
        return;

    if (info.kind == Kind::number && e.mods.isShiftDown())
        startTyping (getLocalBounds());
    else
        resetToDefault();
}

void ValueBox::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (following || inGesture)
        return;

    if (stepped())
    {
        wheelRest += wheel.deltaY * 4.0f;

        if (std::abs (wheelRest) >= 1.0f)
        {
            nudge (wheelRest > 0.0f ? 1.0f : -1.0f);
            wheelRest = 0.0f;
        }
    }
    else
    {
        nudge (wheel.deltaY * (e.mods.isShiftDown() ? 1.2f : 12.0f));
    }
}

// =======================================================================================
//  Key
// =======================================================================================
Key::Key (Shared& s, int paramIndex, const juce::String& t, juce::Colour litColour)
    : Control (s, paramIndex), text (t), lit (litColour)
{
}

void Key::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced (1.5f);
    const float corner = b.getHeight() * 0.5f;
    const bool on = (following ? shownNorm : norm()) >= 0.5f;

    g.setColour (juce::Colour (0x1c201c38));
    g.fillRoundedRectangle (b.translated (0.0f, 1.5f), corner);

    if (on)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2b2836), 0.0f, b.getY(), col::dark, 0.0f, b.getBottom(), false));
        g.fillRoundedRectangle (b, corner);
    }
    else
    {
        g.setGradientFill (juce::ColourGradient (juce::Colours::white, 0.0f, b.getY(),
                                                 hovered ? col::cardLow : juce::Colour (0xfff3f3f8), 0.0f, b.getBottom(), false));
        g.fillRoundedRectangle (b, corner);
        g.setColour (col::line);
        g.drawRoundedRectangle (b.reduced (0.5f), corner, 1.0f);
    }

    if (learning)
    {
        g.setColour (col::violet.withAlpha (0.45f + 0.35f * std::sin ((float) juce::Time::getMillisecondCounter() * 0.008f)));
        g.drawRoundedRectangle (b, corner, 1.6f);
    }

    const float led = juce::jmin (3.4f, b.getHeight() * 0.16f);
    const bool roomForLed = b.getWidth() > textWidth (capsFont (9.6f), text) + 30.0f;

    if (roomForLed)
        drawLed (g, { b.getX() + corner * 0.9f + 1.0f, b.getCentreY() }, led, lit, on ? 1.0f : 0.0f);

    g.setFont (capsFont (9.6f));
    g.setColour (on ? juce::Colours::white : col::ink);
    g.drawText (text, roomForLed ? b.withTrimmedLeft (corner * 0.9f + led + 3.0f).withTrimmedRight (corner * 0.5f) : b,
                juce::Justification::centred, false);
}

void Key::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        showContextMenu();
        return;
    }

    if (! following)
        setRealNow (real >= 0.5f ? 0.0f : 1.0f);
}

// =======================================================================================
//  FreezeKey
// =======================================================================================
FreezeKey::FreezeKey (Shared& s) : Control (s, vox::freeze)
{
}

void FreezeKey::setDialCentre (float x, float y)
{
    setBounds (juce::roundToInt (x) - 62, juce::roundToInt (y) - 58, 124, 150);
}

void FreezeKey::tick()
{
    Control::tick();

    const float target = real >= 0.5f ? 1.0f : 0.0f;
    const float held = shared.audioAlive ? proc.engine.telemetry.frozenGate.load (std::memory_order_relaxed) : 0.0f;

    if (std::abs (target - glow) > 0.002f || std::abs (held - gate) > 0.004f || glow > 0.01f)
    {
        glow += 0.22f * (target - glow);
        gate = held;
        repaint();
    }
}

void FreezeKey::paint (juce::Graphics& g)
{
    const juce::Point<float> c (62.0f, 58.0f);
    const float breathe = 0.85f + 0.15f * std::sin ((float) juce::Time::getMillisecondCounter() * 0.0025f);
    const float light = glow * breathe;

    // the ice lights up from inside, and lights the card around it
    if (light > 0.01f)
    {
        const float reach = 58.0f;
        g.setGradientFill (juce::ColourGradient (col::ice.withAlpha (0.50f * light), c.x, c.y, col::ice.withAlpha (0.0f), c.x + reach, c.y, true));
        g.fillEllipse (c.x - reach, c.y - reach, 2.0f * reach, 2.0f * reach);
    }

    drawSprite (g, art().freezeOff, c, (float) layout::kFreezeCanvas);

    if (glow > 0.01f)
        drawSprite (g, art().freezeOn, c, (float) layout::kFreezeCanvas, juce::jlimit (0.0f, 1.0f, glow));

    // a six-pointed crystal on the key
    {
        juce::Path crystal;

        for (int i = 0; i < 3; ++i)
        {
            const float a = juce::MathConstants<float>::pi * (float) i / 3.0f;
            const float dx = std::sin (a) * 11.0f, dy = std::cos (a) * 11.0f;
            crystal.startNewSubPath (c.x - dx, c.y - dy);
            crystal.lineTo (c.x + dx, c.y + dy);

            for (float sign : { -1.0f, 1.0f })
            {
                const juce::Point<float> tip (c.x + sign * dx * 0.64f, c.y + sign * dy * 0.64f);
                const float b1 = a + 0.6f, b2 = a - 0.6f;
                crystal.startNewSubPath (tip.x + sign * std::sin (b1) * 3.6f, tip.y + sign * std::cos (b1) * 3.6f);
                crystal.lineTo (tip.x, tip.y);
                crystal.lineTo (tip.x + sign * std::sin (b2) * 3.6f, tip.y + sign * std::cos (b2) * 3.6f);
            }
        }

        const auto ink = juce::Colour (0xff6c8fb4).interpolatedWith (juce::Colours::white, glow);
        g.setColour (ink.withAlpha (0.55f + 0.45f * glow));
        g.strokePath (crystal, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // ---- legend
    const bool on = real >= 0.5f;
    drawPrinted (g, "FREEZE", juce::Rectangle<float> (0.0f, c.y + 59.0f, (float) getWidth(), 16.0f), juce::Justification::centred,
                 capsFont (10.5f), on ? col::iceDeep.darker (0.25f) : col::inkDim);
    drawPrinted (g, learning ? juce::String ("MOVE A CONTROL") : (on ? (gate > 0.9f ? juce::String ("HOLDING") : juce::String ("CATCHING")) : juce::String ("OFF")),
                 juce::Rectangle<float> (0.0f, c.y + 75.0f, (float) getWidth(), 15.0f), juce::Justification::centredTop,
                 monoFont (11.0f), on ? col::iceDeep.darker (0.2f) : col::inkFaint.darker (0.25f));
}

void FreezeKey::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        showContextMenu();
        return;
    }

    setRealNow (real >= 0.5f ? 0.0f : 1.0f);
}

// =======================================================================================
//  Chooser
// =======================================================================================
Chooser::Chooser (Shared& s, int paramIndex, const juce::String& text)
    : Control (s, paramIndex), label (text)
{
}

void Chooser::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced (1.0f);
    const float corner = juce::jmin (9.0f, b.getHeight() * 0.5f);
    const int choice = juce::roundToInt (following ? info.fromNorm (shownNorm) : real);

    drawField (g, b, corner);

    if (hovered)
    {
        g.setColour (col::violet.withAlpha (0.35f));
        g.drawRoundedRectangle (b.reduced (0.5f), corner, 1.0f);
    }

    auto text = b.reduced (9.0f, 0.0f).withTrimmedRight (12.0f);

    if (label.isNotEmpty())
    {
        const auto f = capsFont (8.6f);
        const float w = textWidth (f, label.toUpperCase()) + 8.0f;
        g.setFont (f);
        g.setColour (col::inkFaint.darker (0.15f));
        g.drawText (label.toUpperCase(), text.removeFromLeft (w), juce::Justification::centredLeft, false);
    }

    g.setFont (font (FontKind::semiBold, 11.2f, 0.01f));
    g.setColour (col::ink);
    g.drawFittedText (info.choices[juce::jlimit (0, info.choices.size() - 1, choice)], text.toNearestInt(),
                      label.isNotEmpty() ? juce::Justification::centredRight : juce::Justification::centredLeft, 1, 0.8f);

    juce::Path arrow;
    const float x = b.getRight() - 11.0f, y = b.getCentreY();
    arrow.startNewSubPath (x - 3.5f, y - 1.8f);
    arrow.lineTo (x, y + 1.8f);
    arrow.lineTo (x + 3.5f, y - 1.8f);
    g.setColour (col::inkDim);
    g.strokePath (arrow, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void Chooser::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        showContextMenu();
        return;
    }

    if (following)
        return;

    juce::PopupMenu menu;
    menu.setLookAndFeel (&shared.lnf);
    const int current = juce::roundToInt (real);

    for (int i = 0; i < info.choices.size(); ++i)
        menu.addItem (i + 1, info.choices[i], true, i == current);

    juce::Component::SafePointer<Chooser> safe (this);

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth()), [safe] (int result)
    {
        if (safe != nullptr && result > 0)
            safe->setRealNow ((float) (result - 1));
    });
}

void Chooser::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    if (following)
        return;

    wheelRest += wheel.deltaY * 4.0f;

    if (std::abs (wheelRest) >= 1.0f)
    {
        setRealNow (real + (wheelRest > 0.0f ? -1.0f : 1.0f));
        wheelRest = 0.0f;
    }
}

// =======================================================================================
//  Meter
// =======================================================================================
void Meter::tick()
{
    bool changed = false;

    for (int i = 0; i < 2; ++i)
    {
        const float peak = sources[i]->exchange (0.0f, std::memory_order_relaxed);
        const float level = juce::jmax (peak, levels[i] * 0.86f);
        const float hold = juce::jmax (peak, holds[i] * 0.975f);
        changed = changed || std::abs (level - levels[i]) > 1.0e-4f || std::abs (hold - holds[i]) > 1.0e-4f;
        levels[i] = level < 1.0e-5f ? 0.0f : level;
        holds[i] = hold < 1.0e-5f ? 0.0f : hold;
    }

    if (changed)
        repaint();
}

void Meter::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const bool vertical = b.getHeight() > b.getWidth();
    const float gap = 2.0f;

    const auto place = [] (float gain)      // -54 dB .. +6 dB along the meter
    {
        return juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (gain, -80.0f) + 54.0f) / 60.0f);
    };

    for (int i = 0; i < 2; ++i)
    {
        juce::Rectangle<float> slot;

        if (vertical)   slot = juce::Rectangle<float> (b.getX() + (float) i * (b.getWidth() + gap) * 0.5f, b.getY(), (b.getWidth() - gap) * 0.5f, b.getHeight());
        else            slot = juce::Rectangle<float> (b.getX(), b.getY() + (float) i * (b.getHeight() + gap) * 0.5f, b.getWidth(), (b.getHeight() - gap) * 0.5f);

        const float corner = juce::jmin (slot.getWidth(), slot.getHeight()) * 0.5f;
        g.setColour (col::dark);
        g.fillRoundedRectangle (slot, corner);

        const float level = place (levels[i]), hold = place (holds[i]);

        if (level > 0.01f)
        {
            juce::Graphics::ScopedSaveState state (g);
            juce::Path clip;
            clip.addRoundedRectangle (slot.reduced (0.8f), corner);
            g.reduceClipRegion (clip);

            if (vertical)
            {
                g.setGradientFill (juce::ColourGradient (col::purple, 0.0f, slot.getBottom(), col::pink, 0.0f, slot.getY(), false));
                g.fillRect (slot.withTop (slot.getBottom() - slot.getHeight() * level));
            }
            else
            {
                g.setGradientFill (juce::ColourGradient (col::pink, slot.getX(), 0.0f, col::purple, slot.getRight(), 0.0f, false));
                g.fillRect (slot.withWidth (slot.getWidth() * level));
            }
        }

        if (hold > 0.02f)
        {
            g.setColour (holds[i] >= 1.0f ? col::hot : col::star.withAlpha (0.9f));

            if (vertical)   g.fillRect (juce::Rectangle<float> (slot.getX() + 0.8f, slot.getBottom() - slot.getHeight() * hold, slot.getWidth() - 1.6f, 1.4f));
            else            g.fillRect (juce::Rectangle<float> (slot.getX() + slot.getWidth() * hold - 1.4f, slot.getY() + 0.8f, 1.4f, slot.getHeight() - 1.6f));
        }
    }
}

} // namespace vox::ui
