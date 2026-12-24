#include "HostParameters.h"
#include <cmath>

namespace MidiFlux
{

namespace
{
    enum Global { GlobalBypass, GlobalRootKey, GlobalScale, GlobalScaleSequence, NumGlobals };

    const ParameterDefinition& globalDef(int index)
    {
        static const auto defs = []
        {
            std::vector<juce::String> keys, scales;
            for (int k = 0; k < 12; ++k)
                keys.push_back(ScaleTheory::getNoteName(k));
            for (const auto& scale : ScaleTheory::getAllScales())
                scales.push_back(scale.name);

            const auto lastScale = static_cast<float>(scales.size() - 1);
            return std::array<ParameterDefinition, NumGlobals> {{
                { "bypass",         "Bypass",         0.0f, 1.0f,      0.0f, 1.0f, "", { "Off", "On" } },
                { "root_key",       "Root Key",       0.0f, 11.0f,     0.0f, 1.0f, "", keys },
                { "scale",          "Scale",          0.0f, lastScale, 0.0f, 1.0f, "", scales },
                { "scale_sequence", "Scale Sequence", 0.0f, 1.0f,      0.0f, 1.0f, "", { "Off", "On" } }
            }};
        }();
        return defs[static_cast<size_t>(index)];
    }

    const ParameterDefinition& switchDef(int control)
    {
        static const std::array<ParameterDefinition, ChainAutomation::FirstModuleControl> defs = {{
            { "on",       "On",      0.0f, 1.0f, 1.0f, 1.0f, "", { "Off", "On" } },
            { "solo",     "Solo",    0.0f, 1.0f, 0.0f, 1.0f, "", { "Off", "On" } },
            { "parallel", "Routing", 0.0f, 1.0f, 0.0f, 1.0f, "", { "Series", "Parallel" } }
        }};
        return defs[static_cast<size_t>(control)];
    }

    float toRaw(const ParameterDefinition& def, float normalised) noexcept
    {
        float raw = def.minValue + juce::jlimit(0.0f, 1.0f, normalised) * (def.maxValue - def.minValue);
        if (def.step > 0.0f)
            raw = def.minValue + std::round((raw - def.minValue) / def.step) * def.step;
        return juce::jlimit(def.minValue, def.maxValue, raw);
    }

    float toNormalised(const ParameterDefinition& def, float raw) noexcept
    {
        const float range = def.maxValue - def.minValue;
        return range > 0.0f ? juce::jlimit(0.0f, 1.0f, (raw - def.minValue) / range) : 0.0f;
    }
}

//==============================================================================
class HostParameters::Param : public juce::HostedAudioProcessorParameter
{
public:
    Param(int slotIndex, int controlIndex, juce::String parameterID)
        : slot(slotIndex), control(controlIndex), id(std::move(parameterID)) {}

    juce::String getParameterID() const override { return id; }
    float getValue() const override { return value.load(std::memory_order_relaxed); }

    void setValue(float newValue) override
    {
        const auto* d = def.load();
        if (d == nullptr)
            return;

        // Rounded to the control's steps straight away, so the host reads what a reload would give
        value.store(toNormalised(*d, toRaw(*d, newValue)), std::memory_order_relaxed);
        waiting.store(true, std::memory_order_release);
    }

    float getDefaultValue() const override
    {
        const auto* d = def.load();
        return d != nullptr ? toNormalised(*d, d->defaultValue) : 0.0f;
    }

    juce::String getName(int maximumLength) const override
    {
        const juce::SpinLock::ScopedLockType sl(nameLock);
        return name.substring(0, maximumLength);
    }

    void setName(const juce::String& newName)
    {
        const juce::SpinLock::ScopedLockType sl(nameLock);
        name = newName;
    }

    juce::String getLabel() const override { return {}; }

    juce::String getText(float normalised, int maximumLength) const override
    {
        const auto* d = def.load();
        if (d == nullptr)
            return "-";

        const float raw = toRaw(*d, normalised);
        juce::String text;
        if (!d->options.empty())
            text = d->options[static_cast<size_t>(juce::jlimit(0, static_cast<int>(d->options.size()) - 1,
                                                              juce::roundToInt(raw)))];
        else
            text = d->toText(raw);
        return maximumLength > 0 ? text.substring(0, maximumLength) : text;
    }

    float getValueForText(const juce::String& text) const override
    {
        const auto* d = def.load();
        if (d == nullptr)
            return 0.0f;

        const auto wanted = text.trim();
        for (size_t i = 0; i < d->options.size(); ++i)
            if (wanted.equalsIgnoreCase(d->options[i]))
                return toNormalised(*d, static_cast<float>(i));
        return toNormalised(*d, d->fromText(wanted));
    }

    /** The control as it is now in the rack */
    float readRaw(MidiChainProcessor& chain, MidiBlock* block) const noexcept
    {
        if (slot < 0)
        {
            switch (control)
            {
                case GlobalBypass:        return chain.isMasterBypassed() ? 1.0f : 0.0f;
                case GlobalRootKey:       return static_cast<float>(chain.getGlobalRootKey());
                case GlobalScale:         return static_cast<float>(chain.getGlobalScaleType());
                case GlobalScaleSequence: return chain.getScaleProgression().isEnabled() ? 1.0f : 0.0f;
                default:                  return 0.0f;
            }
        }
        switch (control)
        {
            case OnSwitch:       return block->isBypassed() ? 0.0f : 1.0f;
            case SoloSwitch:     return block->isSoloed() ? 1.0f : 0.0f;
            case ParallelSwitch: return block->getRoutingMode() == RoutingMode::Parallel ? 1.0f : 0.0f;
            default:             return block->getParameterValue(control - FirstModuleControl);
        }
    }

    void writeRaw(MidiChainProcessor& chain, MidiBlock* block, float raw) const noexcept
    {
        const bool on = raw >= 0.5f;
        if (slot < 0)
        {
            switch (control)
            {
                case GlobalBypass:        chain.setMasterBypassed(on); break;
                case GlobalRootKey:       chain.setGlobalRootKey(juce::roundToInt(raw)); break;
                case GlobalScale:         chain.setGlobalScaleType(juce::roundToInt(raw)); break;
                case GlobalScaleSequence: chain.getScaleProgression().setEnabled(on); break;
                default:                  break;
            }
            return;
        }
        switch (control)
        {
            case OnSwitch:       block->setBypassed(!on); break;
            case SoloSwitch:     block->setSoloed(on); break;
            case ParallelSwitch: block->setRoutingMode(on ? RoutingMode::Parallel : RoutingMode::Series); break;
            default:             block->setParameterValue(control - FirstModuleControl, raw); break;
        }
    }

    const int slot, control;
    const juce::String id;

    std::atomic<const ParameterDefinition*> def{ nullptr }; // nullptr while nothing uses this parameter
    std::atomic<float> value{ 0.0f };
    std::atomic<bool> waiting{ false };  // set by the host, not yet applied to the rack
    std::atomic<bool> tellHost{ false }; // changed in the rack, not yet reported to the host
    float lastRaw = 0.0f;                // guarded by the chain's lock
    bool gestureActive = false;          // message thread only

private:
    mutable juce::SpinLock nameLock;
    juce::String name;
};

//==============================================================================
HostParameters::HostParameters(juce::AudioProcessor& owner, MidiChainProcessor& chain)
    : processor(owner), chainProcessor(chain)
{
    params.reserve(NumGlobals + NumSlots * NumControls);

    for (int i = 0; i < NumGlobals; ++i)
    {
        auto param = std::make_unique<Param>(-1, i, globalDef(i).id);
        param->def = &globalDef(i);
        param->setName(globalDef(i).name);
        params.push_back(param.get());
        processor.addParameter(param.release());
    }

    for (int slot = 0; slot < NumSlots; ++slot)
    {
        const auto number = juce::String(slot + 1);
        auto group = std::make_unique<juce::AudioProcessorParameterGroup>("slot" + number, "Slot " + number, " | ");
        for (int control = 0; control < NumControls; ++control)
        {
            const auto suffix = control < FirstModuleControl ? switchDef(control).id
                                                             : "p" + juce::String(control - FirstModuleControl + 1);
            auto param = std::make_unique<Param>(slot, control, "slot" + number + "_" + suffix);
            params.push_back(param.get());
            group->addChild(std::move(param));
        }
        processor.addParameterGroup(std::move(group));
    }

    chainProcessor.setAutomation(this);
    hostHasLoadedState();
    namesChanged = false;
    startTimerHz(30);
}

HostParameters::~HostParameters()
{
    stopTimer();
    chainProcessor.setAutomation(nullptr);
}

juce::AudioProcessorParameter* HostParameters::getBypassParameter() const noexcept
{
    return params[GlobalBypass];
}

HostParameters::Param* HostParameters::find(int slot, int control) const noexcept
{
    if (slot < 0 || slot >= NumSlots || control < 0 || control >= NumControls)
        return nullptr;
    return params[static_cast<size_t>(NumGlobals + slot * NumControls + control)];
}

void HostParameters::applyHostChanges(MidiChainProcessor& chain) noexcept
{
    blocksProcessed.fetch_add(1, std::memory_order_relaxed);

    for (auto* p : params)
    {
        if (!p->waiting.load(std::memory_order_relaxed) || !p->waiting.exchange(false, std::memory_order_acquire))
            continue;

        const auto* def = p->def.load(std::memory_order_relaxed);
        auto* block = p->slot >= 0 ? chain.findBlockInSlot(p->slot) : nullptr;
        if (def == nullptr || (p->slot >= 0 && block == nullptr))
            continue;

        const float raw = toRaw(*def, p->getValue());
        if (raw != p->lastRaw)
            p->writeRaw(chain, block, raw);
        p->lastRaw = p->readRaw(chain, block);
        if (p->lastRaw != raw)
            p->value.store(toNormalised(*def, p->lastRaw), std::memory_order_relaxed);
    }
}

void HostParameters::readValues(MidiChainProcessor& chain, bool tellHost) noexcept
{
    int slot = -1;
    MidiBlock* block = nullptr;
    for (auto* p : params)
    {
        if (p->slot != slot)
        {
            slot = p->slot;
            block = chain.findBlockInSlot(slot);
        }

        const auto* def = p->def.load(std::memory_order_relaxed);
        if (def == nullptr || (slot >= 0 && block == nullptr))
            continue;

        // Compared with the last value seen in the rack, not with the host's value, which may be newer
        const float raw = p->readRaw(chain, block);
        if (raw == p->lastRaw)
            continue;

        p->lastRaw = raw;
        p->value.store(toNormalised(*def, raw), std::memory_order_relaxed);
        if (tellHost)
            p->tellHost.store(true, std::memory_order_release);
    }
}

void HostParameters::findOtherChanges(MidiChainProcessor& chain) noexcept
{
    readValues(chain, true);
}

void HostParameters::rackChanged(MidiChainProcessor& chain)
{
    for (auto* p : params)
    {
        if (p->slot >= 0)
        {
            auto* block = chain.findBlockInSlot(p->slot);
            const auto prefix = "Slot " + juce::String(p->slot + 1) + " ";
            const int moduleControl = p->control - FirstModuleControl;

            const ParameterDefinition* def = nullptr;
            if (block != nullptr && moduleControl < 0)
                def = &switchDef(p->control);
            else if (block != nullptr && moduleControl < block->getNumParameters())
                def = &block->getParameterDef(moduleControl);

            p->setName(def != nullptr ? prefix + block->getDisplayName() + ": " + def->name
                                      : prefix + (moduleControl < 0 ? switchDef(p->control).name
                                                                    : "Control " + juce::String(moduleControl + 1))
                                               + " (unused)");

            // A change meant for the module that was here before must not reach the new one
            if (p->def.exchange(def) != def)
                p->waiting = false;

            if (def == nullptr)
            {
                p->lastRaw = 0.0f;
                p->tellHost = p->value.exchange(0.0f) != 0.0f;
                continue;
            }
        }

        const auto* def = p->def.load();
        const float raw = p->readRaw(chain, p->slot >= 0 ? chain.findBlockInSlot(p->slot) : nullptr);
        const float normalised = toNormalised(*def, raw);
        p->lastRaw = raw;
        if (toRaw(*def, p->value.load()) != raw)
        {
            p->waiting = false;
            p->value = normalised;
            p->tellHost = true;
        }
    }

    rackWasReplaced = true;
    namesChanged = true;
}

void HostParameters::applyWaitingChanges()
{
    chainProcessor.serviceAutomation();
}

void HostParameters::hostHasLoadedState()
{
    for (auto* p : params)
        p->tellHost = false;
    rackWasReplaced = false;
}

void HostParameters::setGestureActive(int slot, int control, bool isActive)
{
    auto* p = find(slot, control);
    if (p == nullptr || p->gestureActive == isActive)
        return;

    if (isActive)
    {
        p->gestureActive = true;
        p->beginChangeGesture();
        return;
    }

    // The last movement has to arrive before the gesture ends
    applyWaitingChanges();
    if (p->tellHost.exchange(false))
        p->sendValueChangedMessageToListeners(p->getValue());
    p->endChangeGesture();
    p->gestureActive = false;
}

juce::String HostParameters::getParameterName(int slot, int control) const
{
    const auto* p = find(slot, control);
    return p != nullptr ? p->getName(128) : juce::String();
}

void HostParameters::timerCallback()
{
    // With no audio running, nothing else moves changes between the host and the rack
    const auto processed = blocksProcessed.load();
    if (processed == blocksProcessedAtLastTick)
        applyWaitingChanges();
    blocksProcessedAtLastTick = blocksProcessed.load();

    if (namesChanged.exchange(false))
        processor.updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withParameterInfoChanged(true));

    // Loading a preset isn't a hand on a knob, so it is reported without gestures
    const bool useGestures = !rackWasReplaced.exchange(false);
    for (auto* p : params)
    {
        if (!p->tellHost.load(std::memory_order_relaxed) || !p->tellHost.exchange(false))
            continue;

        const bool ownGesture = useGestures && !p->gestureActive;
        if (ownGesture)
            p->beginChangeGesture();
        p->sendValueChangedMessageToListeners(p->getValue());
        if (ownGesture)
            p->endChangeGesture();
    }
}

} // namespace MidiFlux
