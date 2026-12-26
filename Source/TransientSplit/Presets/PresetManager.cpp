#include "PresetManager.h"
#include "../Parameters/SavedState.h"
#include "../Parameters/ParameterIDs.h"

/** Moves a file to the bin. On Linux, JUCE does so only if there is a bin, and an account that never threw anything away has none yet */
static bool moveToBin(const juce::File& file)
{
   #if JUCE_LINUX
    if (! juce::File("~/.Trash").isDirectory())
        juce::File("~/.local/share/Trash/files").createDirectory();
   #endif
    return file.moveToTrash();
}

PresetManager::PresetManager(juce::AudioProcessorValueTreeState& state)
    : apvts(state)
{
    refreshPresetList();
}

juce::File PresetManager::getPresetsDirectory() const
{
    auto dir = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                   .getChildFile("mtyas")
                   .getChildFile("OmniSplit")
                   .getChildFile("Presets");
    if (!dir.exists())
        dir.createDirectory();
    return dir;
}

void PresetManager::refreshPresetList()
{
    presetList.clear();

    // 1. Load Factory Presets
    auto factory = FactoryPresets::getPresets();
    for (const auto& fp : factory)
    {
        PresetItem item;
        item.name = fp.name;
        item.category = fp.category;
        item.isFactory = true;
        item.paramValues = fp.paramValues;
        presetList.push_back(item);
    }

    // 2. Scan User Presets Directory
    auto dir = getPresetsDirectory();
    auto files = dir.findChildFiles(juce::File::findFiles, false, "*.xml");
    for (const auto& file : files)
    {
        std::unique_ptr<juce::XmlElement> xml(juce::XmlDocument::parse(file));
        if (xml != nullptr)
        {
            PresetItem item;
            item.name = xml->getStringAttribute("presetName", file.getFileNameWithoutExtension());
            item.category = xml->getStringAttribute("category", "User");
            item.isFactory = false;
            item.userFile = file;
            presetList.push_back(item);
        }
    }
}

juce::String PresetManager::getPresetName(int index) const
{
    if (index >= 0 && index < static_cast<int>(presetList.size()))
        return presetList[index].name;
    return {};
}

juce::String PresetManager::getPresetCategory(int index) const
{
    if (index >= 0 && index < static_cast<int>(presetList.size()))
        return presetList[index].category;
    return {};
}

bool PresetManager::isPresetFactory(int index) const
{
    if (index >= 0 && index < static_cast<int>(presetList.size()))
        return presetList[index].isFactory;
    return false;
}

void PresetManager::loadPreset(int index)
{
    if (index < 0 || index >= static_cast<int>(presetList.size()))
        return;

    const auto& item = presetList[index];

    if (item.isFactory)
        loadFactoryPreset(item);
    else
        loadPresetFromFile(item.userFile);
    apvts.state.setProperty("presetName", item.name, nullptr);
}

void PresetManager::loadFactoryPreset(const PresetItem& item)
{
    const auto set = [this](const juce::String& id, float value)
    {
        if (auto* p = apvts.getParameter(id))
            p->setValueNotifyingHost(p->convertTo0to1(value));
        else
            jassertfalse; // a preset names a parameter that does not exist
    };

    // Start clean, but leave alone how the plugin is connected to the DAW and how it is monitored
    const juce::StringArray kept { IDs::outputRoutingMode.getParamID(), IDs::listen.getParamID(), IDs::loudnessMatch.getParamID(),
                                   IDs::difference.getParamID(), IDs::hqDistortion.getParamID(), IDs::splitSidechain.getParamID() };
    for (auto* p : apvts.processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(p); ranged != nullptr && !kept.contains(ranged->getParameterID()))
            ranged->setValueNotifyingHost(ranged->getDefaultValue());

    static const std::map<juce::String, juce::ParameterID> names {
        { "splitAttack", IDs::splitAttack }, { "splitRelease", IDs::splitRelease }, { "splitSensitivity", IDs::splitSensitivity },
        { "splitThreshold", IDs::splitThreshold }, { "splitMode", IDs::splitMode }, { "transientGain", IDs::transientGain },
        { "sustainGain", IDs::sustainGain }, { "masterBalance", IDs::masterBalance }, { "masterDryWet", IDs::masterDryWet },
        { "masterGain", IDs::masterGain }, { "masterLimiter", IDs::masterLimiter } };
    for (const auto& [id, value] : item.paramValues)
    {
        const auto named = names.find(id);
        set(named != names.end() ? named->second.getParamID() : id, value);
    }

    // The presets only say which effects they use: Attack goes through slots 1 to 4 and Body through 5 to 8, one after the other.
    // A part without effects still needs one empty slot to reach the output
    const auto connect = [&](const juce::String& prefix, int firstSlot, float split)
    {
        std::vector<int> used;
        for (int i = 0; i < 4; ++i)
            if (item.paramValues.count(prefix + juce::String(i) + "_type") > 0)
                used.push_back(i);
        if (used.empty())
            used.push_back(0);
        for (int i = 0; i < 4; ++i)
        {
            const auto place = std::find(used.begin(), used.end(), i);
            const auto slot = prefix + juce::String(i);
            const bool on = place != used.end();
            set(slot + "_bypass", on ? 0.0f : 1.0f);
            set(slot + "_src", !on ? 0.0f : place == used.begin() ? split : static_cast<float>(17 + firstSlot + *std::prev(place)));
            set(slot + "_dest", on && std::next(place) == used.end() ? 1.0f : 0.0f);
        }
    };
    if (item.paramValues.count("transSlot0_src") == 0) // the later presets bring their own connections
    {
        connect("transSlot", 0, 2.0f);
        connect("sustSlot", 4, 3.0f);
    }
}

juce::String PresetManager::getCurrentPresetName() const
{
    // The first eight factory presets used to have a number in front, which older projects still carry
    const auto name = apvts.state.getProperty("presetName").toString();
    if (name.length() > 3 && name[0] == '0' && name[1] >= '1' && name[1] <= '8' && name[2] == ' ')
        for (int i = 0; i < 8; ++i)
            if (presetList[static_cast<size_t>(i)].name == name.substring(3))
                return name.substring(3);
    return name;
}

bool PresetManager::saveCurrentPresetAs(const juce::String& presetName, const juce::String& category)
{
    if (presetName.trim().isEmpty())
        return false;

    auto dir = getPresetsDirectory();
    auto file = dir.getChildFile(presetName.trim() + ".xml");

    std::unique_ptr<juce::XmlElement> root(new juce::XmlElement("TransientSplitPreset"));
    root->setAttribute("presetName", presetName.trim());
    root->setAttribute("category", category);

    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> stateXml(state.createXml());
    if (stateXml != nullptr)
    {
        root->addChildElement(stateXml.release());
        const bool ok = root->writeTo(file);
        if (ok)
        {
            apvts.state.setProperty("presetName", presetName.trim(), nullptr);
            refreshPresetList();
        }
        return ok;
    }

    return false;
}

bool PresetManager::overwritePreset(int index)
{
    if (index < 0 || index >= static_cast<int>(presetList.size()))
        return false;

    const auto& item = presetList[index];
    juce::File targetFile = item.userFile;

    if (item.isFactory || !targetFile.existsAsFile())
    {
        auto dir = getPresetsDirectory();
        targetFile = dir.getChildFile(item.name + ".xml");
    }

    return savePresetToFile(targetFile);
}

bool PresetManager::deletePreset(int index)
{
    if (index < 0 || index >= static_cast<int>(presetList.size()))
        return false;

    const auto& item = presetList[index];
    if (item.isFactory)
        return false; // Can't delete built-in factory preset

    if (!item.userFile.existsAsFile() || !moveToBin(item.userFile))
        return false;
    refreshPresetList();
    return true;
}

bool PresetManager::renamePreset(int index, const juce::String& newName)
{
    const auto name = juce::File::createLegalFileName(newName.trim());
    if (index < 0 || index >= getNumPresets() || presetList[static_cast<size_t>(index)].isFactory || name.isEmpty())
        return false;
    const auto item = presetList[static_cast<size_t>(index)];
    const auto target = item.userFile.getSiblingFile(name + ".xml");
    if (target != item.userFile && target.existsAsFile())
        return false;
    const auto xml = juce::XmlDocument::parse(item.userFile);
    if (xml == nullptr)
        return false;
    xml->setAttribute("presetName", name);
    if (!xml->writeTo(target))
        return false;
    if (target != item.userFile)
        item.userFile.deleteFile();
    if (getCurrentPresetName() == item.name)
        apvts.state.setProperty("presetName", name, nullptr);
    refreshPresetList();
    return true;
}

bool PresetManager::savePresetToFile(const juce::File& file)
{
    std::unique_ptr<juce::XmlElement> root(new juce::XmlElement("TransientSplitPreset"));
    root->setAttribute("presetName", file.getFileNameWithoutExtension());
    root->setAttribute("category", "User");

    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> stateXml(state.createXml());
    if (stateXml != nullptr)
    {
        root->addChildElement(stateXml.release());
        const bool ok = root->writeTo(file);
        if (ok)
            refreshPresetList();
        return ok;
    }
    return false;
}

bool PresetManager::loadPresetFromFile(const juce::File& file)
{
    if (!file.existsAsFile())
        return false;

    std::unique_ptr<juce::XmlElement> root(juce::XmlDocument::parse(file));
    if (root == nullptr)
        return false;

    juce::XmlElement* paramsElement = nullptr;
    if (root->hasTagName(apvts.state.getType()))
    {
        paramsElement = root.get();
    }
    else if (root->hasTagName("TransientSplitPreset"))
    {
        paramsElement = root->getChildByName(apvts.state.getType().toString());
    }

    if (paramsElement != nullptr)
    {
        auto state = juce::ValueTree::fromXml(*paramsElement);
        SavedState::upgrade(state);
        SavedState::fillMissing(state, apvts);
        state.setProperty("presetName", file.getFileNameWithoutExtension(), nullptr);
        apvts.replaceState(state);
        return true;
    }

    return false;
}
