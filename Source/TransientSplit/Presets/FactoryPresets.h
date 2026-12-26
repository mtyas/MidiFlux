#pragma once

#include <juce_core/juce_core.h>
#include "../DSP/Effects/BaseEffect.h"
#include <vector>
#include <map>
#include <array>

struct PresetData
{
    juce::String name;
    juce::String category;
    std::map<juce::String, float> paramValues;
};

class FactoryPresets
{
public:
    static std::vector<PresetData> getPresets()
    {
        std::vector<PresetData> presets;

        // 1. Default Clean Split
        {
            PresetData p;
            p.name = "Clean Split";
            p.category = "Utility";
            p.paramValues["masterGain"] = 3.0f;
            p.paramValues["splitAttack"] = 20.0f;
            p.paramValues["splitRelease"] = 150.0f;
            p.paramValues["splitSensitivity"] = 1.0f;
            p.paramValues["splitThreshold"] = -30.0f;
            p.paramValues["splitMode"] = 0.0f;
            p.paramValues["masterBalance"] = 0.0f;
            p.paramValues["masterDryWet"] = 1.0f;
            p.paramValues["masterLimiter"] = 1.0f;
            presets.push_back(p);
        }

        // 2. Punchy Drums (FET Compressor on Transients + Tape & Room Reverb on Sustain)
        {
            PresetData p;
            p.name = "Punchy Drums";
            p.category = "Drums";
            p.paramValues["masterGain"] = 5.0f;
            p.paramValues["splitAttack"] = 15.0f;
            p.paramValues["splitRelease"] = 120.0f;
            p.paramValues["splitSensitivity"] = 1.3f;
            p.paramValues["transientGain"] = 3.0f;
            // Transient Slot 0: FET Compressor
            p.paramValues["transSlot0_type"] = static_cast<float>(EffectType::CompressorFET);
            p.paramValues["transSlot0_p1"] = 0.6f; // Drive
            p.paramValues["transSlot0_p2"] = 0.5f; // Ratio
            p.paramValues["transSlot0_p3"] = 0.7f; // Fast Attack
            p.paramValues["transSlot0_p4"] = 0.8f; // Fast Release
            p.paramValues["transSlot0_mix"] = 0.85f;
            // Sustain Slot 0: Tape Saturation
            p.paramValues["sustSlot0_type"] = static_cast<float>(EffectType::TapeSat);
            p.paramValues["sustSlot0_p1"] = 0.6f;
            p.paramValues["sustSlot0_p2"] = 0.15f;
            p.paramValues["sustSlot0_p3"] = 0.8f;
            p.paramValues["sustSlot0_mix"] = 0.7f;
            // Sustain Slot 1: Room Reverb
            p.paramValues["sustSlot1_type"] = static_cast<float>(EffectType::ReverbRoom);
            p.paramValues["sustSlot1_p1"] = 0.4f;
            p.paramValues["sustSlot1_p2"] = 0.35f;
            p.paramValues["sustSlot1_p3"] = 0.4f;
            p.paramValues["sustSlot1_p4"] = 0.2f;
            p.paramValues["sustSlot1_mix"] = 0.25f;
            presets.push_back(p);
        }

        // 3. Lush Shimmer Pluck (Germanium Fuzz Transients + Shimmer Reverb & Delay on Sustain)
        {
            PresetData p;
            p.name = "Shimmer Pluck";
            p.category = "Synth";
            p.paramValues["masterGain"] = 1.0f;
            p.paramValues["splitAttack"] = 35.0f;
            p.paramValues["splitRelease"] = 200.0f;
            p.paramValues["splitSensitivity"] = 1.1f;
            // Transient Slot 0: Germanium Fuzz
            p.paramValues["transSlot0_type"] = static_cast<float>(EffectType::FuzzGermanium);
            p.paramValues["transSlot0_p1"] = 0.35f;
            p.paramValues["transSlot0_p2"] = 0.65f;
            p.paramValues["transSlot0_p3"] = 0.7f;
            p.paramValues["transSlot0_mix"] = 0.6f;
            // Sustain Slot 0: Stereo Chorus
            p.paramValues["sustSlot0_type"] = static_cast<float>(EffectType::ModulationChorus);
            p.paramValues["sustSlot0_p1"] = 0.25f;
            p.paramValues["sustSlot0_p2"] = 0.7f;
            p.paramValues["sustSlot0_p3"] = 0.6f;
            p.paramValues["sustSlot0_mix"] = 0.8f;
            // Sustain Slot 1: Stereo Delay
            p.paramValues["sustSlot1_type"] = static_cast<float>(EffectType::DelayStereo);
            p.paramValues["sustSlot1_p1"] = 0.4f;
            p.paramValues["sustSlot1_p2"] = 0.5f;
            p.paramValues["sustSlot1_p3"] = 0.6f;
            p.paramValues["sustSlot1_p4"] = 0.7f;
            p.paramValues["sustSlot1_mix"] = 0.4f;
            // Sustain Slot 2: Shimmer Reverb
            p.paramValues["sustSlot2_type"] = static_cast<float>(EffectType::ReverbShimmer);
            p.paramValues["sustSlot2_p1"] = 0.8f;
            p.paramValues["sustSlot2_p2"] = 0.75f;
            p.paramValues["sustSlot2_p3"] = 0.8f;
            p.paramValues["sustSlot2_mix"] = 0.55f;
            presets.push_back(p);
        }

        // 4. Glitch & Bode Cyber Drum (Glitch Stutter on Transients + Bode Shift on Sustain)
        {
            PresetData p;
            p.name = "Cyber Stutter";
            p.category = "Glitch";
            p.paramValues["masterGain"] = 8.0f;
            p.paramValues["splitAttack"] = 14.0f;
            p.paramValues["splitRelease"] = 130.0f;
            // Transient Slot 0: Glitch Stutter
            p.paramValues["transSlot0_type"] = static_cast<float>(EffectType::GlitchStutter);
            p.paramValues["transSlot0_p1"] = 0.25f; // 1/16 slice
            p.paramValues["transSlot0_p2"] = 0.7f;  // Trigger prob
            p.paramValues["transSlot0_p3"] = 0.4f;  // Burst count
            p.paramValues["transSlot0_p4"] = 0.3f;  // Decay feedback
            p.paramValues["transSlot0_mix"] = 0.85f;
            // Sustain Slot 0: Bode Frequency Shifter
            p.paramValues["sustSlot0_type"] = static_cast<float>(EffectType::FrequencyShifter);
            p.paramValues["sustSlot0_p1"] = 0.53f; // Shift +120Hz
            p.paramValues["sustSlot0_p2"] = 0.5f;
            p.paramValues["sustSlot0_p3"] = 0.5f;
            p.paramValues["sustSlot0_p4"] = 0.2f;
            p.paramValues["sustSlot0_mix"] = 0.6f;
            // Sustain Slot 1: Ping-Pong Delay
            p.paramValues["sustSlot1_type"] = static_cast<float>(EffectType::DelayPingPong);
            p.paramValues["sustSlot1_p1"] = 0.35f;
            p.paramValues["sustSlot1_p2"] = 0.45f;
            p.paramValues["sustSlot1_mix"] = 0.4f;
            presets.push_back(p);
        }

        // 5. Aggressive Bass (Hard Clip Distortion on Transients + Opto Glue on Sustain)
        {
            PresetData p;
            p.name = "Aggressive Bass";
            p.category = "Bass";
            p.paramValues["masterGain"] = 0.0f;
            p.paramValues["splitAttack"] = 25.0f;
            p.paramValues["splitRelease"] = 180.0f;
            p.paramValues["transientGain"] = 2.0f;
            // Transient Slot 0: Distortion (Hard clip)
            p.paramValues["transSlot0_type"] = static_cast<float>(EffectType::DistortionHardClip);
            p.paramValues["transSlot0_p1"] = 0.65f;
            p.paramValues["transSlot0_p2"] = 0.8f;
            p.paramValues["transSlot0_p3"] = 0.5f;
            p.paramValues["transSlot0_mix"] = 0.9f;
            // Sustain Slot 0: Opto Compressor
            p.paramValues["sustSlot0_type"] = static_cast<float>(EffectType::CompressorOpto);
            p.paramValues["sustSlot0_p1"] = 0.55f;
            p.paramValues["sustSlot0_p2"] = 0.6f;
            p.paramValues["sustSlot0_p3"] = 0.5f;
            p.paramValues["sustSlot0_p4"] = 0.4f;
            p.paramValues["sustSlot0_mix"] = 0.8f;
            // Sustain Slot 1: Stereo Chorus
            p.paramValues["sustSlot1_type"] = static_cast<float>(EffectType::ModulationChorus);
            p.paramValues["sustSlot1_p1"] = 0.2f;
            p.paramValues["sustSlot1_p2"] = 0.4f;
            p.paramValues["sustSlot1_mix"] = 0.35f;
            presets.push_back(p);
        }

        // 6. Ambient Swells (Tilt EQ & Spring Reverb on Sustain)
        {
            PresetData p;
            p.name = "Ambient Swells";
            p.category = "Ambient";
            p.paramValues["masterGain"] = 7.5f;
            p.paramValues["splitMode"] = 1.0f; // Extended Attack mode
            p.paramValues["splitAttack"] = 80.0f;
            p.paramValues["splitRelease"] = 350.0f;
            p.paramValues["transientGain"] = -4.0f;
            p.paramValues["sustainGain"] = 3.0f;
            // Sustain Slot 0: Tilt EQ
            p.paramValues["sustSlot0_type"] = static_cast<float>(EffectType::EqualizerTilt);
            p.paramValues["sustSlot0_p1"] = 0.7f; // Warm tilt
            p.paramValues["sustSlot0_p2"] = 0.65f;
            p.paramValues["sustSlot0_mix"] = 1.0f;
            // Sustain Slot 1: Spring Reverb
            p.paramValues["sustSlot1_type"] = static_cast<float>(EffectType::ReverbSpring);
            p.paramValues["sustSlot1_p1"] = 0.85f;
            p.paramValues["sustSlot1_p2"] = 0.5f;
            p.paramValues["sustSlot1_p3"] = 0.4f;
            p.paramValues["sustSlot1_p4"] = 0.1f;
            p.paramValues["sustSlot1_mix"] = 0.7f;
            presets.push_back(p);
        }

        // 7. Pitch-Shifted Snare (+12 Semitones on Transients + Tape Echo)
        {
            PresetData p;
            p.name = "Octave Snare";
            p.category = "Drums";
            p.paramValues["masterGain"] = 7.5f;
            p.paramValues["splitAttack"] = 12.0f;
            p.paramValues["splitRelease"] = 100.0f;
            p.paramValues["splitSensitivity"] = 1.4f;
            // Transient Slot 0: Pitch Shifter (+12 Semitones)
            p.paramValues["transSlot0_type"] = static_cast<float>(EffectType::PitchShifter);
            p.paramValues["transSlot0_p1"] = 0.75f; // +12 st
            p.paramValues["transSlot0_p2"] = 0.5f;  // 0 cents
            p.paramValues["transSlot0_p3"] = 0.35f; // 40ms window
            p.paramValues["transSlot0_mix"] = 0.75f;
            // Sustain Slot 0: Tape Echo (Slapback)
            p.paramValues["sustSlot0_type"] = static_cast<float>(EffectType::DelayTapeEcho);
            p.paramValues["sustSlot0_p1"] = 0.08f; // ~90ms
            p.paramValues["sustSlot0_p2"] = 0.2f;
            p.paramValues["sustSlot0_p3"] = 0.6f;
            p.paramValues["sustSlot0_mix"] = 0.6f;
            presets.push_back(p);
        }

        // 8. Lo-Fi Nostalgia (Bitcrusher on Transients + Tape Sat & Plate on Sustain)
        {
            PresetData p;
            p.name = "Lo-Fi Nostalgia";
            p.category = "Keys";
            p.paramValues["masterGain"] = 1.5f;
            p.paramValues["splitAttack"] = 30.0f;
            p.paramValues["splitRelease"] = 220.0f;
            // Transient Slot 0: Bitcrusher
            p.paramValues["transSlot0_type"] = static_cast<float>(EffectType::Bitcrush);
            p.paramValues["transSlot0_p1"] = 0.6f; // ~10 bits
            p.paramValues["transSlot0_p2"] = 0.4f; // ~18kHz downsample
            p.paramValues["transSlot0_p3"] = 0.2f;
            p.paramValues["transSlot0_mix"] = 0.8f;
            // Sustain Slot 0: Tape Saturation
            p.paramValues["sustSlot0_type"] = static_cast<float>(EffectType::TapeSat);
            p.paramValues["sustSlot0_p1"] = 0.6f;
            p.paramValues["sustSlot0_p2"] = 0.7f;
            p.paramValues["sustSlot0_p3"] = 0.35f;
            p.paramValues["sustSlot0_mix"] = 0.9f;
            // Sustain Slot 1: Plate Reverb
            p.paramValues["sustSlot1_type"] = static_cast<float>(EffectType::ReverbPlate);
            p.paramValues["sustSlot1_p1"] = 0.65f;
            p.paramValues["sustSlot1_p2"] = 0.4f;
            p.paramValues["sustSlot1_p3"] = 0.7f;
            p.paramValues["sustSlot1_mix"] = 0.4f;
            presets.push_back(p);
        }

        addMore(presets);
        return presets;
    }

private:
    struct Fx
    {
        EffectType type;
        std::array<float, 5> settings;
        float mix = 1.0f;
        float level = 0.0f;
    };
    struct Chain
    {
        int part; // as in the slots' source menu
        std::vector<Fx> effects;
    };
    struct Mod { int source, slot, setting; float amount; }; // setting 5 is the slot's mix

    enum Part { Whole = 1, Attack, Body, Low, Middle, High, Left, Right, Mid, Side, Loud, Quiet, Harmonic, Noise, InPhase, Spatial };
    enum Source { Lfo1 = 1, Lfo2, Lfo3, Follow1, Follow2, Follow3, Turing1, Turing2, Macro1 };

    static juce::String slotId(int slot) { return slot < 4 ? "transSlot" + juce::String(slot) : "sustSlot" + juce::String(slot - 4); }

    /** Every chain runs from one part of the split through its effects to the main output */
    static void add(std::vector<PresetData>& list, const char* name, const char* category, float gain, std::map<juce::String, float> values,
                    const std::vector<Chain>& chains, const std::vector<Mod>& mods = {})
    {
        PresetData p;
        p.name = name;
        p.category = category;
        p.paramValues = std::move(values);
        p.paramValues["masterGain"] = gain; // about as loud as the sound without the plugin
        int slot = 0;
        for (const auto& chain : chains)
        {
            const auto effects = chain.effects.empty() ? std::vector<Fx> { { EffectType::Bypass, { 0.5f, 0.5f, 0.5f, 0.5f, 0.5f } } } : chain.effects;
            for (size_t i = 0; i < effects.size(); ++i, ++slot)
            {
                const auto id = slotId(slot);
                p.paramValues[id + "_type"] = static_cast<float>(effects[i].type);
                for (size_t k = 0; k < 5; ++k)
                    p.paramValues[id + "_p" + juce::String(static_cast<int>(k) + 1)] = effects[i].settings[k];
                p.paramValues[id + "_mix"] = effects[i].mix;
                p.paramValues[id + "_outgain"] = effects[i].level;
                p.paramValues[id + "_bypass"] = 0.0f;
                p.paramValues[id + "_src"] = i == 0 ? static_cast<float>(chain.part) : static_cast<float>(16 + slot);
                p.paramValues[id + "_dest"] = i + 1 == effects.size() ? 1.0f : 0.0f;
            }
        }
        jassert(slot <= 8);
        for (; slot < 8; ++slot)
        {
            p.paramValues[slotId(slot) + "_bypass"] = 1.0f;
            p.paramValues[slotId(slot) + "_src"] = 0.0f;
            p.paramValues[slotId(slot) + "_dest"] = 0.0f;
        }
        for (size_t i = 0; i < mods.size(); ++i)
        {
            const auto id = "mod_slot" + juce::String(static_cast<int>(i));
            p.paramValues[id + "_src"] = static_cast<float>(mods[i].source);
            p.paramValues[id + "_dest"] = static_cast<float>(17 + mods[i].slot * 6 + mods[i].setting);
            p.paramValues[id + "_depth"] = mods[i].amount;
        }
        list.push_back(std::move(p));
    }

    static void addMore(std::vector<PresetData>& list)
    {
        using T = EffectType;
        using V = std::map<juce::String, float>;
        const auto hits = [](float attack, float release, float sensitivity, float threshold)
        {
            return V { { "splitAttack", attack }, { "splitRelease", release }, { "splitSensitivity", sensitivity }, { "splitThreshold", threshold } };
        };
        const auto with = [](V a, const V& b) { for (const auto& [id, v] : b) a[id] = v; return a; };
        // Filter 1 takes everything below the frequency and Filter 3 everything above it
        const auto crossover = [](float hz)
        {
            return V { { "filt1_type", 1.0f }, { "filt1_freq", hz }, { "filt1_q", 0.71f }, { "filt3_type", 3.0f }, { "filt3_freq", hz }, { "filt3_q", 0.71f } };
        };

        // Utility
        add(list, "More Attack", "Utility", 2.0f, with(hits(18, 120, 0.7f, -40), { { "transientGain", 5.0f }, { "sustainGain", -2.0f } }), { { Attack, {} }, { Body, {} } });
        add(list, "Less Room", "Utility", 3.0f, with(hits(30, 160, 0.7f, -45), { { "sustainGain", -9.0f }, { "trans_lookahead", 1.0f } }), { { Attack, {} }, { Body, {} } });
        add(list, "Wider Picture", "Utility", 3.0f, { { "midside_width", 1.45f } }, { { Mid, {} }, { Side, {} } });
        add(list, "Quiet Parts Up", "Utility", 3.5f, { { "dynsplit_thresh", -26.0f }, { "dynsplit_attack", 8.0f }, { "dynsplit_release", 180.0f }, { "dynsplit_knee", 10.0f } },
            { { Loud, {} }, { Quiet, { { T::CompressorOpto, { 0.5f, 0.3f, 0.5f, 0.1f, 0.0f } } } } });

        // Drums
        add(list, "Tight Kit", "Drums", 0.0f, with(hits(22, 90, 0.7f, -36), { { "transientGain", 3.0f } }),
            { { Attack, { { T::CompressorVCA, { 0.5f, 0.25f, 0.35f, 0.15f, 0.2f } } } }, { Body, { { T::Gate, { 0.45f, 0.02f, 0.2f, 0.3f, 0.2f } }, { T::EqualizerTilt, { 0.55f, 0.5f, 0.1f, 0.15f, 0.4f } } } } });
        add(list, "Gated Hall", "Drums", 3.0f, hits(14, 110, 0.8f, -30),
            { { Attack, { { T::Overdrive, { 0.25f, 0.7f, 0.4f, 0.5f, 0.55f }, 0.6f } } }, { Body, { { T::ReverbHall, { 0.7f, 0.8f, 0.6f, 0.0f, 0.7f }, 0.55f }, { T::Gate, { 0.55f, 0.02f, 0.35f, 0.0f, 0.2f } } } } });
        add(list, "Dub Snare", "Drums", 3.5f, hits(16, 120, 0.8f, -28),
            { { Attack, { { T::TapeSat, { 0.5f, 0.5f, 0.0f, 0.1f, 0.4f } }, { T::DelayTapeEcho, { 0.4f, 0.55f, 0.3f, 0.6f, 0.5f }, 0.35f } } }, { Body, { { T::ReverbSpring, { 0.5f, 0.5f, 0.4f, 0.6f, 0.7f }, 0.35f } } } });
        add(list, "Crushed Room", "Drums", 7.5f, hits(12, 100, 0.8f, -32),
            { { Attack, {} }, { Body, { { T::CompressorFET, { 0.75f, 1.0f, 0.8f, 0.9f, 0.4f } }, { T::DistortionTube, { 0.3f, 0.5f, 0.4f, 0.6f, 0.45f }, 0.6f } } } });

        // Bass
        add(list, "Clean Low, Dirty Top", "Bass", 2.0f, crossover(220),
            { { Low, { { T::CompressorOpto, { 0.45f, 0.25f, 0.4f, 0.2f, 0.0f } } } }, { High, { { T::DistortionTube, { 0.55f, 0.5f, 0.3f, 0.55f, 0.35f }, 0.8f } } } });
        add(list, "Pick and Fuzz", "Bass", 2.5f, hits(12, 140, 0.7f, -34),
            { { Attack, { { T::EqualizerParametric, { 0.5f, 0.75f, 0.68f, 0.2f, 0.6f } } } }, { Body, { { T::FuzzGermanium, { 0.4f, 0.8f, 0.35f, 0.7f, 0.35f }, 0.65f } } } });
        add(list, "Wide Chorus Bass", "Bass", 5.0f, crossover(260),
            { { Low, {} }, { High, { { T::ModulationChorus, { 0.08f, 0.55f, 0.9f, 0.35f, 0.0f }, 0.6f }, { T::EqualizerTilt, { 0.56f, 0.6f, 0.1f, 0.0f, 0.5f } } } } });
        add(list, "Talking Bass", "Bass", 4.5f, with(crossover(180), { { "env1_source", 0.0f }, { "env1_attack", 6.0f }, { "env1_release", 160.0f }, { "env1_gain", 2.0f } }),
            { { Low, {} }, { High, { { T::FilterDualHPLP, { 0.42f, 0.6f, 0.0f, 0.1f, 0.35f } } } } }, { { Follow1, 1, 0, 0.45f } });

        // Guitar
        add(list, "Pick Then Echo", "Guitar", 8.0f, hits(25, 180, 0.6f, -40),
            { { Attack, {} }, { Body, { { T::DelayStereo, { 0.3f, 0.35f, 0.6f, 0.6f, 0.54f }, 0.35f }, { T::ReverbPlate, { 0.5f, 0.7f, 0.5f, 0.3f, 0.7f }, 0.2f } } } });
        add(list, "Spring Twang", "Guitar", 4.0f, hits(20, 150, 0.7f, -38),
            { { Attack, { { T::CompressorVCA, { 0.45f, 0.2f, 0.3f, 0.2f, 0.25f } }, { T::ReverbSpring, { 0.55f, 0.6f, 0.5f, 0.7f, 0.7f }, 0.35f } } }, { Body, { { T::ModulationTremolo, { 0.7f, 0.45f, 0.1f, 0.0f, 0.0f } } } } });
        add(list, "Fuzz Bloom", "Guitar", 0.0f, hits(40, 250, 0.6f, -40),
            { { Attack, {} }, { Body, { { T::FuzzGermanium, { 0.55f, 0.75f, 0.45f, 0.6f, 0.3f } }, { T::DelayPingPong, { 0.35f, 0.3f, 0.8f, 0.5f, 0.0f }, 0.25f }, { T::ReverbHall, { 0.55f, 0.7f, 0.5f, 0.1f, 0.7f }, 0.25f } } } });
        add(list, "Slow Hands", "Guitar", 9.0f, with(hits(45, 300, 0.9f, -45), { { "transientGain", -14.0f }, { "sustainGain", 6.0f }, { "splitMode", 1.0f } }),
            { { Attack, {} }, { Body, { { T::ModulationChorus, { 0.05f, 0.5f, 0.8f, 0.3f, 0.0f }, 0.5f }, { T::ReverbPlate, { 0.75f, 0.8f, 0.4f, 0.4f, 0.7f }, 0.4f } } } });

        // Keys
        add(list, "Soft Hammers", "Keys", 5.0f, with(hits(18, 200, 0.6f, -42), { { "transientGain", -5.0f } }),
            { { Attack, { { T::EqualizerTilt, { 0.38f, 0.5f, 0.0f, 0.0f, 0.5f } } } }, { Body, { { T::ReverbRoom, { 0.4f, 0.6f, 0.5f, 0.5f, 0.65f }, 0.2f } } } });
        add(list, "Phase Keys", "Keys", 9.0f, hits(22, 180, 0.6f, -40),
            { { Attack, { { T::Overdrive, { 0.2f, 0.6f, 0.5f, 0.5f, 0.55f }, 0.5f } } }, { Body, { { T::ModulationPhaser, { 0.05f, 0.7f, 0.45f, 0.45f, 0.0f }, 0.8f }, { T::DelayStereo, { 0.3f, 0.25f, 0.6f, 0.5f, 0.0f }, 0.18f } } } });
        add(list, "Shimmer Tails", "Keys", 2.0f, hits(35, 240, 0.6f, -42),
            { { Attack, {} }, { Body, { { T::ReverbShimmer, { 0.7f, 0.75f, 0.4f, 0.65f, 0.7f }, 0.35f } } } });
        add(list, "Worn Cassette", "Keys", -1.5f, { { "spectral_sens", 0.55f } },
            { { Harmonic, { { T::TapeSat, { 0.45f, 0.7f, 0.45f, 0.5f, 0.35f } } } }, { Noise, { { T::Bitcrush, { 0.65f, 0.3f, 0.0f, 0.55f, 0.5f }, 0.7f, -2.0f } } } });

        // Synth
        add(list, "Pluck Into Pad", "Synth", 4.0f, hits(30, 260, 0.7f, -40),
            { { Attack, {} }, { Body, { { T::ModulationChorus, { 0.06f, 0.7f, 1.0f, 0.4f, 0.0f }, 0.6f }, { T::ReverbHall, { 0.8f, 0.85f, 0.45f, 0.05f, 0.75f }, 0.45f } } } });
        add(list, "Trance Gate", "Synth", 3.0f, { { "midside_width", 1.2f } },
            { { Mid, { { T::ModulationTremolo, { 0.6f, 1.0f, 1.0f, 0.0f, 0.144f } } } }, { Side, { { T::ModulationTremolo, { 0.6f, 0.8f, 0.6f, 1.0f, 0.36f } }, { T::DelayPingPong, { 0.35f, 0.4f, 1.0f, 0.6f, 0.54f }, 0.35f } } } });
        add(list, "Folded Lead", "Synth", -2.0f, with(crossover(400), { { "lfo1_rate", 0.18f } }),
            { { Low, {} }, { High, { { T::DistortionWavefolder, { 0.25f, 0.4f, 0.15f, 0.6f, 0.4f }, 0.6f }, { T::DelayStereo, { 0.3f, 0.35f, 0.65f, 0.55f, 0.54f }, 0.25f } } } }, { { Lfo1, 1, 0, 0.25f } });
        add(list, "Stepping Filter", "Synth", 1.0f, { { "turing1_sync", 1.0f }, { "turing1_subdiv", 4.0f }, { "turing1_prob", 0.25f }, { "turing1_glide", 0.35f }, { "turing1_length", 1.0f } },
            { { Whole, { { T::FilterDualHPLP, { 0.55f, 0.55f, 0.0f, 0.1f, 0.3f } }, { T::DelayPingPong, { 0.35f, 0.35f, 0.9f, 0.6f, 0.54f }, 0.22f } } } }, { { Turing1, 0, 0, 0.5f } });

        // Vocals
        add(list, "Clear Words", "Vocals", 5.5f, with(hits(16, 110, 0.7f, -42), { { "transientGain", 2.0f } }),
            { { Attack, { { T::EqualizerParametric, { 0.42f, 0.86f, 0.56f, 0.15f, 0.56f } } } }, { Body, { { T::CompressorOpto, { 0.5f, 0.3f, 0.5f, 0.2f, 0.2f } } } } });
        add(list, "Plate Behind", "Vocals", 5.5f, hits(20, 140, 0.6f, -42),
            { { Attack, {} }, { Body, { { T::ReverbPlate, { 0.55f, 0.75f, 0.55f, 0.4f, 0.7f }, 0.28f } } } });
        add(list, "Soft Doubles", "Vocals", 2.5f, {},
            { { Whole, {} }, { Whole, { { T::PitchShifter, { 0.5f, 0.5f, 0.35f, 0.0f, 0.62f } }, { T::EqualizerTilt, { 0.45f, 0.5f, 0.0f, 0.0f, 0.5f }, 1.0f, -8.0f } } } });
        add(list, "Old Radio", "Vocals", -6.5f, {},
            { { Whole, { { T::FilterDualHPLP, { 0.72f, 0.2f, 0.6f, 0.2f, 0.15f } }, { T::DistortionTube, { 0.35f, 0.6f, 0.4f, 0.5f, 0.5f }, 0.7f }, { T::ReverbRoom, { 0.2f, 0.3f, 0.5f, 0.8f, 0.3f }, 0.12f } } } });

        // Ambient
        add(list, "Endless Hall", "Ambient", 6.5f, with(hits(60, 400, 0.7f, -45), { { "transientGain", -8.0f }, { "splitMode", 1.0f } }),
            { { Attack, {} }, { Body, { { T::ReverbHall, { 0.95f, 1.0f, 0.4f, 0.2f, 0.75f }, 0.7f }, { T::ModulationChorus, { 0.03f, 0.4f, 1.0f, 0.4f, 0.0f }, 0.4f } } } });
        add(list, "Grain Cloud", "Ambient", 6.5f, with(hits(40, 300, 0.6f, -42), { { "lfo1_rate", 0.07f } }),
            { { Attack, {} }, { Body, { { T::GlitchGranular, { 0.6f, 0.6f, 0.25f, 0.9f, 0.0f }, 0.7f }, { T::ReverbHall, { 0.85f, 0.9f, 0.4f, 0.1f, 0.7f }, 0.5f } } } }, { { Lfo1, 1, 0, 0.35f } });
        add(list, "Under Water", "Ambient", 5.5f, { { "lfo1_rate", 0.12f }, { "lfo2_rate", 0.31f } },
            { { Whole, { { T::FilterDualHPLP, { 0.42f, 0.35f, 0.0f, 0.1f, 0.0f } }, { T::ModulationChorus, { 0.05f, 0.9f, 0.8f, 0.5f, 0.0f }, 0.6f }, { T::ReverbHall, { 0.8f, 0.9f, 0.2f, 0.1f, 0.7f }, 0.4f } } } },
            { { Lfo1, 0, 0, 0.18f }, { Lfo2, 0, 0, 0.06f } });
        add(list, "Notes Stay, Noise Drifts", "Ambient", 6.0f, { { "spectral_sens", 0.5f }, { "spectral_smooth", 30.0f } },
            { { Harmonic, { { T::ReverbPlate, { 0.7f, 0.8f, 0.4f, 0.4f, 0.7f }, 0.3f } } }, { Noise, { { T::DelayPingPong, { 0.45f, 0.65f, 1.0f, 0.45f, 0.0f }, 0.7f }, { T::ReverbShimmer, { 0.8f, 0.75f, 0.45f, 0.6f, 0.7f }, 0.5f } } } });

        // Glitch
        add(list, "Backwards Tails", "Glitch", 9.0f, hits(20, 140, 0.8f, -34),
            { { Attack, {} }, { Body, { { T::GlitchReverse, { 0.25f, 0.4f, 0.1f, 0.2f, 0.36f }, 0.8f }, { T::ReverbRoom, { 0.5f, 0.7f, 0.4f, 0.4f, 0.7f }, 0.25f } } } });
        add(list, "Tape Stops", "Glitch", 2.0f, {},
            { { Whole, { { T::GlitchTapeStop, { 0.67f, 0.35f, 0.4f, 0.4f, 0.0f } }, { T::TapeSat, { 0.4f, 0.5f, 0.15f, 0.2f, 0.3f }, 0.6f } } } });
        add(list, "Random Crusher", "Glitch", 5.0f, with(hits(14, 120, 0.8f, -34), { { "turing1_sync", 1.0f }, { "turing1_subdiv", 4.0f }, { "turing1_prob", 0.6f }, { "turing2_sync", 1.0f }, { "turing2_subdiv", 3.0f }, { "turing2_prob", 0.4f } }),
            { { Attack, { { T::Bitcrush, { 0.45f, 0.35f, 0.1f, 0.8f, 0.0f }, 0.8f } } }, { Body, { { T::FrequencyShifter, { 0.5f, 0.6f, 0.9f, 0.3f, 0.8f }, 0.5f } } } }, { { Turing1, 0, 1, 0.6f }, { Turing2, 1, 0, 0.12f } });
        add(list, "Stutter the Top", "Glitch", 5.5f, crossover(500),
            { { Low, {} }, { High, { { T::GlitchStutter, { 0.25f, 0.55f, 0.3f, 0.6f, 0.144f }, 0.9f }, { T::ModulationFlanger, { 0.04f, 0.6f, 0.3f, 0.7f, 0.0f }, 0.35f } } } });

        // Mix
        add(list, "Gentle Glue", "Mix", -1.5f, with(hits(25, 160, 0.6f, -36), { { "transientGain", 1.0f } }),
            { { Attack, {} }, { Body, { { T::CompressorVCA, { 0.55f, 0.08f, 0.5f, 0.35f, 0.15f } }, { T::TapeSat, { 0.25f, 0.45f, 0.0f, 0.0f, 0.25f }, 0.5f } } } });
        add(list, "Wide Air", "Mix", 3.0f, { { "midside_width", 1.1f } },
            { { Mid, {} }, { Side, { { T::EqualizerTilt, { 0.58f, 0.6f, 0.2f, 0.0f, 0.5f } }, { T::ReverbRoom, { 0.3f, 0.5f, 0.4f, 0.5f, 0.8f }, 0.12f } } } });
        add(list, "Firm Low End", "Mix", 0.5f, crossover(120),
            { { Low, { { T::CompressorVCA, { 0.5f, 0.2f, 0.6f, 0.25f, 0.2f } }, { T::DistortionTube, { 0.12f, 0.4f, 0.2f, 0.5f, 0.6f }, 0.35f } } }, { High, {} } });
    }
};
