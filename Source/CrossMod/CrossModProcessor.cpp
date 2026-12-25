#include "CrossModProcessor.h"
#include "UI/CrossModEditor.h"

CrossModProcessor::CrossModProcessor()
    : AudioProcessor(BusesProperties()
                     .withInput("Audio In", juce::AudioChannelSet::stereo(), false)
                     .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, &undoManager, "Parameters", ParameterFactory::createParameterLayout()),
      presetManager(apvts),
      factoryPresets(FactoryPresets::getPresets())
{
    for (int i = 0; i < CrossModIDs::NUM_MOD_SLOTS; ++i)
    {
        modSlots[(size_t) i] = { apvts.getRawParameterValue(CrossModIDs::modSlotSource(i).getParamID()),
                                 apvts.getRawParameterValue(CrossModIDs::modSlotDest(i).getParamID()),
                                 apvts.getRawParameterValue(CrossModIDs::modSlotAmount(i).getParamID()),
                                 apvts.getRawParameterValue(CrossModIDs::modSlotCurve(i).getParamID()) };
    }

    for (int i = 0; i < 16; ++i)
        seqSteps[(size_t) i] = apvts.getRawParameterValue(CrossModIDs::seqStep(i).getParamID());

    for (int oscillator = 0; oscillator < 2; ++oscillator)
        engine.setDrawnWave(oscillator, std::make_shared<const WaveTable>(WaveFrames::getDefault()));
    apvts.state.addListener(this);

    midiLearnManager.attach(apvts);
    presetManager.initialize();
    midiLearnManager.loadDefaultMapFromFile();
}

CrossModProcessor::~CrossModProcessor()
{
    apvts.state.removeListener(this);
}

WaveFrames CrossModProcessor::getDrawnWave(int oscillator) const
{
    auto wave = WaveFrames::fromText(apvts.state.getProperty(getWaveProperty(oscillator)).toString());
    return wave.frames.empty() ? WaveFrames::getDefault() : wave;
}

void CrossModProcessor::setDrawnWave(int oscillator, const WaveFrames& wave)
{
    if (!wave.frames.empty())
        apvts.state.setProperty(getWaveProperty(oscillator), wave.toText(), &undoManager);
}

void CrossModProcessor::previewDrawnWave(int oscillator, const WaveFrames& wave)
{
    const juce::ScopedLock lock(waveLock);
    engine.setDrawnWave(oscillator, std::make_shared<const WaveTable>(wave));
    loadedWaves[(size_t) oscillator] = "preview";
}

void CrossModProcessor::loadDrawnWave(int oscillator)
{
    const juce::ScopedLock lock(waveLock);
    const auto text = apvts.state.getProperty(getWaveProperty(oscillator)).toString();
    if (text == loadedWaves[(size_t) oscillator])
        return;
    engine.setDrawnWave(oscillator, std::make_shared<const WaveTable>(getDrawnWave(oscillator)));
    loadedWaves[(size_t) oscillator] = text;
}

void CrossModProcessor::valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& property)
{
    if (tree == apvts.state)
        for (int oscillator = 0; oscillator < 2; ++oscillator)
            if (property == getWaveProperty(oscillator))
                loadDrawnWave(oscillator);
}

void CrossModProcessor::valueTreeRedirected(juce::ValueTree&)
{
    for (int oscillator = 0; oscillator < 2; ++oscillator)
        loadDrawnWave(oscillator);
}

void CrossModProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    engine.prepare(sampleRate, samplesPerBlock);
    engine.getInputFollower().prepare(sampleRate, juce::jmax(samplesPerBlock, 8192));
}

void CrossModProcessor::releaseResources()
{
    engine.reset();
}

bool CrossModProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    // Stereo out. The input only modulates, and is optional.
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    const auto input = layouts.getMainInputChannelSet();
    return input.isDisabled() || input == juce::AudioChannelSet::mono() || input == juce::AudioChannelSet::stereo();
}

void CrossModProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    auto totalNumOutputChannels = getTotalNumOutputChannels();

    // The input shares its memory with the output
    {
        const int numInputs = juce::jmin(getMainBusNumInputChannels(), buffer.getNumChannels());
        auto& follower = engine.getInputFollower();
        follower.configure(raw.inputGain->load(), raw.inputAttack->load(), raw.inputRelease->load());
        follower.process(numInputs > 0 ? buffer.getReadPointer(0) : nullptr, numInputs > 1 ? buffer.getReadPointer(1) : nullptr, buffer.getNumSamples());
        inputLevel.store(follower.getLevel(), std::memory_order_relaxed);
    }

    for (auto i = 0; i < totalNumOutputChannels; ++i)
        buffer.clear(i, 0, buffer.getNumSamples());

    // 1. Host BPM
    double bpm = 120.0, quarterNotes = 0.0;
    bool playing = false;
    if (auto* playHead = getPlayHead())
    {
        if (auto position = playHead->getPosition())
        {
            if (position->getBpm().hasValue())
            {
                engine.setBpm(*position->getBpm());
                bpm = *position->getBpm();
            }
            if (position->getIsPlaying() && position->getPpqPosition().hasValue())
            {
                playing = true;
                quarterNotes = *position->getPpqPosition();
            }
        }
    }

    updateClocks(bpm > 20.0 ? bpm : 120.0, playing, quarterNotes);
    engine.getMpe().configure(raw.mpeOn->load() > 0.5f, raw.mpeBendRange->load(), 2.0f);

    // 2. Render up to each MIDI event (including the on-screen keyboard's), then apply it, so notes
    //    and controllers land on their exact sample
    const int numSamples = buffer.getNumSamples();
    keyboardState.processNextMidiBuffer(midiMessages, 0, numSamples, true);

    int position = 0;
    for (const auto metadata : midiMessages)
    {
        const int eventPosition = juce::jlimit(position, numSamples, metadata.samplePosition);
        renderRange(buffer, position, eventPosition);
        position = eventPosition;
        handleMidiMessage(metadata.getMessage());
    }
    renderRange(buffer, position, numSamples);
}

void CrossModProcessor::updateClocks(double bpm, bool playing, double quarterNotes)
{
    const double samplesPerQuarter = getSampleRate() * 60.0 / bpm;
    const auto beats = [](CrossModRawParams::Value rate) { return (double) LFO::getSyncBeats((int) rate->load()); };

    const double seqBeats = beats(raw.seqRate);
    std::array<float, 16> steps;
    for (size_t i = 0; i < steps.size(); ++i)
        steps[i] = seqSteps[i]->load();
    engine.getStepModulator().configure((int) raw.seqLength->load(), raw.seqGlide->load(), steps);
    engine.getStepModulator().setClock(seqBeats * samplesPerQuarter, playing, quarterNotes / seqBeats);
    seqFollowsHost = playing;

    const bool on = raw.arpOn->load() > 0.5f;
    if (on != arpActive)
    {
        // Notes that are held right now do not change sides
        arpActive = on;
        arpeggiator.clear();
        engine.allNotesOff();
    }
    const double arpBeats = beats(raw.arpRate);
    arpeggiator.configure(static_cast<Arpeggiator::Mode>((int) raw.arpMode->load()), (int) raw.arpOctaves->load(), raw.arpGate->load());
    arpeggiator.setHold(raw.arpHold->load() > 0.5f);
    arpeggiator.setClock(arpBeats * samplesPerQuarter, playing, quarterNotes / arpBeats);
}

void CrossModProcessor::startNote(int note, float velocity, int channel)
{
    engine.setNoteStartParameters(static_cast<VoiceMode>((int) raw.voiceMode->load()),
                                  raw.osc1Glide->load(), raw.osc2Glide->load(),
                                  raw.lfo1Retrig->load() > 0.5f, raw.lfo2Retrig->load() > 0.5f);
    engine.setUnison((int) raw.unisonVoices->load(), raw.unisonDetune->load(), raw.unisonWidth->load());
    if (!seqFollowsHost && engine.getActiveVoiceMask() == 0)
        engine.getStepModulator().restart();
    engine.noteOn(note, velocity, channel);
}

void CrossModProcessor::playArpeggiator()
{
    for (const auto& note : arpeggiator.takeEnding())
        engine.noteOff(note.number, note.channel);
    for (const auto& note : arpeggiator.takeStarting())
        startNote(note.number, note.velocity, note.channel);
}

void CrossModProcessor::handleMidiMessage(const juce::MidiMessage& msg)
{
    if (engine.getMpe().handle(msg))
        return;

    const int channel = engine.getMpe().noteChannel(msg);
    if (msg.isNoteOn())
    {
        if (arpActive) arpeggiator.noteOn(msg.getNoteNumber(), msg.getFloatVelocity(), channel);
        else           startNote(msg.getNoteNumber(), msg.getFloatVelocity(), channel);
    }
    else if (msg.isNoteOff())
    {
        if (arpActive) arpeggiator.noteOff(msg.getNoteNumber(), channel);
        else           engine.noteOff(msg.getNoteNumber(), channel);
    }
    else if (msg.isAllNotesOff() || msg.isAllSoundOff())
    {
        arpeggiator.clear();
        engine.allNotesOff();
    }
    else if (msg.isPitchWheel())
    {
        engine.setPitchBend((float) (msg.getPitchWheelValue() - 8192) / 8192.0f);
    }
    else if (msg.isController())
    {
        if (msg.getControllerNumber() == 1) // Mod Wheel
            engine.setModWheel(msg.getControllerValue() / 127.0f);
        else if (msg.getControllerNumber() == 64) // Sustain Pedal
        {
            // With the arpeggiator on, the pedal keeps the chord instead of blurring its notes
            arpeggiator.setPedal(msg.getControllerValue() >= 64);
            engine.setSustainPedal(!arpActive && msg.getControllerValue() >= 64);
        }

        midiLearnManager.processMidiController(msg, apvts);
    }
    else if (msg.isChannelPressure())
    {
        engine.setAftertouch(msg.getChannelPressureValue() / 127.0f);
    }
}

void CrossModProcessor::renderRange(juce::AudioBuffer<float>& buffer, int start, int end)
{
    // Short steps keep modulation of the effects smooth at any host buffer size
    constexpr int maxStep = 64;
    while (start < end)
    {
        int length = juce::jmin(maxStep, end - start);
        if (arpActive)
        {
            if (arpeggiator.samplesUntilEvent() <= 0)
                playArpeggiator();
            length = juce::jlimit(1, length, arpeggiator.samplesUntilEvent());
        }
        juce::AudioBuffer<float> part(buffer.getArrayOfWritePointers(), buffer.getNumChannels(), start, length);
        engine.setInputPosition(start);
        renderPart(part);
        arpeggiator.advance(length);
        start += length;
    }
}

void CrossModProcessor::renderPart(juce::AudioBuffer<float>& buffer)
{
    // 3. Update Mod Matrix Slots from APVTS
    for (int i = 0; i < CrossModIDs::NUM_MOD_SLOTS; ++i)
    {
        const auto& slot = modSlots[(size_t) i];
        engine.setModMatrixSlot(i,
                                static_cast<ModSource>((int) slot.source->load()),
                                static_cast<ModDestination>((int) slot.destination->load()),
                                slot.amount->load(),
                                static_cast<ModCurve>((int) slot.curve->load()));
    }
    engine.setFilterModel(static_cast<FilterModel>((int) raw.filterModel->load()));
    engine.setUnison((int) raw.unisonVoices->load(), raw.unisonDetune->load(), raw.unisonWidth->load());
    engine.setStepRoute(static_cast<ModDestination>((int) raw.seqDest->load()), raw.seqAmount->load());
    engine.setDrawnWaveUse(raw.osc1Drawn->load() > 0.5f, raw.osc1WavePos->load(),
                           raw.osc2Drawn->load() > 0.5f, raw.osc2WavePos->load());

    // 4. Read Synthesis Parameters
    auto voiceMode = static_cast<VoiceMode>((int)raw.voiceMode->load());
    float osc1Glide = raw.osc1Glide->load();
    float osc2Glide = raw.osc2Glide->load();
    float voiceCrossMod = raw.voiceCrossMod->load();

    auto osc1Waveform = static_cast<OscWaveform>((int)raw.osc1Waveform->load());
    int osc1Coarse = (int)raw.osc1Coarse->load();
    float osc1Fine = raw.osc1Fine->load();
    float osc1Level = raw.osc1Level->load();

    auto crossModMode = static_cast<CrossModMode>((int)raw.crossModMode->load());
    float crossMod1to2 = raw.crossMod1to2->load();
    float crossMod2to1 = raw.crossMod2to1->load();

    auto osc2Waveform = static_cast<OscWaveform>((int)raw.osc2Waveform->load());
    int osc2Coarse = (int)raw.osc2Coarse->load();
    float osc2Fine = raw.osc2Fine->load();
    float osc2Level = raw.osc2Level->load();

    auto subOscWaveform = static_cast<OscWaveform>((int)raw.subOscWaveform->load());
    auto subOscOctave = static_cast<SubOscOctave>((int)raw.subOscOctave->load());
    float subOscLevel = raw.subOscLevel->load();

    float filterCutoff = raw.filterCutoff->load();
    float filterResonance = raw.filterResonance->load();
    auto filterType = static_cast<FilterType>((int)raw.filterType->load());
    float filterDrive = raw.filterDrive->load();
    float filterKeyTrack = raw.filterKeyTrack->load();
    float filterEnvAmt = raw.filterEnvAmt->load();

    float ampA = raw.ampAttack->load();
    float ampD = raw.ampDecay->load();
    float ampS = raw.ampSustain->load();
    float ampR = raw.ampRelease->load();

    float filtA = raw.filterAttack->load();
    float filtD = raw.filterDecay->load();
    float filtS = raw.filterSustain->load();
    float filtR = raw.filterRelease->load();

    float modA = raw.modAttack->load();
    float modD = raw.modDecay->load();
    float modS = raw.modSustain->load();
    float modR = raw.modRelease->load();

    float lfo1Rate = raw.lfo1Rate->load();
    auto lfo1Shape = static_cast<LFOShape>((int)raw.lfo1Shape->load());
    bool lfo1Sync = raw.lfo1Sync->load() > 0.5f;
    int lfo1SyncRate = (int)raw.lfo1SyncRate->load();
    bool lfo1Retr = raw.lfo1Retrig->load() > 0.5f;

    float lfo2Rate = raw.lfo2Rate->load();
    auto lfo2Shape = static_cast<LFOShape>((int)raw.lfo2Shape->load());
    bool lfo2Sync = raw.lfo2Sync->load() > 0.5f;
    int lfo2SyncRate = (int)raw.lfo2SyncRate->load();
    bool lfo2Retr = raw.lfo2Retrig->load() > 0.5f;

    float masterVolume = raw.masterVolume->load();
    float masterPan = raw.masterPan->load();
    float stereoWidth = raw.stereoWidth->load();
    float vcaWarmth = raw.vcaSaturation->load();

    auto fxRoutingOrder = static_cast<FxOrder>((int)raw.fxRoutingOrder->load());

    auto modType = static_cast<ModFxType>((int)raw.modFxType->load());
    float modRate = raw.modFxRate->load();
    float modDepth = raw.modFxDepth->load();
    float modFeedback = raw.modFxFeedback->load();
    float modMix = raw.modFxMix->load();

    auto delayType = static_cast<DelayFxType>((int)raw.delayFxType->load());
    float delayTime = raw.delayFxTime->load();
    float delayFeedback = raw.delayFxFeedback->load();
    float delayTone = raw.delayFxTone->load();
    float delayMix = raw.delayFxMix->load();
    bool delaySync = raw.delayFxSync->load() > 0.5f;
    int delaySyncRate = (int)raw.delayFxSyncRate->load();

    auto reverbType = static_cast<ReverbFxType>((int)raw.reverbFxType->load());
    float reverbDecay = raw.reverbFxDecay->load();
    float reverbDamping = raw.reverbFxDamping->load();
    float reverbTone = raw.reverbFxTone->load();
    float reverbMix = raw.reverbFxMix->load();

    // Update envelopes on voices
    engine.updateVoiceEnvelopeParameters(ampA, ampD, ampS, ampR,
                                         filtA, filtD, filtS, filtR,
                                         modA, modD, modS, modR);

    // 5. Render Block
    engine.processBlock(buffer,
                        voiceMode, crossModMode,
                        osc1Glide, osc2Glide, voiceCrossMod,
                        osc1Waveform, osc1Coarse, osc1Fine, osc1Level,
                        osc2Waveform, osc2Coarse, osc2Fine, osc2Level,
                        subOscWaveform, subOscOctave, subOscLevel,
                        crossMod1to2, crossMod2to1,
                        filterCutoff, filterResonance, filterType,
                        filterDrive, filterKeyTrack, filterEnvAmt,
                        ampA, ampD, ampS, ampR,
                        filtA, filtD, filtS, filtR,
                        modA, modD, modS, modR,
                        lfo1Rate, lfo1Shape, lfo1Sync, lfo1SyncRate, lfo1Retr,
                        lfo2Rate, lfo2Shape, lfo2Sync, lfo2SyncRate, lfo2Retr,
                        masterVolume, masterPan, stereoWidth, vcaWarmth,
                        fxRoutingOrder,
                        modType, modRate, modDepth, modFeedback, modMix,
                        delayType, delayTime, delayFeedback, delayTone, delayMix,
                        delaySync, delaySyncRate,
                        reverbType, reverbDecay, reverbDamping, reverbTone, reverbMix);
}

double CrossModProcessor::getTailLengthSeconds() const
{
    // Time for a released note to fade, then for the reverb and the delay's repeats
    double tail = raw.ampRelease->load() * 2.5;
    if (raw.reverbFxMix->load() > 0.001f)
        tail += raw.reverbFxDecay->load();
    if (raw.delayFxMix->load() > 0.001f)
    {
        const double seconds = raw.delayFxSync->load() > 0.5f ? 1.8 : (double) raw.delayFxTime->load();
        const double feedback = juce::jlimit(0.001, 0.95, (double) raw.delayFxFeedback->load());
        tail += juce::jmin(30.0, seconds * (1.0 + std::log(0.001) / std::log(feedback)));
    }
    return tail;
}

juce::AudioProcessorEditor* CrossModProcessor::createEditor()
{
    return new CrossModEditor(*this);
}

int CrossModProcessor::getNumPrograms()
{
    return presetManager.getNumPresets();
}

int CrossModProcessor::getCurrentProgram()
{
    return juce::jmax(0, presetManager.getCurrentPresetIndex());
}

void CrossModProcessor::setCurrentProgram(int index)
{
    presetManager.loadPreset(index);
}

const juce::String CrossModProcessor::getProgramName(int index)
{
    return presetManager.getPresetName(index);
}

void CrossModProcessor::changeProgramName(int index, const juce::String& newName)
{
    juce::ignoreUnused(index, newName);
}

void CrossModProcessor::loadPreset(int presetIndex)
{
    presetManager.loadPreset(presetIndex);
}

int CrossModProcessor::getNumFactoryPresets() const
{
    return presetManager.getNumPresets();
}

juce::String CrossModProcessor::getFactoryPresetName(int index) const
{
    return presetManager.getPresetName(index);
}

// The MIDI map is saved next to the parameters. It must not stay in the parameter tree after loading, or the
// next save would contain the old map as well as the current one.
static void removeMidiMappings(juce::ValueTree& state)
{
    for (int i = state.getNumChildren(); --i >= 0;)
        if (state.getChild(i).hasType("MidiMappings"))
            state.removeChild(i, nullptr);
}

void CrossModProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    removeMidiMappings(state);
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    if (xml != nullptr)
    {
        midiLearnManager.saveToXml(*xml);
        xml->setAttribute("tuning", engine.getTuning().toText());
        xml->setAttribute("preset", presetManager.getCurrentPresetName());
        if (const int width = editorWidth.load(); width > 0)
            xml->setAttribute("editorWidth", width);
        copyXmlToBinary(*xml, destData);
    }
}

void CrossModProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType()))
    {
        auto state = juce::ValueTree::fromXml(*xmlState);
        removeMidiMappings(state);
        for (const char* extra : { "tuning", "preset", "editorWidth" })
            state.removeProperty(extra, nullptr);
        if (const int width = xmlState->getIntAttribute("editorWidth"); width > 0)
            editorWidth = width;
        if (xmlState->hasAttribute("preset"))
            presetManager.setCurrentPresetName(xmlState->getStringAttribute("preset"));
        ParameterFactory::fillMissing(state, *this);
        engine.getTuning().fromText(xmlState->getStringAttribute("tuning"));
        apvts.replaceState(state);
        midiLearnManager.loadFromXml(*xmlState);
        abCompare.projectLoaded();
    }
}

void CrossModProcessor::savePresetToFile(const juce::File& file)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    if (xml != nullptr)
    {
        xml->writeTo(file);
    }
}

bool CrossModProcessor::loadPresetFromFile(const juce::File& file)
{
    std::unique_ptr<juce::XmlElement> xml(juce::XmlDocument::parse(file));
    if (xml != nullptr && xml->hasTagName(apvts.state.getType()))
    {
        auto state = juce::ValueTree::fromXml(*xml);
        ParameterFactory::fillMissing(state, *this);
        apvts.replaceState(state);
        return true;
    }
    return false;
}

// JUCE Plugin Filter Factory
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new CrossModProcessor();
}
