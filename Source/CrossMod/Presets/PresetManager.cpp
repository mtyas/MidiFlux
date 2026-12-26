#include "PresetManager.h"
#include "../Parameters/ParameterIDs.h"
#include "FactoryPresets.h"
#include <algorithm>
#include <map>

/** Moves a file to the bin. On Linux, JUCE does so only if there is a bin, and an account that never threw anything away has none yet */
static bool moveToBin(const juce::File& file)
{
   #if JUCE_LINUX
    if (! juce::File("~/.Trash").isDirectory())
        juce::File("~/.local/share/Trash/files").createDirectory();
   #endif
    return file.moveToTrash();
}

PresetManager::PresetManager(juce::AudioProcessorValueTreeState& apvtsToUse)
    : apvts(apvtsToUse)
{
}

juce::File PresetManager::getPresetsDirectory() const
{
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
        .getChildFile("mtyas")
        .getChildFile("CrossMod")
        .getChildFile("Presets");
}

void PresetManager::initialize()
{
    getPresetsDirectory().createDirectory();
    rescanPresets();
    loadPreset(0);
}

juce::ValueTree PresetManager::makeFactoryState(int factory) const
{
    juce::ValueTree state(apvts.state.getType());
    for (const auto& [id, value] : FactoryPresets::getPresets()[(size_t) factory].values)
    {
        juce::ValueTree p("PARAM");
        p.setProperty("id", id, nullptr);
        p.setProperty("value", value, nullptr);
        state.appendChild(p, nullptr);
    }
    ParameterFactory::fillMissing(state, apvts.processor);
    return state;
}

// Up to version 1.3 the first start wrote the built-in presets into the user's folder. Those copies are not listed a second
// time, unless they were changed
bool PresetManager::isUntouchedFactoryFile(const juce::File& file) const
{
    const auto name = file.getFileNameWithoutExtension();
    if (file.getParentDirectory() != getPresetsDirectory() || !name.substring(2).startsWith(" - "))
        return false;
    const auto key = file.getFullPathName() + juce::String(file.getLastModificationTime().toMilliseconds());
    if (const auto known = untouched.find(key); known != untouched.end())
        return known->second;

    bool same = false;
    const auto& factory = FactoryPresets::getPresets();
    for (int i = 0; i < (int) factory.size() && !same; ++i)
    {
        if (factory[(size_t) i].category != "Version 1" || factory[(size_t) i].name != name.substring(5))
            continue;
        const auto xml = juce::XmlDocument::parse(file);
        if (xml == nullptr)
            break;
        same = true;
        const auto theirs = juce::ValueTree::fromXml(*xml), ours = makeFactoryState(i);
        const auto valueIn = [](const juce::ValueTree& state, const juce::String& id, float missing)
        {
            const auto child = state.getChildWithProperty("id", id);
            return child.isValid() ? (float) child["value"] : missing;
        };
        for (const auto& child : ours)
        {
            const auto id = child["id"].toString();
            // The amount of a slot that is not connected means nothing
            if (id.startsWith("modSlotAmount_") && valueIn(ours, id.replace("Amount", "Source"), 0.0f) == 0.0f && valueIn(theirs, id.replace("Amount", "Source"), 0.0f) == 0.0f)
                continue;
            const auto* parameter = apvts.getParameter(id);
            const float mine = child["value"], other = valueIn(theirs, id, mine);
            same = same && parameter != nullptr && std::abs(parameter->convertTo0to1(mine) - parameter->convertTo0to1(other)) < 0.003f;
        }
    }
    return untouched[key] = same;
}

void PresetManager::rescanPresets()
{
    presets.clear();
    const auto& factory = FactoryPresets::getPresets();
    for (int i = 0; i < (int) factory.size(); ++i)
        presets.push_back({ factory[(size_t) i].name, factory[(size_t) i].category, factory[(size_t) i].note, {}, i });

    const auto dir = getPresetsDirectory();
    auto files = dir.findChildFiles(juce::File::findFiles, true, "*.crossmod;*.xml");
    std::sort(files.begin(), files.end(), [&](const juce::File& a, const juce::File& b)
    {
        // The folder's own files first, then folder by folder
        const auto folderA = a.getParentDirectory(), folderB = b.getParentDirectory();
        if (folderA != folderB)
            return folderA == dir || (folderB != dir && folderA.getFullPathName().compareNatural(folderB.getFullPathName()) < 0);
        return a.getFileName().compareNatural(b.getFileName()) < 0;
    });
    for (const auto& f : files)
        if (!isUntouchedFactoryFile(f))
            presets.push_back({ f.getFileNameWithoutExtension(), f.getParentDirectory() == dir ? getOwnCategoryName() : f.getParentDirectory().getFileName(), {}, f, -1 });

    setCurrentPresetName(currentPresetName);
}

void PresetManager::setCurrentPresetName(const juce::String& name)
{
    const auto find = [this](const juce::String& wanted)
    {
        // The one that was chosen last, where several have the same name
        if (juce::isPositiveAndBelow(currentPresetIndex, getNumPresets()) && presets[(size_t) currentPresetIndex].name == wanted)
            return currentPresetIndex;
        for (int i = 0; i < getNumPresets(); ++i)
            if (presets[(size_t) i].name == wanted)
                return i;
        return -1;
    };
    currentPresetName = name;
    int index = find(name);
    if (index < 0 && name.substring(2).startsWith(" - ")) // "09 - BigBass", as projects from before version 1.4 have it
        index = find(name.substring(5));
    currentPresetIndex = index;
}

juce::String PresetManager::getPresetName(int index) const
{
    return getPreset(index).name;
}

bool PresetManager::loadPreset(int index)
{
    const auto preset = getPreset(index);
    if (preset.factory >= 0)
    {
        apvts.replaceState(makeFactoryState(preset.factory));
        currentPresetName = preset.name;
        currentPresetIndex = index;
        return true;
    }
    if (!loadPresetFromFile(preset.file, false))
        return false;
    for (int i = 0; i < getNumPresets(); ++i)
        if (presets[(size_t) i].file == preset.file)
            currentPresetIndex = i;
    return true;
}

bool PresetManager::loadPresetFromFile(const juce::File& file, bool copyToPresetsFolder)
{
    if (!file.existsAsFile())
        return false;

    std::unique_ptr<juce::XmlElement> xml(juce::XmlDocument::parse(file));
    if (xml == nullptr || !xml->hasTagName(apvts.state.getType()))
        return false;

    auto state = juce::ValueTree::fromXml(*xml);
    ParameterFactory::fillMissing(state, apvts.processor);
    apvts.replaceState(state);
    currentPresetName = file.getFileNameWithoutExtension();
    auto inFolder = file;
    if (copyToPresetsFolder && !file.isAChildOf(getPresetsDirectory()))
    {
        inFolder = getPresetsDirectory().getChildFile(file.getFileName());
        if (inFolder.exists())
            inFolder = inFolder.getNonexistentSibling(); // never over another preset
        file.copyFileTo(inFolder);
        currentPresetName = inFolder.getFileNameWithoutExtension();
    }
    rescanPresets();
    for (int i = 0; i < getNumPresets(); ++i)
        if (presets[(size_t) i].file == inFolder)
            currentPresetIndex = i;
    return true;
}

bool PresetManager::saveCurrentPreset(const juce::String& presetName, const juce::String& category)
{
    const auto name = juce::File::createLegalFileName(presetName.trim());
    if (name.isEmpty())
        return false;
    auto folder = getPresetsDirectory();
    const auto sub = juce::File::createLegalFileName(category.trim());
    if (sub.isNotEmpty() && sub != getOwnCategoryName())
        folder = folder.getChildFile(sub);
    return saveCurrentPresetToFile(folder.getChildFile(name + ".crossmod"));
}

bool PresetManager::saveCurrentPresetToFile(const juce::File& file)
{
    const auto xml = apvts.copyState().createXml();
    file.getParentDirectory().createDirectory();
    if (xml == nullptr || !xml->writeTo(file))
        return false;
    currentPresetName = file.getFileNameWithoutExtension();
    rescanPresets();
    for (int i = 0; i < getNumPresets(); ++i)
        if (presets[(size_t) i].file == file)
            currentPresetIndex = i;
    return true;
}

bool PresetManager::renamePreset(int index, const juce::String& newName)
{
    const auto preset = getPreset(index);
    const auto name = juce::File::createLegalFileName(newName.trim());
    if (!isOwn(index) || name.isEmpty())
        return false;
    const auto target = preset.file.getSiblingFile(name + preset.file.getFileExtension());
    if (target.exists() || !preset.file.moveFileTo(target))
        return false;
    if (currentPresetIndex == index)
        currentPresetName = name;
    rescanPresets();
    return true;
}

bool PresetManager::deletePreset(int index)
{
    if (!isOwn(index) || !moveToBin(getPreset(index).file))
        return false;
    currentPresetIndex = -1;
    rescanPresets();
    return true;
}

juce::StringArray PresetManager::getOwnCategories() const
{
    juce::StringArray names { getOwnCategoryName() };
    for (const auto& folder : getPresetsDirectory().findChildFiles(juce::File::findDirectories, false))
        names.addIfNotAlreadyThere(folder.getFileName());
    return names;
}

void PresetManager::openPresetsFolderInExplorer()
{
    auto dir = getPresetsDirectory();
    if (!dir.exists())
        dir.createDirectory();

    dir.startAsProcess();
}
