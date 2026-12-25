#include "MidiChainProcessor.h"

namespace MidiFlux
{

MidiChainProcessor::MidiChainProcessor()
{
}

MidiChainProcessor::~MidiChainProcessor()
{
}

void MidiChainProcessor::prepare(double sampleRate, int maxSamplesPerBlock)
{
    std::lock_guard<std::recursive_mutex> lock(chainMutex);
    currentSampleRate = sampleRate;
    currentBlockSize = maxSamplesPerBlock;

    mainInputBuffer.ensureSize(16384);
    currentChainBuffer.ensureSize(16384);
    nextBlockBuffer.ensureSize(16384);
    deferredInput.ensureSize(16384);
    outputBuffer.ensureSize(16384);
    mpeBuffer.ensureSize(65536);

    for (auto& block : blocks)
    {
        if (block)
            block->prepare(sampleRate, maxSamplesPerBlock);
    }
}

void MidiChainProcessor::reset()
{
    std::lock_guard<std::recursive_mutex> lock(chainMutex);
    for (auto& block : blocks)
    {
        if (block)
            block->reset();
    }
}

void MidiChainProcessor::panic(juce::MidiBuffer& outBuffer)
{
    std::lock_guard<std::recursive_mutex> lock(chainMutex);
    for (auto& block : blocks)
    {
        if (block)
            block->allNotesOff(outBuffer);
    }
    for (int ch = 1; ch <= 16; ++ch)
    {
        outBuffer.addEvent(juce::MidiMessage::allNotesOff(ch), 0);
        outBuffer.addEvent(juce::MidiMessage::allSoundOff(ch), 0);
    }
}

void MidiChainProcessor::rackChanged()
{
    releaseHeldNotes();

    // Every block keeps its slot; new ones take the first that is free
    std::bitset<ChainAutomation::NumSlots> taken;
    for (auto& block : blocks)
    {
        const int slot = block->getAutomationSlot();
        if (slot >= 0 && slot < ChainAutomation::NumSlots && !taken[static_cast<size_t>(slot)])
            taken.set(static_cast<size_t>(slot));
        else
            block->setAutomationSlot(-1);
    }
    for (auto& block : blocks)
    {
        for (int slot = 0; block->getAutomationSlot() < 0 && slot < ChainAutomation::NumSlots; ++slot)
        {
            if (taken[static_cast<size_t>(slot)])
                continue;
            taken.set(static_cast<size_t>(slot));
            block->setAutomationSlot(slot);
        }
    }

    if (automation != nullptr)
        automation->rackChanged(*this);
}

MidiBlock* MidiChainProcessor::findBlockInSlot(int slot) const noexcept
{
    for (const auto& block : blocks)
        if (block->getAutomationSlot() == slot)
            return block.get();
    return nullptr;
}

void MidiChainProcessor::setAutomation(ChainAutomation* newAutomation)
{
    std::lock_guard<std::recursive_mutex> lock(chainMutex);
    automation = newAutomation;
    if (automation != nullptr)
        automation->rackChanged(*this);
}

void MidiChainProcessor::serviceAutomation()
{
    std::lock_guard<std::recursive_mutex> lock(chainMutex);
    if (automation != nullptr)
    {
        automation->applyHostChanges(*this);
        automation->findOtherChanges(*this);
    }
}

void MidiChainProcessor::pushActivityEvent(int note, uint8_t vel, bool isNoteOn, bool isOutput)
{
    int w = activityWritePos.load(std::memory_order_relaxed);
    activityBuffer[w] = { note, vel, isNoteOn, isOutput };
    activityWritePos.store((w + 1) % activityBufferSize, std::memory_order_release);
}

int MidiChainProcessor::getPendingActivityEvents(std::vector<MidiActivityEvent>& dest)
{
    dest.clear();
    int w = activityWritePos.load(std::memory_order_acquire);
    while (activityReadPos != w)
    {
        dest.push_back(activityBuffer[activityReadPos]);
        activityReadPos = (activityReadPos + 1) % activityBufferSize;
    }
    return static_cast<int>(dest.size());
}

uint64_t MidiChainProcessor::getRoutingSignature() const noexcept
{
    uint64_t signature = 1;
    for (const auto& b : blocks)
        if (b)
            signature = signature * 31 + (b->isSoloed() ? 1u : 0u) + (b->isBypassed() ? 2u : 0u)
                      + (b->getRoutingMode() == RoutingMode::Parallel ? 4u : 0u);
    return signature;
}

void MidiChainProcessor::finishOutput(juce::MidiBuffer& midiBuffer, const juce::MidiBuffer& output, bool releaseHeldNotes)
{
    outputBuffer.clear();
    if (releaseHeldNotes)
    {
        for (int ch = 0; ch < 16; ++ch)
        {
            auto& notes = soundingNotes[static_cast<size_t>(ch)];
            if (notes.none())
                continue;
            for (int note = 0; note < 128; ++note)
                if (notes[static_cast<size_t>(note)])
                    outputBuffer.addEvent(juce::MidiMessage::noteOff(ch + 1, note), 0);
            notes.reset();
        }
    }
    if (releaseHeldNotes)
        mpeOutput.clearNotes();
    if (isMpe() && !masterBypassed.load(std::memory_order_relaxed))
    {
        mpeBuffer.clear();
        mpeOutput.process(midiBuffer, output, mpeBuffer);
        outputBuffer.addEvents(mpeBuffer, 0, -1, 0);
    }
    else
    {
        mpeOutput.followKeys(midiBuffer);
        outputBuffer.addEvents(output, 0, -1, 0);
    }

    for (const auto meta : outputBuffer)
    {
        const auto msg = meta.getMessage();
        if (msg.isNoteOnOrOff())
            soundingNotes[static_cast<size_t>(msg.getChannel() - 1)][static_cast<size_t>(msg.getNoteNumber())] = msg.isNoteOn();
        else if (msg.isAllNotesOff() || msg.isAllSoundOff())
            soundingNotes[static_cast<size_t>(msg.getChannel() - 1)].reset();
    }

    midiBuffer.clear();
    midiBuffer.addEvents(outputBuffer, 0, -1, 0);
}

void MidiChainProcessor::processMidi(juce::MidiBuffer& midiBuffer, BlockContext ctx)
{
    // Log incoming MIDI for visualizer
    for (const auto meta : midiBuffer)
    {
        auto msg = meta.getMessage();
        if (msg.isNoteOn())
            pushActivityEvent(msg.getNoteNumber(), msg.getVelocity(), true, false);
        else if (msg.isNoteOff())
            pushActivityEvent(msg.getNoteNumber(), 0, false, false);
    }

    isDawPlayingFlag.store(ctx.isPlaying, std::memory_order_relaxed);

    std::unique_lock<std::recursive_mutex> lock(chainMutex, std::try_to_lock);
    if (!lock.owns_lock())
    {
        // The UI is changing the chain this instant. Hold this block's MIDI and process it with the
        // next one: letting it through unprocessed would sound wrong notes that may never be released.
        for (const auto meta : midiBuffer)
            deferredInput.addEvent(meta.data, meta.numBytes, 0);
        midiBuffer.clear();
        return;
    }

    if (automation != nullptr)
        automation->applyHostChanges(*this);
    const juce::ScopeGuard reportChanges { [this] { if (automation != nullptr) automation->findOtherChanges(*this); } };

    if (!deferredInput.isEmpty())
    {
        deferredInput.addEvents(midiBuffer, 0, -1, 0);
        midiBuffer.clear();
        midiBuffer.addEvents(deferredInput, 0, -1, 0);
        deferredInput.clear();
    }

    for (const auto meta : midiBuffer)
    {
        const auto msg = meta.getMessage();
        if (msg.isController())
            midiLearnManager.processMidiController(msg, *this);
    }

    // When the path from input to output changes, the note-offs still to come may no longer match the
    // notes that are sounding, so release those first
    const bool bypassed = masterBypassed.load(std::memory_order_relaxed);
    const auto routing = getRoutingSignature() * 4 + (bypassed ? 1u : 0u) + (isMpe() ? 2u : 0u);
    const bool releaseHeldNotes = heldNotesReleaseRequested.exchange(false) || routing != lastRoutingSignature;
    lastRoutingSignature = routing;

    if (bypassed)
    {
        currentChainBuffer.clear();
        currentChainBuffer.addEvents(midiBuffer, 0, -1, 0);
        finishOutput(midiBuffer, currentChainBuffer, releaseHeldNotes);
        return;
    }

    if (scaleProgression.isEnabled())
    {
        auto pb = scaleProgression.getPlaybackState(ctx.ppqPosition, ctx.timeSigNumerator, ctx.timeSigDenominator);
        pb.isPlaying = ctx.isPlaying;
        lastPlaybackState = pb;

        ctx.rootKey = pb.activeRootKey;
        ctx.scaleType = pb.activeScaleType;
    }
    else
    {
        ctx.rootKey = globalRootKey.load(std::memory_order_relaxed);
        ctx.scaleType = globalScaleType.load(std::memory_order_relaxed);
    }

    ctx.mpe = isMpe();
    seedBlocksForBar(ctx);

    // Check if any block is soloed
    bool hasSolo = false;
    for (const auto& b : blocks)
    {
        if (b && b->isSoloed())
        {
            hasSolo = true;
            break;
        }
    }

    mainInputBuffer.clear();
    mainInputBuffer.addEvents(midiBuffer, 0, -1, 0);

    currentChainBuffer.clear();
    currentChainBuffer.addEvents(midiBuffer, 0, -1, 0);

    for (size_t i = 0; i < blocks.size(); ++i)
    {
        auto& block = blocks[i];
        if (!block)
            continue;

        if (hasSolo && !block->isSoloed())
        {
            // If another block is soloed, this block is bypassed
            continue;
        }

        if (block->isBypassed())
        {
            block->flushIfNewlyBypassed(currentChainBuffer);
            continue;
        }
        block->flushIfNewlyBypassed(currentChainBuffer);

        nextBlockBuffer.clear();

        if (block->getRoutingMode() == RoutingMode::Parallel && i > 0)
        {
            // Parallel routing: processes raw DAW input directly, output merges into chain
            block->notesIn.add(mainInputBuffer);
            block->processBlock(mainInputBuffer, nextBlockBuffer, ctx);
            block->notesOut.add(nextBlockBuffer);
            currentChainBuffer.addEvents(nextBlockBuffer, 0, -1, 0);
        }
        else
        {
            // Series routing: processes output of previous module
            block->notesIn.add(currentChainBuffer);
            block->processBlock(currentChainBuffer, nextBlockBuffer, ctx);
            block->notesOut.add(nextBlockBuffer);
            currentChainBuffer.swapWith(nextBlockBuffer);
        }
    }

    finishOutput(midiBuffer, currentChainBuffer, releaseHeldNotes);

    // Log outgoing MIDI for visualizer
    for (const auto meta : midiBuffer)
    {
        auto msg = meta.getMessage();
        if (msg.isNoteOn())
            pushActivityEvent(msg.getNoteNumber(), msg.getVelocity(), true, true);
        else if (msg.isNoteOff())
            pushActivityEvent(msg.getNoteNumber(), 0, false, true);
    }
}

int MidiChainProcessor::getNumBlocks()
{
    std::lock_guard<std::recursive_mutex> lock(chainMutex);
    return static_cast<int>(blocks.size());
}

std::shared_ptr<MidiBlock> MidiChainProcessor::shareBlock(int index) const
{
    const std::lock_guard<std::recursive_mutex> lock(chainMutex);
    return index >= 0 && index < static_cast<int>(blocks.size()) ? blocks[static_cast<size_t>(index)] : nullptr;
}

MidiBlock* MidiChainProcessor::getBlock(int index)
{
    std::lock_guard<std::recursive_mutex> lock(chainMutex);
    if (index >= 0 && index < static_cast<int>(blocks.size()))
        return blocks[index].get();
    return nullptr;
}

void MidiChainProcessor::addBlock(const juce::String& typeId)
{
    auto newBlock = MidiBlockFactory::createBlock(typeId);
    if (!newBlock)
        return;

    newBlock->prepare(currentSampleRate, currentBlockSize);

    {
        std::lock_guard<std::recursive_mutex> lock(chainMutex);
        blocks.push_back(std::move(newBlock));
        rackChanged();
    }

    if (onChainModified)
        onChainModified();
}

void MidiChainProcessor::insertBlock(int index, const juce::String& typeId)
{
    auto newBlock = MidiBlockFactory::createBlock(typeId);
    if (!newBlock)
        return;

    newBlock->prepare(currentSampleRate, currentBlockSize);

    {
        std::lock_guard<std::recursive_mutex> lock(chainMutex);
        index = juce::jlimit(0, static_cast<int>(blocks.size()), index);
        blocks.insert(blocks.begin() + index, std::move(newBlock));
        midiLearnManager.remapBlockInserted(index);
        rackChanged();
    }

    if (onChainModified)
        onChainModified();
}

void MidiChainProcessor::removeBlock(int index)
{
    {
        std::lock_guard<std::recursive_mutex> lock(chainMutex);
        if (index >= 0 && index < static_cast<int>(blocks.size()))
        {
            blocks.erase(blocks.begin() + index);
            midiLearnManager.remapBlockRemoved(index);
            rackChanged();
        }
    }

    if (onChainModified)
        onChainModified();
}

void MidiChainProcessor::duplicateBlock(int index)
{
    const auto original = shareBlock(index);
    if (original == nullptr)
        return;
    std::shared_ptr<MidiBlock> copy = MidiBlockFactory::createBlock(original->getTypeId());
    if (copy == nullptr)
        return;
    copy->prepare(currentSampleRate, currentBlockSize);

    {
        std::lock_guard<std::recursive_mutex> lock(chainMutex);
        auto state = original->getState();
        state.removeProperty("slot", nullptr); // it gets one of its own
        copy->setState(state);
        const int at = juce::jlimit(0, static_cast<int>(blocks.size()), index + 1);
        blocks.insert(blocks.begin() + at, std::move(copy));
        midiLearnManager.remapBlockInserted(at);
        rackChanged();
    }

    if (onChainModified)
        onChainModified();
}

void MidiChainProcessor::moveBlock(int fromIndex, int toIndex)
{
    {
        std::lock_guard<std::recursive_mutex> lock(chainMutex);
        int n = static_cast<int>(blocks.size());
        if (fromIndex >= 0 && fromIndex < n && toIndex >= 0 && toIndex < n && fromIndex != toIndex)
        {
            auto moved = std::move(blocks[fromIndex]);
            blocks.erase(blocks.begin() + fromIndex);
            blocks.insert(blocks.begin() + toIndex, std::move(moved));
            midiLearnManager.remapBlockMoved(fromIndex, toIndex);
            rackChanged();
        }
    }

    if (onChainModified)
        onChainModified();
}

void MidiChainProcessor::clearAllBlocks()
{
    {
        std::lock_guard<std::recursive_mutex> lock(chainMutex);
        blocks.clear();
        rackChanged();
    }

    if (onChainModified)
        onChainModified();
}

void MidiChainProcessor::randomizeAll()
{
    randomizeRack(true);
}

void MidiChainProcessor::randomizeRack(bool randomizeModules)
{
    {
        std::lock_guard<std::recursive_mutex> lock(chainMutex);
        FastRandom rng;

        if (randomizeModules)
        {
            blocks.clear();

            // Choose between 1 and 6 modules
            int count = rng.nextInt(1, 6);

            static const std::vector<const char*> allTypes = {
                "arpeggiator", "chords", "euclidean", "ratchet", "probability",
                "scale_quantize", "harmonizer", "transpose", "transform",
                "time_quantize", "humanizer", "delay",
                "lfo", "mutator", "mapper", "filter",
                "voice_leading"
            };

            std::vector<const char*> pool = allTypes;
            // Fisher-Yates shuffle
            for (int i = static_cast<int>(pool.size()) - 1; i > 0; --i)
            {
                int j = rng.nextInt(0, i);
                std::swap(pool[i], pool[j]);
            }

            for (int i = 0; i < count; ++i)
            {
                auto blk = MidiBlockFactory::createBlock(pool[i]);
                if (blk)
                {
                    blk->prepare(currentSampleRate, currentBlockSize);
                    blk->randomize();
                    blocks.push_back(std::move(blk));
                }
            }
        }
        else
        {
            for (auto& block : blocks)
            {
                if (block)
                    block->randomize();
            }
        }
        rackChanged();
    }

    if (onChainModified)
        onChainModified();
}

void MidiChainProcessor::setRandomLocked(bool shouldBeLocked)
{
    randomSeed.store(shouldBeLocked ? FastRandom().nextInt(1, 0x7ffffffe) : 0, std::memory_order_relaxed);
}

void MidiChainProcessor::seedBlocksForBar(const BlockContext& ctx)
{
    const int seed = randomSeed.load(std::memory_order_relaxed);
    if (seed == 0 || !ctx.isPlaying)
    {
        lastSeededBar = std::numeric_limits<juce::int64>::min();
        return;
    }

    // The bar that this buffer ends in, so that a note right on the first beat always belongs to its own bar
    const double quartersPerBar = 4.0 * juce::jmax(1, ctx.timeSigNumerator) / juce::jmax(1, ctx.timeSigDenominator);
    const double bufferLength = juce::jmax(0, ctx.numSamples - 1) * ctx.bpm / (60.0 * juce::jmax(1.0, ctx.sampleRate));
    const auto bar = static_cast<juce::int64>(std::floor((ctx.ppqPosition + bufferLength) / quartersPerBar + 1.0e-6));
    if (bar == lastSeededBar && seed == lastSeed)
        return;
    lastSeededBar = bar;
    lastSeed = seed;

    FastRandom mix(static_cast<uint64_t>(seed) * 0x9e3779b97f4a7c15ULL ^ (static_cast<uint64_t>(bar) + 1) * 0xd6e8feb86659fd93ULL);
    for (auto& block : blocks)
        block->seedRandom(mix.nextU64());
}

ScaleProgression::PlaybackState MidiChainProcessor::getLastPlaybackState() const
{
    std::lock_guard<std::recursive_mutex> lock(chainMutex);
    return lastPlaybackState;
}

juce::ValueTree MidiChainProcessor::getState() const
{
    std::lock_guard<std::recursive_mutex> lock(chainMutex);
    juce::ValueTree root("MidiFluxState");
    root.setProperty("rootKey", globalRootKey.load(), nullptr);
    root.setProperty("scaleType", globalScaleType.load(), nullptr);
    root.setProperty("masterBypassed", masterBypassed.load(), nullptr);
    root.setProperty("randomSeed", randomSeed.load(), nullptr);
    root.setProperty("presetName", presetName, nullptr);

    root.addChild(scaleProgression.getState(), -1, nullptr);
    root.addChild(midiLearnManager.getState(), -1, nullptr);

    juce::ValueTree blocksTree("Blocks");
    for (const auto& block : blocks)
    {
        if (block)
            blocksTree.addChild(block->getState(), -1, nullptr);
    }
    root.addChild(blocksTree, -1, nullptr);
    return root;
}

void MidiChainProcessor::setState(const juce::ValueTree& vt)
{
    if (vt.hasType("MidiFluxState"))
    {
        if (vt.hasProperty("rootKey"))
            setGlobalRootKey(static_cast<int>(vt.getProperty("rootKey")));
        if (vt.hasProperty("scaleType"))
            setGlobalScaleType(static_cast<int>(vt.getProperty("scaleType")));
        if (vt.hasProperty("masterBypassed"))
            setMasterBypassed(static_cast<bool>(vt.getProperty("masterBypassed")));
        randomSeed.store(static_cast<int>(vt.getProperty("randomSeed", 0)), std::memory_order_relaxed);

        if (vt.hasProperty("presetName"))
            setPresetName(vt.getProperty("presetName").toString());

        auto seqTree = vt.getChildWithName("ScaleProgression");
        if (seqTree.isValid())
        {
            std::lock_guard<std::recursive_mutex> lock(chainMutex);
            scaleProgression.setState(seqTree);
        }

        auto learnTree = vt.getChildWithName("MidiMappings");
        if (learnTree.isValid())
        {
            midiLearnManager.setState(learnTree);
        }

        auto blocksTree = vt.getChildWithName("Blocks");
        if (blocksTree.isValid())
        {
            std::vector<std::shared_ptr<MidiBlock>> newBlocks;
            for (int i = 0; i < blocksTree.getNumChildren(); ++i)
            {
                auto child = blocksTree.getChild(i);
                juce::String typeId = child.getProperty("type").toString();
                auto block = MidiBlockFactory::createBlock(typeId);
                if (block)
                {
                    block->prepare(currentSampleRate, currentBlockSize);
                    block->setState(child);
                    newBlocks.push_back(std::move(block));
                }
            }

            {
                std::lock_guard<std::recursive_mutex> lock(chainMutex);
                blocks = std::move(newBlocks);
                rackChanged();
            }
        }
    }

    if (onChainModified)
        onChainModified();
}

} // namespace MidiFlux
