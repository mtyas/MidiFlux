#pragma once

#include <array>
#include <atomic>
#include <vector>
#include <utility>
#include <juce_audio_basics/juce_audio_basics.h>
#include "CrossModVoice.h"
#include "LFO.h"
#include "ModMatrix.h"
#include "StepModulator.h"
#include "InputFollower.h"
#include "Effects/FxChain.h"
#include "../Parameters/ParameterIDs.h"

class CrossModEngine
{
public:
    static constexpr int NUM_VOICES = 16;

    CrossModEngine() = default;

    void prepare(double sampleRate, int maxBlockSize = 512)
    {
        currentSampleRate = sampleRate;
        for (auto& voice : voices)
        {
            voice.setSampleRate(sampleRate);
        }
        lfo1.setSampleRate(sampleRate);
        lfo2.setSampleRate(sampleRate);
        fxChain.prepare(sampleRate);
        noteStack.reserve(128);
        monoScratch.assign((size_t) std::max(1, maxBlockSize), 0.0f);
        reset();
    }

    void reset()
    {
        for (auto& voice : voices)
        {
            voice.reset();
        }
        noteStack.clear();
        sustainPedal = false;
        clearSustainedNotes();
        mpe.reset();

        for (int i = 0; i < NUM_VOICES; ++i)
            voices[i].setSeed(0x9e3779b9u * (uint32_t) (i + 3));
        lfo1.setSeed(0x51ed270bu);
        lfo2.setSeed(0xa3b195c5u);
        lfo1.resetPhase();
        lfo2.resetPhase();
        fxChain.reset();
        lastPlayedMidiNote = -1.0f;
    }

    void setBpm(double bpm)
    {
        currentBpm = bpm;
    }

    void setVoiceMode(VoiceMode mode)
    {
        if (currentVoiceMode != mode)
        {
            allNotesOff();
            noteStack.clear();
            currentVoiceMode = mode;
        }
    }

    /** Settings that take effect when a note starts. Call before passing on the block's notes. */
    void setNoteStartParameters(VoiceMode mode, float glide1Sec, float glide2Sec, bool retrigLfo1, bool retrigLfo2)
    {
        setVoiceMode(mode);
        currentGlide1Sec = glide1Sec;
        currentGlide2Sec = glide2Sec;
        lfo1Retrig = retrigLfo1;
        lfo2Retrig = retrigLfo2;
    }

    void setSustainPedal(bool down)
    {
        sustainPedal = down;
        if (down) return;

        for (int channel = 0; channel <= 16; ++channel)
            for (int note = 0; note < 128; ++note)
                if (std::exchange(sustainedNotes[(size_t) channel][(size_t) note], false))
                    releaseNote(note, channel);
    }

    void setFilterModel(FilterModel model)
    {
        if (model == currentFilterModel) return;
        currentFilterModel = model;
        for (auto& voice : voices)
            voice.setFilterModel(model);
    }

    /** Extra detuned voices for every key in the poly modes. The number counts for the notes that follow. */
    void setUnison(int voicesPerNote, float detuneCents, float width) noexcept
    {
        unisonVoices = std::clamp(voicesPerNote, 1, 4);
        unisonDetune = detuneCents * 0.01f;
        unisonWidth = width;
    }

    StepModulator& getStepModulator() noexcept { return stepModulator; }
    InputFollower& getInputFollower() noexcept { return inputFollower; }
    /** Which sample of the input the next call to processBlock starts with */
    void setInputPosition(int sample) noexcept { inputPosition = sample; }
    void setStepRoute(ModDestination destination, float amount) noexcept
    {
        stepDestination = std::abs(amount) > 0.0001f ? destination : ModDestination::None;
        stepAmount = amount;
    }

    MpeInput& getMpe() noexcept { return mpe; }
    NoteTuning& getTuning() noexcept { return tuning; }

    void setDrawnWave(int oscillator, std::shared_ptr<const WaveTable> table) { waveSlots[(size_t) oscillator].set(std::move(table)); }

    void setDrawnWaveUse(bool use1, float position1, bool use2, float position2) noexcept
    {
        const auto* table1 = waveSlots[0].get();
        const auto* table2 = waveSlots[1].get();
        for (auto& voice : voices)
            voice.setDrawnWaves(use1 ? table1 : nullptr, position1, use2 ? table2 : nullptr, position2);
    }

    /** channel is only given with MPE, where each key has its own */
    void noteOn(int midiNote, float velocity, int channel = 0)
    {
        if (velocity <= 0.001f)
        {
            noteOff(midiNote, channel);
            return;
        }

        if (tuning.isActive() && !tuning.isNoteUsed(midiNote))
            return;

        sustainedNotes[(size_t) channel][(size_t) (midiNote & 127)] = false;

        // LFO retriggering
        if (lfo1Retrig) lfo1.resetPhase();
        if (lfo2Retrig) lfo2.resetPhase();

        if (currentVoiceMode == VoiceMode::Mono)
        {
            bool isLegato = !noteStack.empty() && voices[0].isActive();
            removeFromNoteStack(midiNote);
            noteStack.push_back({ midiNote, velocity, channel });

            voices[0].noteOn(midiNote, velocity, isLegato, currentGlide1Sec, currentGlide2Sec, lastPlayedMidiNote);
            voices[0].setChannel(channel);
        }
        else if (currentVoiceMode == VoiceMode::MonoUnison)
        {
            bool isLegato = !noteStack.empty() && voices[0].isActive();
            removeFromNoteStack(midiNote);
            noteStack.push_back({ midiNote, velocity, channel });

            constexpr int UNISON_COUNT = 8;
            for (int u = 0; u < UNISON_COUNT; ++u)
            {
                if (!isLegato && !voices[u].isActive())
                {
                    float phi = (float)u * (6.2831853f / 8.0f);
                    voices[u].setInitialPhase(phi, phi + 1.5707963f, phi * 0.5f);
                }
                voices[u].noteOn(midiNote, velocity, isLegato, currentGlide1Sec, currentGlide2Sec, lastPlayedMidiNote);
                voices[u].setChannel(channel);
            }
        }
        else
        {
            // Polyphonic modes (PolyMultiMono, CyclicRing, SympatheticAll, RootDriver, ChaosDiffuse)
            for (int u = 0; u < unisonVoices; ++u)
            {
                const float place = unisonVoices > 1 ? 2.0f * (float) u / (float) (unisonVoices - 1) - 1.0f : 0.0f;
                int voiceIndex = findVoicePlayingNote(midiNote, channel, place);
                if (voiceIndex < 0)
                    voiceIndex = findFreeVoiceIndex();
                if (unisonVoices > 1 && !voices[voiceIndex].isActive())
                    voices[voiceIndex].setInitialPhase(1.7f * (float) u, 2.9f * (float) u, 0.6f * (float) u);
                unisonPlace[(size_t) voiceIndex] = place;
                unisonGain[(size_t) voiceIndex] = 1.0f / std::sqrt((float) unisonVoices);
                voices[voiceIndex].noteOn(midiNote, velocity, false, currentGlide1Sec, currentGlide2Sec, lastPlayedMidiNote);
                voices[voiceIndex].setChannel(channel);
                voiceAge[voiceIndex] = ++voiceAgeCounter;
            }
        }
        lastPlayedMidiNote = (float)midiNote;
    }

    void noteOff(int midiNote, int channel = 0)
    {
        if (sustainPedal)
            sustainedNotes[(size_t) channel][(size_t) (midiNote & 127)] = true;
        else
            releaseNote(midiNote, channel);
    }

    void releaseNote(int midiNote, int channel = 0)
    {
        if (currentVoiceMode == VoiceMode::Mono)
        {
            removeFromNoteStack(midiNote);
            if (noteStack.empty())
            {
                voices[0].noteOff();
            }
            else
            {
                auto& lastNote = noteStack.back();
                voices[0].noteOn(lastNote.first, lastNote.second, true, currentGlide1Sec, currentGlide2Sec, lastPlayedMidiNote);
                voices[0].setChannel(lastNote.channel);
                lastPlayedMidiNote = (float)lastNote.first;
            }
        }
        else if (currentVoiceMode == VoiceMode::MonoUnison)
        {
            removeFromNoteStack(midiNote);
            if (noteStack.empty())
            {
                constexpr int UNISON_COUNT = 8;
                for (int u = 0; u < UNISON_COUNT; ++u)
                    voices[u].noteOff();
            }
            else
            {
                auto& lastNote = noteStack.back();
                constexpr int UNISON_COUNT = 8;
                for (int u = 0; u < UNISON_COUNT; ++u)
                {
                    voices[u].noteOn(lastNote.first, lastNote.second, true, currentGlide1Sec, currentGlide2Sec, lastPlayedMidiNote);
                    voices[u].setChannel(lastNote.channel);
                }
                lastPlayedMidiNote = (float)lastNote.first;
            }
        }
        else
        {
            for (int i = 0; i < NUM_VOICES; ++i)
            {
                if (voices[i].isActive() && voices[i].getActiveMidiNote() == midiNote && voices[i].getChannel() == channel)
                {
                    voices[i].noteOff();
                }
            }
        }
    }

    void allNotesOff()
    {
        for (auto& voice : voices)
        {
            voice.noteOff();
        }
        sustainPedal = false;
        clearSustainedNotes();
        noteStack.clear();
    }

    void setPitchBend(float normalizedBipolar)
    {
        pitchBend = std::clamp(normalizedBipolar, -1.0f, 1.0f);
    }

    void setModWheel(float normalized0to1)
    {
        modWheel = std::clamp(normalized0to1, 0.0f, 1.0f);
    }

    void setAftertouch(float normalized0to1)
    {
        aftertouch = std::clamp(normalized0to1, 0.0f, 1.0f);
    }

    void setModMatrixSlot(int slotIndex, ModSource src, ModDestination dest, float amount, ModCurve curve = ModCurve::Linear)
    {
        modMatrix.setSlot(slotIndex, src, dest, amount, curve);
    }

    // Process a block of stereo audio
    void processBlock(juce::AudioBuffer<float>& buffer,
                      VoiceMode voiceMode, CrossModMode crossModMode,
                      float osc1GlideSec, float osc2GlideSec, float voiceCrossModDepth,
                      OscWaveform osc1Waveform, int osc1Coarse, float osc1Fine, float osc1Level,
                      OscWaveform osc2Waveform, int osc2Coarse, float osc2Fine, float osc2Level,
                      OscWaveform subOscWaveform, SubOscOctave subOscOctave, float subOscLevel,
                      float crossMod1to2, float crossMod2to1,
                      float filterCutoff, float filterResonance, FilterType filterType,
                      float filterDrive, float filterKeyTrack, float filterEnvAmt,
                      float ampA, float ampD, float ampS, float ampR,
                      float filtA, float filtD, float filtS, float filtR,
                      float modA, float modD, float modS, float modR,
                      float lfo1Rate, LFOShape lfo1Shape, bool lfo1Sync, int lfo1SyncRate, bool lfo1Retr,
                      float lfo2Rate, LFOShape lfo2Shape, bool lfo2Sync, int lfo2SyncRate, bool lfo2Retr,
                      float masterVolume, float masterPan, float stereoWidth, float vcaWarmth,
                      FxOrder fxOrder,
                      ModFxType modType, float modRate, float modDepth, float modFeedback, float modMix,
                      DelayFxType delayType, float delayTime, float delayFeedback, float delayTone, float delayMix,
                      bool delaySync, int delaySyncRate,
                      ReverbFxType reverbType, float reverbDecay, float reverbDamping, float reverbTone, float reverbMix)
    {
        if (currentVoiceMode != voiceMode)
        {
            allNotesOff();
            noteStack.clear();
            currentVoiceMode = voiceMode;
        }

        currentGlide1Sec = osc1GlideSec;
        currentGlide2Sec = osc2GlideSec;
        lfo1Retrig = lfo1Retr;
        lfo2Retrig = lfo2Retr;

        // Configure LFOs
        lfo1.setShape(lfo1Shape);
        lfo1.setRateHz(lfo1Rate);
        lfo1.setBpmAndSync(currentBpm, lfo1Sync, lfo1SyncRate);

        lfo2.setShape(lfo2Shape);
        lfo2.setRateHz(lfo2Rate);
        lfo2.setBpmAndSync(currentBpm, lfo2Sync, lfo2SyncRate);

        int numSamples = buffer.getNumSamples();
        if (numSamples <= 0) return;

        float* channelDataL = buffer.getWritePointer(0);
        float* channelDataR = (buffer.getNumChannels() > 1) ? buffer.getWritePointer(1) : nullptr;

        tuning.update();
        for (auto& voice : voices)
        {
            voice.setTuning(tuning.isActive() ? &tuning : nullptr);
            voice.setExpression(mpe.get(voice.getChannel()));
        }

        // Track active voice indices for voice-crossmod ring / unison
        ActiveVoices activeIndices;

        for (int sample = 0; sample < numSamples; ++sample)
        {
            // Collect currently active voices
            activeIndices.clear();
            if (voiceMode == VoiceMode::Mono)
            {
                if (voices[0].isActive())
                    activeIndices.push_back(0);
            }
            else if (voiceMode == VoiceMode::MonoUnison)
            {
                for (int i = 0; i < 8; ++i)
                {
                    if (voices[i].isActive())
                        activeIndices.push_back(i);
                }
            }
            else
            {
                for (int i = 0; i < NUM_VOICES; ++i)
                {
                    if (voices[i].isActive())
                        activeIndices.push_back(i);
                }
            }

            // Set up inter-voice coupling in poly cross-mod modes
            bool isCrossModPoly = (voiceMode == VoiceMode::CyclicRing ||
                                   voiceMode == VoiceMode::SympatheticAll ||
                                   voiceMode == VoiceMode::RootDriver ||
                                   voiceMode == VoiceMode::ChaosDiffuse);

            if (isCrossModPoly && activeIndices.size() > 1)
                coupleVoices(activeIndices, voiceMode);
            else
                for (int idx : activeIndices)
                    voices[(size_t) idx].setInterVoiceInput(0.0f);

            // Evaluate global LFOs
            float lfo1Sample = lfo1.getNextSample(globalLfo1RateOffset);
            float lfo2Sample = lfo2.getNextSample(globalLfo2RateOffset);
            const float stepSample = stepModulator.next();
            const float audioIn = inputFollower.at(inputPosition + sample);

            float sumL = 0.0f;
            float sumR = 0.0f;

            for (int idx : activeIndices)
            {
                auto& voice = voices[idx];

                // Gather modulation sources for this voice
                ModSourceValues sources;
                voice.fillModSources(sources, lfo1Sample, lfo2Sample, modWheel, pitchBend, aftertouch);
                sources.audioIn = audioIn;

                // Evaluate modulation matrix for this voice
                ModDestinationOffsets offsets;
                modMatrix.evaluate(sources, offsets);

                // If in MonoUnison mode, apply unison detune and stereo spread
                if (voiceMode == VoiceMode::MonoUnison)
                {
                    float spreadFactor = ((float)idx - 3.5f) / 3.5f; // -1.0 to +1.0
                    float unisonDetuneSemis = spreadFactor * (voiceCrossModDepth * 12.0f); // up to +/- 12 semitones!
                    float unisonPanOffset = spreadFactor * 0.75f; // stereo width spread

                    offsets.osc1PitchSemis += unisonDetuneSemis;
                    offsets.osc2PitchSemis += unisonDetuneSemis;
                    offsets.vcaPan += unisonPanOffset;
                }

                else
                {
                    const float place = unisonPlace[(size_t) idx];
                    offsets.osc1PitchSemis += place * unisonDetune;
                    offsets.osc2PitchSemis += place * unisonDetune;
                    offsets.vcaPan += place * unisonWidth;
                }

                if (stepDestination != ModDestination::None)
                    ModMatrix::add(stepDestination, stepSample * stepAmount, offsets);

                // Update LFO rate modulation from matrix if any
                globalLfo1RateOffset = offsets.lfo1RateMod;
                globalLfo2RateOffset = offsets.lfo2RateMod;

                float vL = 0.0f;
                float vR = 0.0f;
                voice.renderNextSample(vL, vR, offsets,
                                       lfo1Sample, lfo2Sample, modWheel, pitchBend, aftertouch,
                                       osc1GlideSec, osc2GlideSec, stereoWidth,
                                       crossModMode,
                                       osc1Waveform, osc1Coarse, osc1Fine, osc1Level,
                                       osc2Waveform, osc2Coarse, osc2Fine, osc2Level,
                                       subOscWaveform, subOscOctave, subOscLevel,
                                       crossMod1to2, crossMod2to1,
                                       voiceCrossModDepth,
                                       filterCutoff, filterResonance, filterType,
                                       filterDrive, filterKeyTrack, filterEnvAmt,
                                       masterVolume, masterPan, vcaWarmth);

                if (voiceMode == VoiceMode::MonoUnison)
                {
                    vL *= 0.22f;
                    vR *= 0.22f;
                }
                else
                {
                    vL *= unisonGain[(size_t) idx];
                    vR *= unisonGain[(size_t) idx];
                }

                sumL += vL;
                sumR += vR;
            }

            channelDataL[sample] += sumL;
            if (channelDataR)
            {
                channelDataR[sample] += sumR;
            }

            // Record Pre-FX stereo scope samples
            preFxScopeBufferL[scopeWriteIdx] = channelDataL[sample];
            preFxScopeBufferR[scopeWriteIdx] = (channelDataR != nullptr) ? channelDataR[sample] : channelDataL[sample];
            scopeWriteIdx = (scopeWriteIdx + 1) % SCOPE_BUFFER_SIZE;
        }

        // 6. Master / Global Modulation Matrix Evaluation for FX & Voice Cross-Mod
        ModSourceValues masterSources;
        const int newLeader = findLeader(activeIndices);
        const bool jumped = std::exchange(leader, newLeader) != newLeader;
        const float glideTime = newLeader >= 0 && voices[(size_t) newLeader].isKeyDown() ? 0.004f : 0.06f; // a new note counts at once
        const float keep = std::exp(-(float) numSamples / (glideTime * (float) currentSampleRate));
        if (newLeader >= 0)
        {
            voices[(size_t) newLeader].fillModSources(masterSources,
                                                        lfo1.getLastOutput(), lfo2.getLastOutput(),
                                                        modWheel, pitchBend, aftertouch);
        }
        else
        {
            masterSources.lfo1 = lfo1.getLastOutput();
            masterSources.lfo2 = lfo2.getLastOutput();
            masterSources.modWheel = modWheel;
            masterSources.pitchBend = pitchBend;
            masterSources.aftertouch = aftertouch;
        }
        {
            float* const perNote[] = { &masterSources.ampEnv, &masterSources.filterEnv, &masterSources.modEnv, &masterSources.randomSH, &masterSources.velocity, &masterSources.keyTrack };
            for (size_t i = 0; i < followed.size(); ++i)
                *perNote[i] = followed[i].next(*perNote[i], jumped, keep);
        }
        masterSources.audioIn = inputFollower.at(inputPosition + numSamples - 1);

        ModDestinationOffsets masterOffsets;
        modMatrix.evaluate(masterSources, masterOffsets);
        if (stepDestination != ModDestination::None)
            ModMatrix::add(stepDestination, stepModulator.getCurrent() * stepAmount, masterOffsets);
        for (size_t i = 0; i < shownOffsets.size(); ++i)
            shownOffsets[i].store(getOffset(masterOffsets, static_cast<ModDestination>(i)), std::memory_order_relaxed);
        for (size_t i = 0; i < shownSources.size(); ++i)
            shownSources[i].store(masterSources.get(static_cast<ModSource>(i)), std::memory_order_relaxed);
        const float octavesUp = followedCutoff.next(newLeader < 0 ? 0.0f : std::log2(std::max(1.0f, voices[(size_t) newLeader].getCurrentCutoff()) / filterCutoff), jumped, keep);
        shownCutoff.store(newLeader < 0 && std::abs(octavesUp) < 0.02f ? 0.0f : filterCutoff * std::exp2(octavesUp), std::memory_order_relaxed);

        // Apply matrix offsets to all FX parameters
        float effModRate = std::clamp(modRate + masterOffsets.modFxRate, 0.05f, 15.0f);
        float effModDepth = std::clamp(modDepth + masterOffsets.modFxDepth, 0.0f, 1.0f);
        float effModFeedback = std::clamp(modFeedback + masterOffsets.modFxFeedback, 0.0f, 0.95f);
        float effModMix = std::clamp(modMix + masterOffsets.modFxMix, 0.0f, 1.0f);

        float effDelayTime = std::clamp(delayTime + masterOffsets.delayFxTime, 0.01f, 1.8f);
        float effDelayFeedback = std::clamp(delayFeedback + masterOffsets.delayFxFeedback, 0.0f, 0.95f);
        float effDelayTone = std::clamp(delayTone + masterOffsets.delayFxTone, 0.0f, 1.0f);
        float effDelayMix = std::clamp(delayMix + masterOffsets.delayFxMix, 0.0f, 1.0f);

        float effReverbDecay = std::clamp(reverbDecay + masterOffsets.reverbFxDecay, 0.1f, 10.0f);
        float effReverbDamping = std::clamp(reverbDamping + masterOffsets.reverbFxDamping, 0.0f, 1.0f);
        float effReverbTone = std::clamp(reverbTone + masterOffsets.reverbFxTone, 0.0f, 1.0f);
        float effReverbMix = std::clamp(reverbMix + masterOffsets.reverbFxMix, 0.0f, 1.0f);

        // Run Master FX Chain
        fxChain.setDelayBpmAndSync(currentBpm, delaySync, delaySyncRate);
        if (channelDataR != nullptr)
        {
            fxChain.process(channelDataL, channelDataR, numSamples,
                            fxOrder,
                            modType, effModRate, effModDepth, effModFeedback, effModMix,
                            delayType, effDelayTime, effDelayFeedback, effDelayTone, effDelayMix,
                            reverbType, effReverbDecay, effReverbDamping, effReverbTone, effReverbMix);

            lastMasterL = channelDataL[numSamples - 1];
            lastMasterR = channelDataR[numSamples - 1];
            notePeak(0, buffer.getMagnitude(0, 0, numSamples));
            notePeak(1, buffer.getMagnitude(1, 0, numSamples));

            // Record Post-FX stereo scope samples
            int recStart = (scopeWriteIdx - numSamples + SCOPE_BUFFER_SIZE) % SCOPE_BUFFER_SIZE;
            for (int s = 0; s < numSamples; ++s)
            {
                int idx = (recStart + s) % SCOPE_BUFFER_SIZE;
                postFxScopeBufferL[idx] = channelDataL[s];
                postFxScopeBufferR[idx] = channelDataR[s];
            }
        }
        else
        {
            if ((int) monoScratch.size() < numSamples)
                monoScratch.resize((size_t) numSamples); // only if the host exceeds its own maximum
            std::copy_n(channelDataL, numSamples, monoScratch.data());
            fxChain.process(channelDataL, monoScratch.data(), numSamples,
                            fxOrder,
                            modType, effModRate, effModDepth, effModFeedback, effModMix,
                            delayType, effDelayTime, effDelayFeedback, effDelayTone, effDelayMix,
                            reverbType, effReverbDecay, effReverbDamping, effReverbTone, effReverbMix);

            lastMasterL = channelDataL[numSamples - 1];
            lastMasterR = lastMasterL;
            for (int channel : { 0, 1 })
                notePeak(channel, buffer.getMagnitude(0, 0, numSamples));

            int recStart = (scopeWriteIdx - numSamples + SCOPE_BUFFER_SIZE) % SCOPE_BUFFER_SIZE;
            for (int s = 0; s < numSamples; ++s)
            {
                int idx = (recStart + s) % SCOPE_BUFFER_SIZE;
                postFxScopeBufferL[idx] = channelDataL[s];
                postFxScopeBufferR[idx] = channelDataL[s];
            }
        }
    }

    /** What the matrix and the steps add to a destination, in its own units; for the newest voice */
    float getShownOffset(ModDestination destination) const noexcept { return shownOffsets[(size_t) destination].load(std::memory_order_relaxed); }
    float getShownSource(ModSource source) const noexcept { return shownSources[(size_t) source].load(std::memory_order_relaxed); }
    float getShownStep() const noexcept { return stepModulator.getCurrent(); }
    /** Where the filter of the newest voice is, or 0 when nothing plays */
    float getShownCutoff() const noexcept { return shownCutoff.load(std::memory_order_relaxed); }
    float getLfoPhase(int lfo) const noexcept { return lfo == 0 ? lfo1.getPhase() : lfo2.getPhase(); }
    double getSampleRate() const noexcept { return currentSampleRate; }

    /** The highest level since the last call */
    float takePeak(int channel) noexcept { return peaks[(size_t) channel].exchange(0.0f, std::memory_order_relaxed); }

    void updateVoiceEnvelopeParameters(float ampA, float ampD, float ampS, float ampR,
                                       float filtA, float filtD, float filtS, float filtR,
                                       float modA, float modD, float modS, float modR)
    {
        for (auto& voice : voices)
        {
            voiceSetEnvelopes(voice, ampA, ampD, ampS, ampR,
                              filtA, filtD, filtS, filtR,
                              modA, modD, modS, modR);
        }
    }

    // Voice activity mask for UI LEDs
    uint32_t getActiveVoiceMask() const
    {
        uint32_t mask = 0;
        for (int i = 0; i < NUM_VOICES; ++i)
        {
            if (voices[i].isActive())
                mask |= (1u << i);
        }
        return mask;
    }

    /** For the window, like the mask: envelope 0 = amp, 1 = filter, 2 = mod */
    struct EnvelopeState { Envelope::State state; float level; };
    EnvelopeState getEnvelopeState(int voice, int envelope) const
    {
        const auto& e = voices[voice].getEnvelope(envelope);
        return { voices[voice].isActive() ? e.getState() : Envelope::State::Idle, e.getCurrentLevel() };
    }

    float getLastOutputL() const { return lastMasterL; }
    float getLastOutputR() const { return lastMasterR; }
    float getLfo1Output() const { return lfo1.getLastOutput(); }
    float getLfo2Output() const { return lfo2.getLastOutput(); }

    void copyPreFxScope(float* destL, float* destR, int numSamples) const
    {
        for (int i = 0; i < numSamples; ++i)
        {
            int idx = (scopeWriteIdx - numSamples + i + SCOPE_BUFFER_SIZE) % SCOPE_BUFFER_SIZE;
            destL[i] = preFxScopeBufferL[idx];
            destR[i] = preFxScopeBufferR[idx];
        }
    }

    void copyPostFxScope(float* destL, float* destR, int numSamples) const
    {
        for (int i = 0; i < numSamples; ++i)
        {
            int idx = (scopeWriteIdx - numSamples + i + SCOPE_BUFFER_SIZE) % SCOPE_BUFFER_SIZE;
            destL[i] = postFxScopeBufferL[idx];
            destR[i] = postFxScopeBufferR[idx];
        }
    }

private:
    /** Fixed-size list of the voices sounding right now */
    struct ActiveVoices
    {
        void clear() noexcept { count = 0; }
        void push_back(int voice) noexcept { index[count++] = voice; }
        bool empty() const noexcept { return count == 0; }
        size_t size() const noexcept { return count; }
        int back() const noexcept { return index[count - 1]; }
        int operator[](size_t i) const noexcept { return index[i]; }
        const int* begin() const noexcept { return index.data(); }
        const int* end() const noexcept { return index.data() + count; }

        std::array<int, NUM_VOICES> index {};
        size_t count = 0;
    };

    /** Lets the voices modulate each other. A released voice lets go as it fades, and the voice behind it in the ring (or
        the next lowest note) takes its place little by little, so that nothing jumps when it falls silent. */
    void coupleVoices(const ActiveVoices& active, VoiceMode mode) noexcept
    {
        const size_t M = active.size();
        std::array<float, NUM_VOICES> signal {}, presence {};
        float totalPresence = 0.0f;
        for (size_t k = 0; k < M; ++k)
        {
            const auto& voice = voices[(size_t) active[k]];
            signal[k] = voice.getVoiceOutputForCoupling();
            presence[k] = voice.getPresence();
            totalPresence += presence[k];
        }

        // The neighbour in the ring, seen through those that are fading. `there`: how much of a neighbour there is
        const auto neighbour = [&](size_t k, size_t step, float& there)
        {
            float sum = 0.0f, left = 1.0f;
            for (size_t j = (k + step) % M; j != k && left > 1.0e-4f; j = (j + step) % M)
            {
                sum += left * presence[j] * signal[j];
                left *= 1.0f - presence[j];
            }
            there = 1.0f - left;
            return sum;
        };

        switch (mode)
        {
            case VoiceMode::CyclicRing:
                for (size_t k = 0; k < M; ++k)
                {
                    float there = 0.0f;
                    const float previous = neighbour(k, M - 1, there);
                    voices[(size_t) active[k]].setInterVoiceInput(previous * 0.5f, 0.0f, previous * 1.5f, there);
                }
                break;

            case VoiceMode::SympatheticAll:
            {
                float sum = 0.0f;
                for (size_t k = 0; k < M; ++k)
                    sum += presence[k] * signal[k];
                for (size_t k = 0; k < M; ++k)
                {
                    const float others = (sum - presence[k] * signal[k]) / std::max(1.0f, totalPresence - presence[k]);
                    voices[(size_t) active[k]].setInterVoiceInput(others * 0.4f, others * 1.8f);
                }
                break;
            }

            case VoiceMode::RootDriver:
            {
                std::array<size_t, NUM_VOICES> order {}; // from the lowest note up; insertion sort, they are few
                for (size_t k = 0; k < M; ++k)
                {
                    size_t at = k;
                    const float pitch = voices[(size_t) active[k]].getTargetMidiNote();
                    for (; at > 0 && voices[(size_t) active[order[at - 1]]].getTargetMidiNote() > pitch; --at)
                        order[at] = order[at - 1];
                    order[at] = k;
                }
                float upper = 0.0f, upperPresence = 0.0f;
                for (size_t k = 0; k < M; ++k)
                {
                    upper += presence[k] * signal[k] * signal[k];
                    upperPresence += presence[k];
                }
                float root = 0.0f, rootless = 1.0f; // rootless: how much room the lower notes leave to be the root
                for (size_t i = 0; i < M; ++i)
                {
                    const size_t k = order[i];
                    upper -= presence[k] * signal[k] * signal[k];
                    upperPresence -= presence[k];
                    const float back = std::max(0.0f, upper) / std::max(1.0f, upperPresence);
                    voices[(size_t) active[k]].setInterVoiceInput(root * 2.2f + rootless * back * 0.35f);
                    root += rootless * presence[k] * signal[k];
                    rootless *= 1.0f - presence[k];
                }
                break;
            }

            case VoiceMode::ChaosDiffuse:
                for (size_t k = 0; k < M; ++k)
                {
                    float there = 0.0f;
                    const float previous = neighbour(k, M - 1, there), next = neighbour(k, 1, there), own = signal[k];
                    const float chaos = there * (std::tanh((next - previous) * 2.5f) + 0.35f * std::sin(next * 6.28f) - 0.2f * own * own * own);
                    voices[(size_t) active[k]].setInterVoiceInput(chaos * 1.4f, std::abs(chaos) * 0.6f);
                }
                break;

            default: break;
        }
    }

    /** The voice that the window and the effects follow: the newest one whose key is down, or else the newest that sounds */
    int findLeader(const ActiveVoices& active) const noexcept
    {
        int best = -1;
        for (int i : active)
            if (best < 0 || std::make_pair(voices[(size_t) i].isKeyDown(), voiceAge[(size_t) i]) > std::make_pair(voices[(size_t) best].isKeyDown(), voiceAge[(size_t) best]))
                best = i;
        return best;
    }

    /** Follows a value of the leading voice. When another voice takes the lead, or none is left, it glides there */
    struct Followed
    {
        float next(float target, bool jumped, float keep) noexcept
        {
            difference = jumped ? value - target : difference;
            difference *= keep;
            if (std::abs(difference) < 1.0e-4f) difference = 0.0f;
            return value = target + difference;
        }
        float value = 0.0f, difference = 0.0f;
    };
    std::array<Followed, 6> followed;
    Followed followedCutoff; // in octaves above the CUTOFF knob
    int leader = -1;

    std::array<std::atomic<float>, (size_t) ModDestination::Count> shownOffsets {};
    std::array<std::atomic<float>, (size_t) ModSource::Count> shownSources {};
    std::array<std::atomic<float>, 2> peaks {};
    std::atomic<float> shownCutoff { 0.0f };
    void notePeak(int channel, float level) noexcept
    {
        auto& peak = peaks[(size_t) channel];
        if (level > peak.load(std::memory_order_relaxed))
            peak.store(level, std::memory_order_relaxed);
    }

    bool sustainPedal = false;
    std::array<std::array<bool, 128>, 17> sustainedNotes {};
    void clearSustainedNotes() noexcept { for (auto& channel : sustainedNotes) channel.fill(false); }

    MpeInput mpe;
    NoteTuning tuning;
    std::array<WaveTableSlot, 2> waveSlots;
    std::vector<float> monoScratch;

    void removeFromNoteStack(int midiNote)
    {
        noteStack.erase(
            std::remove_if(noteStack.begin(), noteStack.end(),
                           [midiNote](const HeldNote& p) { return p.first == midiNote; }),
            noteStack.end());
    }

    int findVoicePlayingNote(int midiNote, int channel, float place)
    {
        for (int i = 0; i < NUM_VOICES; ++i)
        {
            if (voices[i].isActive() && voices[i].getActiveMidiNote() == midiNote && voices[i].getChannel() == channel
                && unisonPlace[(size_t) i] == place)
                return i;
        }
        return -1;
    }

    int findFreeVoiceIndex()
    {
        // 1. Look for inactive voice
        for (int i = 0; i < NUM_VOICES; ++i)
        {
            if (!voices[i].isActive())
                return i;
        }

        // 2. Otherwise steal the oldest one that is only ringing out, or else the oldest
        int releasedIdx = -1;
        for (int i = 0; i < NUM_VOICES; ++i)
            if (!voices[i].isKeyDown() && (releasedIdx < 0 || voiceAge[i] < voiceAge[releasedIdx]))
                releasedIdx = i;
        if (releasedIdx >= 0)
            return releasedIdx;

        int oldestIdx = 0;
        uint64_t oldestAge = UINT64_MAX;
        for (int i = 0; i < NUM_VOICES; ++i)
        {
            if (voiceAge[i] < oldestAge)
            {
                oldestAge = voiceAge[i];
                oldestIdx = i;
            }
        }
        return oldestIdx;
    }

    void voiceSetEnvelopes(CrossModVoice& voice,
                           float ampA, float ampD, float ampS, float ampR,
                           float filtA, float filtD, float filtS, float filtR,
                           float modA, float modD, float modS, float modR);

    double currentSampleRate = 44100.0;
    double currentBpm = 120.0;
    VoiceMode currentVoiceMode = VoiceMode::PolyMultiMono;

    std::array<CrossModVoice, NUM_VOICES> voices;
    std::array<uint64_t, NUM_VOICES> voiceAge { 0 };
    uint64_t voiceAgeCounter = 0;

    struct HeldNote { int first; float second; int channel; };
    std::vector<HeldNote> noteStack; // for mono legato
    float currentGlide1Sec = 0.0f;
    float currentGlide2Sec = 0.0f;
    float lastPlayedMidiNote = -1.0f;

    LFO lfo1;
    LFO lfo2;
    bool lfo1Retrig = true;
    bool lfo2Retrig = false;
    float globalLfo1RateOffset = 0.0f;
    float globalLfo2RateOffset = 0.0f;

    FilterModel currentFilterModel = FilterModel::Classic;
    int unisonVoices = 1;
    float unisonDetune = 0.0f, unisonWidth = 0.0f;
    std::array<float, NUM_VOICES> unisonPlace {};
    std::array<float, NUM_VOICES> unisonGain = []() { std::array<float, NUM_VOICES> a {}; a.fill(1.0f); return a; }();
    StepModulator stepModulator;
    InputFollower inputFollower;
    int inputPosition = 0;
    ModDestination stepDestination = ModDestination::None;
    float stepAmount = 0.0f;

    ModMatrix modMatrix;
    FxChain fxChain;

    float pitchBend = 0.0f;
    float modWheel = 0.0f;
    float aftertouch = 0.0f;

    float lastMasterL = 0.0f;
    float lastMasterR = 0.0f;

    static constexpr int SCOPE_BUFFER_SIZE = 512;
    std::array<float, SCOPE_BUFFER_SIZE> preFxScopeBufferL { 0.0f };
    std::array<float, SCOPE_BUFFER_SIZE> preFxScopeBufferR { 0.0f };
    std::array<float, SCOPE_BUFFER_SIZE> postFxScopeBufferL { 0.0f };
    std::array<float, SCOPE_BUFFER_SIZE> postFxScopeBufferR { 0.0f };
    int scopeWriteIdx = 0;
};
