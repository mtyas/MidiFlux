#include "MidiLearnManager.h"
#include "MidiChainProcessor.h"
#include "../Common/UserDataFolder.h"
#include <algorithm>
#include <cmath>

namespace MidiFlux
{

MidiLearnManager::MidiLearnManager() = default;

MidiLearnManager::Target MidiLearnManager::parseTarget(const juce::String& paramID)
{
    if (paramID == "global:rootKey")        return { Target::RootKey };
    if (paramID == "global:scaleType")      return { Target::ScaleType };
    if (paramID == "global:scaleSeqEnable") return { Target::ScaleSeqEnable };

    const auto parts = juce::StringArray::fromTokens(paramID, ":", "");
    if (parts.size() < 3 || parts[0] != "block")
        return {};

    const int block = parts[1].getIntValue();
    if (parts[2] == "power")                       return { Target::Power, block };
    if (parts[2] == "routing")                     return { Target::Routing, block };
    if (parts[2] == "param" && parts.size() == 4)  return { Target::Param, block, parts[3].getIntValue() };
    return {};
}

juce::String MidiLearnManager::formatTarget(const Target& target)
{
    const auto block = "block:" + juce::String(target.block);
    switch (target.kind)
    {
        case Target::Power:          return block + ":power";
        case Target::Routing:        return block + ":routing";
        case Target::Param:          return block + ":param:" + juce::String(target.param);
        case Target::RootKey:        return "global:rootKey";
        case Target::ScaleType:      return "global:scaleType";
        case Target::ScaleSeqEnable: return "global:scaleSeqEnable";
        case Target::None:           break;
    }
    return {};
}

template <typename Predicate>
void MidiLearnManager::removeEntries(Predicate&& shouldRemove)
{
    const auto end = std::remove_if(entries.begin(), entries.begin() + numEntries, shouldRemove);
    numEntries = static_cast<int>(end - entries.begin());
}

void MidiLearnManager::addEntry(const Entry& entry) noexcept
{
    if (numEntries < MAX_MAPPINGS)
        entries[static_cast<size_t>(numEntries++)] = entry;
}

void MidiLearnManager::startLearning(const juce::String& paramID)
{
    const auto target = parseTarget(paramID);
    const juce::SpinLock::ScopedLockType sl(lock);
    learningTarget = target;
    learningActive.store(true, std::memory_order_release);
}

void MidiLearnManager::cancelLearning()
{
    const juce::SpinLock::ScopedLockType sl(lock);
    learningTarget = {};
    learningActive.store(false, std::memory_order_release);
}

bool MidiLearnManager::isLearningParam(const juce::String& paramID) const
{
    if (!learningActive.load(std::memory_order_acquire))
        return false;
    return getLearningParamID() == paramID;
}

juce::String MidiLearnManager::getLearningParamID() const
{
    Target target;
    {
        const juce::SpinLock::ScopedLockType sl(lock);
        target = learningTarget;
    }
    return formatTarget(target);
}

void MidiLearnManager::setMapping(const juce::String& paramID, int cc, int channel)
{
    const auto target = parseTarget(paramID);
    if (target.kind == Target::None)
        return;

    cc = juce::jlimit(0, 127, cc);
    channel = juce::jlimit(0, 16, channel);

    const juce::SpinLock::ScopedLockType sl(lock);
    // A controller drives one parameter, and a parameter follows one controller
    removeEntries([&](const Entry& m) {
        return m.target == target || (m.cc == cc && (m.channel == channel || m.channel == 0 || channel == 0));
    });
    addEntry({ target, channel, cc });
}

void MidiLearnManager::removeMappingForParam(const juce::String& paramID)
{
    const auto target = parseTarget(paramID);
    const juce::SpinLock::ScopedLockType sl(lock);
    removeEntries([&](const Entry& m) { return m.target == target; });
}

void MidiLearnManager::removeMappingForCC(int cc, int channel)
{
    const juce::SpinLock::ScopedLockType sl(lock);
    removeEntries([&](const Entry& m) {
        return m.cc == cc && (m.channel == channel || channel == 0 || m.channel == 0);
    });
}

void MidiLearnManager::clearAllMappings()
{
    const juce::SpinLock::ScopedLockType sl(lock);
    numEntries = 0;
    learningTarget = {};
    learningActive.store(false, std::memory_order_release);
}

bool MidiLearnManager::getMappingForParam(const juce::String& paramID, int& outCC, int& outChannel) const
{
    const auto target = parseTarget(paramID);
    const juce::SpinLock::ScopedLockType sl(lock);
    for (int i = 0; i < numEntries; ++i)
    {
        const auto& m = entries[static_cast<size_t>(i)];
        if (m.target == target)
        {
            outCC = m.cc;
            outChannel = m.channel;
            return true;
        }
    }
    return false;
}

std::vector<MidiMapping> MidiLearnManager::getAllMappings() const
{
    std::array<Entry, MAX_MAPPINGS> copy;
    int count = 0;
    {
        const juce::SpinLock::ScopedLockType sl(lock);
        copy = entries;
        count = numEntries;
    }

    std::vector<MidiMapping> result;
    for (int i = 0; i < count; ++i)
    {
        const auto& m = copy[static_cast<size_t>(i)];
        result.push_back({ formatTarget(m.target), m.channel, m.cc });
    }
    return result;
}

void MidiLearnManager::remapBlockMoved(int fromIndex, int toIndex)
{
    if (fromIndex == toIndex)
        return;

    const juce::SpinLock::ScopedLockType sl(lock);
    for (int i = 0; i < numEntries; ++i)
    {
        auto& target = entries[static_cast<size_t>(i)].target;
        if (!target.isInBlock())
            continue;

        if (target.block == fromIndex)
            target.block = toIndex;
        else if (fromIndex < toIndex && target.block > fromIndex && target.block <= toIndex)
            --target.block;
        else if (fromIndex > toIndex && target.block >= toIndex && target.block < fromIndex)
            ++target.block;
    }
}

void MidiLearnManager::remapBlockInserted(int index)
{
    const juce::SpinLock::ScopedLockType sl(lock);
    for (int i = 0; i < numEntries; ++i)
    {
        auto& target = entries[static_cast<size_t>(i)].target;
        if (target.isInBlock() && target.block >= index)
            ++target.block;
    }
}

void MidiLearnManager::remapBlockRemoved(int index)
{
    const juce::SpinLock::ScopedLockType sl(lock);
    removeEntries([index](const Entry& m) { return m.target.isInBlock() && m.target.block == index; });
    for (int i = 0; i < numEntries; ++i)
    {
        auto& target = entries[static_cast<size_t>(i)].target;
        if (target.isInBlock() && target.block > index)
            --target.block;
    }
}

void MidiLearnManager::applyParameterChange(const Target& target, int ccVal, MidiChainProcessor& chain)
{
    const float normVal = static_cast<float>(ccVal) / 127.0f;

    if (target.isInBlock())
    {
        auto* block = chain.getBlock(target.block);
        if (!block)
            return;

        if (target.kind == Target::Power)
        {
            block->setBypassed(ccVal < 64);
        }
        else if (target.kind == Target::Routing)
        {
            block->setRoutingMode(ccVal >= 64 ? RoutingMode::Parallel : RoutingMode::Series);
        }
        else if (target.param >= 0 && target.param < block->getNumParameters())
        {
            const auto& def = block->getParameterDef(target.param);
            float val = def.minValue + normVal * (def.maxValue - def.minValue);
            if (def.step > 0.0f)
                val = def.minValue + std::round((val - def.minValue) / def.step) * def.step;
            block->setParameterValue(target.param, val);
        }
    }
    else if (target.kind == Target::RootKey)
    {
        chain.setGlobalRootKey(juce::jlimit(0, 11, static_cast<int>(normVal * 12.0f)));
    }
    else if (target.kind == Target::ScaleType)
    {
        chain.setGlobalScaleType(juce::jlimit(0, static_cast<int>(NumScales) - 1,
                                              static_cast<int>(normVal * static_cast<float>(NumScales))));
    }
    else if (target.kind == Target::ScaleSeqEnable)
    {
        chain.getScaleProgression().setEnabled(ccVal >= 64);
    }
}

void MidiLearnManager::processMidiController(const juce::MidiMessage& msg, MidiChainProcessor& chain)
{
    // Controllers 120 and up are channel mode messages (all notes off, ...), never mapped
    if (!msg.isController() || msg.getControllerNumber() >= 120)
        return;

    const int cc = msg.getControllerNumber();
    const int channel = msg.getChannel();

    std::array<Target, 16> matches;
    size_t numMatches = 0;
    {
        const juce::SpinLock::ScopedLockType sl(lock);

        if (learningActive.load(std::memory_order_acquire))
        {
            const auto target = std::exchange(learningTarget, Target {});
            learningActive.store(false, std::memory_order_release);
            if (target.kind != Target::None)
            {
                // Learned controllers respond on any channel
                removeEntries([&](const Entry& m) { return m.target == target || m.cc == cc; });
                addEntry({ target, 0, cc });
            }
        }

        for (int i = 0; i < numEntries && numMatches < matches.size(); ++i)
        {
            const auto& m = entries[static_cast<size_t>(i)];
            if (m.cc == cc && (m.channel == 0 || m.channel == channel))
                matches[numMatches++] = m.target;
        }
    }

    for (size_t i = 0; i < numMatches; ++i)
        applyParameterChange(matches[i], msg.getControllerValue(), chain);
}

juce::ValueTree MidiLearnManager::getState() const
{
    juce::ValueTree tree("MidiMappings");
    for (const auto& m : getAllMappings())
    {
        juce::ValueTree child("Mapping");
        child.setProperty("paramID", m.paramID, nullptr);
        child.setProperty("cc", m.cc, nullptr);
        child.setProperty("channel", m.channel, nullptr);
        tree.addChild(child, -1, nullptr);
    }
    return tree;
}

void MidiLearnManager::setState(const juce::ValueTree& vt)
{
    const juce::Identifier type("MidiMappings");
    const auto root = vt.hasType(type) ? vt : vt.getChildWithName(type);
    if (!root.isValid())
        return;

    std::vector<Entry> loaded;
    for (const auto& child : root)
    {
        if (!child.hasType("Mapping"))
            continue;

        const Entry entry { parseTarget(child.getProperty("paramID", "").toString()),
                            juce::jlimit(0, 16, static_cast<int>(child.getProperty("channel", 0))),
                            static_cast<int>(child.getProperty("cc", 0)) };
        if (entry.target.kind != Target::None && entry.cc >= 0 && entry.cc <= 127)
            loaded.push_back(entry);
    }

    const juce::SpinLock::ScopedLockType sl(lock);
    numEntries = 0;
    for (const auto& entry : loaded)
        addEntry(entry);
}

juce::File MidiLearnManager::getDefaultMappingsFile()
{
    return userDataFolder().getChildFile("midi_mappings.xml");
}

void MidiLearnManager::saveDefaultMapToFile()
{
    auto file = getDefaultMappingsFile();
    file.getParentDirectory().createDirectory();

    auto vt = getState();
    std::unique_ptr<juce::XmlElement> xml(vt.createXml());
    if (xml != nullptr)
        xml->writeTo(file);
}

void MidiLearnManager::loadDefaultMapFromFile()
{
    auto file = getDefaultMappingsFile();
    if (!file.existsAsFile())
        return;

    std::unique_ptr<juce::XmlElement> xml = juce::parseXML(file);
    if (xml != nullptr)
    {
        auto vt = juce::ValueTree::fromXml(*xml);
        if (vt.isValid())
            setState(vt);
    }
}

} // namespace MidiFlux
