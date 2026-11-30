#pragma once

#include "Widgets.h"

namespace vox::ui
{

/** MORPH: a puck on a small window. Its four corners are four stored sounds; where the
    puck is decides how much of each is heard. */
class MorphPad : public juce::Component,
                 public juce::SettableTooltipClient
{
public:
    explicit MorphPad (Shared&);

    void tick();
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    void moveTo (juce::Point<float>);

    Shared& shared;
    VoxShimmerProcessor& proc;
    float shownX = 0.5f, shownY = 0.5f, glow = 0.0f;
    bool dragging = false, on = false;
};

// =======================================================================================
/** A round key with a drawn sign on it: the arrows, undo and redo, the heart, the power key. */
class IconButton : public juce::Button
{
public:
    enum class Icon { previous, next, undo, redo, heart, power, close };

    IconButton (const juce::String& name, Icon);

    /** A lit key shows its sign in the accent colours. */
    void setLit (bool b)                { if (lit != b) { lit = b; repaint(); } }

    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

private:
    Icon icon;
    bool lit = false;
};

// =======================================================================================
/** The preset window in the top bar: category and name of the sound that is loaded. */
class PresetWindow : public juce::Component,
                     public juce::SettableTooltipClient
{
public:
    explicit PresetWindow (Shared&);

    std::function<void()> onClick;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override       { if (onClick != nullptr) onClick(); }
    void mouseEnter (const juce::MouseEvent&) override      { hovered = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override       { hovered = false; repaint(); }

private:
    Shared& shared;
    bool hovered = false;
};

// =======================================================================================
/** The preset library: categories on the left, presets on the right, a field to search in. */
class PresetBrowser : public juce::Component,
                      private juce::ListBoxModel
{
public:
    explicit PresetBrowser (Shared&);
    ~PresetBrowser() override;

    std::function<void()> onClose;

    /** Call when the library or the current preset has changed. */
    void refresh();
    void opened();

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    int getNumRows() override;
    void paintListBoxItem (int row, juce::Graphics&, int width, int height, bool selected) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;
    void returnKeyPressed (int row) override;

    void rebuild();
    void chooseCategory (int index);
    void saveCurrent();

    Shared& shared;
    VoxShimmerProcessor& proc;
    juce::StringArray categories;           // "All", "Favourites", then the library's own
    int category = 0;
    std::vector<int> rows;                  // indices into the library, as filtered
    juce::ListBox list;
    juce::TextEditor search, nameField;
    juce::TextButton saveButton { "SAVE AS" }, deleteButton { "DELETE" }, folderButton { "FOLDER" };
    IconButton closeButton { "Close", IconButton::Icon::close };
    juce::OwnedArray<juce::TextButton> categoryButtons;
    juce::String message;
};

} // namespace vox::ui
