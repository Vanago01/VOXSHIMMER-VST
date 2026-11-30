#include "PresetManager.h"
#include "../PluginProcessor.h"

namespace vox
{

namespace
{
    constexpr const char* kExtension = ".voxpreset";
    constexpr const char* kUserCategory = "User";
}

PresetManager::PresetManager (VoxShimmerProcessor& p) : processor (p)
{
    juce::PropertiesFile::Options options;
    options.applicationName = "VOXSHIMMER";
    options.folderName = "VBEATS";
    options.filenameSuffix = ".settings";
    options.osxLibrarySubFolder = "Application Support";
    options.millisecondsBeforeSaving = 800;
    if (factoryOnly)
        settings = std::make_unique<juce::PropertiesFile> (juce::File::getSpecialLocation (juce::File::tempDirectory)
                                                               .getChildFile ("VOXSHIMMER-tools.settings"), options);
    else
        settings = std::make_unique<juce::PropertiesFile> (options);

    favourites.addTokens (settings->getValue ("favourites"), "|", "");
    favourites.removeEmptyStrings();
    rescan();
}

juce::File PresetManager::userFolder()
{
   #if JUCE_MAC
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
             .getChildFile ("Application Support/VBEATS/VOXSHIMMER/Presets");
   #else
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
             .getChildFile ("VBEATS/VOXSHIMMER/Presets");
   #endif
}

void PresetManager::rescan()
{
    entries.clear();
    const auto& factory = factoryPresets();

    // factory presets, category by category in the order of the browser
    for (const char* category : presetCategories())
        for (int i = 0; i < (int) factory.size(); ++i)
            if (juce::String (factory[(size_t) i].category) == category)
            {
                Entry e;
                e.name = factory[(size_t) i].name;
                e.category = category;
                e.description = factory[(size_t) i].description;
                e.factoryIndex = i;
                entries.push_back (std::move (e));
            }

    // (a preset filed under a category the browser does not know still has to show up)
    for (int i = 0; i < (int) factory.size(); ++i)
    {
        bool listed = false;

        for (const auto& e : entries)
            listed = listed || e.factoryIndex == i;

        if (! listed)
        {
            Entry e;
            e.name = factory[(size_t) i].name;
            e.category = factory[(size_t) i].category;
            e.description = factory[(size_t) i].description;
            e.factoryIndex = i;
            entries.push_back (std::move (e));
        }
    }

    const auto folder = userFolder();

    if (! factoryOnly && folder.isDirectory())
    {
        auto files = folder.findChildFiles (juce::File::findFiles, false, juce::String ("*") + kExtension);
        files.sort();

        for (const auto& f : files)
        {
            Entry e;
            e.name = f.getFileNameWithoutExtension();
            e.category = kUserCategory;
            e.factory = false;
            e.file = f;
            entries.push_back (std::move (e));
        }
    }

    // keep pointing at the preset that is loaded
    current = -1;

    for (int i = 0; i < (int) entries.size(); ++i)
        if (entries[(size_t) i].name == currentName && entries[(size_t) i].category == currentCategory)
            current = i;
}

juce::StringArray PresetManager::getCategories() const
{
    juce::StringArray categories;

    for (const auto& e : entries)
        categories.addIfNotAlreadyThere (e.category);

    return categories;
}

void PresetManager::setCurrent (int index, const juce::String& name, const juce::String& category)
{
    current = index;
    currentName = name;
    currentCategory = category;
    modified = false;
    changed();
}

void PresetManager::changed()
{
    if (onChange != nullptr)
        onChange();
}

void PresetManager::markModified()
{
    if (! modified)
    {
        modified = true;
        changed();
    }
}

void PresetManager::load (int index)
{
    if (index < 0 || index >= (int) entries.size())
        return;

    const auto& e = entries[(size_t) index];

    if (e.factory)
    {
        processor.applyFactoryPreset (factoryPresets()[(size_t) e.factoryIndex]);
    }
    else
    {
        const auto xml = juce::XmlDocument::parse (e.file);

        if (xml == nullptr)
            return;

        const auto tree = juce::ValueTree::fromXml (*xml);

        if (! tree.isValid())
            return;

        processor.applyStateTree (tree, VoxShimmerProcessor::ApplyMode::preset);
    }

    setCurrent (index, e.name, e.category);
    processor.presetWasLoaded();
}

void PresetManager::step (int delta)
{
    if (entries.empty())
        return;

    const int count = (int) entries.size();
    const int from = current >= 0 ? current : (delta > 0 ? -1 : 0);
    load (((from + delta) % count + count) % count);
}

juce::String PresetManager::saveUser (const juce::String& rawName)
{
    const auto name = juce::File::createLegalFileName (rawName.trim()).substring (0, 60).trim();

    if (name.isEmpty())
        return "Give the preset a name.";

    const auto folder = userFolder();

    if (! folder.isDirectory() && folder.createDirectory().failed())
        return "The presets folder could not be created.";

    auto state = processor.captureState();
    state.setProperty ("presetName", name, nullptr);
    state.setProperty ("presetCategory", kUserCategory, nullptr);

    const auto xml = state.createXml();
    const auto file = folder.getChildFile (name + kExtension);

    if (xml == nullptr || ! xml->writeTo (file))
        return "The preset could not be written.";

    currentName = name;
    currentCategory = kUserCategory;
    rescan();
    modified = false;
    processor.presetWasLoaded();
    changed();
    return {};
}

bool PresetManager::removeUser (int index)
{
    if (index < 0 || index >= (int) entries.size() || entries[(size_t) index].factory)
        return false;

    const bool removed = entries[(size_t) index].file.moveToTrash();
    rescan();
    changed();
    return removed;
}

bool PresetManager::isFavourite (const juce::String& name) const
{
    return favourites.contains (name);
}

void PresetManager::toggleFavourite (const juce::String& name)
{
    if (favourites.contains (name))     favourites.removeString (name);
    else                                favourites.add (name);

    settings->setValue ("favourites", favourites.joinIntoString ("|"));
    changed();
}

bool PresetManager::keepMix() const             { return settings->getBoolValue ("keepMix", false); }
void PresetManager::setKeepMix (bool b)         { settings->setValue ("keepMix", b); }
double PresetManager::uiScale() const           { return settings->getDoubleValue ("uiScale", 0.0); }
void PresetManager::setUiScale (double scale)   { settings->setValue ("uiScale", scale); }

void PresetManager::saveToState (juce::ValueTree& state) const
{
    state.setProperty ("presetName", currentName, nullptr);
    state.setProperty ("presetCategory", currentCategory, nullptr);
    state.setProperty ("presetModified", modified, nullptr);
}

void PresetManager::restoreFromState (const juce::ValueTree& state)
{
    currentName = state.getProperty ("presetName", "Init").toString().substring (0, 80);
    currentCategory = state.getProperty ("presetCategory", "").toString().substring (0, 80);
    modified = (bool) state.getProperty ("presetModified", false);
    current = -1;

    for (int i = 0; i < (int) entries.size(); ++i)
        if (entries[(size_t) i].name == currentName && entries[(size_t) i].category == currentCategory)
            current = i;

    changed();
}

} // namespace vox
