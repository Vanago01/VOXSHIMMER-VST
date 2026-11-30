#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "FactoryPresets.h"

class VoxShimmerProcessor;

namespace vox
{

/** The preset library: the factory presets that are part of the plug-in, and the user's
    own, one file each in the VOXSHIMMER presets folder. Message thread only. */
class PresetManager
{
public:
    struct Entry
    {
        juce::String name, category, description;
        bool factory = true;
        int factoryIndex = -1;
        juce::File file;
    };

    explicit PresetManager (VoxShimmerProcessor&);

    const std::vector<Entry>& getEntries() const noexcept       { return entries; }
    juce::StringArray getCategories() const;

    int getCurrentIndex() const noexcept                        { return current; }
    const juce::String& getCurrentName() const noexcept         { return currentName; }
    const juce::String& getCurrentCategory() const noexcept     { return currentCategory; }
    bool isModified() const noexcept                            { return modified; }
    void markModified();

    void load (int index);
    void step (int delta);

    /** Writes the current sound to the user's presets folder. Returns an empty string, or what went wrong. */
    juce::String saveUser (const juce::String& name);
    bool removeUser (int index);
    void rescan();

    bool isFavourite (const juce::String& name) const;
    void toggleFavourite (const juce::String& name);

    bool keepMix() const;
    void setKeepMix (bool);

    /** For the tools that measure and photograph the plug-in: what they find must not depend
        on what the person at this computer has saved. Set before a processor is made, and
        the user's own presets, favourites and preferences are neither read nor written. */
    static inline bool factoryOnly = false;

    /** The window size chosen last, for instances that have none of their own yet (0: never chosen). */
    double uiScale() const;
    void setUiScale (double scale);

    static juce::File userFolder();

    void saveToState (juce::ValueTree&) const;
    void restoreFromState (const juce::ValueTree&);

    /** Called when the current preset, its name or the list has changed. */
    std::function<void()> onChange;

private:
    void setCurrent (int index, const juce::String& name, const juce::String& category);
    void changed();

    VoxShimmerProcessor& processor;
    std::vector<Entry> entries;
    std::unique_ptr<juce::PropertiesFile> settings;
    juce::StringArray favourites;
    int current = -1;
    juce::String currentName { "Init" }, currentCategory;
    bool modified = false;
};

} // namespace vox
