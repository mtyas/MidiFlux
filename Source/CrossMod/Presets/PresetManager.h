#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_core/juce_core.h>
#include <map>
#include <vector>

struct PresetInfo
{
    juce::String name, category, note;
    juce::File file;  // the user's own
    int factory = -1; // or which of the built-in ones it is
};

/** The built-in presets, then those in the user's folder. Folders inside it are their categories */
class PresetManager
{
public:
    PresetManager(juce::AudioProcessorValueTreeState& apvtsToUse);
    ~PresetManager() = default;

    void initialize();
    void rescanPresets();

    int getNumPresets() const { return static_cast<int>(presets.size()); }
    juce::String getPresetName(int index) const;
    PresetInfo getPreset(int index) const { return juce::isPositiveAndBelow(index, getNumPresets()) ? presets[(size_t) index] : PresetInfo(); }
    bool isOwn(int index) const { return getPreset(index).file != juce::File(); }
    int getCurrentPresetIndex() const { return currentPresetIndex; }
    juce::String getCurrentPresetName() const { return currentPresetName; }
    /** Only the name, for a project that is opened again. The index is -1 if there is no such preset here */
    void setCurrentPresetName(const juce::String& name);

    bool loadPreset(int index);
    bool loadPresetFromFile(const juce::File& file, bool copyToPresetsFolder = false);
    bool saveCurrentPreset(const juce::String& presetName, const juce::String& category = {});
    bool saveCurrentPresetToFile(const juce::File& file);

    /** Only for the user's own. A deleted preset goes to the bin */
    bool renamePreset(int index, const juce::String& newName);
    bool deletePreset(int index);

    /** The folders for the user's own presets */
    juce::StringArray getOwnCategories() const;
    static juce::String getOwnCategoryName() { return "User"; }

    juce::File getPresetsDirectory() const;
    void openPresetsFolderInExplorer();

private:
    juce::AudioProcessorValueTreeState& apvts;
    std::vector<PresetInfo> presets;
    int currentPresetIndex = 0;
    juce::String currentPresetName;

    juce::ValueTree makeFactoryState(int factory) const;
    bool isUntouchedFactoryFile(const juce::File& file) const;
    mutable std::map<juce::String, bool> untouched; // by path and time, as reading them takes a while
};
