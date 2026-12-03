#include "PluginEditor.h"

#include "UI/Display.h"
#include "UI/Extras.h"
#include "UI/Panels.h"
#include "UI/UpdateNotice.h"
#include "UI/Widgets.h"
#include "Update/UpdateCheck.h"

using namespace vox::ui;
namespace lay = vox::ui::layout;

namespace
{
    /** Visible, and so is everything it sits in. (Unlike isShowing() this does not ask for a
        window, so it also holds when the editor is drawn into a picture.) */
    bool visibleInTree (const juce::Component* c)
    {
        for (; c != nullptr; c = c->getParentComponent())
            if (! c->isVisible())
                return false;

        return true;
    }

    /** One of the ten tabs under the main controls. */
    class TabKey : public juce::Button
    {
    public:
        TabKey (const juce::String& indexText, const juce::String& name) : juce::Button (name), index (indexText)
        {
            setClickingTogglesState (false);
        }

        /** The little lamp on a tab says whether its module is switched on. */
        void setLamp (bool shown, bool lit, juce::Colour colour)
        {
            if (shown != hasLamp || lit != lampOn || colour != lamp)
            {
                hasLamp = shown;
                lampOn = lit;
                lamp = colour;
                repaint();
            }
        }

        void paintButton (juce::Graphics& g, bool highlighted, bool down) override
        {
            const auto b = getLocalBounds().toFloat().reduced (2.0f, 3.0f);
            const float corner = 12.0f;
            const bool selected = getToggleState();

            g.setColour (juce::Colour (0x20201c38));
            g.fillRoundedRectangle (b.translated (0.0f, 1.8f), corner);

            if (selected || down)
            {
                g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2c2937), 0.0f, b.getY(), col::dark, 0.0f, b.getBottom(), false));
                g.fillRoundedRectangle (b, corner);
            }
            else
            {
                g.setGradientFill (juce::ColourGradient (juce::Colours::white, 0.0f, b.getY(),
                                                         highlighted ? col::cardLow : juce::Colour (0xfff2f2f7), 0.0f, b.getBottom(), false));
                g.fillRoundedRectangle (b, corner);
                g.setColour (col::line);
                g.drawRoundedRectangle (b.reduced (0.5f), corner, 1.0f);
            }

            const auto indexFont = capsFont (9.0f);
            const auto nameFont = capsFont (9.8f);
            const float indexWidth = index.isNotEmpty() ? textWidth (indexFont, index) + 7.0f : 0.0f;
            const float total = indexWidth + textWidth (nameFont, getName()) + (hasLamp ? 14.0f : 0.0f);
            float x = b.getCentreX() - total * 0.5f;

            if (index.isNotEmpty())
            {
                drawAccentText (g, index, juce::Rectangle<float> (x, b.getY(), indexWidth, b.getHeight()), juce::Justification::centredLeft, indexFont);
                x += indexWidth;
            }

            g.setFont (nameFont);
            g.setColour (selected || down ? juce::Colours::white : col::ink);
            g.drawText (getName(), juce::Rectangle<float> (x, b.getY(), 200.0f, b.getHeight()), juce::Justification::centredLeft, false);

            if (hasLamp)
                drawLed (g, { b.getCentreX() + total * 0.5f - 3.0f, b.getCentreY() }, 2.8f, lamp, lampOn ? 1.0f : 0.0f);
        }

    private:
        juce::String index;
        bool hasLamp = false, lampOn = false;
        juce::Colour lamp { col::magenta };
    };
}

// =======================================================================================
//  the faceplate and everything on it
// =======================================================================================
class VoxShimmerEditor::Canvas : public juce::Component,
                                 public juce::DragAndDropContainer,
                                 private juce::ChangeListener
{
public:
    Canvas (VoxShimmerProcessor& p, VoxLookAndFeel& l)
        : proc (p), shared (p, l), display (shared), freeze (shared),
          inMeter (p.engine.telemetry.inPeak[0], p.engine.telemetry.inPeak[1]),
          outMeter (p.engine.telemetry.outPeak[0], p.engine.telemetry.outPeak[1]),
          morphPad (shared), morphOn (shared, vox::morphOn, "ON", col::purple),
          presetWindow (shared), browser (shared)
    {
        setSize (lay::kWidth, lay::kHeight);
        shared.canvas = this;
        shared.stateEdited = [this] { proc.presets->markModified(); };

        // ---- the display
        addAndMakeVisible (display);
        display.setBounds (lay::glassOf (lay::screen, lay::kScreenRim));

        // ---- the ten main controls
        const int mainParams[lay::kMainCount] { vox::shimmer, vox::space, vox::decay, vox::pitch, vox::diffusion,
                                                vox::bloom, vox::width, vox::modulation, vox::freeze, vox::dream };

        for (int i = 0; i < lay::kMainCount; ++i)
        {
            if (i == lay::kFreezeIndex)
            {
                addAndMakeVisible (freeze);
                freeze.setDialCentre (lay::mainX (i), (float) lay::kMainY);
                continue;
            }

            auto* k = dials.add (new Knob (shared, mainParams[i], Knob::Style::main));
            addAndMakeVisible (k);
            k->setDialCentre (lay::mainX (i), (float) lay::kMainY);
        }

        // ---- input, mix and output
        const int leftParams[] { vox::inGain, vox::mix, vox::outGain, vox::dryLevel, vox::wetLevel };
        const char* const leftNames[] { "Input", "Mix", "Output", "Dry", "Wet" };

        for (int i = 0; i < 5; ++i)
        {
            const auto& d = lay::leftDials[i];
            auto* k = dials.add (new Knob (shared, leftParams[i], Knob::Style::baked, leftNames[i], d.r));
            addAndMakeVisible (k);
            k->setDialCentre (d.x, d.y);
        }

        addAndMakeVisible (inMeter);
        addAndMakeVisible (outMeter);
        inMeter.setBounds (52, 97, 68, 9);
        outMeter.setBounds (164, 97, 68, 9);

        // ---- morph and the pad macro
        addAndMakeVisible (morphPad);
        morphPad.setBounds (lay::glassOf (lay::morph, lay::kMorphRim));
        addAndMakeVisible (morphOn);
        morphOn.setBounds (1192, 73, 58, 22);

        {
            auto* k = dials.add (new Knob (shared, vox::pad, Knob::Style::baked, "To Pad", lay::padDial.r));
            addAndMakeVisible (k);
            k->setDialCentre (lay::padDial.x, lay::padDial.y);
        }

        static const char* const letters[] { "A", "B", "C", "D" };
        static const char* const places[] { "top left", "top right", "bottom left", "bottom right" };

        for (int i = 0; i < 4; ++i)
        {
            auto& b = corners[i];
            b.setButtonText (letters[i]);
            b.setTooltip (juce::String ("Corner ") + letters[i] + " of the MORPH pad (" + places[i] + "). Click to put it on the controls and edit it; "
                                                     "with STORE lit, click to keep the current sound here.");
            b.onClick = [this, i]
            {
                if (store.getToggleState())
                {
                    proc.storeMorphCorner (i);
                    store.setToggleState (false, juce::dontSendNotification);
                }
                else
                {
                    // to hear and change one corner, the controls have to be in charge again
                    proc.undoManager.beginNewTransaction ("Recall corner");
                    proc.setReal (vox::morphOn, 0.0f);
                    proc.recallMorphCorner (i);
                }
            };

            addAndMakeVisible (b);
            b.setBounds (1116 + i * 34, 240, 31, 25);
        }

        store.setClickingTogglesState (true);
        store.setTooltip ("Lit: the next of A, B, C, D you press keeps the sound that is on the controls now.");
        addAndMakeVisible (store);
        store.setBounds (1116, 270, 133, 25);

        // ---- the tabs
        const auto& names = panelNames();

        for (int i = 0; i < Panel::kNumPanels; ++i)
        {
            auto* t = tabs.add (new TabKey (i < 8 ? juce::String (i + 1).paddedLeft ('0', 2) : juce::String(), names[i]));
            t->onClick = [this, i] { showPanel (i); };
            addAndMakeVisible (t);

            if (i < 8)          t->setBounds (14 + i * 120, 511, 116, 38);
            else if (i == 8)    t->setBounds (990, 511, 124, 38);
            else                t->setBounds (1118, 511, 148, 38);
        }

        // ---- the top bar
        const auto add = [this] (juce::Button& b, juce::Rectangle<int> area, const juce::String& tip, std::function<void()> click)
        {
            b.setTooltip (tip);
            b.onClick = std::move (click);
            addAndMakeVisible (b);
            b.setBounds (area);
        };

        add (power, { 252, 15, 30, 30 }, "On / bypass. Bypassed, the voice passes untouched and the engines rest.",
             [this] { proc.setReal (vox::bypass, proc.getReal (vox::bypass) >= 0.5f ? 0.0f : 1.0f); });
        add (previous, { 392, 15, 30, 30 }, "The preset before this one.", [this] { proc.presets->step (-1); });
        add (next, { 858, 15, 30, 30 }, "The next preset.", [this] { proc.presets->step (1); });
        add (favourite, { 896, 15, 30, 30 }, "Keep this preset among your favourites.",
             [this] { proc.presets->toggleFavourite (proc.presets->getCurrentName()); });
        add (save, { 934, 16, 62, 28 }, "Save the sound as a preset of your own.", [this] { showPresets (true); });
        add (slotA, { 1006, 16, 33, 28 }, "A / B: two sounds side by side. This is A.", [this] { if (proc.getActiveSlot() != 0) proc.switchSlot(); });
        add (slotB, { 1039, 16, 33, 28 }, "A / B: two sounds side by side. This is B.", [this] { if (proc.getActiveSlot() != 1) proc.switchSlot(); });
        add (undo, { 1082, 15, 30, 30 }, "Undo.", [this] { proc.undo(); });
        add (redo, { 1116, 15, 30, 30 }, "Redo.", [this] { proc.redo(); });
        add (quality, { 1154, 16, 52, 28 }, "Oversampling of saturation, tape and the enhancer: off, 2x or 4x. Click to change.",
             [this] { proc.setReal (vox::oversampling, (float) ((juce::roundToInt (proc.getReal (vox::oversampling)) + 1) % 3)); });
        add (menu, { 1212, 16, 56, 28 }, "Window size, preset options and more.", [this] { showMenu(); });

        slotA.setConnectedEdges (juce::Button::ConnectedOnRight);
        slotB.setConnectedEdges (juce::Button::ConnectedOnLeft);

        addAndMakeVisible (presetWindow);
        presetWindow.setBounds (lay::glassOf (lay::preset, lay::kPresetRim));
        presetWindow.onClick = [this] { showPresets (! browser.isVisible()); };

        // ---- the library, above everything else
        addChildComponent (browser);
        browser.setBounds (228, 44, 824, 500);
        browser.onClose = [this] { showPresets (false); };

        proc.presets->onChange = [this]
        {
            presetWindow.repaint();
            browser.refresh();
            updateTopBar();
        };

        // ---- a newer version on the website: a notice comes down over the top of the display
        addChildComponent (notice);
        notice.setTopLeftPosition (lay::screen.getCentreX() - UpdateNotice::kWidth / 2, lay::screen.getY() - 2);
        notice.onLater = [this] { updates->later(); };
        notice.onUpdate = [this]
        {
            if (vox::update::isVersion (notice.version()))
                vox::update::updatePage (notice.version()).launchInDefaultBrowser();

            updates->updateChosen();
        };

        updates->addChangeListener (this);
        updates->windowOpened();

        showPanel (juce::jlimit (0, Panel::kNumPanels - 1, proc.getUiTab()));
        updateTopBar();
        refreshNotice();
    }

    ~Canvas() override
    {
        updates->removeChangeListener (this);
        proc.presets->onChange = nullptr;
    }

    std::function<void (double)> onScaleChosen;
    std::function<double()> currentScale;

    // -----------------------------------------------------------------------------------
    void paint (juce::Graphics& g) override
    {
        if (const auto& plate = art().faceplate; plate.isValid())
        {
            g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            g.drawImage (plate, getLocalBounds().toFloat());
        }
        else
        {
            g.fillAll (col::page);
        }

        // ---- the name on the instrument
        const auto logoFont = font (FontKind::heavy, 21.0f, -0.01f);
        g.setFont (logoFont);
        g.setColour (col::ink);
        g.drawText ("VOXSHIMMER", juce::Rectangle<float> (22.0f, 9.0f, 220.0f, 28.0f), juce::Justification::centredLeft, false);

        float x = 22.0f + textWidth (logoFont, "VOXSHIMMER") + 8.0f;
        const juce::Colour dots[] { col::pink, col::purple, col::ice };
        const float sizes[] { 3.3f, 2.7f, 2.1f };

        for (int i = 0; i < 3; ++i)
        {
            g.setColour (dots[i].withAlpha (1.0f - 0.18f * (float) i));
            g.fillEllipse (x, 29.0f - sizes[i], 2.0f * sizes[i], 2.0f * sizes[i]);
            x += 2.0f * sizes[i] + 3.5f;
        }

        drawPrinted (g, "ETHEREAL VOCAL DESIGNER", juce::Rectangle<float> (23.0f, 37.0f, 240.0f, 12.0f), juce::Justification::centredLeft,
                     capsFont (7.8f), col::inkFaint);

        // ---- legends on the two side cards
        drawSectionHeader (g, juce::Rectangle<float> (30.0f, 75.0f, 120.0f, 16.0f), {}, "MIX");
        drawPrinted (g, "IN", juce::Rectangle<float> (30.0f, 95.0f, 20.0f, 12.0f), juce::Justification::centredLeft, capsFont (8.6f), col::inkFaint);
        drawPrinted (g, "OUT", juce::Rectangle<float> (134.0f, 95.0f, 28.0f, 12.0f), juce::Justification::centredLeft, capsFont (8.6f), col::inkFaint);
        drawSectionHeader (g, juce::Rectangle<float> (1050.0f, 75.0f, 120.0f, 16.0f), {}, "MORPH");
    }

    // -----------------------------------------------------------------------------------
    void tick()
    {
        const auto beat = proc.engine.telemetry.heartbeat.load (std::memory_order_relaxed);
        quietTicks = beat == lastBeat ? quietTicks + 1 : 0;
        lastBeat = beat;
        shared.audioAlive = quietTicks < 8;

        for (auto* c : shared.controls)
            if (visibleInTree (c))
                c->tick();

        display.tick();
        notice.tick();
        inMeter.tick();
        outMeter.tick();
        morphPad.tick();

        if (auto* p = panels[(size_t) currentPanel].get())
            p->tick();

        if (++slowTicks >= 5)
        {
            slowTicks = 0;
            updateTopBar();
        }
    }

    void showPanel (int index)
    {
        index = juce::jlimit (0, Panel::kNumPanels - 1, index);
        auto& panel = panels[(size_t) index];

        if (panel == nullptr)
        {
            panel = makePanel (index, shared);
            addChildComponent (*panel);
            panel->setTopLeftPosition (lay::detailCard.getPosition());
        }

        for (auto& p : panels)
            if (p != nullptr)
                p->setVisible (p == panel);

        currentPanel = index;
        proc.setUiTab (index);

        for (int i = 0; i < tabs.size(); ++i)
            tabs[i]->setToggleState (i == index, juce::dontSendNotification);

        if (browser.isVisible())
            browser.toFront (false);
    }

    void showView (int index)       { display.setView (index); }

    void showPresets (bool shouldShow)
    {
        if (shouldShow == browser.isVisible())
            return;

        browser.setVisible (shouldShow);

        if (shouldShow)
        {
            browser.toFront (true);
            browser.opened();
        }

        refreshNotice();        // (out of the way of the library while it is open)
    }

    bool presetsShowing() const     { return browser.isVisible(); }

    /** For the snapshot tool: the notice, as if the website had this version. */
    void forceNotice (const juce::String& version)
    {
        forcedNotice = version;
        refreshNotice();
    }

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override     { refreshNotice(); }

    void refreshNotice()
    {
        const auto version = forcedNotice.isNotEmpty() ? forcedNotice : updates->announce();

        if (version.isEmpty() || browser.isVisible())
            notice.hide();
        else
            notice.show (version, vox::update::Checker::running());
    }

    void updateTopBar()
    {
        undo.setEnabled (proc.undoManager.canUndo());
        redo.setEnabled (proc.undoManager.canRedo());
        favourite.setLit (proc.presets->isFavourite (proc.presets->getCurrentName()));

        const bool bypassed = proc.getReal (vox::bypass) >= 0.5f;
        power.setLit (! bypassed);
        power.setToggleState (bypassed, juce::dontSendNotification);

        slotA.setToggleState (proc.getActiveSlot() == 0, juce::dontSendNotification);
        slotB.setToggleState (proc.getActiveSlot() == 1, juce::dontSendNotification);

        static const char* const qualities[] { "OS OFF", "OS 2x", "OS 4x" };
        quality.setButtonText (qualities[juce::jlimit (0, 2, juce::roundToInt (proc.getReal (vox::oversampling)))]);

        // ---- the lamps on the tabs
        const int lamps[Panel::kNumPanels] { vox::revOn, vox::spOn, vox::clOn, vox::rvOn, vox::grOn, -2, vox::stOn, vox::tnOn, vox::evOn, -1 };

        for (int i = 0; i < tabs.size(); ++i)
        {
            auto* tab = static_cast<TabKey*> (tabs[i]);
            bool lit = false;

            if (lamps[i] == -2)             // modulation: lit when the matrix moves anything
            {
                for (int cell = vox::matrixBase; cell < vox::kNumParams && ! lit; ++cell)
                    lit = std::abs (proc.getReal (cell)) > 0.05f;
            }
            else if (lamps[i] >= 0)
            {
                lit = proc.getReal (lamps[i]) >= 0.5f;
            }

            tab->setLamp (lamps[i] != -1, lit, col::spectrum (0.06f + 0.1f * (float) i));
        }
    }

    void showMenu()
    {
        juce::PopupMenu m;
        m.setLookAndFeel (&shared.lnf);

        const double now = currentScale != nullptr ? currentScale() : 1.0;
        juce::PopupMenu sizes;

        for (int percent : { 60, 75, 90, 100, 125, 150, 200 })
            sizes.addItem (1000 + percent, juce::String (percent) + " %", true, std::abs (now * 100.0 - (double) percent) < 2.0);

        m.addSubMenu ("Window size", sizes);
        m.addSeparator();
        m.addItem (1, "Keep MIX when changing presets", true, proc.presets->keepMix());
        m.addItem (2, "Open the presets folder");
        m.addItem (3, "Copy this sound to the other A / B slot");
        m.addSeparator();
        m.addItem (4, "Set every control back to its default");
        m.addItem (5, "Forget all MIDI controllers");
        m.addSeparator();
        m.addItem (9, juce::String ("VOXSHIMMER ") + VOX_VERSION_STRING + "  -  free software, AGPL-3.0", false);

        juce::Component::SafePointer<Canvas> safe (this);

        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (menu), [safe] (int result)
        {
            if (safe == nullptr || result == 0)
                return;

            auto& p = safe->proc;

            if (result >= 1000)
            {
                if (safe->onScaleChosen != nullptr)
                    safe->onScaleChosen ((double) (result - 1000) / 100.0);

                return;
            }

            switch (result)
            {
                case 1:     p.presets->setKeepMix (! p.presets->keepMix()); break;

                case 2:
                {
                    const auto folder = vox::PresetManager::userFolder();
                    folder.createDirectory();
                    folder.revealToUser();
                    break;
                }

                case 3:     p.copyToOtherSlot(); break;

                case 4:
                    p.undoManager.beginNewTransaction ("Defaults");

                    for (int i = 0; i < vox::kNumParams; ++i)
                        if ((vox::info (i).flags & vox::flagNoPreset) == 0)
                            p.setReal (i, vox::info (i).def);

                    p.presets->markModified();
                    break;

                case 5:
                    for (int i = 0; i < vox::kNumParams; ++i)
                        p.clearMidiMapping (i);
                    break;

                default:    break;
            }
        });
    }

    VoxShimmerProcessor& proc;
    Shared shared;

    Display display;
    juce::OwnedArray<Knob> dials;
    FreezeKey freeze;
    Meter inMeter, outMeter;
    MorphPad morphPad;
    Key morphOn;
    juce::TextButton corners[4], store { "STORE" };

    juce::OwnedArray<juce::Button> tabs;
    std::array<std::unique_ptr<Panel>, Panel::kNumPanels> panels;
    int currentPanel = 0;

    IconButton power { "Power", IconButton::Icon::power }, previous { "Previous", IconButton::Icon::previous },
               next { "Next", IconButton::Icon::next }, favourite { "Favourite", IconButton::Icon::heart },
               undo { "Undo", IconButton::Icon::undo }, redo { "Redo", IconButton::Icon::redo };
    juce::TextButton save { "SAVE" }, slotA { "A" }, slotB { "B" }, quality { "OS 2x" }, menu { "MENU" };
    PresetWindow presetWindow;
    PresetBrowser browser;

    juce::SharedResourcePointer<vox::update::Checker> updates;      // one for every open window
    UpdateNotice notice;
    juce::String forcedNotice;

    juce::uint32 lastBeat = 0;
    int quietTicks = 100, slowTicks = 0;
};

// =======================================================================================
//  the editor: a window around the faceplate
// =======================================================================================
VoxShimmerEditor::VoxShimmerEditor (VoxShimmerProcessor& p)
    : juce::AudioProcessorEditor (p), processor (p)
{
    setLookAndFeel (&lnf);
    tooltips.setLookAndFeel (&lnf);

    canvas = std::make_unique<Canvas> (p, lnf);
    canvas->onScaleChosen = [this] (double s) { applyScale (s); };
    canvas->currentScale = [this] { return (double) getWidth() / (double) lay::kWidth; };
    addAndMakeVisible (*canvas);

    // The size this session was saved with; failing that, the size chosen last in any session.
    // (Read first: setting the size limits below resizes the editor, and that is remembered.)
    double scale = processor.getUiScale();

    if (scale < 0.5 && processor.presets != nullptr)
        scale = processor.presets->uiScale();

    setWantsKeyboardFocus (true);
    setResizable (true, true);

    if (auto* limits = getConstrainer())
        limits->setFixedAspectRatio ((double) lay::kWidth / (double) lay::kHeight);

    setResizeLimits (lay::kWidth * 6 / 10, lay::kHeight * 6 / 10, lay::kWidth * 2, lay::kHeight * 2);

    // the very first time: a size that fits this screen, with room for the title bar and
    // toolbar a host puts around a plug-in. No size, old or new, may be larger than that.
    double fit = 2.0;

    if (const auto* screen = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
    {
        const auto area = screen->userBounds;

        if (area.getWidth() > 0.0f && area.getHeight() > 0.0f)
        {
            fit = juce::jmin ((double) area.getWidth() * 0.96 / (double) lay::kWidth, (double) area.getHeight() * 0.90 / (double) lay::kHeight);

            if (scale < 0.5)
                scale = juce::jmin (1.0, std::floor (fit * 20.0) / 20.0);
        }
    }

    if (scale < 0.5)
        scale = 1.0;

    scale = juce::jlimit (0.6, 2.0, juce::jmin (scale, fit));

    setSize (juce::roundToInt (lay::kWidth * scale), juce::roundToInt (lay::kHeight * scale));
    opening = false;
    startTimerHz (30);
}

VoxShimmerEditor::~VoxShimmerEditor()
{
    stopTimer();
    canvas.reset();
    tooltips.setLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

void VoxShimmerEditor::paint (juce::Graphics& g)
{
    g.fillAll (col::page);
}

void VoxShimmerEditor::resized()
{
    if (canvas == nullptr)
        return;

    const double scale = (double) getWidth() / (double) lay::kWidth;
    canvas->setTransform (juce::AffineTransform::scale ((float) scale));
    canvas->setBounds (0, 0, lay::kWidth, lay::kHeight);
    lnf.uiScale = (float) scale;
    processor.setUiScale (scale);

    // A size the user chose - from the menu, or by dragging the corner - is also the size the
    // next new instance opens with. A size a host or a tool sets is not.
    const bool byHand = chosenFromMenu || juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown();

    if (! opening && byHand && processor.presets != nullptr && std::abs (processor.presets->uiScale() - scale) > 0.005)
        processor.presets->setUiScale (scale);
}

void VoxShimmerEditor::applyScale (double newScale)
{
    newScale = juce::jlimit (0.6, 2.0, newScale);
    const juce::ScopedValueSetter<bool> fromMenu (chosenFromMenu, true);
    setSize (juce::roundToInt (lay::kWidth * newScale), juce::roundToInt (lay::kHeight * newScale));
}

bool VoxShimmerEditor::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress ('z', juce::ModifierKeys::commandModifier, 0))
    {
        processor.undo();
        return true;
    }

    if (key == juce::KeyPress ('y', juce::ModifierKeys::commandModifier, 0)
         || key == juce::KeyPress ('z', juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier, 0))
    {
        processor.redo();
        return true;
    }

    if (key == juce::KeyPress::escapeKey && canvas != nullptr && canvas->presetsShowing())
    {
        canvas->showPresets (false);
        return true;
    }

    return false;
}

void VoxShimmerEditor::timerCallback()
{
    if (canvas != nullptr)
        canvas->tick();
}

void VoxShimmerEditor::refreshNow()             { timerCallback(); }
void VoxShimmerEditor::showPanel (int index)    { if (canvas != nullptr) canvas->showPanel (index); }
void VoxShimmerEditor::showView (int index)     { if (canvas != nullptr) canvas->showView (index); }
void VoxShimmerEditor::showPresets (bool b)     { if (canvas != nullptr) canvas->showPresets (b); }
void VoxShimmerEditor::showUpdateNotice (const juce::String& version)  { if (canvas != nullptr) canvas->forceNotice (version); }
