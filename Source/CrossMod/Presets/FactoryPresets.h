#pragma once

#include <juce_core/juce_core.h>
#include <map>
#include <vector>

struct PresetData
{
    juce::String category, name, note;
    std::map<juce::String, float> values; // what is not here has its default
};

class FactoryPresets
{
public:
    static const std::vector<PresetData>& getPresets()
    {
        static const auto presets = []
        {
            std::vector<PresetData> all;
            for (const auto& row : rows)
            {
                PresetData p { row.category, row.name, row.note, {} };
                for (const auto& value : juce::StringArray::fromTokens(row.values, " ", ""))
                    p.values[value.upToFirstOccurrenceOf("=", false, false)] = value.fromFirstOccurrenceOf("=", false, false).getFloatValue();
                all.push_back(std::move(p));
            }
            return all;
        }();
        return presets;
    }

private:
    struct Row { const char *category, *name, *note, *values; };
    static constexpr Row rows[] = {
        { "Start here", "Init", "Two plain sines, one on each side: a place to start from",
          "ampAttack=0.001 delayFxFeedback=0.474 delayFxTime=0.559 filterAttack=0.001 filterCutoff=15000 filterDecay=0.3 filterDrive=0.05 filterKeyTrack=0.5 "
          "filterSustain=0.5 lfo1SyncRate=1 lfo2Rate=3 lfo2SyncRate=0 modFxFeedback=0.211 modFxRate=0.41 reverbFxDecay=0.61 vcaSaturation=0.1 voiceMode=2" },
        { "Bass", "Rubber Transistor", "Transistor filter, two saws. Mod wheel opens it",
          "voiceMode=0 osc1Waveform=2 osc2Waveform=2 osc1Fine=-6 osc2Fine=6 osc1Level=0.6 osc2Level=0.6 subOscWaveform=3 subOscOctave=0 subOscLevel=0.4 "
          "filterModel=5 filterCutoff=190 filterResonance=0.45 filterDrive=0.35 filterEnvAmt=0.5 filterKeyTrack=0.25 ampAttack=0.002 ampDecay=0.4 ampSustain=0.7 "
          "ampRelease=0.12 filterAttack=0.002 filterDecay=0.28 filterSustain=0.15 filterRelease=0.15 osc1Glide=0.03 osc2Glide=0.05 stereoWidth=0.25 "
          "vcaSaturation=0.3 modSlotSource_0=8 modSlotDest_0=8 modSlotAmount_0=0.4 modSlotSource_1=7 modSlotDest_1=8 modSlotAmount_1=0.12 masterVolume=0.649" },
        { "Bass", "Acid Diode", "Diode filter at the edge of whistling, sliding steps. Mod wheel adds bite",
          "voiceMode=0 osc1Waveform=2 osc1Level=0.8 osc2Level=0 filterModel=6 filterCutoff=210 filterResonance=0.8 filterDrive=0.45 filterEnvAmt=0.55 "
          "filterKeyTrack=0.2 ampAttack=0.002 ampDecay=0.25 ampSustain=0.5 ampRelease=0.06 filterAttack=0.002 filterDecay=0.18 filterSustain=0 filterRelease=0.1 "
          "osc1Glide=0.06 osc2Glide=0.06 stereoWidth=0 vcaSaturation=0.45 seqDest=8 seqAmount=0.35 seqRate=2 seqGlide=0.1 seqLength=8 seqStep_1=0.6 "
          "seqStep_2=-0.3 seqStep_3=0.2 seqStep_4=0.9 seqStep_5=-0.2 seqStep_6=0.4 seqStep_7=-0.5 delayFxType=1 delayFxSync=1 delayFxSyncRate=6 "
          "delayFxFeedback=0.35 delayFxTone=0.5 delayFxMix=0.14 modSlotSource_0=8 modSlotDest_0=9 modSlotAmount_0=0.25 modSlotSource_1=7 modSlotDest_1=8 "
          "modSlotAmount_1=0.25 masterVolume=1" },
        { "Bass", "Deep Phase", "Phase modulation between two sines: solid and round. Mod wheel adds growl",
          "voiceMode=0 crossModMode=1 osc1Waveform=0 osc2Waveform=0 osc2Coarse=0 crossMod1to2=0.06 crossMod2to1=0.02 osc1Level=0.65 osc2Level=0.5 "
          "subOscWaveform=0 subOscOctave=0 subOscLevel=0.5 filterModel=5 filterCutoff=900 filterResonance=0.1 filterEnvAmt=0.25 filterKeyTrack=0.5 "
          "ampAttack=0.002 ampDecay=0.5 ampSustain=0.75 ampRelease=0.15 filterAttack=0.002 filterDecay=0.3 filterSustain=0.2 filterRelease=0.2 modAttack=0.001 "
          "modDecay=0.25 modSustain=0.1 modRelease=0.2 stereoWidth=0.2 vcaSaturation=0.4 modSlotSource_0=5 modSlotDest_0=3 modSlotAmount_0=0.12 modSlotSource_1=8 "
          "modSlotDest_1=3 modSlotAmount_1=0.2 masterVolume=0.511" },
        { "Bass", "Growler", "Screamer filter moved by a synced LFO. Mod wheel changes how far",
          "voiceMode=0 osc1Waveform=2 osc2Waveform=3 osc2Coarse=-12 osc1Level=0.6 osc2Level=0.55 crossModMode=2 crossMod1to2=0.05 subOscWaveform=0 subOscOctave=1 "
          "subOscLevel=0.45 filterModel=8 filterType=1 filterCutoff=260 filterResonance=0.72 filterDrive=0.7 filterEnvAmt=0.2 filterKeyTrack=0.4 ampAttack=0.003 "
          "ampDecay=0.3 ampSustain=0.9 ampRelease=0.15 lfo1Shape=1 lfo1Sync=1 lfo1SyncRate=5 modSlotSource_0=1 modSlotDest_0=8 modSlotAmount_0=0.28 "
          "modSlotSource_1=8 modSlotDest_1=8 modSlotAmount_1=0.3 modSlotSource_2=1 modSlotDest_2=3 modSlotAmount_2=0.05 stereoWidth=0.3 vcaSaturation=0.5 "
          "reverbFxType=1 reverbFxDecay=0.5 reverbFxDamping=0.5 reverbFxTone=0.5 reverbFxMix=0.06 masterVolume=0.465" },
        { "Bass", "Square Root", "Two squares and a sub at unison, clean cascade filter",
          "voiceMode=0 osc1Waveform=3 osc2Waveform=3 osc2Fine=7 osc1Level=0.5 osc2Level=0.5 subOscWaveform=0 subOscOctave=2 subOscLevel=0.5 filterModel=7 "
          "filterCutoff=380 filterResonance=0.3 filterEnvAmt=0.4 filterKeyTrack=0.4 ampAttack=0.002 ampDecay=0.35 ampSustain=0.6 ampRelease=0.1 "
          "filterAttack=0.002 filterDecay=0.22 filterSustain=0.1 filterRelease=0.12 stereoWidth=0.35 vcaSaturation=0.2 modSlotSource_0=8 modSlotDest_0=8 "
          "modSlotAmount_0=0.4 modSlotSource_1=7 modSlotDest_1=8 modSlotAmount_1=0.15 masterVolume=0.463" },
        { "Bass", "Slap FM", "A short FM knock on every note. Velocity makes it harder",
          "voiceMode=0 crossModMode=0 osc1Waveform=0 osc2Waveform=0 osc1Coarse=12 osc1Level=0.18 osc2Level=0.75 crossMod1to2=0.02 subOscWaveform=1 subOscOctave=0 "
          "subOscLevel=0.4 filterModel=0 filterCutoff=2400 filterResonance=0.15 filterEnvAmt=0.2 filterKeyTrack=0.5 ampAttack=0.001 ampDecay=0.6 ampSustain=0.4 "
          "ampRelease=0.1 filterAttack=0.001 filterDecay=0.15 filterSustain=0.1 filterRelease=0.1 modAttack=0.001 modDecay=0.07 modSustain=0 modRelease=0.05 "
          "modSlotSource_0=5 modSlotDest_0=3 modSlotAmount_0=0.22 modSlotSource_1=7 modSlotDest_1=3 modSlotAmount_1=0.06 modSlotSource_2=8 modSlotDest_2=3 "
          "modSlotAmount_2=0.15 stereoWidth=0.15 vcaSaturation=0.35 modFxType=0 modFxRate=0.6 modFxDepth=0.4 modFxFeedback=0.1 modFxMix=0.12 masterVolume=0.997" },
        { "Bass", "Comb Pluck Bass", "The comb filter as a string. The cutoff is its tuning",
          "voiceMode=0 osc1Waveform=3 osc2Waveform=2 osc1Level=0.5 osc2Level=0.5 osc2Fine=4 filterModel=3 filterCutoff=261.6 filterResonance=0.86 "
          "filterKeyTrack=0.5 ampAttack=0.001 ampDecay=0.7 ampSustain=0.25 ampRelease=0.2 subOscWaveform=0 subOscOctave=0 subOscLevel=0.55 stereoWidth=0.2 "
          "vcaSaturation=0.3 modSlotSource_0=8 modSlotDest_0=9 modSlotAmount_0=-0.3 reverbFxType=1 reverbFxDecay=0.6 reverbFxDamping=0.5 reverbFxTone=0.5 "
          "reverbFxMix=0.07 masterVolume=0.761" },
        { "Lead", "Whistling Cascade", "No oscillators at all: the filter whistles, in tune, and you play it",
          "voiceMode=0 osc1Level=0 osc2Level=0 subOscLevel=0 filterModel=7 filterType=1 filterCutoff=523.3 filterResonance=0.97 filterKeyTrack=0.5 ampAttack=0.04 "
          "ampDecay=0.3 ampSustain=1 ampRelease=0.25 lfo1Shape=0 lfo1Rate=5.4 modSlotSource_0=8 modSlotDest_0=22 modSlotAmount_0=0.3 modSlotSource_1=1 "
          "modSlotDest_1=8 modSlotAmount_1=0.004 osc1Glide=0.08 osc2Glide=0.08 stereoWidth=0 vcaSaturation=0.1 delayFxType=0 delayFxSync=1 delayFxSyncRate=6 "
          "delayFxFeedback=0.4 delayFxTone=0.5 delayFxMix=0.22 reverbFxType=2 reverbFxDecay=2.8 reverbFxDamping=0.4 reverbFxTone=0.6 reverbFxMix=0.2 "
          "masterVolume=0.288" },
        { "Lead", "Hard Screamer", "Two saws into the rough filter. Mod wheel adds cross modulation",
          "voiceMode=0 osc1Waveform=2 osc2Waveform=2 osc2Coarse=7 osc2Fine=5 osc1Level=0.6 osc2Level=0.45 crossModMode=0 filterModel=8 filterCutoff=900 "
          "filterResonance=0.7 filterDrive=0.65 filterEnvAmt=0.4 filterKeyTrack=0.5 ampAttack=0.003 ampDecay=0.3 ampSustain=0.85 ampRelease=0.15 "
          "filterAttack=0.004 filterDecay=0.4 filterSustain=0.4 filterRelease=0.2 osc1Glide=0.05 osc2Glide=0.07 lfo1Shape=0 lfo1Rate=5.5 modSlotSource_0=8 "
          "modSlotDest_0=4 modSlotAmount_0=0.12 modSlotSource_1=8 modSlotDest_1=8 modSlotAmount_1=0.2 vcaSaturation=0.5 stereoWidth=0.4 delayFxType=3 "
          "delayFxSync=1 delayFxSyncRate=5 delayFxFeedback=0.35 delayFxTone=0.6 delayFxMix=0.16 reverbFxType=0 reverbFxDecay=1.2 reverbFxDamping=0.4 "
          "reverbFxTone=0.6 reverbFxMix=0.1 masterVolume=0.6" },
        { "Lead", "Sync-ish Zero", "Through-zero FM sweeps like a hard sync lead",
          "voiceMode=0 crossModMode=2 osc1Waveform=2 osc2Waveform=0 osc2Coarse=12 osc1Level=0.7 osc2Level=0.2 crossMod2to1=0.1 filterModel=1 filterCutoff=3200 "
          "filterResonance=0.25 filterEnvAmt=0.25 filterKeyTrack=0.5 ampAttack=0.002 ampDecay=0.4 ampSustain=0.8 ampRelease=0.18 modAttack=0.002 modDecay=0.7 "
          "modSustain=0.15 modRelease=0.3 modSlotSource_0=5 modSlotDest_0=4 modSlotAmount_0=0.25 modSlotSource_1=8 modSlotDest_1=4 modSlotAmount_1=0.2 "
          "osc1Glide=0.04 osc2Glide=0.04 vcaSaturation=0.3 stereoWidth=0.3 delayFxType=0 delayFxSync=1 delayFxSyncRate=5 delayFxFeedback=0.3 delayFxTone=0.5 "
          "delayFxMix=0.15 masterVolume=1" },
        { "Lead", "Glass Flute", "Soft triangle, breathing filter. Aftertouch or the wheel for vibrato",
          "voiceMode=0 osc1Waveform=1 osc2Waveform=0 osc2Coarse=12 osc1Level=0.7 osc2Level=0.2 crossMod1to2=0 filterModel=5 filterCutoff=1500 filterResonance=0.3 "
          "filterEnvAmt=0.15 filterKeyTrack=0.5 ampAttack=0.06 ampDecay=0.3 ampSustain=0.85 ampRelease=0.3 filterAttack=0.08 filterDecay=0.4 filterSustain=0.5 "
          "filterRelease=0.3 lfo1Shape=0 lfo1Rate=5.2 modSlotSource_0=1 modSlotDest_0=8 modSlotAmount_0=0.03 modSlotSource_1=1 modSlotDest_1=1 "
          "modSlotAmount_1=0.004 modSlotSource_2=1 modSlotDest_2=2 modSlotAmount_2=0.004 osc1Glide=0.06 osc2Glide=0.09 modSlotSource_3=8 modSlotDest_3=8 "
          "modSlotAmount_3=0.25 stereoWidth=0.35 delayFxType=0 delayFxSync=1 delayFxSyncRate=8 delayFxFeedback=0.35 delayFxTone=0.5 delayFxMix=0.16 "
          "reverbFxType=2 reverbFxDecay=3.2 reverbFxDamping=0.35 reverbFxTone=0.6 reverbFxMix=0.24 masterVolume=1" },
        { "Lead", "Wide Unison", "Eight stacked voices. Mod wheel closes the filter",
          "voiceMode=1 voiceCrossMod=0.012 osc1Waveform=2 osc2Waveform=2 osc2Coarse=-12 osc1Level=0.55 osc2Level=0.45 filterModel=1 filterCutoff=5200 "
          "filterResonance=0.12 filterEnvAmt=0.2 filterKeyTrack=0.4 ampAttack=0.004 ampDecay=0.4 ampSustain=0.85 ampRelease=0.25 stereoWidth=0.8 "
          "vcaSaturation=0.3 modSlotSource_0=8 modSlotDest_0=8 modSlotAmount_0=-0.4 modFxType=3 modFxRate=0.8 modFxDepth=0.5 modFxFeedback=0.2 modFxMix=0.25 "
          "reverbFxType=2 reverbFxDecay=2.2 reverbFxDamping=0.4 reverbFxTone=0.6 reverbFxMix=0.16 masterVolume=1" },
        { "Lead", "Table Slider", "A drawn wave scanned by the mod envelope. The wheel sets where it starts",
          "voiceMode=0 osc1Drawn=1 osc1WavePos=0.05 osc2Waveform=3 osc2Coarse=-12 osc1Level=0.7 osc2Level=0.25 filterModel=5 filterCutoff=2800 "
          "filterResonance=0.25 filterEnvAmt=0.2 filterKeyTrack=0.5 ampAttack=0.003 ampDecay=0.4 ampSustain=0.85 ampRelease=0.18 modAttack=0.002 modDecay=0.6 "
          "modSustain=0.2 modRelease=0.3 modSlotSource_0=5 modSlotDest_0=30 modSlotAmount_0=0.8 modSlotSource_1=8 modSlotDest_1=30 modSlotAmount_1=0.4 "
          "modSlotSource_2=7 modSlotDest_2=8 modSlotAmount_2=0.15 osc1Glide=0.04 osc2Glide=0.04 vcaSaturation=0.3 stereoWidth=0.35 delayFxType=3 delayFxSync=1 "
          "delayFxSyncRate=6 delayFxFeedback=0.35 delayFxTone=0.6 delayFxMix=0.16 reverbFxType=0 reverbFxDecay=1.6 reverbFxDamping=0.35 reverbFxTone=0.6 "
          "reverbFxMix=0.12 masterVolume=1" },
        { "Lead", "Diode Talker", "A talking lead: diode band-pass moved by the envelope and the wheel",
          "voiceMode=0 osc1Waveform=3 osc2Waveform=2 osc2Fine=8 osc1Level=0.6 osc2Level=0.4 filterModel=6 filterType=2 filterCutoff=420 filterResonance=0.76 "
          "filterDrive=0.5 filterEnvAmt=0.45 filterKeyTrack=0.5 ampAttack=0.004 ampDecay=0.3 ampSustain=0.9 ampRelease=0.15 filterAttack=0.05 filterDecay=0.35 "
          "filterSustain=0.3 filterRelease=0.2 osc1Glide=0.05 osc2Glide=0.05 modSlotSource_0=8 modSlotDest_0=8 modSlotAmount_0=0.4 modSlotSource_1=7 "
          "modSlotDest_1=8 modSlotAmount_1=0.15 vcaSaturation=0.45 stereoWidth=0.25 delayFxType=1 delayFxSync=1 delayFxSyncRate=6 delayFxFeedback=0.35 "
          "delayFxTone=0.5 delayFxMix=0.17 masterVolume=0.477" },
        { "Pad", "Sympathetic Choir", "Every note bends the others through the filter. Play chords",
          "voiceMode=4 voiceCrossMod=0.16 osc1Waveform=1 osc2Waveform=2 osc2Coarse=12 osc1Fine=-5 osc2Fine=5 osc1Level=0.6 osc2Level=0.25 filterModel=5 "
          "filterCutoff=650 filterResonance=0.3 filterEnvAmt=0.3 filterKeyTrack=0.4 ampAttack=0.7 ampDecay=1 ampSustain=0.85 ampRelease=1.8 filterAttack=1.1 "
          "filterDecay=1.5 filterSustain=0.6 filterRelease=1.8 lfo1Shape=0 lfo1Rate=0.13 modSlotSource_0=1 modSlotDest_0=8 modSlotAmount_0=0.12 modSlotSource_1=8 "
          "modSlotDest_1=14 modSlotAmount_1=0.35 stereoWidth=0.9 modFxType=3 modFxRate=0.35 modFxDepth=0.6 modFxFeedback=0.1 modFxMix=0.35 reverbFxType=2 "
          "reverbFxDecay=5 reverbFxDamping=0.35 reverbFxTone=0.6 reverbFxMix=0.3 masterVolume=0.797" },
        { "Pad", "Slow Glacier", "Four voices to a note, drifting very slowly",
          "voiceMode=2 unisonVoices=4 unisonDetune=14 unisonWidth=0.95 osc1Waveform=2 osc2Waveform=2 osc2Coarse=-12 osc1Level=0.5 osc2Level=0.4 filterModel=7 "
          "filterCutoff=700 filterResonance=0.2 filterEnvAmt=0.25 filterKeyTrack=0.3 ampAttack=1.6 ampDecay=1.5 ampSustain=0.9 ampRelease=3 filterAttack=2.4 "
          "filterDecay=2 filterSustain=0.6 filterRelease=3 lfo1Shape=0 lfo1Rate=0.07 lfo2Shape=1 lfo2Rate=0.11 modSlotSource_0=1 modSlotDest_0=8 "
          "modSlotAmount_0=0.16 modSlotSource_1=2 modSlotDest_1=11 modSlotAmount_1=0.2 modSlotSource_2=8 modSlotDest_2=8 modSlotAmount_2=0.3 stereoWidth=0.9 "
          "reverbFxType=2 reverbFxDecay=7 reverbFxDamping=0.3 reverbFxTone=0.6 reverbFxMix=0.35 masterVolume=0.381" },
        { "Pad", "Vowel Clouds", "The vowel filter wanders from U to I",
          "voiceMode=2 unisonVoices=2 unisonDetune=10 unisonWidth=0.8 osc1Waveform=2 osc2Waveform=3 osc2Fine=-6 osc1Level=0.5 osc2Level=0.3 filterModel=4 "
          "filterCutoff=700 filterResonance=0.6 filterKeyTrack=0 ampAttack=0.8 ampDecay=1 ampSustain=0.85 ampRelease=2.2 lfo1Shape=0 lfo1Rate=0.09 "
          "modSlotSource_0=1 modSlotDest_0=8 modSlotAmount_0=0.35 modSlotSource_1=6 modSlotDest_1=8 modSlotAmount_1=0.12 modSlotSource_2=8 modSlotDest_2=8 "
          "modSlotAmount_2=0.4 stereoWidth=0.85 modFxType=3 modFxRate=0.4 modFxDepth=0.6 modFxFeedback=0.1 modFxMix=0.4 reverbFxType=2 reverbFxDecay=5.5 "
          "reverbFxDamping=0.35 reverbFxTone=0.65 reverbFxMix=0.32 masterVolume=0.901" },
        { "Pad", "Notched Dawn", "A deep notch drifts through a bright chord",
          "voiceMode=2 osc1Waveform=2 osc2Waveform=2 osc1Fine=-8 osc2Fine=8 osc1Level=0.5 osc2Level=0.5 subOscWaveform=1 subOscOctave=2 subOscLevel=0.25 "
          "filterModel=2 filterCutoff=1200 filterResonance=0.75 filterKeyTrack=0.3 ampAttack=0.9 ampDecay=1 ampSustain=0.9 ampRelease=2 lfo1Shape=1 lfo1Rate=0.17 "
          "modSlotSource_0=1 modSlotDest_0=8 modSlotAmount_0=0.3 modSlotSource_1=8 modSlotDest_1=8 modSlotAmount_1=0.35 stereoWidth=0.9 modFxType=2 "
          "modFxRate=0.18 modFxDepth=0.6 modFxFeedback=0.4 modFxMix=0.3 reverbFxType=0 reverbFxDecay=4 reverbFxDamping=0.35 reverbFxTone=0.7 reverbFxMix=0.26 "
          "masterVolume=0.532" },
        { "Pad", "Root Tide", "The lowest note plays the others. Change the bass to change the chord",
          "voiceMode=5 voiceCrossMod=0.06 osc1Waveform=0 osc2Waveform=1 osc2Coarse=12 osc2Fine=4 osc1Level=0.6 osc2Level=0.35 filterModel=5 filterCutoff=1400 "
          "filterResonance=0.2 filterEnvAmt=0.2 filterKeyTrack=0.4 ampAttack=0.6 ampDecay=1 ampSustain=0.85 ampRelease=1.6 filterAttack=1 filterDecay=1 "
          "filterSustain=0.6 filterRelease=1.5 modSlotSource_0=8 modSlotDest_0=14 modSlotAmount_0=0.2 lfo1Shape=0 lfo1Rate=0.2 modSlotSource_1=1 modSlotDest_1=11 "
          "modSlotAmount_1=0.15 stereoWidth=0.85 modFxType=0 modFxRate=0.5 modFxDepth=0.5 modFxFeedback=0.1 modFxMix=0.25 reverbFxType=2 reverbFxDecay=4.5 "
          "reverbFxDamping=0.35 reverbFxTone=0.6 reverbFxMix=0.28 masterVolume=0.677" },
        { "Pad", "Octave Halo", "The sub oscillator plays two octaves up, like a faint organ",
          "voiceMode=2 osc1Waveform=1 osc2Waveform=2 osc2Fine=6 osc1Level=0.55 osc2Level=0.3 subOscWaveform=0 subOscOctave=4 subOscLevel=0.22 filterModel=1 "
          "filterCutoff=1500 filterResonance=0.15 filterEnvAmt=0.2 filterKeyTrack=0.5 ampAttack=0.5 ampDecay=1 ampSustain=0.85 ampRelease=1.5 lfo1Shape=0 "
          "lfo1Rate=0.25 modSlotSource_0=1 modSlotDest_0=7 modSlotAmount_0=0.12 modSlotSource_1=8 modSlotDest_1=7 modSlotAmount_1=0.4 stereoWidth=0.8 modFxType=3 "
          "modFxRate=0.5 modFxDepth=0.5 modFxFeedback=0.1 modFxMix=0.35 reverbFxType=2 reverbFxDecay=4 reverbFxDamping=0.35 reverbFxTone=0.65 reverbFxMix=0.28 "
          "masterVolume=0.618" },
        { "Pad", "Morphing Tables", "Two drawn waves morph against each other. The wheel pushes them further",
          "voiceMode=2 unisonVoices=2 unisonDetune=9 unisonWidth=0.8 osc1Drawn=1 osc1WavePos=0.2 osc2Drawn=1 osc2WavePos=0.7 osc1Fine=-4 osc2Fine=5 osc1Level=0.5 "
          "osc2Level=0.45 filterModel=1 filterCutoff=2600 filterResonance=0.15 filterKeyTrack=0.4 ampAttack=0.6 ampDecay=1 ampSustain=0.85 ampRelease=1.8 "
          "lfo1Shape=0 lfo1Rate=0.12 lfo2Shape=1 lfo2Rate=0.08 modSlotSource_0=1 modSlotDest_0=30 modSlotAmount_0=0.4 modSlotSource_1=2 modSlotDest_1=31 "
          "modSlotAmount_1=0.35 modSlotSource_2=8 modSlotDest_2=30 modSlotAmount_2=0.5 stereoWidth=0.9 modFxType=3 modFxRate=0.4 modFxDepth=0.5 modFxFeedback=0.1 "
          "modFxMix=0.3 reverbFxType=2 reverbFxDecay=4.5 reverbFxDamping=0.35 reverbFxTone=0.65 reverbFxMix=0.28 masterVolume=0.667" },
        { "Pad", "Dark Engine", "Low, dense and slightly alarming. The wheel lets the filter whistle",
          "voiceMode=3 voiceCrossMod=0.05 crossModMode=2 osc1Waveform=2 osc2Waveform=3 osc2Coarse=-12 osc1Level=0.5 osc2Level=0.4 subOscWaveform=0 subOscOctave=0 "
          "subOscLevel=0.35 filterModel=6 filterCutoff=300 filterResonance=0.55 filterEnvAmt=0.25 filterKeyTrack=0.3 ampAttack=1.2 ampDecay=1 ampSustain=0.9 "
          "ampRelease=2.4 filterAttack=2 filterDecay=2 filterSustain=0.5 filterRelease=2 lfo1Shape=0 lfo1Rate=0.1 modSlotSource_0=1 modSlotDest_0=8 "
          "modSlotAmount_0=0.15 modSlotSource_1=8 modSlotDest_1=9 modSlotAmount_1=0.5 stereoWidth=0.8 reverbFxType=1 reverbFxDecay=2.5 reverbFxDamping=0.5 "
          "reverbFxTone=0.4 reverbFxMix=0.22 masterVolume=0.711" },
        { "Keys", "Tine Piano", "Phase modulated tines. Play harder for more bark",
          "voiceMode=2 crossModMode=1 osc1Waveform=0 osc1Coarse=24 osc2Waveform=0 osc1Level=0.05 osc2Level=0.75 crossMod1to2=0.012 filterModel=0 "
          "filterCutoff=6000 filterResonance=0.05 filterKeyTrack=0.4 ampAttack=0.001 ampDecay=1.8 ampSustain=0.12 ampRelease=0.35 modAttack=0.001 modDecay=0.35 "
          "modSustain=0 modRelease=0.2 modSlotSource_0=5 modSlotDest_0=3 modSlotAmount_0=0.03 modSlotSource_1=7 modSlotDest_1=3 modSlotAmount_1=0.035 "
          "modSlotCurve_1=1 lfo1Shape=0 lfo1Rate=4.6 modSlotSource_2=1 modSlotDest_2=11 modSlotAmount_2=0.18 modSlotSource_3=8 modSlotDest_3=18 "
          "modSlotAmount_3=0.4 stereoWidth=0.3 modFxType=0 modFxRate=0.7 modFxDepth=0.45 modFxFeedback=0.05 modFxMix=0.25 reverbFxType=0 reverbFxDecay=1.4 "
          "reverbFxDamping=0.4 reverbFxTone=0.6 reverbFxMix=0.12 masterVolume=0.626" },
        { "Keys", "Clav Comb", "A comb filter gives the strings, velocity the brightness",
          "voiceMode=2 osc1Waveform=3 osc2Waveform=2 osc1Level=0.45 osc2Level=0.4 filterModel=3 filterType=3 filterCutoff=523.3 filterResonance=0.7 "
          "filterKeyTrack=0.5 ampAttack=0.001 ampDecay=0.45 ampSustain=0.12 ampRelease=0.08 modSlotSource_0=7 modSlotDest_0=10 modSlotAmount_0=0.12 "
          "modSlotSource_1=8 modSlotDest_1=9 modSlotAmount_1=0.25 stereoWidth=0.35 vcaSaturation=0.35 modFxType=2 modFxRate=0.5 modFxDepth=0.6 modFxFeedback=0.45 "
          "modFxMix=0.3 reverbFxType=1 reverbFxDecay=0.7 reverbFxDamping=0.5 reverbFxTone=0.6 reverbFxMix=0.08 masterVolume=0.63" },
        { "Keys", "Pipe Dream", "A small organ: unison, octave and two octaves",
          "voiceMode=2 osc1Waveform=0 osc2Waveform=0 osc2Coarse=12 osc1Level=0.6 osc2Level=0.35 subOscWaveform=0 subOscOctave=4 subOscLevel=0.25 "
          "crossMod2to1=0.015 filterModel=0 filterCutoff=7000 filterResonance=0 filterKeyTrack=0.2 ampAttack=0.012 ampDecay=0.1 ampSustain=1 ampRelease=0.09 "
          "lfo1Shape=0 lfo1Rate=6.2 modSlotSource_0=8 modSlotDest_0=16 modSlotAmount_0=0.4 modSlotSource_1=1 modSlotDest_1=11 modSlotAmount_1=0.1 stereoWidth=0.5 "
          "modFxType=3 modFxRate=6.4 modFxDepth=0.35 modFxFeedback=0.1 modFxMix=0.35 reverbFxType=2 reverbFxDecay=2.6 reverbFxDamping=0.4 reverbFxTone=0.6 "
          "reverbFxMix=0.2 masterVolume=0.529" },
        { "Keys", "Electric Harpsi", "Bright plucked saws, an octave apart",
          "voiceMode=2 osc1Waveform=2 osc2Waveform=3 osc1Coarse=12 osc1Level=0.45 osc2Level=0.4 filterModel=7 filterType=3 filterCutoff=350 filterResonance=0.3 "
          "filterKeyTrack=0.5 ampAttack=0.001 ampDecay=0.9 ampSustain=0.05 ampRelease=0.15 modAttack=0.001 modDecay=0.1 modSustain=0 modRelease=0.1 "
          "modSlotSource_0=5 modSlotDest_0=3 modSlotAmount_0=0.1 modSlotSource_1=7 modSlotDest_1=10 modSlotAmount_1=0.1 modSlotSource_2=8 modSlotDest_2=8 "
          "modSlotAmount_2=0.3 stereoWidth=0.5 modFxType=0 modFxRate=0.9 modFxDepth=0.4 modFxFeedback=0.1 modFxMix=0.2 reverbFxType=1 reverbFxDecay=1.1 "
          "reverbFxDamping=0.4 reverbFxTone=0.7 reverbFxMix=0.14 masterVolume=0.549" },
        { "Keys", "Felt Hammer", "Soft, muffled and close. Velocity opens it",
          "voiceMode=2 osc1Waveform=1 osc2Waveform=0 osc2Coarse=12 osc1Level=0.7 osc2Level=0.18 subOscWaveform=0 subOscOctave=0 subOscLevel=0.2 filterModel=5 "
          "filterCutoff=420 filterResonance=0.1 filterEnvAmt=0.3 filterKeyTrack=0.4 ampAttack=0.004 ampDecay=1.4 ampSustain=0 ampRelease=0.4 filterAttack=0.002 "
          "filterDecay=0.3 filterSustain=0.05 filterRelease=0.3 modSlotSource_0=7 modSlotDest_0=8 modSlotAmount_0=0.3 modSlotSource_1=8 modSlotDest_1=8 "
          "modSlotAmount_1=0.3 stereoWidth=0.4 vcaSaturation=0.25 reverbFxType=1 reverbFxDecay=1.3 reverbFxDamping=0.55 reverbFxTone=0.4 reverbFxMix=0.18 "
          "masterVolume=0.59" },
        { "Keys", "Ring Toy", "A broken toy piano: ring modulation set by the note",
          "voiceMode=2 crossModMode=4 osc1Waveform=0 osc2Waveform=1 osc2Coarse=19 osc2Fine=11 osc1Level=0.6 osc2Level=0.25 crossMod1to2=0.25 crossMod2to1=0.2 "
          "filterModel=2 filterCutoff=2000 filterResonance=0.4 filterKeyTrack=0.5 ampAttack=0.001 ampDecay=0.7 ampSustain=0 ampRelease=0.3 modSlotSource_0=6 "
          "modSlotDest_0=2 modSlotAmount_0=0.02 modSlotSource_1=8 modSlotDest_1=4 modSlotAmount_1=0.4 stereoWidth=0.6 delayFxType=3 delayFxSync=1 "
          "delayFxSyncRate=5 delayFxFeedback=0.3 delayFxTone=0.6 delayFxMix=0.16 reverbFxType=1 reverbFxDecay=1.2 reverbFxDamping=0.4 reverbFxTone=0.7 "
          "reverbFxMix=0.16 masterVolume=1" },
        { "Pluck and bell", "Galactic Bells", "Bells from ring modulation, wide and long",
          "voiceMode=2 crossModMode=4 osc1Waveform=0 osc1Coarse=12 osc2Waveform=0 osc2Coarse=31 osc2Fine=-14 osc1Level=0.6 osc2Level=0.5 crossMod1to2=0.4 "
          "crossMod2to1=0.3 filterModel=7 filterType=3 filterCutoff=300 filterResonance=0.2 filterKeyTrack=0.5 ampAttack=0.001 ampDecay=2.6 ampSustain=0 "
          "ampRelease=2.4 modSlotSource_0=6 modSlotDest_0=11 modSlotAmount_0=0.35 modSlotSource_1=8 modSlotDest_1=4 modSlotAmount_1=0.3 stereoWidth=0.9 "
          "delayFxType=3 delayFxSync=1 delayFxSyncRate=6 delayFxFeedback=0.45 delayFxTone=0.6 delayFxMix=0.24 reverbFxType=2 reverbFxDecay=5 reverbFxDamping=0.25 "
          "reverbFxTone=0.75 reverbFxMix=0.32 masterVolume=0.352" },
        { "Pluck and bell", "Ping!", "The filter alone, struck by its envelope. The keys tune it",
          "voiceMode=2 osc1Level=0 osc2Level=0 subOscLevel=0 subOscWaveform=3 filterModel=7 filterType=2 filterCutoff=523.3 filterResonance=0.93 "
          "filterKeyTrack=0.5 ampAttack=0.001 ampDecay=0.5 ampSustain=0 ampRelease=0.4 modAttack=0.001 modDecay=0.02 modSustain=0 modRelease=0.02 "
          "modSlotSource_0=5 modSlotDest_0=8 modSlotAmount_0=0.35 modSlotSource_1=6 modSlotDest_1=11 modSlotAmount_1=0.4 modSlotSource_2=8 modSlotDest_2=8 "
          "modSlotAmount_2=0.2 stereoWidth=0.5 delayFxType=3 delayFxSync=1 delayFxSyncRate=3 delayFxFeedback=0.5 delayFxTone=0.6 delayFxMix=0.28 reverbFxType=0 "
          "reverbFxDecay=2.5 reverbFxDamping=0.3 reverbFxTone=0.7 reverbFxMix=0.22 masterVolume=0.721" },
        { "Pluck and bell", "Karplus Garden", "Plucked comb strings in a bright room. Try chords",
          "voiceMode=2 osc1Waveform=2 osc2Waveform=3 osc1Level=0.4 osc2Level=0.3 filterModel=3 filterType=0 filterCutoff=261.6 filterResonance=0.93 "
          "filterKeyTrack=0.5 ampAttack=0.001 ampDecay=1.4 ampSustain=0 ampRelease=0.8 modSlotSource_0=6 modSlotDest_0=11 modSlotAmount_0=0.3 modSlotSource_1=7 "
          "modSlotDest_1=10 modSlotAmount_1=0.15 modSlotSource_2=8 modSlotDest_2=9 modSlotAmount_2=-0.25 stereoWidth=0.7 delayFxType=0 delayFxSync=1 "
          "delayFxSyncRate=5 delayFxFeedback=0.3 delayFxTone=0.6 delayFxMix=0.14 reverbFxType=0 reverbFxDecay=2.4 reverbFxDamping=0.3 reverbFxTone=0.7 "
          "reverbFxMix=0.22 masterVolume=0.344" },
        { "Pluck and bell", "Diode Marimba", "A short woody knock with a nasal edge",
          "voiceMode=2 osc1Waveform=0 osc2Waveform=0 osc2Coarse=24 osc1Level=1 osc2Level=0.3 subOscWaveform=1 subOscOctave=3 subOscLevel=0.35 vcaSaturation=0.7 "
          "filterDrive=0.4 filterModel=6 filterType=1 filterCutoff=900 filterResonance=0.6 filterEnvAmt=0.4 filterKeyTrack=0.5 ampAttack=0.001 ampDecay=0.35 "
          "ampSustain=0 ampRelease=0.25 filterAttack=0.001 filterDecay=0.08 filterSustain=0 filterRelease=0.08 modSlotSource_0=7 modSlotDest_0=8 "
          "modSlotAmount_0=0.2 modSlotSource_1=8 modSlotDest_1=9 modSlotAmount_1=0.3 stereoWidth=0.4 reverbFxType=1 reverbFxDecay=1.4 reverbFxDamping=0.4 "
          "reverbFxTone=0.6 reverbFxMix=0.18 masterVolume=0.905" },
        { "Pluck and bell", "Frozen Harp", "An arpeggio of thin glass, three octaves",
          "voiceMode=2 arpOn=1 arpMode=2 arpRate=2 arpOctaves=3 arpGate=0.4 osc1Waveform=1 osc2Waveform=0 osc2Coarse=19 osc1Level=0.5 osc2Level=0.25 "
          "crossModMode=1 crossMod2to1=0.03 filterModel=1 filterCutoff=2600 filterResonance=0.35 filterEnvAmt=0.2 filterKeyTrack=0.5 ampAttack=0.001 ampDecay=0.5 "
          "ampSustain=0 ampRelease=0.5 modSlotSource_0=6 modSlotDest_0=11 modSlotAmount_0=0.45 modSlotSource_1=8 modSlotDest_1=4 modSlotAmount_1=0.12 "
          "stereoWidth=0.7 delayFxType=3 delayFxSync=1 delayFxSyncRate=6 delayFxFeedback=0.5 delayFxTone=0.65 delayFxMix=0.28 reverbFxType=2 reverbFxDecay=4.5 "
          "reverbFxDamping=0.25 reverbFxTone=0.7 reverbFxMix=0.32 masterVolume=1" },
        { "Pluck and bell", "Zero Gravity Bell", "Through-zero FM, metallic at first and pure at the end",
          "voiceMode=2 crossModMode=2 osc1Waveform=0 osc2Waveform=0 osc1Coarse=17 osc2Coarse=0 osc1Fine=30 osc1Level=0.12 osc2Level=0.7 crossMod1to2=0.03 "
          "ampAttack=0.001 ampDecay=3 ampSustain=0 ampRelease=2.5 modAttack=0.001 modDecay=1 modSustain=0 modRelease=1 modSlotSource_0=5 modSlotDest_0=3 "
          "modSlotAmount_0=0.16 modSlotSource_1=7 modSlotDest_1=3 modSlotAmount_1=0.05 modSlotSource_2=8 modSlotDest_2=3 modSlotAmount_2=0.15 filterModel=0 "
          "filterCutoff=9000 filterResonance=0 stereoWidth=0.6 modSlotSource_3=6 modSlotDest_3=11 modSlotAmount_3=0.2 reverbFxType=2 reverbFxDecay=4.5 "
          "reverbFxDamping=0.3 reverbFxTone=0.7 reverbFxMix=0.3 masterVolume=0.444" },
        { "Brass and strings", "Lush Phase Brass", "Two phase modulated oscillators swell like a brass section",
          "voiceMode=2 crossModMode=1 osc1Waveform=2 osc2Waveform=2 osc1Fine=-5 osc2Fine=6 osc1Level=0.55 osc2Level=0.5 crossMod1to2=0.01 filterModel=5 "
          "filterCutoff=260 filterResonance=0.22 filterEnvAmt=0.55 filterKeyTrack=0.4 ampAttack=0.03 ampDecay=0.5 ampSustain=0.85 ampRelease=0.35 "
          "filterAttack=0.09 filterDecay=0.7 filterSustain=0.55 filterRelease=0.4 modSlotSource_0=7 modSlotDest_0=8 modSlotAmount_0=0.2 modSlotSource_1=8 "
          "modSlotDest_1=8 modSlotAmount_1=0.25 stereoWidth=0.75 vcaSaturation=0.3 modFxType=0 modFxRate=0.4 modFxDepth=0.5 modFxFeedback=0.1 modFxMix=0.28 "
          "reverbFxType=2 reverbFxDecay=2.4 reverbFxDamping=0.4 reverbFxTone=0.6 reverbFxMix=0.2 masterVolume=0.542" },
        { "Brass and strings", "Diode Horns", "A sharper, narrower section, for stabs",
          "voiceMode=2 unisonVoices=2 unisonDetune=9 unisonWidth=0.7 osc1Waveform=2 osc2Waveform=3 osc2Fine=4 osc1Level=0.6 osc2Level=0.35 filterModel=6 "
          "filterCutoff=380 filterResonance=0.35 filterDrive=0.4 filterEnvAmt=0.55 filterKeyTrack=0.4 ampAttack=0.006 ampDecay=0.4 ampSustain=0.7 ampRelease=0.18 "
          "filterAttack=0.03 filterDecay=0.3 filterSustain=0.35 filterRelease=0.2 modSlotSource_0=7 modSlotDest_0=8 modSlotAmount_0=0.2 modSlotSource_1=8 "
          "modSlotDest_1=8 modSlotAmount_1=0.3 stereoWidth=0.6 vcaSaturation=0.4 reverbFxType=1 reverbFxDecay=1.2 reverbFxDamping=0.4 reverbFxTone=0.6 "
          "reverbFxMix=0.15 masterVolume=0.482" },
        { "Brass and strings", "Coupled Strings", "Each string bows the next. Hold a chord and let go of one note",
          "voiceMode=3 voiceCrossMod=0.1 osc1Waveform=2 osc2Waveform=2 osc2Coarse=12 osc1Fine=-4 osc2Fine=5 osc1Level=0.55 osc2Level=0.25 filterModel=7 "
          "filterCutoff=1100 filterResonance=0.15 filterEnvAmt=0.2 filterKeyTrack=0.4 ampAttack=0.35 ampDecay=0.8 ampSustain=0.85 ampRelease=1.1 filterAttack=0.5 "
          "filterDecay=1 filterSustain=0.6 filterRelease=1 lfo1Shape=0 lfo1Rate=5.1 modSlotSource_0=1 modSlotDest_0=1 modSlotAmount_0=0.003 modSlotSource_1=8 "
          "modSlotDest_1=14 modSlotAmount_1=0.35 stereoWidth=0.85 modFxType=3 modFxRate=0.6 modFxDepth=0.5 modFxFeedback=0.1 modFxMix=0.35 reverbFxType=2 "
          "reverbFxDecay=3.4 reverbFxDamping=0.35 reverbFxTone=0.6 reverbFxMix=0.25 masterVolume=0.667" },
        { "Brass and strings", "Solo Bow", "One player. The wheel presses the bow harder",
          "voiceMode=0 osc1Waveform=2 osc2Waveform=1 osc2Fine=3 osc1Level=0.6 osc2Level=0.3 filterModel=5 filterType=2 filterCutoff=900 filterResonance=0.35 "
          "filterEnvAmt=0.2 filterKeyTrack=0.35 ampAttack=0.09 ampDecay=0.4 ampSustain=0.9 ampRelease=0.25 filterAttack=0.12 filterDecay=0.4 filterSustain=0.6 "
          "filterRelease=0.3 lfo1Shape=0 lfo1Rate=5.6 lfo2Shape=1 lfo2Rate=0.3 modSlotSource_0=1 modSlotDest_0=1 modSlotAmount_0=0.005 modSlotSource_1=1 "
          "modSlotDest_1=2 modSlotAmount_1=0.005 modSlotSource_2=8 modSlotDest_2=4 modSlotAmount_2=0.05 modSlotSource_3=8 modSlotDest_3=8 modSlotAmount_3=0.2 "
          "osc1Glide=0.06 osc2Glide=0.06 stereoWidth=0.3 vcaSaturation=0.4 reverbFxType=2 reverbFxDecay=2.4 reverbFxDamping=0.4 reverbFxTone=0.55 "
          "reverbFxMix=0.22 masterVolume=1" },
        { "Rhythm", "Acid Runner", "Diode arpeggio with an accent pattern",
          "voiceMode=0 arpOn=1 arpMode=0 arpRate=2 arpOctaves=2 arpGate=0.55 osc1Waveform=2 osc1Level=0.8 osc2Level=0 filterModel=6 filterCutoff=260 "
          "filterResonance=0.84 filterDrive=0.4 filterEnvAmt=0.45 filterKeyTrack=0.3 ampAttack=0.001 ampDecay=0.2 ampSustain=0.4 ampRelease=0.05 "
          "filterAttack=0.001 filterDecay=0.14 filterSustain=0 filterRelease=0.08 seqDest=8 seqAmount=0.4 seqRate=2 seqGlide=0 seqLength=8 seqStep_0=1 "
          "seqStep_3=0.6 seqStep_6=0.8 osc1Glide=0.02 vcaSaturation=0.45 stereoWidth=0.1 modSlotSource_0=8 modSlotDest_0=8 modSlotAmount_0=0.35 delayFxType=3 "
          "delayFxSync=1 delayFxSyncRate=6 delayFxFeedback=0.4 delayFxTone=0.55 delayFxMix=0.2 masterVolume=1" },
        { "Rhythm", "Gated Choir", "A held chord, chopped by the step modulator",
          "voiceMode=2 unisonVoices=2 unisonDetune=12 unisonWidth=0.9 osc1Waveform=2 osc2Waveform=2 osc2Coarse=12 osc1Level=0.45 osc2Level=0.25 filterModel=4 "
          "filterCutoff=900 filterResonance=0.55 ampAttack=0.01 ampDecay=0.5 ampSustain=0.9 ampRelease=0.3 masterVolume=0.4 seqDest=10 seqAmount=0.8 seqRate=2 "
          "seqGlide=0.08 seqLength=16 seqStep_0=1 seqStep_1=-1 seqStep_2=0.4 seqStep_3=-1 seqStep_4=0.8 seqStep_5=-1 seqStep_6=1 seqStep_7=0.3 seqStep_8=1 "
          "seqStep_9=-1 seqStep_10=0.5 seqStep_11=-1 seqStep_12=1 seqStep_13=0.6 seqStep_14=-1 seqStep_15=-1 modSlotSource_0=8 modSlotDest_0=8 "
          "modSlotAmount_0=0.4 stereoWidth=0.8 delayFxType=3 delayFxSync=1 delayFxSyncRate=6 delayFxFeedback=0.4 delayFxTone=0.6 delayFxMix=0.18 reverbFxType=2 "
          "reverbFxDecay=2.8 reverbFxDamping=0.35 reverbFxTone=0.6 reverbFxMix=0.2" },
        { "Rhythm", "Stepping Stones", "Steps play a tune on the pitch of oscillator 2",
          "voiceMode=2 osc1Waveform=1 osc2Waveform=3 osc1Level=0.45 osc2Level=0.35 seqDest=2 seqAmount=0.5 seqRate=5 seqGlide=0 seqLength=8 seqStep_1=0.58 "
          "seqStep_2=0.25 seqStep_3=1 seqStep_5=0.58 seqStep_6=-0.42 seqStep_7=0.25 filterModel=5 filterCutoff=1100 filterResonance=0.4 filterEnvAmt=0.3 "
          "filterKeyTrack=0.4 ampAttack=0.002 ampDecay=0.4 ampSustain=0.6 ampRelease=0.25 filterAttack=0.002 filterDecay=0.2 filterSustain=0.2 filterRelease=0.2 "
          "modSlotSource_0=8 modSlotDest_0=8 modSlotAmount_0=0.35 stereoWidth=0.8 delayFxType=3 delayFxSync=1 delayFxSyncRate=6 delayFxFeedback=0.4 "
          "delayFxTone=0.6 delayFxMix=0.2 reverbFxType=0 reverbFxDecay=1.8 reverbFxDamping=0.35 reverbFxTone=0.65 reverbFxMix=0.14 masterVolume=1" },
        { "Rhythm", "Random Machine", "Sample and hold on a whistling filter",
          "voiceMode=2 osc1Waveform=3 osc2Waveform=2 osc2Coarse=-12 osc1Level=0.35 osc2Level=0.35 filterModel=7 filterCutoff=700 filterResonance=0.86 "
          "filterKeyTrack=0.3 ampAttack=0.002 ampDecay=0.3 ampSustain=0.8 ampRelease=0.2 lfo1Shape=5 lfo1Sync=1 lfo1SyncRate=2 modSlotSource_0=1 modSlotDest_0=8 "
          "modSlotAmount_0=0.35 lfo2Shape=5 lfo2Sync=1 lfo2SyncRate=5 modSlotSource_1=2 modSlotDest_1=11 modSlotAmount_1=0.4 modSlotSource_2=8 modSlotDest_2=9 "
          "modSlotAmount_2=0.12 stereoWidth=0.6 delayFxType=3 delayFxSync=1 delayFxSyncRate=6 delayFxFeedback=0.45 delayFxTone=0.6 delayFxMix=0.22 reverbFxType=1 "
          "reverbFxDecay=1.4 reverbFxDamping=0.4 reverbFxTone=0.6 reverbFxMix=0.12 masterVolume=0.543" },
        { "Rhythm", "Pumping Saws", "Four-on-the-floor breathing, in time with the song",
          "voiceMode=2 unisonVoices=3 unisonDetune=16 unisonWidth=0.9 osc1Waveform=2 osc2Waveform=2 osc2Coarse=12 osc1Level=0.45 osc2Level=0.3 filterModel=1 "
          "filterCutoff=3800 filterResonance=0.12 filterKeyTrack=0.3 ampAttack=0.004 ampDecay=0.4 ampSustain=0.9 ampRelease=0.3 lfo1Shape=2 lfo1Sync=1 "
          "lfo1SyncRate=8 masterVolume=0.5 modSlotSource_0=1 modSlotDest_0=10 modSlotAmount_0=0.46 modSlotSource_1=1 modSlotDest_1=8 modSlotAmount_1=0.14 "
          "modSlotSource_2=8 modSlotDest_2=8 modSlotAmount_2=-0.35 stereoWidth=0.9 reverbFxType=2 reverbFxDecay=2.4 reverbFxDamping=0.4 reverbFxTone=0.6 "
          "reverbFxMix=0.18" },
        { "Rhythm", "Chord Stabber", "One chord per beat: the arpeggiator plays all keys at once",
          "voiceMode=2 arpOn=1 arpMode=5 arpRate=6 arpOctaves=1 arpGate=0.35 osc1Waveform=2 osc2Waveform=3 osc1Fine=-7 osc2Fine=7 osc1Level=0.5 osc2Level=0.4 "
          "filterModel=8 filterType=0 filterCutoff=700 filterResonance=0.45 filterDrive=0.4 filterEnvAmt=0.45 filterKeyTrack=0.3 ampAttack=0.001 ampDecay=0.3 "
          "ampSustain=0.2 ampRelease=0.12 filterAttack=0.001 filterDecay=0.16 filterSustain=0.05 filterRelease=0.1 modSlotSource_0=8 modSlotDest_0=8 "
          "modSlotAmount_0=0.35 stereoWidth=0.8 vcaSaturation=0.3 delayFxType=0 delayFxSync=1 delayFxSyncRate=6 delayFxFeedback=0.45 delayFxTone=0.5 "
          "delayFxMix=0.25 reverbFxType=0 reverbFxDecay=1.6 reverbFxDamping=0.35 reverbFxTone=0.6 reverbFxMix=0.16 masterVolume=0.657" },
        { "Texture and effect", "Alien Parliament", "Chaotic coupling: every chord argues",
          "voiceMode=6 voiceCrossMod=0.22 crossModMode=4 osc1Waveform=1 osc2Waveform=0 osc2Coarse=5 osc2Fine=22 osc1Level=0.55 osc2Level=0.45 crossMod2to1=0.1 "
          "filterModel=8 filterType=2 filterCutoff=800 filterResonance=0.6 filterKeyTrack=0.4 filterEnvAmt=0.3 ampAttack=0.05 ampDecay=1 ampSustain=0.7 "
          "ampRelease=1.4 filterAttack=0.3 filterDecay=1 filterSustain=0.4 filterRelease=1 lfo1Shape=5 lfo1Rate=3.1 modSlotSource_0=1 modSlotDest_0=2 "
          "modSlotAmount_0=0.08 modSlotSource_1=8 modSlotDest_1=14 modSlotAmount_1=0.45 stereoWidth=0.9 delayFxType=1 delayFxTime=0.31 delayFxFeedback=0.5 "
          "delayFxTone=0.45 delayFxMix=0.25 reverbFxType=2 reverbFxDecay=3.8 reverbFxDamping=0.35 reverbFxTone=0.6 reverbFxMix=0.24 masterVolume=1" },
        { "Texture and effect", "Sick Robot II", "An audio-rate LFO on a nasal diode filter",
          "voiceMode=0 crossModMode=2 osc1Waveform=1 osc2Waveform=1 osc2Coarse=-5 osc1Level=0.55 osc2Level=0.55 crossMod1to2=0.2 crossMod2to1=0.06 "
          "subOscWaveform=0 subOscOctave=0 subOscLevel=0.4 filterModel=6 filterCutoff=300 filterResonance=0.75 filterEnvAmt=0.5 filterKeyTrack=0.3 "
          "ampAttack=0.002 ampDecay=0.3 ampSustain=0.8 ampRelease=0.2 filterAttack=0.002 filterDecay=0.3 filterSustain=0.5 filterRelease=0.3 lfo1Shape=0 "
          "lfo1Rate=320 modSlotSource_0=1 modSlotDest_0=8 modSlotAmount_0=0.3 modSlotSource_1=11 modSlotDest_1=12 modSlotAmount_1=0.3 modSlotSource_2=8 "
          "modSlotDest_2=12 modSlotAmount_2=0.4 vcaSaturation=0.3 stereoWidth=0.6 reverbFxType=1 reverbFxDecay=0.6 reverbFxDamping=0.6 reverbFxTone=0.5 "
          "reverbFxMix=0.13 masterVolume=1" },
        { "Texture and effect", "Radio Between Stations", "Two whistles beat against each other in the noise of FM",
          "voiceMode=2 crossModMode=0 osc1Waveform=0 osc1Coarse=31 osc2Waveform=0 osc2Coarse=36 osc2Fine=40 osc1Level=0.2 osc2Level=0.15 crossMod1to2=0.5 "
          "crossMod2to1=0.45 filterModel=7 filterType=2 filterCutoff=1500 filterResonance=0.94 filterKeyTrack=0.2 ampAttack=0.3 ampDecay=1 ampSustain=0.8 "
          "ampRelease=1.2 lfo1Shape=5 lfo1Rate=7.3 lfo2Shape=1 lfo2Rate=0.16 modSlotSource_0=1 modSlotDest_0=8 modSlotAmount_0=0.05 modSlotSource_1=2 "
          "modSlotDest_1=8 modSlotAmount_1=0.3 modSlotSource_2=8 modSlotDest_2=8 modSlotAmount_2=0.4 stereoWidth=0.9 delayFxType=0 delayFxTime=0.42 "
          "delayFxFeedback=0.55 delayFxTone=0.4 delayFxMix=0.25 reverbFxType=1 reverbFxDecay=2 reverbFxDamping=0.5 reverbFxTone=0.4 reverbFxMix=0.2 "
          "masterVolume=0.307" },
        { "Texture and effect", "Falling Apart", "Pitch, filter and pan drop away while you hold the key",
          "voiceMode=2 osc1Waveform=2 osc2Waveform=3 osc2Fine=13 osc1Level=0.5 osc2Level=0.4 crossModMode=3 crossMod1to2=0.2 filterModel=5 filterCutoff=5000 "
          "filterResonance=0.7 filterKeyTrack=0.3 ampAttack=0.004 ampDecay=2.5 ampSustain=0.4 ampRelease=1.5 modAttack=0.001 modDecay=4 modSustain=1 modRelease=2 "
          "lfo2Shape=1 lfo2Rate=0.4 modSlotSource_0=5 modSlotDest_0=1 modSlotAmount_0=-0.5 modSlotSource_1=5 modSlotDest_1=2 modSlotAmount_1=-0.46 "
          "modSlotSource_2=5 modSlotDest_2=8 modSlotAmount_2=-0.4 modSlotSource_3=2 modSlotDest_3=11 modSlotAmount_3=0.35 modSlotSource_4=8 modSlotDest_4=4 "
          "modSlotAmount_4=0.3 stereoWidth=0.8 delayFxType=0 delayFxTime=0.6 delayFxFeedback=0.6 delayFxTone=0.35 delayFxMix=0.3 reverbFxType=2 reverbFxDecay=5 "
          "reverbFxDamping=0.4 reverbFxTone=0.5 reverbFxMix=0.3 masterVolume=1" },
        { "Texture and effect", "Submarine", "Slow pings in deep water",
          "voiceMode=2 osc1Level=0.25 osc2Level=0 osc1Waveform=0 subOscWaveform=0 subOscOctave=1 subOscLevel=0.3 filterModel=5 filterType=2 filterCutoff=700 "
          "filterResonance=0.94 filterKeyTrack=0.4 ampAttack=0.005 ampDecay=1.6 ampSustain=0 ampRelease=2.5 modAttack=0.001 modDecay=0.3 modSustain=0 "
          "modRelease=0.2 modSlotSource_0=5 modSlotDest_0=8 modSlotAmount_0=0.12 modSlotSource_1=6 modSlotDest_1=11 modSlotAmount_1=0.5 modSlotSource_2=8 "
          "modSlotDest_2=8 modSlotAmount_2=0.3 stereoWidth=0.6 delayFxType=0 delayFxTime=0.75 delayFxFeedback=0.62 delayFxTone=0.3 delayFxMix=0.4 reverbFxType=2 "
          "reverbFxDecay=8 reverbFxDamping=0.5 reverbFxTone=0.35 reverbFxMix=0.42 masterVolume=0.685" },
        { "Texture and effect", "Tape Heart", "A detuned, fluttering memory. The wheel makes it worse",
          "voiceMode=2 osc1Waveform=1 osc2Waveform=2 osc2Coarse=12 osc2Fine=-14 osc1Level=0.6 osc2Level=0.18 filterModel=1 filterCutoff=1300 filterResonance=0.2 "
          "filterKeyTrack=0.4 ampAttack=0.12 ampDecay=0.8 ampSustain=0.85 ampRelease=1 lfo1Shape=0 lfo1Rate=0.55 lfo2Shape=5 lfo2Rate=9 modSlotSource_0=1 "
          "modSlotDest_0=1 modSlotAmount_0=0.008 modSlotSource_1=1 modSlotDest_1=2 modSlotAmount_1=0.011 modSlotSource_2=2 modSlotDest_2=1 modSlotAmount_2=0.002 "
          "modSlotSource_3=8 modSlotDest_3=4 modSlotAmount_3=0.06 stereoWidth=0.75 vcaSaturation=0.5 modFxType=0 modFxRate=0.35 modFxDepth=0.7 modFxFeedback=0.1 "
          "modFxMix=0.4 delayFxType=0 delayFxTime=0.38 delayFxFeedback=0.45 delayFxTone=0.35 delayFxMix=0.22 reverbFxType=1 reverbFxDecay=1.8 "
          "reverbFxDamping=0.55 reverbFxTone=0.4 reverbFxMix=0.2 masterVolume=0.625" },
        { "Texture and effect", "Vowel Machine", "Speaks in steps, a syllable to every eighth",
          "voiceMode=0 osc1Waveform=2 osc2Waveform=3 osc2Coarse=-12 osc1Level=0.6 osc2Level=0.4 filterModel=4 filterCutoff=800 filterResonance=0.75 "
          "ampAttack=0.004 ampDecay=0.3 ampSustain=0.95 ampRelease=0.12 seqDest=8 seqAmount=0.6 seqRate=5 seqGlide=0.25 seqLength=8 seqStep_0=-1 seqStep_1=0.8 "
          "seqStep_2=-0.3 seqStep_3=0.2 seqStep_4=1 seqStep_5=-0.7 seqStep_6=0.5 seqStep_7=-0.1 osc1Glide=0.05 osc2Glide=0.05 modSlotSource_0=8 modSlotDest_0=8 "
          "modSlotAmount_0=0.35 filterDrive=0.8 vcaSaturation=0.9 stereoWidth=0.3 delayFxType=1 delayFxSync=1 delayFxSyncRate=6 delayFxFeedback=0.3 "
          "delayFxTone=0.5 delayFxMix=0.14 reverbFxType=1 reverbFxDecay=0.9 reverbFxDamping=0.5 reverbFxTone=0.5 reverbFxMix=0.1 masterVolume=1" },
        { "Version 1", "Init Dual Sine", "From the first version of CrossMod",
          "ampAttack=0.001 delayFxFeedback=0.474 delayFxTime=0.559 filterAttack=0.001 filterCutoff=15000 filterDecay=0.3 filterDrive=0.05 filterKeyTrack=0.2 "
          "filterSustain=0.5 lfo1SyncRate=1 lfo2Rate=3 lfo2SyncRate=0 modFxFeedback=0.211 modFxRate=0.41 reverbFxDecay=0.61 vcaSaturation=0.1 voiceMode=1" },
        { "Version 1", "Deep Cross Bass", "From the first version of CrossMod",
          "ampAttack=0.001 ampDecay=0.4 ampRelease=0.19 ampSustain=0.459 crossMod1to2=0.427 crossMod2to1=0.568 crossModMode=1 delayFxFeedback=0.601 "
          "delayFxMix=0.078 delayFxTime=0.029 delayFxTone=0.319 filterAttack=0.001 filterCutoff=228.6 filterDecay=0.822 filterDrive=0.728 filterEnvAmt=0.47 "
          "filterRelease=0.15 filterResonance=0.307 filterSustain=0.223 filterType=1 glideTime=0.04 lfo1Rate=0.35 lfo1SyncRate=1 lfo2Rate=0.44 lfo2Shape=0 "
          "lfo2SyncRate=0 masterVolume=0.55 modAttack=0.265 modDecay=0.473 modFxFeedback=0.211 modFxRate=0.41 modRelease=0.416 osc1Fine=-5.3 osc1Level=0.664 "
          "osc2Coarse=-12 osc2Fine=4 osc2Level=0.623 reverbFxDecay=0.61 reverbFxMix=0.03 reverbFxType=2 subOscLevel=0.453 subOscWaveform=3 vcaSaturation=0.781 "
          "voiceCrossMod=0.015 voiceMode=0" },
        { "Version 1", "Galactic Bell Matrix", "From the first version of CrossMod",
          "ampAttack=0.001 ampDecay=0.331 ampRelease=0.991 ampSustain=0 crossMod1to2=0.1 crossMod2to1=0.004 crossModMode=4 delayFxFeedback=0.464 delayFxMix=0.118 "
          "delayFxTime=0.159 delayFxTone=0.722 delayFxType=3 filterAttack=0.001 filterCutoff=715.8 filterDecay=0.055 filterDrive=0.767 filterEnvAmt=-0.63 "
          "filterKeyTrack=0.4 filterRelease=0.387 filterResonance=0.754 filterSustain=0 filterType=3 lfo1Rate=0.71 lfo1Shape=4 lfo1SyncRate=1 lfo2Rate=0.44 "
          "lfo2Shape=0 lfo2SyncRate=0 masterVolume=0.646 modAttack=0.046 modDecay=1.018 modFxDepth=0.334 modFxFeedback=0.122 modFxMix=0.691 modFxRate=0.06 "
          "modFxType=1 modRelease=0.416 modSlotAmount_0=0.4 modSlotAmount_1=0.5 modSlotAmount_4=0.73 modSlotAmount_5=1 modSlotDest_1=1 modSlotDest_4=3 "
          "modSlotDest_5=12 modSlotSource_0=5 modSlotSource_1=1 modSlotSource_4=7 modSlotSource_5=6 osc1Coarse=12 osc1Fine=-6.4 osc1Level=0.968 osc2Coarse=13 "
          "osc2Fine=2.7 osc2Level=0.957 reverbFxDecay=0.36 reverbFxMix=0.094 reverbFxTone=0.297 reverbFxType=2 subOscLevel=0.872 subOscWaveform=2 "
          "vcaSaturation=0.494 voiceCrossMod=0.129 voiceMode=5" },
        { "Version 1", "Inter-Voice Shimmer (X-Voice)", "From the first version of CrossMod",
          "ampAttack=0.15 ampDecay=1.5 ampRelease=1 ampSustain=0.85 crossMod1to2=0.033 crossMod2to1=0.069 delayFxFeedback=0.372 delayFxMix=0.115 "
          "delayFxTime=0.274 delayFxTone=0.583 filterAttack=0.073 filterCutoff=386.9 filterDecay=0.473 filterDrive=0.107 filterEnvAmt=0.93 filterKeyTrack=0.68 "
          "filterRelease=0.416 filterResonance=0.45 filterType=1 glideTime=0.001 lfo1Rate=0.91 lfo1Shape=5 lfo1Sync=1 lfo1SyncRate=1 lfo2Rate=0.09 lfo2Shape=0 "
          "lfo2SyncRate=0 masterVolume=0.748 modAttack=0.265 modDecay=0.473 modFxFeedback=0.211 modFxMix=0.131 modFxRate=0.41 modRelease=0.416 "
          "modSlotAmount_0=-0.105 modSlotAmount_4=1 modSlotDest_0=13 modSlotDest_4=18 modSlotSource_0=1 modSlotSource_4=2 osc1Fine=-1.9 osc1Glide=0.025 "
          "osc1Level=0.704 osc2Coarse=12 osc2Fine=12.5 osc2Glide=0.001 osc2Level=0.718 reverbFxDecay=0.61 reverbFxMix=0.152 vcaSaturation=0.335 "
          "voiceCrossMod=0.124 voiceMode=3" },
        { "Version 1", "Coupled Harmonic String (X-Voice)", "From the first version of CrossMod",
          "ampAttack=0.79 ampDecay=0.8 ampRelease=2.552 ampSustain=0.7 crossMod1to2=0.037 crossMod2to1=0.049 crossModMode=2 delayFxFeedback=0.507 "
          "delayFxMix=0.157 delayFxTime=0.19 filterAttack=1.29 filterCutoff=214.9 filterDecay=1.758 filterDrive=0.25 filterEnvAmt=0.5 filterKeyTrack=0.45 "
          "filterRelease=2.285 filterResonance=0.65 filterSustain=0.597 lfo1Rate=0.03 lfo1SyncRate=1 lfo2Rate=0.44 lfo2Shape=0 lfo2SyncRate=0 masterVolume=0.52 "
          "modAttack=7.345 modDecay=1.645 modFxFeedback=0.267 modFxMix=0.256 modFxRate=0.19 modFxType=3 modRelease=1.576 modSlotAmount_0=0.09 "
          "modSlotAmount_4=-0.32 modSlotDest_0=8 modSlotDest_4=14 modSlotSource_0=1 modSlotSource_4=5 modSustain=0.618 osc1Glide=0.05 osc1Level=0.6 "
          "osc1Waveform=2 osc2Coarse=12 osc2Fine=2 osc2Glide=0.05 osc2Waveform=2 reverbFxDecay=0.61 reverbFxMix=0.144 stereoWidth=0.747 subOscLevel=0.677 "
          "vcaSaturation=0.2 voiceCrossMod=0.329 voiceMode=4" },
        { "Version 1", "Cybernetic Lead", "From the first version of CrossMod",
          "ampAttack=0.001 ampDecay=1.066 ampRelease=0.25 ampSustain=0.827 crossMod1to2=0.178 crossMod2to1=0.118 crossModMode=4 delayFxFeedback=0.698 "
          "delayFxMix=0.219 delayFxTime=0.042 delayFxTone=0.255 filterAttack=0.001 filterCutoff=341.9 filterDecay=2.112 filterDrive=0.566 filterEnvAmt=0.49 "
          "filterKeyTrack=0.6 filterRelease=4.449 filterResonance=0.403 filterSustain=0.52 filterType=1 glideTime=0.07 lfo1Rate=338.5 lfo1SyncRate=1 "
          "lfo2Rate=261.1 lfo2Shape=0 lfo2SyncRate=7 masterVolume=0.619 modAttack=0.052 modDecay=0.105 modFxDepth=0.291 modFxFeedback=0.624 modFxMix=0.106 "
          "modFxRate=0.06 modFxType=2 modRelease=1.28 modSlotAmount_0=0.335 modSlotAmount_1=0.215 modSlotAmount_2=0.5 modSlotAmount_4=0.6 modSlotAmount_5=0.5 "
          "modSlotDest_0=3 modSlotDest_1=12 modSlotDest_2=13 modSlotDest_4=4 modSlotDest_5=12 modSlotSource_0=1 modSlotSource_1=5 modSlotSource_2=11 "
          "modSlotSource_4=2 modSlotSource_5=11 modSustain=0.52 osc1Fine=21.1 osc1Glide=0.024 osc1Level=0.871 osc2Fine=0.1 osc2Glide=0.002 osc2Level=0.845 "
          "reverbFxDecay=0.61 reverbFxMix=0.133 stereoWidth=0.702 subOscLevel=0.352 subOscWaveform=1 vcaSaturation=0.279 voiceCrossMod=0.031 voiceMode=0" },
        { "Version 1", "Lush Vintage Brass", "From the first version of CrossMod",
          "ampAttack=0.001 ampDecay=0.518 ampRelease=1.825 ampSustain=0.639 crossMod1to2=0.379 crossMod2to1=0.533 crossModMode=1 delayFxFeedback=0.342 "
          "delayFxMix=0.317 delayFxTime=0.095 delayFxTone=0.166 delayFxType=1 filterAttack=0.238 filterCutoff=104.1 filterDecay=1.193 filterDrive=0.586 "
          "filterEnvAmt=0.7 filterKeyTrack=0.4 filterRelease=1.585 filterResonance=0.234 filterSustain=0.439 filterType=1 lfo1Rate=0.35 lfo1SyncRate=1 "
          "lfo2Rate=0.44 lfo2Shape=0 lfo2SyncRate=0 masterPan=-0.02 masterVolume=0.722 modAttack=0.095 modDecay=0.078 modFxDepth=0.211 modFxFeedback=0.343 "
          "modFxMix=0.381 modFxRate=0.18 modRelease=1.298 modSlotAmount_0=-0.52 modSlotDest_0=4 modSlotSource_0=5 modSustain=1 osc1Fine=-6 osc1Glide=0.001 "
          "osc1Waveform=3 osc2Fine=6 osc2Glide=0.002 osc2Waveform=3 reverbFxDamping=0.351 reverbFxDecay=0.61 reverbFxMix=0.171 reverbFxType=1 stereoWidth=0.811 "
          "subOscLevel=0.253 vcaSaturation=0.35 voiceCrossMod=0.006 voiceMode=5" },
        { "Version 1", "Alien Ring Mod Poly (X-Voice)", "From the first version of CrossMod",
          "ampAttack=0.04 ampDecay=1.2 ampRelease=1.93 ampSustain=0.5 crossMod1to2=0.099 crossMod2to1=0.073 crossModMode=4 delayFxFeedback=0.211 delayFxMix=0.349 "
          "delayFxTime=0.183 delayFxTone=0.261 delayFxType=1 filterAttack=0.001 filterCutoff=579.1 filterDecay=0.7 filterDrive=0.388 filterEnvAmt=0.78 "
          "filterKeyTrack=0.4 filterRelease=1.234 filterResonance=0 filterSustain=0.573 lfo1Rate=0.44 lfo1Shape=5 lfo1SyncRate=1 lfo2Rate=3 lfo2Shape=0 "
          "lfo2SyncRate=0 modAttack=0.265 modDecay=0.473 modFxFeedback=0.211 modFxMix=0.163 modFxRate=0.41 modRelease=0.416 modSlotAmount_0=0.7 "
          "modSlotAmount_1=0.5 modSlotAmount_2=0.885 modSlotAmount_4=0.72 modSlotAmount_5=0.54 modSlotAmount_6=0.25 modSlotDest_0=2 modSlotDest_1=13 "
          "modSlotDest_2=13 modSlotDest_4=3 modSlotDest_5=11 modSlotDest_6=19 modSlotSource_0=1 modSlotSource_1=7 modSlotSource_2=1 modSlotSource_4=2 "
          "modSlotSource_5=6 modSlotSource_6=10 osc1Coarse=15 osc1Glide=0.621 osc1Level=1 osc2Coarse=9 osc2Fine=11 osc2Glide=0.034 osc2Level=1 reverbFxDecay=0.61 "
          "reverbFxMix=0.235 vcaSaturation=0.35 voiceCrossMod=0.262 voiceMode=5" },
        { "Version 1", "BigBass", "From the first version of CrossMod",
          "ampAttack=0.002 crossMod1to2=0.325 crossMod2to1=0.065 crossModMode=2 delayFxFeedback=0.474 delayFxTime=0.559 filterAttack=0.001 filterCutoff=3099 "
          "filterDecay=0.3 filterDrive=0.447 filterEnvAmt=0.58 filterKeyTrack=0.36 filterSustain=0.5 lfo1SyncRate=1 lfo2Rate=3 lfo2SyncRate=0 masterVolume=0.55 "
          "modFxDepth=0.309 modFxFeedback=0.54 modFxRate=0.41 modFxType=2 osc1Level=0.591 osc1Waveform=1 osc2Coarse=-5 osc2Level=0.604 osc2Waveform=1 "
          "reverbFxDamping=1 reverbFxDecay=0.22 reverbFxTone=0.228 stereoWidth=0.769 subOscLevel=0.464 vcaSaturation=0.204 voiceCrossMod=0.011 voiceMode=1" },
        { "Version 1", "Sick Robot", "From the first version of CrossMod",
          "ampAttack=0.002 crossMod1to2=0.325 crossMod2to1=0.065 crossModMode=2 delayFxFeedback=0.155 delayFxMix=0.077 delayFxTime=0.117 filterAttack=0.001 "
          "filterCutoff=50.2 filterDecay=0.3 filterDrive=0.236 filterEnvAmt=0.58 filterKeyTrack=0 filterResonance=0.847 filterSustain=0.5 lfo1Rate=721.3 "
          "lfo1SyncRate=1 lfo2Rate=3 lfo2SyncRate=0 masterVolume=0.55 modFxDepth=0.309 modFxFeedback=0.54 modFxRate=0.41 modFxType=2 modSlotAmount_0=0.74 "
          "modSlotAmount_4=0.5 modSlotDest_0=8 modSlotDest_4=12 modSlotSource_0=1 modSlotSource_4=11 osc1Level=0.591 osc1Waveform=1 osc2Coarse=-5 osc2Level=0.604 "
          "osc2Waveform=1 reverbFxDamping=1 reverbFxDecay=0.22 reverbFxMix=0.136 reverbFxTone=0.228 reverbFxType=1 stereoWidth=0.769 subOscLevel=0.464 "
          "vcaSaturation=0.204 voiceCrossMod=0.491 voiceMode=3" },
        { "Version 1", "Unstable keys", "From the first version of CrossMod",
          "ampAttack=0.001 crossMod1to2=0.1 crossMod2to1=0.014 crossModMode=2 delayFxFeedback=0.474 delayFxMix=0.168 delayFxTime=0.113 filterAttack=0.001 "
          "filterCutoff=92.2 filterDecay=0.702 filterDrive=0.285 filterEnvAmt=0.75 filterKeyTrack=0.2 filterRelease=0.567 filterResonance=0.471 "
          "filterSustain=0.657 filterType=2 lfo1Rate=2.49 lfo1SyncRate=1 lfo2Rate=0.03 lfo2SyncRate=0 modAttack=10 modDecay=0.063 modFxFeedback=0.211 "
          "modFxMix=0.112 modFxRate=0.41 modRelease=0.001 modSlotAmount_0=0.01 modSlotAmount_1=0.095 modSlotAmount_4=-0.005 modSlotDest_0=1 modSlotDest_1=4 "
          "modSlotDest_4=2 modSlotSource_0=1 modSlotSource_1=5 modSlotSource_4=2 modSustain=0.163 osc1Level=0.393 osc2Coarse=12 osc2Fine=-5.9 osc2Level=0.407 "
          "reverbFxDecay=0.61 reverbFxMix=0.075 stereoWidth=0.763 subOscLevel=0.347 subOscWaveform=1 vcaSaturation=0.175 voiceCrossMod=0.197 voiceMode=3" },
    };
};
