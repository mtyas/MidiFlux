#include "ParameterIDs.h"
#include "ValueText.h"
#include <map>

namespace
{
/** A list of choices that has grown since it was first released. The DAW records automation as a place between 0 and 1,
    so the first choices keep the places they always had and the new ones go in between. `order`: which choice is at each place */
class GrownChoice : public juce::AudioParameterChoice
{
public:
    GrownChoice(const juce::ParameterID& id, const juce::String& name, const juce::StringArray& names, std::vector<int> order)
        : juce::AudioParameterChoice(id, name, names, 0), range(makeRange(std::move(order)))
    {
        jassert(range.convertTo0to1(0.0f) == 0.0f); // the default was worked out by the base class
    }

    const juce::NormalisableRange<float>& getNormalisableRange() const override { return range; }

private:
    static juce::NormalisableRange<float> makeRange(std::vector<int> order)
    {
        const float last = (float) order.size() - 1.0f;
        std::vector<float> places(order.size());
        for (size_t i = 0; i < order.size(); ++i)
            places[(size_t) order[i]] = (float) i / last;
        juce::NormalisableRange<float> r(0.0f, last,
            [order](float, float end, float v) { return (float) order[(size_t) juce::roundToInt(juce::jlimit(0.0f, 1.0f, v) * end)]; },
            [places](float, float end, float v) { return places[(size_t) juce::roundToInt(juce::jlimit(0.0f, end, v))]; },
            [](float start, float end, float v) { return (float) juce::roundToInt(juce::jlimit(start, end, v)); });
        r.interval = 1.0f;
        return r;
    }

    const juce::NormalisableRange<float> range;
};
}

juce::StringArray ParameterFactory::getVoiceModeChoices()
{
    return {
        "Mono",
        "Mono Unison",
        "Poly (Multi-Mono)",
        "Cyclic Ring",
        "Sympathetic All",
        "Root Driver",
        "Chaos Diffuse"
    };
}

juce::StringArray ParameterFactory::getVoiceXModAlgoChoices()
{
    return { "Cyclic Ring", "Sympathetic All", "Root Driver", "Chaotic Diffuse" };
}

juce::StringArray ParameterFactory::getCrossModModeChoices()
{
    return { "FM (Freq Mod)", "PM (Phase Mod)", "TZ-FM (Through-Zero)", "AM (Amplitude Mod)", "Ring Mod" };
}

juce::StringArray ParameterFactory::getOscWaveformChoices()
{
    return { "Sine", "Triangle", "Saw", "Square" };
}

juce::StringArray ParameterFactory::getSubOscOctaveChoices()
{
    return { "-1 Octave", "-2 Octaves", "Same Octave", "+1 Octave", "+2 Octaves" };
}

juce::StringArray ParameterFactory::getFilterTypeChoices()
{
    return { "Lowpass 24dB", "Lowpass 12dB", "Bandpass 12dB", "Highpass 12dB" };
}

juce::StringArray ParameterFactory::getFilterModelChoices()
{
    return { "Classic", "Ladder", "Notch", "Comb", "Vowel", "Transistor", "Diode", "Cascade", "Screamer" };
}

juce::StringArray ParameterFactory::getArpModeChoices()
{
    return { "Up", "Down", "Up / Down", "As Played", "Random", "Chord" };
}

void ParameterFactory::fillMissing(juce::ValueTree& state, const juce::AudioProcessor& processor)
{
    for (auto* parameter : processor.getParameters())
    {
        auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(parameter);
        if (ranged == nullptr || state.getChildWithProperty("id", ranged->getParameterID()).isValid())
            continue;
        juce::ValueTree child("PARAM");
        child.setProperty("id", ranged->getParameterID(), nullptr);
        child.setProperty("value", ranged->convertFrom0to1(ranged->getDefaultValue()), nullptr);
        state.appendChild(child, nullptr);
    }
}

juce::StringArray ParameterFactory::getLFOShapeChoices()
{
    return { "Sine", "Triangle", "Saw Up", "Saw Down", "Square", "Sample & Hold" };
}

juce::StringArray ParameterFactory::getSyncRateChoices()
{
    return {
        "1/32", "1/16T", "1/16", "1/16D", "1/8T", "1/8", "1/8D",
        "1/4T", "1/4", "1/4D", "1/2", "1/2D", "1 Bar", "2 Bars", "4 Bars"
    };
}

juce::StringArray ParameterFactory::getModSourceChoices()
{
    return {
        "Off",
        "LFO 1",
        "LFO 2",
        "Amp Env",
        "Filter Env",
        "Mod Env",
        "Random S&H",
        "Velocity",
        "Mod Wheel",
        "Pitch Bend",
        "Aftertouch",
        "Key Track",
        "MPE Slide",
        "Audio In"
    };
}

juce::StringArray ParameterFactory::getModDestinationChoices()
{
    return {
        "Off",
        "Osc 1 Pitch",
        "Osc 2 Pitch",
        "CrossMod 1->2",
        "CrossMod 2->1",
        "Osc 1 Level",
        "Osc 2 Level",
        "Sub Osc Level",
        "VCF Cutoff",
        "VCF Resonance",
        "VCA Level",
        "VCA Pan",
        "LFO 1 Rate",
        "LFO 2 Rate",
        "Voice Cross-Mod",
        "Mod FX Rate",
        "Mod FX Depth",
        "Mod FX Feedback",
        "Mod FX Amount",
        "Delay FX Time",
        "Delay FX Feedback",
        "Delay FX Tone",
        "Delay FX Amount",
        "Reverb FX Decay",
        "Reverb FX Damping",
        "Reverb FX Tone",
        "Reverb FX Amount",
        "Osc 1 Glide",
        "Osc 2 Glide",
        "Stereo Width",
        "Osc 1 Wave",
        "Osc 2 Wave"
    };
}

juce::StringArray ParameterFactory::getModCurveChoices()
{
    return { "Linear", "Exponential", "Logarithmic", "S-Curve", "8 Steps" };
}

ModDestination ParameterFactory::getModDestinationFor(const juce::String& parameterID)
{
    static const std::map<juce::String, ModDestination> destinations {
        { CrossModIDs::osc1Coarse.getParamID(), ModDestination::Osc1Pitch },
        { CrossModIDs::osc1Fine.getParamID(), ModDestination::Osc1Pitch },
        { CrossModIDs::osc2Coarse.getParamID(), ModDestination::Osc2Pitch },
        { CrossModIDs::osc2Fine.getParamID(), ModDestination::Osc2Pitch },
        { CrossModIDs::crossMod1to2.getParamID(), ModDestination::CrossMod1to2 },
        { CrossModIDs::crossMod2to1.getParamID(), ModDestination::CrossMod2to1 },
        { CrossModIDs::osc1Level.getParamID(), ModDestination::Osc1Level },
        { CrossModIDs::osc2Level.getParamID(), ModDestination::Osc2Level },
        { CrossModIDs::subOscLevel.getParamID(), ModDestination::SubOscLevel },
        { CrossModIDs::filterCutoff.getParamID(), ModDestination::FilterCutoff },
        { CrossModIDs::filterResonance.getParamID(), ModDestination::FilterResonance },
        { CrossModIDs::masterVolume.getParamID(), ModDestination::VCALevel },
        { CrossModIDs::masterPan.getParamID(), ModDestination::VCAPan },
        { CrossModIDs::lfo1Rate.getParamID(), ModDestination::LFO1Rate },
        { CrossModIDs::lfo2Rate.getParamID(), ModDestination::LFO2Rate },
        { CrossModIDs::voiceCrossMod.getParamID(), ModDestination::VoiceCrossModDepth },
        { CrossModIDs::modFxRate.getParamID(), ModDestination::ModFxRate },
        { CrossModIDs::modFxDepth.getParamID(), ModDestination::ModFxDepth },
        { CrossModIDs::modFxFeedback.getParamID(), ModDestination::ModFxFeedback },
        { CrossModIDs::modFxMix.getParamID(), ModDestination::ModFxMix },
        { CrossModIDs::delayFxTime.getParamID(), ModDestination::DelayFxTime },
        { CrossModIDs::delayFxFeedback.getParamID(), ModDestination::DelayFxFeedback },
        { CrossModIDs::delayFxTone.getParamID(), ModDestination::DelayFxTone },
        { CrossModIDs::delayFxMix.getParamID(), ModDestination::DelayFxMix },
        { CrossModIDs::reverbFxDecay.getParamID(), ModDestination::ReverbFxDecay },
        { CrossModIDs::reverbFxDamping.getParamID(), ModDestination::ReverbFxDamping },
        { CrossModIDs::reverbFxTone.getParamID(), ModDestination::ReverbFxTone },
        { CrossModIDs::reverbFxMix.getParamID(), ModDestination::ReverbFxMix },
        { CrossModIDs::osc1Glide.getParamID(), ModDestination::Osc1Glide },
        { CrossModIDs::osc2Glide.getParamID(), ModDestination::Osc2Glide },
        { CrossModIDs::stereoWidth.getParamID(), ModDestination::StereoWidth },
        { CrossModIDs::osc1WavePos.getParamID(), ModDestination::Osc1Wave },
        { CrossModIDs::osc2WavePos.getParamID(), ModDestination::Osc2Wave },
    };
    const auto found = destinations.find(parameterID);
    return found != destinations.end() ? found->second : ModDestination::None;
}

juce::StringArray ParameterFactory::getModFxTypeChoices()
{
    return { "Chorus", "Flanger", "Phaser", "Ensemble" };
}

juce::StringArray ParameterFactory::getDelayFxTypeChoices()
{
    return { "Tape Delay", "BBD Analog", "Digital", "Ping-Pong" };
}

juce::StringArray ParameterFactory::getReverbFxTypeChoices()
{
    return { "Plate Reverb", "Room Reverb", "Hall Reverb" };
}

juce::StringArray ParameterFactory::getFxOrderChoices()
{
    return { "MOD > DLY > RVB", "DLY > MOD > RVB", "MOD > RVB > DLY", "RVB > DLY > MOD" };
}

juce::AudioProcessorValueTreeState::ParameterLayout ParameterFactory::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    // Voice & Master
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        CrossModIDs::voiceMode, "Voice Mode", getVoiceModeChoices(), 2)); // Default Poly (Multi-Mono)

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        CrossModIDs::voiceXModAlgo, "Voice X-Mod Algorithm", getVoiceXModAlgoChoices(), 0)); // Default Cyclic Ring

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        CrossModIDs::glideTime, "Glide Time",
        juce::NormalisableRange<float>(0.0f, 2.0f, 0.001f, 0.35f), 0.05f, ValueText::attributes(ValueText::Unit::Time, juce::NormalisableRange<float>(0.0f, 2.0f, 0.001f, 0.35f))));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        CrossModIDs::osc1Glide, "Osc 1 Glide",
        juce::NormalisableRange<float>(0.0f, 2.0f, 0.001f, 0.35f), 0.0f, ValueText::attributes(ValueText::Unit::Time, juce::NormalisableRange<float>(0.0f, 2.0f, 0.001f, 0.35f))));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        CrossModIDs::osc2Glide, "Osc 2 Glide",
        juce::NormalisableRange<float>(0.0f, 2.0f, 0.001f, 0.35f), 0.0f, ValueText::attributes(ValueText::Unit::Time, juce::NormalisableRange<float>(0.0f, 2.0f, 0.001f, 0.35f))));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        CrossModIDs::voiceCrossMod, "Voice Cross-Mod Depth",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f, 0.5f), 0.0f, ValueText::attributes(ValueText::Unit::Percent, juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f, 0.5f))));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        CrossModIDs::masterVolume, "Master Volume",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f, 0.5f), 0.5f, ValueText::attributes(ValueText::Unit::Percent, juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f, 0.5f))));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        CrossModIDs::masterPan, "Master Pan",
        juce::NormalisableRange<float>(-1.0f, 1.0f, 0.01f), 0.0f, ValueText::attributes(ValueText::Unit::Pan, juce::NormalisableRange<float>(-1.0f, 1.0f, 0.01f))));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        CrossModIDs::stereoWidth, "Stereo Width",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.75f, ValueText::attributes(ValueText::Unit::Percent, juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f))));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        CrossModIDs::vcaSaturation, "VCA Warmth",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.15f, ValueText::attributes(ValueText::Unit::Percent, juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f))));

    // Oscillator 1
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        CrossModIDs::osc1Waveform, "Osc 1 Waveform", getOscWaveformChoices(), 0)); // Default Sine

    params.push_back(std::make_unique<juce::AudioParameterInt>(
        CrossModIDs::osc1Coarse, "Osc 1 Coarse", -36, 36, 0, juce::AudioParameterIntAttributes().withStringFromValueFunction([](int v, int) { return ValueText::write(ValueText::Unit::Semitones, (float) v); })));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        CrossModIDs::osc1Fine, "Osc 1 Fine",
        juce::NormalisableRange<float>(-100.0f, 100.0f, 0.1f), 0.0f, ValueText::attributes(ValueText::Unit::Cents, juce::NormalisableRange<float>(-100.0f, 100.0f, 0.1f))));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        CrossModIDs::osc1Level, "Osc 1 Level",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.5f, ValueText::attributes(ValueText::Unit::Percent, juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f))));

    // Sub Oscillator (Independent, isolated from cross-mod)
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        CrossModIDs::subOscWaveform, "Sub Osc Waveform", getOscWaveformChoices(), 0)); // Default Sine

    params.push_back(std::make_unique<GrownChoice>(
        CrossModIDs::subOscOctave, "Sub Osc Octave", getSubOscOctaveChoices(), std::vector<int> { 0, 2, 3, 4, 1 })); // Default -1 Octave

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        CrossModIDs::subOscLevel, "Sub Osc Level",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f, ValueText::attributes(ValueText::Unit::Percent, juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f)))); // Default 0.0

    // Cross Modulation
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        CrossModIDs::crossModMode, "Cross-Mod Mode", getCrossModModeChoices(), 0)); // Default FM

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        CrossModIDs::crossMod1to2, "Cross-Mod 1->2",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f, 0.4f), 0.0f, ValueText::attributes(ValueText::Unit::Percent, juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f, 0.4f))));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        CrossModIDs::crossMod2to1, "Cross-Mod 2->1",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f, 0.4f), 0.0f, ValueText::attributes(ValueText::Unit::Percent, juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f, 0.4f))));

    // Oscillator 2
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        CrossModIDs::osc2Waveform, "Osc 2 Waveform", getOscWaveformChoices(), 0)); // Default Sine

    params.push_back(std::make_unique<juce::AudioParameterInt>(
        CrossModIDs::osc2Coarse, "Osc 2 Coarse", -36, 36, 0, juce::AudioParameterIntAttributes().withStringFromValueFunction([](int v, int) { return ValueText::write(ValueText::Unit::Semitones, (float) v); })));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        CrossModIDs::osc2Fine, "Osc 2 Fine",
        juce::NormalisableRange<float>(-100.0f, 100.0f, 0.1f), 0.0f, ValueText::attributes(ValueText::Unit::Cents, juce::NormalisableRange<float>(-100.0f, 100.0f, 0.1f))));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        CrossModIDs::osc2Level, "Osc 2 Level",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.5f, ValueText::attributes(ValueText::Unit::Percent, juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f))));

    // Filter (VCF)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        CrossModIDs::filterCutoff, "Cutoff",
        juce::NormalisableRange<float>(20.0f, 20000.0f, 0.1f, 0.25f), 12000.0f, ValueText::attributes(ValueText::Unit::Hertz, juce::NormalisableRange<float>(20.0f, 20000.0f, 0.1f, 0.25f))));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        CrossModIDs::filterResonance, "Resonance",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.1f, ValueText::attributes(ValueText::Unit::Percent, juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f))));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        CrossModIDs::filterType, "Filter Type", getFilterTypeChoices(), 0));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        CrossModIDs::filterDrive, "Filter Drive",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.1f, ValueText::attributes(ValueText::Unit::Percent, juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f))));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        CrossModIDs::filterKeyTrack, "Key Tracking",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.005f), 0.5f, ValueText::attributes(ValueText::Unit::Tracking, juce::NormalisableRange<float>(0.0f, 1.0f, 0.005f))));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        CrossModIDs::filterEnvAmt, "Filter Env Amount",
        juce::NormalisableRange<float>(-1.0f, 1.0f, 0.01f), 0.0f, ValueText::attributes(ValueText::Unit::SignedPercent, juce::NormalisableRange<float>(-1.0f, 1.0f, 0.01f))));

    // Amp Envelope
    auto envTimeRange = juce::NormalisableRange<float>(0.001f, 10.0f, 0.001f, 0.25f);

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        CrossModIDs::ampAttack, "Amp Attack", envTimeRange, 0.01f, ValueText::attributes(ValueText::Unit::Time, envTimeRange)));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        CrossModIDs::ampDecay, "Amp Decay", envTimeRange, 0.3f, ValueText::attributes(ValueText::Unit::Time, envTimeRange)));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        CrossModIDs::ampSustain, "Amp Sustain",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.8f, ValueText::attributes(ValueText::Unit::Percent, juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f))));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        CrossModIDs::ampRelease, "Amp Release", envTimeRange, 0.2f, ValueText::attributes(ValueText::Unit::Time, envTimeRange)));

    // Filter Envelope
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        CrossModIDs::filterAttack, "Filter Attack", envTimeRange, 0.02f, ValueText::attributes(ValueText::Unit::Time, envTimeRange)));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        CrossModIDs::filterDecay, "Filter Decay", envTimeRange, 0.5f, ValueText::attributes(ValueText::Unit::Time, envTimeRange)));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        CrossModIDs::filterSustain, "Filter Sustain",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.4f, ValueText::attributes(ValueText::Unit::Percent, juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f))));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        CrossModIDs::filterRelease, "Filter Release", envTimeRange, 0.3f, ValueText::attributes(ValueText::Unit::Time, envTimeRange)));

    // Mod Envelope
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        CrossModIDs::modAttack, "Mod Attack", envTimeRange, 0.05f, ValueText::attributes(ValueText::Unit::Time, envTimeRange)));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        CrossModIDs::modDecay, "Mod Decay", envTimeRange, 0.5f, ValueText::attributes(ValueText::Unit::Time, envTimeRange)));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        CrossModIDs::modSustain, "Mod Sustain",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f, ValueText::attributes(ValueText::Unit::Percent, juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f))));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        CrossModIDs::modRelease, "Mod Release", envTimeRange, 0.3f, ValueText::attributes(ValueText::Unit::Time, envTimeRange)));

    // LFO 1 (Audio-rate range up to 2000 Hz)
    auto lfoRateRange = juce::NormalisableRange<float>(0.01f, 2000.0f, 0.01f, 0.25f);

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        CrossModIDs::lfo1Rate, "LFO 1 Rate", lfoRateRange, 2.0f, ValueText::attributes(ValueText::Unit::Hertz, lfoRateRange)));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        CrossModIDs::lfo1Shape, "LFO 1 Shape", getLFOShapeChoices(), 0)); // Sine
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        CrossModIDs::lfo1Sync, "LFO 1 Sync", false));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        CrossModIDs::lfo1SyncRate, "LFO 1 Sync Rate", getSyncRateChoices(), 8)); // 1/4
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        CrossModIDs::lfo1Retrig, "LFO 1 Retrigger", true));

    // LFO 2 (Audio-rate range up to 2000 Hz)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        CrossModIDs::lfo2Rate, "LFO 2 Rate", lfoRateRange, 5.0f, ValueText::attributes(ValueText::Unit::Hertz, lfoRateRange)));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        CrossModIDs::lfo2Shape, "LFO 2 Shape", getLFOShapeChoices(), 1)); // Triangle
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        CrossModIDs::lfo2Sync, "LFO 2 Sync", false));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        CrossModIDs::lfo2SyncRate, "LFO 2 Sync Rate", getSyncRateChoices(), 5)); // 1/8
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        CrossModIDs::lfo2Retrig, "LFO 2 Retrigger", false));

    // Modulation Matrix (16 Slots)
    auto sourceChoices = getModSourceChoices();
    auto destChoices = getModDestinationChoices();

    constexpr int firstSlotsInOldOrder = 8;
    const auto addSlot = [&](int i)
    {
        params.push_back(std::make_unique<juce::AudioParameterChoice>(
            CrossModIDs::modSlotSource(i), "Slot " + juce::String(i + 1) + " Source",
            sourceChoices, 0));

        params.push_back(std::make_unique<juce::AudioParameterChoice>(
            CrossModIDs::modSlotDest(i), "Slot " + juce::String(i + 1) + " Destination",
            destChoices, 0));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            CrossModIDs::modSlotAmount(i), "Slot " + juce::String(i + 1) + " Amount",
            juce::NormalisableRange<float>(-1.0f, 1.0f, 0.005f), 0.0f, ValueText::attributes(ValueText::Unit::SignedPercent, juce::NormalisableRange<float>(-1.0f, 1.0f, 0.005f))));
    };
    for (int i = 0; i < firstSlotsInOldOrder; ++i)
        addSlot(i);

    // Modulation Effect
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        CrossModIDs::modFxType, "Mod FX Type", getModFxTypeChoices(), 0));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        CrossModIDs::modFxRate, "Mod FX Rate",
        juce::NormalisableRange<float>(0.05f, 15.0f, 0.01f, 0.35f), 1.2f, ValueText::attributes(ValueText::Unit::Hertz, juce::NormalisableRange<float>(0.05f, 15.0f, 0.01f, 0.35f))));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        CrossModIDs::modFxDepth, "Mod FX Depth",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.6f, ValueText::attributes(ValueText::Unit::Percent, juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f))));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        CrossModIDs::modFxFeedback, "Mod FX Feedback",
        juce::NormalisableRange<float>(0.0f, 0.95f, 0.001f), 0.2f, ValueText::attributes(ValueText::Unit::Percent, juce::NormalisableRange<float>(0.0f, 0.95f, 0.001f))));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        CrossModIDs::modFxMix, "Mod FX Amount",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f, ValueText::attributes(ValueText::Unit::Percent, juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f))));

    // Delay Effect
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        CrossModIDs::delayFxType, "Delay FX Type", getDelayFxTypeChoices(), 0));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        CrossModIDs::delayFxTime, "Delay FX Time",
        juce::NormalisableRange<float>(0.01f, 1.8f, 0.001f, 0.35f), 0.35f, ValueText::attributes(ValueText::Unit::Time, juce::NormalisableRange<float>(0.01f, 1.8f, 0.001f, 0.35f))));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        CrossModIDs::delayFxFeedback, "Delay FX Feedback",
        juce::NormalisableRange<float>(0.0f, 0.95f, 0.001f), 0.45f, ValueText::attributes(ValueText::Unit::Percent, juce::NormalisableRange<float>(0.0f, 0.95f, 0.001f))));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        CrossModIDs::delayFxTone, "Delay FX Tone",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.65f, ValueText::attributes(ValueText::Unit::Percent, juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f))));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        CrossModIDs::delayFxMix, "Delay FX Amount",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f, ValueText::attributes(ValueText::Unit::Percent, juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f))));
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        CrossModIDs::delayFxSync, "Delay BPM Sync", false));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        CrossModIDs::delayFxSyncRate, "Delay Sync Rate", getSyncRateChoices(), 8)); // 1/4

    // Reverb Effect
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        CrossModIDs::reverbFxType, "Reverb FX Type", getReverbFxTypeChoices(), 0));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        CrossModIDs::reverbFxDecay, "Reverb FX Decay",
        juce::NormalisableRange<float>(0.1f, 10.0f, 0.01f, 0.35f), 2.5f, ValueText::attributes(ValueText::Unit::Seconds, juce::NormalisableRange<float>(0.1f, 10.0f, 0.01f, 0.35f))));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        CrossModIDs::reverbFxDamping, "Reverb FX Damping",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.3f, ValueText::attributes(ValueText::Unit::Percent, juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f))));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        CrossModIDs::reverbFxTone, "Reverb FX Tone",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.7f, ValueText::attributes(ValueText::Unit::Percent, juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f))));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        CrossModIDs::reverbFxMix, "Reverb FX Amount",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f, ValueText::attributes(ValueText::Unit::Percent, juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f))));

    // FX Routing Order
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        CrossModIDs::fxRoutingOrder, "FX Routing Order", getFxOrderChoices(), 0));

    // Added later: new parameters go last, so hosts that count parameters keep finding the old ones
    for (int i = 0; i < CrossModIDs::NUM_MOD_SLOTS; ++i)
    {
        if (i >= firstSlotsInOldOrder)
            addSlot(i);
        params.push_back(std::make_unique<juce::AudioParameterChoice>(
            CrossModIDs::modSlotCurve(i), "Slot " + juce::String(i + 1) + " Curve", getModCurveChoices(), 0));
    }

    const juce::NormalisableRange<float> unit(0.0f, 1.0f, 0.001f);
    params.push_back(std::make_unique<juce::AudioParameterBool>(CrossModIDs::osc1Drawn, "Osc 1 Drawn Wave", false));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(CrossModIDs::osc1WavePos, "Osc 1 Wave Position", unit, 0.0f, ValueText::attributes(ValueText::Unit::Percent, unit)));
    params.push_back(std::make_unique<juce::AudioParameterBool>(CrossModIDs::osc2Drawn, "Osc 2 Drawn Wave", false));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(CrossModIDs::osc2WavePos, "Osc 2 Wave Position", unit, 0.0f, ValueText::attributes(ValueText::Unit::Percent, unit)));
    params.push_back(std::make_unique<juce::AudioParameterBool>(CrossModIDs::mpeOn, "MPE", false));
    params.push_back(std::make_unique<juce::AudioParameterInt>(CrossModIDs::mpeBendRange, "MPE Bend Range", 1, 96, 48));

    params.push_back(std::make_unique<GrownChoice>(CrossModIDs::filterModel, "Filter Model", getFilterModelChoices(), std::vector<int> { 0, 5, 1, 6, 2, 7, 3, 8, 4 }));
    params.push_back(std::make_unique<juce::AudioParameterInt>(CrossModIDs::unisonVoices, "Unison Voices", 1, 4, 1));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(CrossModIDs::unisonDetune, "Unison Detune",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f, 0.5f), 12.0f, ValueText::attributes(ValueText::Unit::CentsPlain, juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f, 0.5f))));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(CrossModIDs::unisonWidth, "Unison Width", unit, 0.6f, ValueText::attributes(ValueText::Unit::Percent, unit)));

    params.push_back(std::make_unique<juce::AudioParameterBool>(CrossModIDs::arpOn, "Arp", false));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(CrossModIDs::arpMode, "Arp Mode", getArpModeChoices(), 0));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(CrossModIDs::arpRate, "Arp Rate", getSyncRateChoices(), 2));
    params.push_back(std::make_unique<juce::AudioParameterInt>(CrossModIDs::arpOctaves, "Arp Octaves", 1, 4, 1));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(CrossModIDs::arpGate, "Arp Gate",
        juce::NormalisableRange<float>(0.05f, 1.0f, 0.01f), 0.5f, ValueText::attributes(ValueText::Unit::Percent, juce::NormalisableRange<float>(0.05f, 1.0f, 0.01f))));
    params.push_back(std::make_unique<juce::AudioParameterBool>(CrossModIDs::arpHold, "Arp Hold", false));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(CrossModIDs::seqDest, "Seq Destination", getModDestinationChoices(), 0));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(CrossModIDs::seqAmount, "Seq Amount",
        juce::NormalisableRange<float>(-1.0f, 1.0f, 0.005f), 0.5f, ValueText::attributes(ValueText::Unit::SignedPercent, juce::NormalisableRange<float>(-1.0f, 1.0f, 0.005f))));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(CrossModIDs::seqRate, "Seq Rate", getSyncRateChoices(), 2));
    params.push_back(std::make_unique<juce::AudioParameterInt>(CrossModIDs::seqLength, "Seq Length", 1, 16, 16));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(CrossModIDs::seqGlide, "Seq Glide", unit, 0.0f, ValueText::attributes(ValueText::Unit::Percent, unit)));
    for (int i = 0; i < 16; ++i)
        params.push_back(std::make_unique<juce::AudioParameterFloat>(CrossModIDs::seqStep(i), "Seq Step " + juce::String(i + 1),
            juce::NormalisableRange<float>(-1.0f, 1.0f, 0.01f), 0.0f, ValueText::attributes(ValueText::Unit::SignedPercent, juce::NormalisableRange<float>(-1.0f, 1.0f, 0.01f))));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(CrossModIDs::inputGain, "Input Sensitivity",
        juce::NormalisableRange<float>(-12.0f, 36.0f, 0.1f), 6.0f, ValueText::attributes(ValueText::Unit::Decibels, juce::NormalisableRange<float>(-12.0f, 36.0f, 0.1f))));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(CrossModIDs::inputAttack, "Input Attack",
        juce::NormalisableRange<float>(0.5f, 500.0f, 0.1f, 0.35f), 5.0f, ValueText::attributes(ValueText::Unit::Milliseconds, juce::NormalisableRange<float>(0.5f, 500.0f, 0.1f, 0.35f))));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(CrossModIDs::inputRelease, "Input Release",
        juce::NormalisableRange<float>(5.0f, 3000.0f, 1.0f, 0.35f), 150.0f, ValueText::attributes(ValueText::Unit::Milliseconds, juce::NormalisableRange<float>(5.0f, 3000.0f, 1.0f, 0.35f))));

    return { params.begin(), params.end() };
}
