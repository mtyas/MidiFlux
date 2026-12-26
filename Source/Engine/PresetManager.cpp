#include "PresetManager.h"
#include "../Common/ScaleTheory.h"
#include "../Common/UserDataFolder.h"
#include <algorithm>
#include <utility>
#include <vector>

namespace MidiFlux
{

// Raise this when factory presets are added, so that existing users get them too
static constexpr int factoryPresetsVersion = 2;

std::vector<Preset> PresetManager::getFactoryPresets()
{
    std::vector<Preset> presets;

    // Preset 1: Generative Ambient Arp
    {
        juce::ValueTree vt("MidiFluxState");
        vt.setProperty("rootKey", 0, nullptr);   // C
        vt.setProperty("scaleType", 0, nullptr); // Major
        vt.setProperty("masterBypassed", false, nullptr);

        juce::ValueTree blocks("Blocks");

        // Chords
        juce::ValueTree b1("Block");
        b1.setProperty("type", "chords", nullptr);
        b1.setProperty("bypassed", false, nullptr);
        b1.setProperty("chordType", 0.0f, nullptr); // Diatonic Auto
        b1.setProperty("voicing", 3.0f, nullptr);   // Spread Open
        b1.setProperty("strumSpeed", 30.0f, nullptr);
        blocks.addChild(b1, -1, nullptr);

        // Arp
        juce::ValueTree b2("Block");
        b2.setProperty("type", "arpeggiator", nullptr);
        b2.setProperty("bypassed", false, nullptr);
        b2.setProperty("arpMode", 6.0f, nullptr);     // Brownian Walk
        b2.setProperty("arpRate", 6.0f, nullptr);     // 1/8D
        b2.setProperty("octaveRange", 2.0f, nullptr);
        b2.setProperty("euclideanPulses", 5.0f, nullptr);
        b2.setProperty("euclideanSteps", 8.0f, nullptr);
        b2.setProperty("mutateChance", 0.25f, nullptr);
        blocks.addChild(b2, -1, nullptr);

        // Mutator
        juce::ValueTree b3("Block");
        b3.setProperty("type", "mutator", nullptr);
        b3.setProperty("bypassed", false, nullptr);
        b3.setProperty("pitchMutate", 0.25f, nullptr);
        b3.setProperty("octaveJump", 0.15f, nullptr);
        b3.setProperty("rhythmSlipMs", 20.0f, nullptr);
        blocks.addChild(b3, -1, nullptr);

        // Delay
        juce::ValueTree b4("Block");
        b4.setProperty("type", "delay", nullptr);
        b4.setProperty("bypassed", false, nullptr);
        b4.setProperty("delayTime", 3.0f, nullptr);  // 1/8D
        b4.setProperty("repeats", 4.0f, nullptr);
        b4.setProperty("decay", 0.60f, nullptr);
        b4.setProperty("pitchShift", 7.0f, nullptr); // Rising fifths
        blocks.addChild(b4, -1, nullptr);

        // Humanizer
        juce::ValueTree b5("Block");
        b5.setProperty("type", "humanizer", nullptr);
        b5.setProperty("bypassed", false, nullptr);
        b5.setProperty("timeJitter", 18.0f, nullptr);
        b5.setProperty("velJitter", 14.0f, nullptr);
        blocks.addChild(b5, -1, nullptr);

        vt.addChild(blocks, -1, nullptr);
        presets.push_back({ "Generative Ambient Arp", vt });
    }

    // Preset 2: Neo-Soul Strummer
    {
        juce::ValueTree vt("MidiFluxState");
        vt.setProperty("rootKey", 2, nullptr);   // D
        vt.setProperty("scaleType", 4, nullptr); // Dorian
        vt.setProperty("masterBypassed", false, nullptr);

        juce::ValueTree blocks("Blocks");

        juce::ValueTree b1("Block");
        b1.setProperty("type", "chords", nullptr);
        b1.setProperty("bypassed", false, nullptr);
        b1.setProperty("chordType", 0.0f, nullptr); // Diatonic Auto
        b1.setProperty("voicing", 1.0f, nullptr);   // Drop-2
        b1.setProperty("strumSpeed", 35.0f, nullptr);
        b1.setProperty("strumDir", 2.0f, nullptr);  // Alternate
        b1.setProperty("velRamp", -0.2f, nullptr);
        blocks.addChild(b1, -1, nullptr);

        juce::ValueTree b2("Block");
        b2.setProperty("type", "humanizer", nullptr);
        b2.setProperty("bypassed", false, nullptr);
        b2.setProperty("timeJitter", 22.0f, nullptr);
        b2.setProperty("pushPull", 8.0f, nullptr);   // Laid-back
        b2.setProperty("velJitter", 16.0f, nullptr);
        blocks.addChild(b2, -1, nullptr);

        vt.addChild(blocks, -1, nullptr);
        presets.push_back({ "Neo-Soul Strummer", vt });
    }

    // Preset 3: Glitch Mutator & Ratchet
    {
        juce::ValueTree vt("MidiFluxState");
        vt.setProperty("rootKey", 9, nullptr);   // A
        vt.setProperty("scaleType", 1, nullptr); // Minor
        vt.setProperty("masterBypassed", false, nullptr);

        juce::ValueTree blocks("Blocks");

        juce::ValueTree b1("Block");
        b1.setProperty("type", "mutator", nullptr);
        b1.setProperty("bypassed", false, nullptr);
        b1.setProperty("pitchMutate", 0.50f, nullptr);
        b1.setProperty("octaveJump", 0.30f, nullptr);
        b1.setProperty("rhythmSlip", 0.40f, nullptr);
        b1.setProperty("rhythmSlipMs", 45.0f, nullptr);
        blocks.addChild(b1, -1, nullptr);

        juce::ValueTree b2("Block");
        b2.setProperty("type", "ratchet", nullptr);
        b2.setProperty("bypassed", false, nullptr);
        b2.setProperty("ratchetChance", 0.60f, nullptr);
        b2.setProperty("subdiv", 5.0f, nullptr);    // Random
        b2.setProperty("burstRate", 1.0f, nullptr); // 1/32
        blocks.addChild(b2, -1, nullptr);

        juce::ValueTree b3("Block");
        b3.setProperty("type", "probability", nullptr);
        b3.setProperty("bypassed", false, nullptr);
        b3.setProperty("gateProb", 0.80f, nullptr);
        b3.setProperty("ghostNoteProb", 0.15f, nullptr);
        blocks.addChild(b3, -1, nullptr);

        vt.addChild(blocks, -1, nullptr);
        presets.push_back({ "Glitch Mutator & Ratchet", vt });
    }

    // Preset 4: Acid Cyber-Arp & CC LFO
    {
        juce::ValueTree vt("MidiFluxState");
        vt.setProperty("rootKey", 0, nullptr);
        vt.setProperty("scaleType", 1, nullptr); // Minor
        vt.setProperty("masterBypassed", false, nullptr);

        juce::ValueTree blocks("Blocks");

        juce::ValueTree b1("Block");
        b1.setProperty("type", "arpeggiator", nullptr);
        b1.setProperty("bypassed", false, nullptr);
        b1.setProperty("arpMode", 2.0f, nullptr);     // Up/Down
        b1.setProperty("arpRate", 2.0f, nullptr);     // 1/16
        b1.setProperty("octaveRange", 2.0f, nullptr);
        b1.setProperty("gateLength", 0.65f, nullptr);
        b1.setProperty("mutateChance", 0.20f, nullptr);
        blocks.addChild(b1, -1, nullptr);

        juce::ValueTree b2("Block");
        b2.setProperty("type", "lfo", nullptr);
        b2.setProperty("bypassed", false, nullptr);
        b2.setProperty("target", 2.0f, nullptr);     // Cutoff
        b2.setProperty("waveform", 0.0f, nullptr);   // Sine
        b2.setProperty("syncRate", 3.0f, nullptr);   // 1/2
        b2.setProperty("depth", 0.75f, nullptr);
        blocks.addChild(b2, -1, nullptr);

        vt.addChild(blocks, -1, nullptr);
        presets.push_back({ "Acid Cyber-Arp & LFO", vt });
    }

    // Preset 5: Euclidean Polyrhythms
    {
        juce::ValueTree vt("MidiFluxState");
        vt.setProperty("rootKey", 0, nullptr);
        vt.setProperty("scaleType", 0, nullptr);
        vt.setProperty("masterBypassed", false, nullptr);

        juce::ValueTree blocks("Blocks");

        juce::ValueTree b1("Block");
        b1.setProperty("type", "euclidean", nullptr);
        b1.setProperty("bypassed", false, nullptr);
        b1.setProperty("pulses", 5.0f, nullptr);
        b1.setProperty("steps", 8.0f, nullptr);
        b1.setProperty("rate", 2.0f, nullptr);
        blocks.addChild(b1, -1, nullptr);

        juce::ValueTree b2("Block");
        b2.setProperty("type", "harmonizer", nullptr);
        b2.setProperty("bypassed", false, nullptr);
        b2.setProperty("v1Interval", 3.0f, nullptr); // Diat 5th Up
        b2.setProperty("v2Interval", 6.0f, nullptr); // -1 Octave
        blocks.addChild(b2, -1, nullptr);

        vt.addChild(blocks, -1, nullptr);
        presets.push_back({ "Euclidean Polyrhythms", vt });
    }

    using Settings = std::vector<std::pair<const char*, float>>;
    const auto add = [&presets](const juce::String& name, int rootKey, ScaleType scale,
                                const std::vector<std::pair<const char*, Settings>>& rack)
    {
        juce::ValueTree vt("MidiFluxState");
        vt.setProperty("rootKey", rootKey, nullptr);
        vt.setProperty("scaleType", static_cast<int>(scale), nullptr);
        vt.setProperty("masterBypassed", false, nullptr);

        juce::ValueTree blocks("Blocks");
        for (const auto& [type, settings] : rack)
        {
            juce::ValueTree block("Block");
            block.setProperty("type", type, nullptr);
            block.setProperty("bypassed", false, nullptr);
            for (const auto& [id, value] : settings)
                block.setProperty(id, value, nullptr);
            blocks.addChild(block, -1, nullptr);
        }
        vt.addChild(blocks, -1, nullptr);
        presets.push_back({ name, vt });
    };

    // Long minor-key runs over three octaves, with an octave echo behind them
    add("Cinematic Arp Cascades", 2, Scale_NaturalMinor, {
        { "chords",      { { "voicing", 3.0f }, { "strumSpeed", 0.0f } } },
        { "arpeggiator", { { "arpMode", 2.0f }, { "arpRate", 2.0f }, { "octaveRange", 3.0f }, { "gateLength", 0.9f }, { "mutateChance", 0.05f } } },
        { "delay",       { { "delayTime", 3.0f }, { "repeats", 3.0f }, { "decay", 0.55f }, { "pitchShift", 12.0f } } } });

    // Minor 7th chords, slowly strummed and a little behind the beat
    add("Lo-Fi Soul Chords", 5, Scale_Dorian, {
        { "chords",    { { "chordType", 5.0f }, { "voicing", 1.0f }, { "strumSpeed", 28.0f }, { "velRamp", -0.15f } } },
        { "humanizer", { { "timeJitter", 14.0f }, { "pushPull", 12.0f }, { "velJitter", 18.0f }, { "durJitter", 0.2f }, { "grooveFeel", 2.0f } } } });

    // Hold a hat note: steady 1/8 notes with rolls thrown in
    add("Trap Hi-Hat Rolls", 0, Scale_Chromatic, {
        { "arpeggiator", { { "arpRate", 1.0f }, { "gateLength", 0.5f }, { "mutateChance", 0.0f } } },
        { "ratchet",     { { "ratchetChance", 0.35f }, { "subdiv", 5.0f }, { "burstRate", 1.0f }, { "velDecay", -0.25f } } },
        { "probability", { { "gateProb", 1.0f }, { "velMin", 60.0f }, { "velMax", 115.0f }, { "velRandomize", 0.35f } } } });

    // Hold a few notes: slow, latched and never quite the same twice
    add("Evolving Ambient Drone", 4, Scale_Lydian, {
        { "arpeggiator", { { "arpMode", 6.0f }, { "arpRate", 0.0f }, { "octaveRange", 2.0f }, { "gateLength", 1.5f }, { "skipChance", 0.2f }, { "mutateChance", 0.3f }, { "holdMode", 1.0f } } },
        { "harmonizer",  { { "v1Interval", 3.0f }, { "v2Interval", 5.0f }, { "voiceProb", 0.6f } } },
        { "lfo",         { { "target", 2.0f }, { "syncRate", 0.0f }, { "waveform", 6.0f }, { "depth", 0.5f } } } });

    // Tightens live playing to 1/16 notes, keeps it in key and adds swing
    add("Tight Funk Quantize", 9, Scale_PentatonicMinor, {
        { "time_quantize",  { { "grid", 6.0f }, { "strength", 0.9f }, { "swing", 0.18f } } },
        { "scale_quantize", { { "snapAmount", 1.0f }, { "syncGlobal", 1.0f } } },
        { "humanizer",      { { "timeJitter", 0.0f }, { "velJitter", 10.0f }, { "durJitter", 0.1f } } } });

    static const struct { const char *name, *category, *description; } about[] = {
        { "Generative Ambient Arp", "Arpeggios", "Hold a chord: spread notes wander up and down, and now and then one changes." },
        { "Acid Cyber-Arp & LFO", "Arpeggios", "A sixteenth-note line with an LFO that sends controller movements to your synth." },
        { "Cinematic Arp Cascades", "Arpeggios", "Long minor-key runs over three octaves, with an octave echo behind them." },
        { "Neo-Soul Strummer", "Chords", "One key plays a strummed, slightly loose soul chord." },
        { "Lo-Fi Soul Chords", "Chords", "Minor sevenths, slowly strummed and a little behind the beat." },
        { "Glitch Mutator & Ratchet", "Rhythm", "Rolls, skipped notes and wrong turns for drums or short sounds." },
        { "Euclidean Polyrhythms", "Rhythm", "Evenly spread pulses in patterns of different lengths." },
        { "Trap Hi-Hat Rolls", "Rhythm", "Hold a hat note: steady eighths with rolls thrown in." },
        { "Evolving Ambient Drone", "Ambient", "Hold a few notes: slow, latched and never quite the same twice." },
        { "Tight Funk Quantize", "Live Playing", "Tightens what you play to sixteenths, keeps it in key and adds swing." } };
    for (auto& p : presets)
        for (const auto& a : about)
            if (p.name == a.name)
            {
                p.isFactory = true;
                p.category = a.category;
                p.description = a.description;
            }
    return presets;
}

std::vector<Preset> PresetManager::activePresets;
bool PresetManager::initialized = false;

juce::File PresetManager::getPresetsFile()
{
    const auto dir = userDataFolder();
    dir.createDirectory();
    return dir.getChildFile("UserPresets.xml");
}

void PresetManager::ensureInitialized()
{
    if (!initialized)
    {
        initialized = true;
        loadFromDisk();
        if (activePresets.empty())
        {
            activePresets = getFactoryPresets();
            saveToDisk();
        }
    }
}

std::vector<Preset>& PresetManager::getPresets()
{
    ensureInitialized();
    return activePresets;
}

void PresetManager::applyPreset(MidiChainProcessor& chain, int presetIndex)
{
    ensureInitialized();
    if (presetIndex >= 0 && presetIndex < static_cast<int>(activePresets.size()))
    {
        chain.setState(activePresets[presetIndex].state);
        chain.setPresetName(activePresets[presetIndex].name);
    }
}

void PresetManager::saveCurrentPreset(int index, const juce::ValueTree& state)
{
    ensureInitialized();
    if (index >= 0 && index < static_cast<int>(activePresets.size()))
    {
        activePresets[index].state = state.createCopy();
        saveToDisk();
    }
}

int PresetManager::find(const juce::String& name)
{
    const auto& all = getPresets();
    for (int i = 0; i < static_cast<int>(all.size()); ++i)
        if (all[static_cast<size_t>(i)].name == name)
            return i;
    return -1;
}

bool PresetManager::renamePreset(int index, const juce::String& newName)
{
    ensureInitialized();
    if (index < 0 || index >= static_cast<int>(activePresets.size()) || activePresets[static_cast<size_t>(index)].isFactory
        || newName.trim().isEmpty() || find(newName.trim()) >= 0)
        return false;
    activePresets[static_cast<size_t>(index)].name = newName.trim();
    saveToDisk();
    return true;
}

void PresetManager::addPreset(const juce::String& name, const juce::ValueTree& state, const juce::String& category)
{
    ensureInitialized();
    if (const int i = find(name); i >= 0)
    {
        auto& p = activePresets[static_cast<size_t>(i)];
        p.state = state.createCopy();
        if (!p.isFactory)
            p.category = category;
        saveToDisk();
        return;
    }
    activePresets.push_back({ name, state.createCopy(), false, category });
    saveToDisk();
}

void PresetManager::deletePreset(int index)
{
    ensureInitialized();
    if (index >= 0 && index < static_cast<int>(activePresets.size()) && activePresets.size() > 1)
    {
        activePresets.erase(activePresets.begin() + index);
        saveToDisk();
    }
}

void PresetManager::resetToFactoryDefaults()
{
    activePresets = getFactoryPresets();
    saveToDisk();
}

void PresetManager::saveToDisk()
{
    juce::ValueTree root("MidiFluxPresets");
    root.setProperty("factoryVersion", factoryPresetsVersion, nullptr);
    for (const auto& p : activePresets)
    {
        juce::ValueTree pTree("Preset");
        pTree.setProperty("name", p.name, nullptr);
        pTree.setProperty("isFactory", p.isFactory, nullptr);
        pTree.setProperty("category", p.category, nullptr);
        pTree.addChild(p.state.createCopy(), -1, nullptr);
        root.addChild(pTree, -1, nullptr);
    }
    std::unique_ptr<juce::XmlElement> xml(root.createXml());
    if (xml != nullptr)
        xml->writeTo(getPresetsFile());
}

void PresetManager::loadFromDisk()
{
    auto file = getPresetsFile();
    if (!file.existsAsFile())
        return;

    std::unique_ptr<juce::XmlElement> xml = juce::parseXML(file);
    if (xml == nullptr)
        return;

    auto root = juce::ValueTree::fromXml(*xml);
    if (!root.isValid() || root.getType() != juce::Identifier("MidiFluxPresets"))
        return;

    activePresets.clear();
    const auto known = getFactoryPresets();
    for (int i = 0; i < root.getNumChildren(); ++i)
    {
        auto c = root.getChild(i);
        if (c.getType() == juce::Identifier("Preset") && c.getNumChildren() > 0)
        {
            Preset p;
            p.name = c.getProperty("name", "Preset").toString();
            p.category = c.getProperty("category", "My presets").toString();
            // Earlier versions didn't mark the plugin's own presets
            for (const auto& factory : known)
                if (factory.name == p.name)
                {
                    p.isFactory = true;
                    p.category = factory.category;
                    p.description = factory.description;
                }
            p.state = c.getChild(0).createCopy();
            activePresets.push_back(p);
        }
    }

    // Saved by an earlier version: add the factory presets that are new since then. Once saved with the
    // current version, any the user deletes stay deleted.
    if (!activePresets.empty() && static_cast<int>(root.getProperty("factoryVersion", 1)) < factoryPresetsVersion)
    {
        for (const auto& factory : getFactoryPresets())
        {
            const bool exists = std::any_of(activePresets.begin(), activePresets.end(),
                                            [&](const Preset& p) { return p.name == factory.name; });
            if (!exists)
                activePresets.push_back(factory);
        }
        saveToDisk();
    }
}

} // namespace MidiFlux
