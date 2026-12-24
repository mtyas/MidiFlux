#include "TransientSplitProcessor.h"
#include "UI/TransientSplitEditor.h"
#include "Parameters/SavedState.h"

namespace
{
    juce::Identifier xyMotionProperty(int pad) { return pad == 0 ? "xy1_motion" : "xy2_motion"; }
}

TransientSplitProcessor::TransientSplitProcessor()
    : AudioProcessor(BusesProperties()
                     .withInput("Input", juce::AudioChannelSet::stereo(), true)
                     .withInput("Sidechain", juce::AudioChannelSet::stereo(), false)
                     .withOutput("Out 1 (Main)", juce::AudioChannelSet::stereo(), true)
                     .withOutput("Out 2 (Aux 1)", juce::AudioChannelSet::stereo(), false)
                     .withOutput("Out 3 (Aux 2)", juce::AudioChannelSet::stereo(), false)
                     .withOutput("Out 4 (Aux 3)", juce::AudioChannelSet::stereo(), false)),
      apvts(*this, &undoManager, "Parameters", ParameterFactory::createParameterLayout()),
      presetManager(apvts)
{
    SavedState::stamp(apvts.state);
    apvts.state.addListener(this);
}

TransientSplitProcessor::~TransientSplitProcessor()
{
    stopTimer();
    apvts.state.removeListener(this);
}

void TransientSplitProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    engine.prepare(sampleRate, samplesPerBlock);
    updateEngineParameters();
    setLatencySamples(engine.getLatencySamples());
    startTimerHz(XYMotionLoop::PointsPerSecond);
}

void TransientSplitProcessor::releaseResources()
{
    engine.reset();
}

bool TransientSplitProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto& mainIn = layouts.getMainInputChannelSet();
    const auto& mainOut = layouts.getMainOutputChannelSet();

    if (mainOut != juce::AudioChannelSet::mono() && mainOut != juce::AudioChannelSet::stereo())
        return false;

    if (mainIn != mainOut && mainIn != juce::AudioChannelSet::mono())
        return false;

    for (int b = 1; b < layouts.outputBuses.size(); ++b)
    {
        const auto& auxOut = layouts.outputBuses[b];
        if (!auxOut.isDisabled() && auxOut != juce::AudioChannelSet::mono() && auxOut != juce::AudioChannelSet::stereo())
            return false;
    }

    for (int b = 1; b < layouts.inputBuses.size(); ++b)
    {
        const auto& auxIn = layouts.inputBuses[b];
        if (!auxIn.isDisabled() && auxIn != juce::AudioChannelSet::mono() && auxIn != juce::AudioChannelSet::stereo())
            return false;
    }

    return true;
}

void TransientSplitProcessor::updateXYPad(int pad, float x, float y, float speedOffset, double seconds)
{
    auto& mod = engine.getModEngine();
    const auto i = static_cast<size_t>(pad);
    const float speed = raw.xySpeed[i]->load() * std::pow(2.0f, speedOffset * 2.0f);
    const bool playing = raw.xyPlay[i]->load() > 0.5f && raw.xyRecord[i]->load() < 0.5f && !mod.isXYHeld(pad);

    XYMotionPoint position { x, y };
    mod.getXYMotion(pad).advance(playing, seconds, speed, position);
    if (pad == 0)
        mod.setXYPad1(position.x, position.y);
    else
        mod.setXYPad2(position.x, position.y);
}

void TransientSplitProcessor::updateEngineParameters(int numSamples)
{
    auto& mod = engine.getModEngine();

    // 0. Engine Mode
    const int engMode = static_cast<int>(raw.engineMode->load());
    engine.setEngineMode(engMode);

    // 1. Modulators: 3 LFOs
    auto updateLfo = [&](ModLFO& lfo, RawValue waveId, RawValue rateId,
                         RawValue syncId, RawValue subdivId,
                         RawValue smoothId, ModDest rateModDest)
    {
        const int w = static_cast<int>(waveId->load());
        float r = rateId->load();
        const bool s = syncId->load() > 0.5f;
        const int div = static_cast<int>(subdivId->load());
        float sm = smoothId->load();
        r = std::clamp(r + mod.getOffset(rateModDest), 0.01f, 50.0f);
        // The menu has one sawtooth, the engine two
        static constexpr LfoWaveform waves[] = { LfoWaveform::Sine, LfoWaveform::Triangle, LfoWaveform::SawUp,
                                                 LfoWaveform::Square, LfoWaveform::SampleAndHold, LfoWaveform::RandomSmooth };
        lfo.setParameters(waves[std::clamp(w, 0, 5)], r, s, div, sm);
    };

    updateLfo(mod.getLFO1(), raw.lfo1Wave, raw.lfo1Rate, raw.lfo1Sync, raw.lfo1Subdiv, raw.lfo1Smooth, ModDest::LFO1_Rate);
    updateLfo(mod.getLFO2(), raw.lfo2Wave, raw.lfo2Rate, raw.lfo2Sync, raw.lfo2Subdiv, raw.lfo2Smooth, ModDest::LFO2_Rate);
    updateLfo(mod.getLFO3(), raw.lfo3Wave, raw.lfo3Rate, raw.lfo3Sync, raw.lfo3Subdiv, raw.lfo3Smooth, ModDest::LFO3_Rate);

    // 2. Modulators: 3 Envelope Followers
    auto updateEnv = [&](ModEnvelopeFollower& env, RawValue srcId, RawValue attId,
                         RawValue relId, RawValue gainId)
    {
        const int src = static_cast<int>(srcId->load());
        const float att = attId->load();
        const float rel = relId->load();
        const float g   = gainId->load();
        env.setParameters(static_cast<EnvFollowerSource>(src), att, rel, g);
    };

    updateEnv(mod.getEnv1(), raw.env1Source, raw.env1Attack, raw.env1Release, raw.env1Gain);
    updateEnv(mod.getEnv2(), raw.env2Source, raw.env2Attack, raw.env2Release, raw.env2Gain);
    updateEnv(mod.getEnv3(), raw.env3Source, raw.env3Attack, raw.env3Release, raw.env3Gain);

    // 3. Modulators: 2 Turing Machines
    auto updateTuring = [&](ModTuringMachine& tur, RawValue probId, RawValue lenId,
                            RawValue syncId, RawValue subdivId,
                            RawValue rateId, RawValue glideId, ModDest probMod)
    {
        float p = probId->load();
        const int len = static_cast<int>(lenId->load());
        const bool s = syncId->load() > 0.5f;
        const int div = static_cast<int>(subdivId->load());
        const float r = rateId->load();
        float g = glideId->load();
        p = std::clamp(p + mod.getOffset(probMod), 0.0f, 1.0f);
        tur.setParameters(p, len, s, div, r, g);
    };

    updateTuring(mod.getTuring1(), raw.turing1Prob, raw.turing1Length, raw.turing1Sync, raw.turing1Subdiv, raw.turing1Rate, raw.turing1Glide, ModDest::Turing1_Prob);
    updateTuring(mod.getTuring2(), raw.turing2Prob, raw.turing2Length, raw.turing2Sync, raw.turing2Subdiv, raw.turing2Rate, raw.turing2Glide, ModDest::Turing2_Prob);

    // 4. 4 Macros
    const float m1 = raw.macro1->load();
    const float m2 = raw.macro2->load();
    const float m3 = raw.macro3->load();
    const float m4 = raw.macro4->load();
    mod.setMacros(m1, m2, m3, m4);

    // 5. 2 XY Pads
    const float xy1X = raw.xy1_x->load();
    const float xy1Y = raw.xy1_y->load();
    const double seconds = numSamples / currentSampleRate;
    updateXYPad(0, xy1X, xy1Y, mod.getOffset(ModDest::XY1_Speed), seconds);

    const float xy2X = raw.xy2_x->load();
    const float xy2Y = raw.xy2_y->load();
    updateXYPad(1, xy2X, xy2Y, mod.getOffset(ModDest::XY2_Speed), seconds);

    // 6. Mod Matrix Routings (8 slots)
    for (int i = 0; i < ModMatrix::NumRoutingSlots; ++i)
    {
        const int src = static_cast<int>(raw.modSlotSource[(size_t) i]->load());
        const int dst = static_cast<int>(raw.modSlotDest[(size_t) i]->load());
        const float depth = raw.modSlotDepth[(size_t) i]->load();
        mod.getMatrix().setSlot(i, static_cast<ModSource>(src), static_cast<ModDest>(dst), depth);
    }

    // 7. Pre-Processors: Transient Splitter Controls
    float attackMs    = raw.transientAttack->load();
    float releaseMs   = raw.transientRelease->load();
    float sensitivity = raw.transientSensitivity->load();
    float threshDb    = raw.transientThreshold->load();
    const int modeIdx       = static_cast<int>(raw.detectionMode->load());
    const float lookahead   = raw.lookahead->load();
    const float transGain   = raw.transientGain->load();
    const float sustGain    = raw.sustainGain->load();

    attackMs    = std::clamp(attackMs + mod.getOffset(ModDest::SplitAttack) * 50.0f, 1.0f, 100.0f);
    releaseMs   = std::clamp(releaseMs + mod.getOffset(ModDest::SplitRelease) * 200.0f, 10.0f, 500.0f);
    sensitivity = std::clamp(sensitivity + mod.getOffset(ModDest::SplitSensitivity), 0.0f, 1.0f);
    threshDb    = std::clamp(threshDb + mod.getOffset(ModDest::SplitThreshold) * 30.0f, -60.0f, 0.0f);

    engine.setSplitParameters(attackMs, releaseMs, sensitivity, threshDb,
                              static_cast<DetectionMode>(modeIdx), lookahead);
    engine.setChannelGains(transGain, sustGain);
    engine.setChannelPans(raw.transientPan->load(), raw.sustainPan->load());

    // Solo and mute of the Attack / Body streams. Solo wins, as on a mixer.
    const auto isOn = [](RawValue value) { return value->load() > 0.5f; };
    const bool soloTrans = isOn(raw.transientSolo), soloSust = isOn(raw.sustainSolo);
    const bool anySolo = soloTrans || soloSust;
    engine.setChannelsAudible(anySolo ? soloTrans : !isOn(raw.transientMute),
                              anySolo ? soloSust  : !isOn(raw.sustainMute));

    // 8. Pre-Processors: 3-Band ZDF Filter Bank
    for (int b = 0; b < 3; ++b)
    {
        const int typeIdx = static_cast<int>(raw.filterType[(size_t) b]->load());
        float freq  = raw.filterFreq[(size_t) b]->load();
        float q     = raw.filterQ[(size_t) b]->load();
        float gain  = raw.filterGain[(size_t) b]->load();
        float drive = raw.filterDrive[(size_t) b]->load();
        const bool bypass = raw.filterBypass[(size_t) b]->load() > 0.5f;
        const bool solo   = raw.filterSolo[(size_t) b]->load() > 0.5f;
        const bool mute   = raw.filterMute[(size_t) b]->load() > 0.5f;

        const int baseFiltDst = 5 + b * 4;
        freq  = std::clamp(freq * std::pow(2.0f, mod.getOffset(static_cast<ModDest>(baseFiltDst + 0)) * 2.0f), 20.0f, 20000.0f);
        q     = std::clamp(q + mod.getOffset(static_cast<ModDest>(baseFiltDst + 1)) * 5.0f, 0.1f, 18.0f);
        gain  = std::clamp(gain + mod.getOffset(static_cast<ModDest>(baseFiltDst + 2)) * 12.0f, -24.0f, 24.0f);
        drive = std::clamp(drive + mod.getOffset(static_cast<ModDest>(baseFiltDst + 3)) * 2.0f, 1.0f, 10.0f);

        engine.setFilterParameters(b, static_cast<FilterBankType>(typeIdx), freq, q, gain, drive, bypass, solo, mute);
    }

    // 8b. Pre-Processors: Mid/Side & Stereo
    const float msWidth = raw.midSideWidth->load();
    const float msBal   = raw.midSideBalance->load();
    engine.setMidSideParameters(msWidth, msBal);

    // 8c. Pre-Processors: Dynamic Splitter
    const float dynThresh = raw.dynSplitThreshold->load();
    const float dynAtt    = raw.dynSplitAttack->load();
    const float dynRel    = raw.dynSplitRelease->load();
    const float dynKnee   = raw.dynSplitKnee->load();
    engine.setDynamicSplitParameters(dynThresh, dynAtt, dynRel, dynKnee);

    // 8d. Pre-Processors: Spectral & Harmonic
    const float specSens  = raw.spectralHarmonicSens->load();
    const float specFocus = raw.spectralFocus->load();
    const float specSmooth = raw.spectralSmoothing->load();
    engine.setSpectralHarmonicParameters(specSens, specFocus, specSmooth);
    engine.setHighQualitySpectral(isOn(raw.spectralHq));

    // 8e. Pre-Processors: Phase & Spatial
    const float phaseThresh = raw.phaseSpatialThresh->load();
    const float phaseWindow = raw.phaseSpatialWindow->load();
    const float phaseSpread = raw.phaseSpatialSpread->load();
    engine.setPhaseSpatialParameters(phaseThresh, phaseWindow, phaseSpread);

    // 9. Master Controls
    float masterBal          = raw.masterBalance->load();
    masterBal                = std::clamp(masterBal + mod.getOffset(ModDest::Master_Balance), -1.0f, 1.0f);
    float masterDryWet       = raw.masterDryWet->load();
    masterDryWet             = std::clamp(masterDryWet + mod.getOffset(ModDest::Master_DryWet), 0.0f, 1.0f);
    float masterGain         = raw.masterGain->load();
    masterGain               = std::clamp(masterGain + mod.getOffset(ModDest::Master_Gain) * 12.0f, -24.0f, 24.0f);
    const bool limiterOn     = raw.masterLimiter->load() > 0.5f;

    engine.setMasterParameters(masterBal, masterDryWet, masterGain, limiterOn);
    engine.setOutputMode(static_cast<int>(raw.outputRoutingMode->load()));
    engine.setListen(static_cast<int>(raw.listen->load()));
    engine.setCompare(isOn(raw.loudnessMatch), isOn(raw.difference));
    engine.setHighQualityDistortion(isOn(raw.hqDistortion));

    // 10. Transient Chain Slots (Slots 1..4)
    auto& tChain = engine.getTransientChain();
    for (int i = 0; i < 4; ++i)
    {
        const int src       = static_cast<int>(raw.transSlotSrc[(size_t) i]->load());
        const int typeIdx   = static_cast<int>(raw.transSlotType[(size_t) i]->load());
        const bool bypass   = raw.transSlotBypass[(size_t) i]->load() > 0.5f;
        float p1            = raw.transSlotP1[(size_t) i]->load();
        float p2            = raw.transSlotP2[(size_t) i]->load();
        float p3            = raw.transSlotP3[(size_t) i]->load();
        float p4            = raw.transSlotP4[(size_t) i]->load();
        float p5            = raw.transSlotP5[(size_t) i]->load();
        float mix           = raw.transSlotMix[(size_t) i]->load();
        const float inGain  = raw.transSlotInGain[(size_t) i]->load();
        const float outGain = raw.transSlotOutGain[(size_t) i]->load();
        const int dest      = static_cast<int>(raw.transSlotDest[(size_t) i]->load());

        // Mod Matrix offsets: Slot 1..8 start at ModDest index 17
        const int baseDst = 17 + i * 6;
        p1  = std::clamp(p1 + mod.getOffset(static_cast<ModDest>(baseDst + 0)), 0.0f, 1.0f);
        p2  = std::clamp(p2 + mod.getOffset(static_cast<ModDest>(baseDst + 1)), 0.0f, 1.0f);
        p3  = std::clamp(p3 + mod.getOffset(static_cast<ModDest>(baseDst + 2)), 0.0f, 1.0f);
        p4  = std::clamp(p4 + mod.getOffset(static_cast<ModDest>(baseDst + 3)), 0.0f, 1.0f);
        p5  = std::clamp(p5 + mod.getOffset(static_cast<ModDest>(baseDst + 4)), 0.0f, 1.0f);
        mix = std::clamp(mix + mod.getOffset(static_cast<ModDest>(baseDst + 5)), 0.0f, 1.0f);

        tChain.setSlotType(i, static_cast<EffectType>(typeIdx));
        tChain.setSlotBypass(i, bypass);
        tChain.setSlotParameters(i, p1, p2, p3, p4, p5, mix);
        tChain.setSlotLevels(i, inGain, outGain);
        engine.setSlotInputSource(i, src);
        engine.setSlotRouting(i, dest);
    }

    // 11. Sustain Chain Slots (Slots 5..8)
    auto& sChain = engine.getSustainChain();
    for (int i = 0; i < 4; ++i)
    {
        const int src       = static_cast<int>(raw.sustSlotSrc[(size_t) i]->load());
        const int typeIdx   = static_cast<int>(raw.sustSlotType[(size_t) i]->load());
        const bool bypass   = raw.sustSlotBypass[(size_t) i]->load() > 0.5f;
        float p1            = raw.sustSlotP1[(size_t) i]->load();
        float p2            = raw.sustSlotP2[(size_t) i]->load();
        float p3            = raw.sustSlotP3[(size_t) i]->load();
        float p4            = raw.sustSlotP4[(size_t) i]->load();
        float p5            = raw.sustSlotP5[(size_t) i]->load();
        float mix           = raw.sustSlotMix[(size_t) i]->load();
        const float inGain  = raw.sustSlotInGain[(size_t) i]->load();
        const float outGain = raw.sustSlotOutGain[(size_t) i]->load();
        const int dest      = static_cast<int>(raw.sustSlotDest[(size_t) i]->load());

        const int baseDst = 41 + i * 6;
        p1  = std::clamp(p1 + mod.getOffset(static_cast<ModDest>(baseDst + 0)), 0.0f, 1.0f);
        p2  = std::clamp(p2 + mod.getOffset(static_cast<ModDest>(baseDst + 1)), 0.0f, 1.0f);
        p3  = std::clamp(p3 + mod.getOffset(static_cast<ModDest>(baseDst + 2)), 0.0f, 1.0f);
        p4  = std::clamp(p4 + mod.getOffset(static_cast<ModDest>(baseDst + 3)), 0.0f, 1.0f);
        p5  = std::clamp(p5 + mod.getOffset(static_cast<ModDest>(baseDst + 4)), 0.0f, 1.0f);
        mix = std::clamp(mix + mod.getOffset(static_cast<ModDest>(baseDst + 5)), 0.0f, 1.0f);

        sChain.setSlotType(i, static_cast<EffectType>(typeIdx));
        sChain.setSlotBypass(i, bypass);
        sChain.setSlotParameters(i, p1, p2, p3, p4, p5, mix);
        sChain.setSlotLevels(i, inGain, outGain);
        engine.setSlotInputSource(4 + i, src);
        engine.setSlotRouting(4 + i, dest);
    }
}

void TransientSplitProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& /*midiMessages*/)
{
    juce::ScopedNoDenormals noDenormals;

    if (auto* playHead = getPlayHead())
    {
        if (auto pos = playHead->getPosition())
        {
            if (pos->getBpm().hasValue())
                engine.setHostBpm(*pos->getBpm());

            if (pos->getPpqPosition().hasValue())
            {
                const bool isPlaying = pos->getIsPlaying();
                // The sound that comes out now is from this much earlier in the song
                const double lateBeats = engine.getLatencySamples() / currentSampleRate * pos->getBpm().orFallback(120.0) / 60.0;
                engine.syncToHostPosition(*pos->getPpqPosition() - lateBeats, isPlaying);
            }
        }
    }

    auto mainBusBuffer = getBusBuffer(buffer, false, 0);
    auto aux1BusBuffer = (getBusCount(false) > 1 && getBus(false, 1)->isEnabled()) ? getBusBuffer(buffer, false, 1) : juce::AudioBuffer<float>();
    auto aux2BusBuffer = (getBusCount(false) > 2 && getBus(false, 2)->isEnabled()) ? getBusBuffer(buffer, false, 2) : juce::AudioBuffer<float>();
    auto aux3BusBuffer = (getBusCount(false) > 3 && getBus(false, 3)->isEnabled()) ? getBusBuffer(buffer, false, 3) : juce::AudioBuffer<float>();

    const auto sidechainBus = (getBusCount(true) > 1 && getBus(true, 1)->isEnabled()) ? getBusBuffer(buffer, true, 1) : juce::AudioBuffer<float>();
    const bool useSidechain = sidechainBus.getNumChannels() > 0 && raw.splitSidechain->load() > 0.5f;
    const bool monoInput = getMainBusNumInputChannels() == 1 && mainBusBuffer.getNumChannels() > 1;

    const int numSamples = buffer.getNumSamples();
    for (int start = 0; start < numSamples; start += MaxStep)
    {
        const int length = juce::jmin(MaxStep, numSamples - start);

        // Hosts use the same memory for inputs and outputs, so take the sidechain before writing anything
        if (useSidechain)
            for (int ch = 0; ch < 2; ++ch)
                sidechain.copyFrom(ch, 0, sidechainBus, juce::jmin(ch, sidechainBus.getNumChannels() - 1), start, length);

        // Mono input on a stereo track: the second channel does not hold the input
        if (monoInput)
            mainBusBuffer.copyFrom(1, start, mainBusBuffer, 0, start, length);

        const auto part = [start, length](juce::AudioBuffer<float>& bus)
        {
            return juce::AudioBuffer<float>(bus.getArrayOfWritePointers(), bus.getNumChannels(), start, length);
        };
        auto mainPart = part(mainBusBuffer);
        auto aux1Part = part(aux1BusBuffer);
        auto aux2Part = part(aux2BusBuffer);
        auto aux3Part = part(aux3BusBuffer);

        updateEngineParameters(length);
        engine.process(mainPart,
                       aux1Part.getNumChannels() > 0 ? &aux1Part : nullptr,
                       aux2Part.getNumChannels() > 0 ? &aux2Part : nullptr,
                       aux3Part.getNumChannels() > 0 ? &aux3Part : nullptr,
                       useSidechain ? sidechain.getArrayOfReadPointers() : nullptr);
    }
}

void TransientSplitProcessor::timerCallback()
{
    // Changing the lookahead or the HQ split changes the delay the host has to compensate for. Checked here because telling
    // the host from the audio thread would allocate memory there
    const int latency = engine.getLatencySamples();
    if (latency != getLatencySamples())
        setLatencySamples(latency);

    recordXYMotion();
}

void TransientSplitProcessor::recordXYMotion()
{
    const std::array<std::pair<RawValue, RawValue>, 2> pads { { { raw.xy1_x, raw.xy1_y }, { raw.xy2_x, raw.xy2_y } } };
    for (int pad = 0; pad < 2; ++pad)
    {
        const auto i = static_cast<size_t>(pad);
        auto& points = recordedMotion[i];
        const bool recording = raw.xyRecord[i]->load() > 0.5f;

        if (recording && !wasRecording[i])
            points.clear();
        if (recording && points.size() < XYMotionLoop::MaxPoints)
            points.push_back({ pads[i].first->load(), pads[i].second->load() });
        if (!recording && wasRecording[i])
            apvts.state.setProperty(xyMotionProperty(pad), XYMotionLoop::toText(points), nullptr);

        wasRecording[i] = recording;
    }
}

void TransientSplitProcessor::loadXYMotion()
{
    for (int pad = 0; pad < 2; ++pad)
        engine.getModEngine().getXYMotion(pad).setPoints(
            XYMotionLoop::fromText(apvts.state.getProperty(xyMotionProperty(pad)).toString()));
}

void TransientSplitProcessor::valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& property)
{
    if (tree == apvts.state && (property == xyMotionProperty(0) || property == xyMotionProperty(1)))
        loadXYMotion();
}

void TransientSplitProcessor::valueTreeRedirected(juce::ValueTree&)
{
    loadXYMotion();
}

juce::AudioProcessorEditor* TransientSplitProcessor::createEditor()
{
    return new TransientSplitEditor(*this);
}

int TransientSplitProcessor::getNumPrograms()
{
    return presetManager.getNumPresets();
}

int TransientSplitProcessor::getCurrentProgram()
{
    return currentProgramIndex;
}

void TransientSplitProcessor::setCurrentProgram(int index)
{
    currentProgramIndex = index;
    presetManager.loadPreset(index);
}

const juce::String TransientSplitProcessor::getProgramName(int index)
{
    return presetManager.getPresetName(index);
}

void TransientSplitProcessor::changeProgramName(int /*index*/, const juce::String& /*newName*/)
{
}

void TransientSplitProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    if (const int width = editorWidth.load(); width > 0)
        xml->setAttribute("editorWidth", width);
    copyXmlToBinary(*xml, destData);
}

void TransientSplitProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType()))
    {
        if (const int width = xmlState->getIntAttribute("editorWidth"); width > 0)
            editorWidth = width;
        xmlState->removeAttribute("editorWidth");
        auto state = juce::ValueTree::fromXml(*xmlState);
        SavedState::upgrade(state);
        SavedState::fillMissing(state, apvts);
        for (const auto& id : { IDs::xy1_rec, IDs::xy2_rec }) // a project never opens in the middle of a recording
            if (auto record = state.getChildWithProperty("id", id.getParamID()); record.isValid())
                record.setProperty("value", 0.0f, nullptr);
        apvts.replaceState(state);
        abCompare.projectLoaded();
    }
}

// JUCE Plugin Factory
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new TransientSplitProcessor();
}
