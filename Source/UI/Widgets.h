#pragma once

#include "../PluginProcessor.h"
#include "Theme.h"
#include "Layout.h"

namespace vox::ui
{

class Control;

/** What every control of an editor shares. */
struct Shared
{
    Shared (VoxShimmerProcessor& p, VoxLookAndFeel& l) : processor (p), lnf (l) {}

    VoxShimmerProcessor& processor;
    VoxLookAndFeel& lnf;
    juce::Array<Control*> controls;             // everything that follows a parameter
    juce::Component* canvas = nullptr;          // the faceplate: positions across it decide the accent colour
    bool audioAlive = false;                    // the engine is running, so what it reports is current
    std::function<void()> stateEdited;          // something that is not a parameter was changed (a curve, a corner)
};

/** The modulation-matrix destination a parameter belongs to, or -1. */
int modDestinationFor (int paramIndex) noexcept;

/** A short description of a parameter, for the tooltips. */
juce::String helpFor (int paramIndex);

// =======================================================================================
/** Base of everything that shows and changes one parameter. */
class Control : public juce::Component,
                public juce::SettableTooltipClient
{
public:
    Control (Shared&, int paramIndex);
    ~Control() override;

    int getParamIndex() const noexcept      { return index; }

    /** Thirty times a second, from the editor: picks up what MORPH, EVOLVE and the
        modulation matrix are doing to the parameter, and repaints if that shows. */
    virtual void tick();

protected:
    float norm() const noexcept             { return info.toNorm (real); }
    float defaultNorm() const noexcept      { return info.toNorm (info.def); }
    bool stepped() const noexcept           { return info.kind != Kind::number || info.range.interval >= 0.99f; }
    juce::String valueText() const          { return formatValue (index, real); }

    void beginGesture();
    void setNormInGesture (float n);
    void endGesture();
    void setRealNow (float value);
    void resetToDefault();
    void nudge (float steps);                               // mouse wheel
    void showContextMenu();
    void startTyping (juce::Rectangle<int> where);
    void stopTyping();

    virtual void valueChanged()             { repaint(); }
    virtual juce::Rectangle<int> typingBounds() const   { return getLocalBounds(); }

    /** Where the control is across the faceplate, 0 .. 1: the accent runs from pink to ice. */
    float accentPosition (juce::Point<float> local) const;

    Shared& shared;
    VoxShimmerProcessor& proc;
    const int index;
    const ParamInfo& info;

    float real = 0.0f;              // the parameter as the host has it
    float shownNorm = 0.0f;         // the parameter as it sounds right now
    bool following = false;         // MORPH is in charge of it
    bool learning = false;          // waiting for a MIDI controller
    bool inGesture = false;

private:
    juce::ParameterAttachment attachment;
    std::unique_ptr<juce::TextEditor> typing;
};

// =======================================================================================
/** A dial. The large ones and those on the two side cards are part of the rendered
    faceplate, so only their light, pointer and legend are drawn; the panels' dials are
    sprites from the same Blender scene. */
class Knob : public Control,
             public juce::DragAndDropTarget
{
public:
    enum class Style { main, baked, medium, small };

    Knob (Shared&, int paramIndex, Style, const juce::String& label = {}, float radius = 0.0f);

    /** Places the control so that its dial is centred on a point of its parent. */
    void setDialCentre (float x, float y);
    void setLabel (const juce::String& text)    { label = text; repaint(); }

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseEnter (const juce::MouseEvent&) override  { hovered = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override   { hovered = false; repaint(); }

    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDragEnter (const SourceDetails&) override  { dropHover = true; repaint(); }
    void itemDragExit (const SourceDetails&) override   { dropHover = false; repaint(); }
    void itemDropped (const SourceDetails&) override;

private:
    juce::Point<float> dial() const;
    juce::Rectangle<int> valueArea() const;
    juce::Rectangle<int> typingBounds() const override     { return valueArea(); }

    Style style;
    juce::String label;
    float radius, dragNorm = 0.0f, wheelRest = 0.0f;
    juce::Point<float> lastDrag;
    bool hovered = false, dropHover = false;
};

// =======================================================================================
/** A number in a recessed field: drag it, wheel it, double-click to reset. Where there are
    many values and little room - the cloud's layers, the LFOs, the matrix. */
class ValueBox : public Control
{
public:
    ValueBox (Shared&, int paramIndex, const juce::String& label = {});

    /** Only the bar and a short number: for the cells of the modulation matrix. */
    void setCompact (bool b)        { compact = b; }

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseEnter (const juce::MouseEvent&) override  { hovered = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override   { hovered = false; repaint(); }

private:
    juce::String label;
    float dragNorm = 0.0f, wheelRest = 0.0f;
    juce::Point<float> lastDrag;
    bool compact = false, hovered = false;
};

// =======================================================================================
/** A key that is on or off. */
class Key : public Control
{
public:
    Key (Shared&, int paramIndex, const juce::String& text, juce::Colour lit = col::magenta);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override  { hovered = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override   { hovered = false; repaint(); }

private:
    juce::String text;
    juce::Colour lit;
    bool hovered = false;
};

/** FREEZE: the large key in the row of main controls. */
class FreezeKey : public Control
{
public:
    explicit FreezeKey (Shared&);

    void setDialCentre (float x, float y);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void tick() override;

private:
    float glow = 0.0f, gate = 0.0f;
};

// =======================================================================================
/** One of several: shows the choice, a click opens the list, the wheel steps through it. */
class Chooser : public Control
{
public:
    Chooser (Shared&, int paramIndex, const juce::String& label = {});

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseEnter (const juce::MouseEvent&) override  { hovered = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override   { hovered = false; repaint(); }

private:
    juce::String label;
    float wheelRest = 0.0f;
    bool hovered = false;
};

// =======================================================================================
/** A pair of level meters. The audio thread raises the peaks, this lets them fall. */
class Meter : public juce::Component
{
public:
    Meter (std::atomic<float>& left, std::atomic<float>& right) : sources { &left, &right } {}

    void tick();
    void paint (juce::Graphics&) override;

private:
    std::atomic<float>* sources[2];
    float levels[2] { 0.0f, 0.0f }, holds[2] { 0.0f, 0.0f };
};

} // namespace vox::ui
