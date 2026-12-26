#include <iostream>
#include "AllocationCounter.h"
#include <cassert>
#include <functional>
#include <set>
#include <juce_core/juce_core.h>
#include "../Source/Common/ChordDetector.h"
#include "../Source/Common/ScaleTheory.h"
#include "../Source/Common/MidiBlockFactory.h"
#include "../Source/Blocks/ChordBlock.h"
#include "../Source/Common/UserDataFolder.h"
#include "../Source/Engine/MidiChainProcessor.h"
#include "../Source/Engine/PresetManager.h"
#include "../Source/Engine/UndoHistoryManager.h"
#include "../Source/PluginProcessor.h"
#include "MidiFluxWindowTest.h"

using namespace MidiFlux;

void testScaleTheory()
{
    std::cout << "[TEST] Running ScaleTheory tests..." << std::endl;

    // 1. C Major (Ionian): 0, 2, 4, 5, 7, 9, 11
    std::set<int> majorExpected = { 0, 2, 4, 5, 7, 9, 11 };
    for (int st = 0; st < 12; ++st)
    {
        bool expected = (majorExpected.count(st) > 0);
        assert(ScaleTheory::isNoteInScale(60 + st, 0, Scale_Major) == expected);
    }

    // 2. C Dorian: 0, 2, 3, 5, 7, 9, 10 (Natural 6th, Minor 3rd & 7th)
    std::set<int> dorianExpected = { 0, 2, 3, 5, 7, 9, 10 };
    for (int st = 0; st < 12; ++st)
    {
        bool expected = (dorianExpected.count(st) > 0);
        bool actual = ScaleTheory::isNoteInScale(60 + st, 0, Scale_Dorian);
        if (actual != expected)
        {
            std::cerr << "Dorian mismatch at semitone " << st << ": expected " << expected << ", got " << actual << std::endl;
            assert(false);
        }
    }

    // 3. C Phrygian: 0, 1, 3, 5, 7, 8, 10 (Minor 2nd, 3rd, 6th, 7th)
    std::set<int> phrygianExpected = { 0, 1, 3, 5, 7, 8, 10 };
    for (int st = 0; st < 12; ++st)
    {
        bool expected = (phrygianExpected.count(st) > 0);
        assert(ScaleTheory::isNoteInScale(60 + st, 0, Scale_Phrygian) == expected);
    }

    // 4. C Lydian: 0, 2, 4, 6, 7, 9, 11 (#4)
    std::set<int> lydianExpected = { 0, 2, 4, 6, 7, 9, 11 };
    for (int st = 0; st < 12; ++st)
    {
        bool expected = (lydianExpected.count(st) > 0);
        assert(ScaleTheory::isNoteInScale(60 + st, 0, Scale_Lydian) == expected);
    }

    // 5. C Mixolydian: 0, 2, 4, 5, 7, 9, 10 (b7)
    std::set<int> mixoExpected = { 0, 2, 4, 5, 7, 9, 10 };
    for (int st = 0; st < 12; ++st)
    {
        bool expected = (mixoExpected.count(st) > 0);
        assert(ScaleTheory::isNoteInScale(60 + st, 0, Scale_Mixolydian) == expected);
    }

    // Diatonic transposition: C4 (60) + 2 degrees in C Major = E4 (64)
    int third = ScaleTheory::transposeDiatonic(60, 2, 0, Scale_Major);
    assert(third == 64);

    // D4 (62) + 2 degrees in C Major = F4 (65)
    int minorThird = ScaleTheory::transposeDiatonic(62, 2, 0, Scale_Major);
    assert(minorThird == 65);

    std::cout << "  -> ScaleTheory (Major, Dorian, Phrygian, Lydian, Mixolydian) passed!" << std::endl;
}

void testChordInversions()
{
    std::cout << "[TEST] Running Chord Inversions tests..." << std::endl;

    // C Major triad: {0, 4, 7} (C, E, G)
    std::vector<int> triad = { 0, 4, 7 };

    // Root position: {0, 4, 7}
    auto inv0 = ScaleTheory::applyInversion(triad, 0, 0);
    assert(inv0.size() == 3);
    assert(inv0[0] == 0 && inv0[1] == 4 && inv0[2] == 7);

    // 1st Inversion: C moved up an octave -> {4, 7, 12} (E, G, C)
    auto inv1 = ScaleTheory::applyInversion(triad, 1, 0);
    assert(inv1.size() == 3);
    assert(inv1[0] == 4 && inv1[1] == 7 && inv1[2] == 12);
    // Crucial check: lowest note is 4 (E, the third), highest note is 12 (C, root an octave up)
    // Pitch classes must be strictly {0, 4, 7}:
    assert((inv1[0] % 12) == 4);
    assert((inv1[1] % 12) == 7);
    assert((inv1[2] % 12) == 0);

    // 2nd Inversion: C and E moved up an octave -> {7, 12, 16} (G, C, E)
    auto inv2 = ScaleTheory::applyInversion(triad, 2, 0);
    assert(inv2.size() == 3);
    assert(inv2[0] == 7 && inv2[1] == 12 && inv2[2] == 16);
    // Pitch classes must be strictly {7, 0, 4}:
    assert((inv2[0] % 12) == 7);
    assert((inv2[1] % 12) == 0);
    assert((inv2[2] % 12) == 4);

    // C Dominant 7: {0, 4, 7, 10}
    std::vector<int> dom7 = { 0, 4, 7, 10 };
    // 3rd Inversion: C, E, G moved up -> {10, 12, 16, 19} (Bb in bass)
    auto inv3 = ScaleTheory::applyInversion(dom7, 3, 0);
    assert(inv3.size() == 4);
    assert(inv3[0] == 10 && inv3[1] == 12 && inv3[2] == 16 && inv3[3] == 19);

    std::cout << "  -> Chord Inversions (Root, 1st, 2nd, 3rd) perfectly preserved chord nature and pitch classes!" << std::endl;
}

void testUndoRedoManager()
{
    std::cout << "[TEST] Running UndoRedoManager tests..." << std::endl;

    MidiChainProcessor chain;
    chain.prepare(44100.0, 512);

    UndoHistoryManager undoMgr;
    undoMgr.reset(chain.getState());

    assert(!undoMgr.canUndo());
    assert(!undoMgr.canRedo());

    // Action 1: add chords block
    chain.addBlock("chords");
    undoMgr.pushState(chain.getState());
    assert(undoMgr.canUndo());
    assert(!undoMgr.canRedo());
    assert(chain.getNumBlocks() == 1);

    // Action 2: add arpeggiator block
    chain.addBlock("arpeggiator");
    undoMgr.pushState(chain.getState());
    assert(chain.getNumBlocks() == 2);

    // Test Undo 1: should return to 1 block
    bool u1 = undoMgr.undo(chain);
    assert(u1);
    assert(chain.getNumBlocks() == 1);
    assert(chain.getBlock(0)->getTypeId() == "chords");
    assert(undoMgr.canUndo());
    assert(undoMgr.canRedo());

    // Test Redo 1: should return to 2 blocks
    bool r1 = undoMgr.redo(chain);
    assert(r1);
    assert(chain.getNumBlocks() == 2);
    assert(chain.getBlock(1)->getTypeId() == "arpeggiator");

    // Test Undo all the way to 0 blocks
    undoMgr.undo(chain); // back to 1
    undoMgr.undo(chain); // back to 0
    assert(chain.getNumBlocks() == 0);
    assert(!undoMgr.canUndo());
    assert(undoMgr.canRedo());

    std::cout << "  -> UndoRedoManager passed!" << std::endl;
}

void testBlockCatalog()
{
    std::cout << "[TEST] Running BlockCatalog tests..." << std::endl;

    const auto& catalog = MidiBlockFactory::getCatalog();
    assert(catalog.size() == 19);

    for (const auto& item : catalog)
    {
        auto block = MidiBlockFactory::createBlock(item.typeId);
        assert(block != nullptr);
        assert(block->getTypeId() == item.typeId);
        assert(block->getNumParameters() > 0);
    }

    std::cout << "  -> BlockCatalog (all 19 modules) passed!" << std::endl;
}

void testScaleAndTimingSeparation()
{
    std::cout << "[TEST] Running Scale & Time Quantizer separation tests..." << std::endl;

    // 1. ScaleQuantizeBlock: verify 0% snap leaves notes untouched, 100% snaps
    auto scaleBlock = MidiBlockFactory::createBlock("scale_quantize");
    assert(scaleBlock != nullptr);
    scaleBlock->setParameterValue(1, 0.0f); // Custom
    scaleBlock->setParameterValue(2, 0.0f); // C
    scaleBlock->setParameterValue(3, 0.0f); // Major

    BlockContext ctx;
    ctx.rootKey = 0;
    ctx.scaleType = 0;
    ctx.numSamples = 128;
    ctx.sampleRate = 44100.0;

    // At 0% snap amount (parameter 0 = 0.0f), C#4 (61) must stay 61 (unquantized)
    scaleBlock->setParameterValue(0, 0.0f);
    juce::MidiBuffer in, out;
    in.addEvent(juce::MidiMessage::noteOn(1, 61, (uint8_t)100), 0);
    scaleBlock->processBlock(in, out, ctx);
    int receivedPitch = -1;
    for (const auto m : out)
    {
        if (m.getMessage().isNoteOn())
            receivedPitch = m.getMessage().getNoteNumber();
    }
    assert(receivedPitch == 61); // Unquantized!

    // At 100% snap amount (parameter 0 = 1.0f), C#4 (61) must snap to in-scale C (60) or D (62)
    scaleBlock->setParameterValue(0, 1.0f);
    in.clear();
    out.clear();
    in.addEvent(juce::MidiMessage::noteOn(1, 61, (uint8_t)100), 0);
    scaleBlock->processBlock(in, out, ctx);
    receivedPitch = -1;
    for (const auto m : out)
    {
        if (m.getMessage().isNoteOn())
            receivedPitch = m.getMessage().getNoteNumber();
    }
    assert(receivedPitch == 60 || receivedPitch == 62); // Quantized!

    // 2. LfoBlock: verify LFO generates CC messages
    auto lfoBlock = MidiBlockFactory::createBlock("lfo");
    assert(lfoBlock != nullptr);
    lfoBlock->prepare(44100.0, 512);
    lfoBlock->setParameterValue(0, 0.0f); // CC 1 Mod
    in.clear();
    out.clear();
    ctx.numSamples = 512;
    lfoBlock->processBlock(in, out, ctx);
    bool producedCC = false;
    for (const auto m : out)
    {
        if (m.getMessage().isController())
            producedCC = true;
    }
    assert(producedCC);

    std::cout << "  -> Scale & Time Quantizer separation & LFO tests passed!" << std::endl;
}

void testArpeggiatorHoldAndSustain()
{
    std::cout << "[TEST] Running Arpeggiator Hold, Sustain & Key release tests..." << std::endl;

    auto arpBlock = MidiBlockFactory::createBlock("arpeggiator");
    assert(arpBlock != nullptr);
    arpBlock->prepare(44100.0, 512);

    BlockContext ctx;
    ctx.sampleRate = 44100.0;
    ctx.numSamples = 512;
    ctx.bpm = 120.0;
    ctx.isPlaying = true;

    // 1. Send NoteOn for C4 (60)
    juce::MidiBuffer in;
    juce::MidiBuffer out;
    in.addEvent(juce::MidiMessage::noteOn(1, 60, (uint8_t)100), 0);
    arpBlock->processBlock(in, out, ctx);

    // Process a few blocks so the arp triggers notes
    bool producedNotes = false;
    for (int b = 0; b < 25; ++b)
    {
        in.clear();
        out.clear();
        arpBlock->processBlock(in, out, ctx);
        for (const auto m : out)
        {
            if (m.getMessage().isNoteOn())
                producedNotes = true;
        }
    }
    assert(producedNotes);

    // 2. Send NoteOff with Hold OFF and Sustain OFF
    in.clear();
    out.clear();
    in.addEvent(juce::MidiMessage::noteOff(1, 60), 0);
    arpBlock->processBlock(in, out, ctx);

    // After NoteOff, it must NOT produce any new NoteOn events!
    for (int b = 0; b < 15; ++b)
    {
        in.clear();
        out.clear();
        arpBlock->processBlock(in, out, ctx);
        for (const auto m : out)
        {
            assert(!m.getMessage().isNoteOn());
        }
    }

    // 3. Test Sustain Pedal (CC 64)
    // Send NoteOn
    in.clear();
    out.clear();
    in.addEvent(juce::MidiMessage::noteOn(1, 64, (uint8_t)100), 0);
    // Press Sustain Pedal down
    in.addEvent(juce::MidiMessage::controllerEvent(1, 64, 127), 0);
    arpBlock->processBlock(in, out, ctx);

    // Release NoteOff while sustain is still down
    in.clear();
    out.clear();
    in.addEvent(juce::MidiMessage::noteOff(1, 64), 0);
    arpBlock->processBlock(in, out, ctx);

    // Should STILL produce notes because sustain pedal is down!
    bool sustainedNotes = false;
    for (int b = 0; b < 25; ++b)
    {
        in.clear();
        out.clear();
        arpBlock->processBlock(in, out, ctx);
        for (const auto m : out)
        {
            if (m.getMessage().isNoteOn())
                sustainedNotes = true;
        }
    }
    assert(sustainedNotes);

    // Release sustain pedal (CC 64 = 0)
    in.clear();
    out.clear();
    in.addEvent(juce::MidiMessage::controllerEvent(1, 64, 0), 0);
    arpBlock->processBlock(in, out, ctx);

    // Now arp must stop completely!
    for (int b = 0; b < 15; ++b)
    {
        in.clear();
        out.clear();
        arpBlock->processBlock(in, out, ctx);
        for (const auto m : out)
        {
            assert(!m.getMessage().isNoteOn());
        }
    }

    // 4. Test Hold Mode (Latch) & Chord Replacement & Turning Hold OFF
    arpBlock->setParameterValue(9, 1.0f); // Hold ON

    // Play chord C4 (60) + E4 (64)
    in.clear();
    out.clear();
    in.addEvent(juce::MidiMessage::noteOn(1, 60, (uint8_t)100), 0);
    in.addEvent(juce::MidiMessage::noteOn(1, 64, (uint8_t)100), 0);
    arpBlock->processBlock(in, out, ctx);

    // Release both keys (NoteOff)
    in.clear();
    out.clear();
    in.addEvent(juce::MidiMessage::noteOff(1, 60), 0);
    in.addEvent(juce::MidiMessage::noteOff(1, 64), 0);
    arpBlock->processBlock(in, out, ctx);

    // Because Hold is ON, it MUST keep playing 60 and 64!
    bool holdPlaying = false;
    for (int b = 0; b < 25; ++b)
    {
        in.clear();
        out.clear();
        arpBlock->processBlock(in, out, ctx);
        for (const auto m : out)
        {
            if (m.getMessage().isNoteOn())
            {
                holdPlaying = true;
                int n = m.getMessage().getNoteNumber();
                assert(n == 60 || n == 64);
            }
        }
    }
    assert(holdPlaying);

    // Play a NEW chord: G4 (67) + B4 (71)
    in.clear();
    out.clear();
    in.addEvent(juce::MidiMessage::noteOn(1, 67, (uint8_t)100), 0);
    in.addEvent(juce::MidiMessage::noteOn(1, 71, (uint8_t)100), 0);
    arpBlock->processBlock(in, out, ctx);

    // Release both keys
    in.clear();
    out.clear();
    in.addEvent(juce::MidiMessage::noteOff(1, 67), 0);
    in.addEvent(juce::MidiMessage::noteOff(1, 71), 0);
    arpBlock->processBlock(in, out, ctx);

    // Old notes 60 and 64 must NOT stick! Only 67 and 71 should play
    bool newChordPlaying = false;
    for (int b = 0; b < 25; ++b)
    {
        in.clear();
        out.clear();
        arpBlock->processBlock(in, out, ctx);
        for (const auto m : out)
        {
            if (m.getMessage().isNoteOn())
            {
                newChordPlaying = true;
                int n = m.getMessage().getNoteNumber();
                assert(n == 67 || n == 71); // Crucial: 60 and 64 were discarded!
            }
        }
    }
    assert(newChordPlaying);

    // Turn Hold OFF! It must immediately stop playing and never stick!
    arpBlock->setParameterValue(9, 0.0f); // Hold OFF
    for (int b = 0; b < 25; ++b)
    {
        in.clear();
        out.clear();
        arpBlock->processBlock(in, out, ctx);
        for (const auto m : out)
        {
            assert(!m.getMessage().isNoteOn());
        }
    }

    std::cout << "  -> Arpeggiator Hold & Sustain test passed!" << std::endl;
}

void testStrummingAndTiming()
{
    std::cout << "[TEST] Running Strumming & Timing delayed queue tests..." << std::endl;

    auto chordBlock = MidiBlockFactory::createBlock("chords");
    assert(chordBlock != nullptr);
    chordBlock->prepare(44100.0, 128); // Small buffer size: 128 samples (~2.9ms)
    chordBlock->setParameterValue(0, 1.0f); // Major chord (3 notes)
    chordBlock->setParameterValue(3, 40.0f); // 40ms strum speed (approx 1764 samples)

    BlockContext ctx;
    ctx.sampleRate = 44100.0;
    ctx.numSamples = 128;
    ctx.bpm = 120.0;
    ctx.isPlaying = true;

    // Send Note-On at sample 0 in block 0
    juce::MidiBuffer in;
    juce::MidiBuffer out;
    in.addEvent(juce::MidiMessage::noteOn(1, 60, (uint8_t)100), 0);
    chordBlock->processBlock(in, out, ctx);

    // In block 0, the root note (60) must fire immediately
    int notesFired = 0;
    for (const auto m : out)
    {
        if (m.getMessage().isNoteOn())
        {
            assert(m.getMessage().getNoteNumber() == 60);
            notesFired++;
        }
    }
    assert(notesFired == 1);

    // Process subsequent blocks (each 128 samples = 2.9ms)
    // Over the next 50 blocks (approx 145ms), the remaining 2 chord notes (64 and 67) must fire across future blocks!
    for (int b = 1; b < 50; ++b)
    {
        in.clear();
        out.clear();
        chordBlock->processBlock(in, out, ctx);
        for (const auto m : out)
        {
            if (m.getMessage().isNoteOn())
            {
                notesFired++;
            }
        }
    }
    assert(notesFired == 3);

    std::cout << "  -> Strumming & Timing delayed queue tests passed!" << std::endl;
}

void testRandomizeRackAndVisualFeedback()
{
    std::cout << "[TEST] Running Randomize Rack, DAW Transport & Visual Status tests..." << std::endl;

    MidiChainProcessor chain;
    chain.prepare(44100.0, 512);

    // Test DAW playing flag propagation
    assert(!chain.isDawPlaying());
    chain.setIsDawPlaying(true);
    assert(chain.isDawPlaying());
    chain.setIsDawPlaying(false);
    assert(!chain.isDawPlaying());

    // Test randomizeRack(true) with module selection
    chain.randomizeRack(true);
    assert(chain.getNumBlocks() >= 1);
    assert(chain.getNumBlocks() <= 6);

    // Verify all blocks have valid status descriptions
    for (int i = 0; i < chain.getNumBlocks(); ++i)
    {
        auto* blk = chain.getBlock(i);
        assert(blk != nullptr);
        juce::String desc = blk->getStatusDescription();
        assert(!desc.isEmpty());
    }

    // Verify diverse selections across multiple rolls without duplicate types in a single rack
    std::set<int> uniqueCounts;
    std::set<juce::String> uniqueFirstModules;
    for (int roll = 0; roll < 15; ++roll)
    {
        chain.randomizeRack(true);
        int num = chain.getNumBlocks();
        assert(num >= 1 && num <= 6);
        uniqueCounts.insert(num);

        std::set<juce::String> typesInRack;
        for (int i = 0; i < num; ++i)
        {
            auto* b = chain.getBlock(i);
            assert(b != nullptr);
            // Verify no duplicate types within the same generated rack
            assert(typesInRack.count(b->getTypeId()) == 0);
            typesInRack.insert(b->getTypeId());
        }
        if (num > 0)
            uniqueFirstModules.insert(chain.getBlock(0)->getTypeId());
    }
    // With 15 rolls, we must have observed multiple distinct rack sizes and starting modules
    assert(uniqueCounts.size() >= 2);
    assert(uniqueFirstModules.size() >= 2);

    // Check DAW playback requirement specifics
    auto arp = MidiBlockFactory::createBlock("arpeggiator");
    arp->setParameterValue(10, 1.0f); // DAW Sync
    assert(arp->requiresDawPlayback() == true);
    arp->setParameterValue(10, 0.0f); // Key Pressed (free running)
    assert(arp->requiresDawPlayback() == false);

    auto euc = MidiBlockFactory::createBlock("euclidean");
    assert(euc->requiresDawPlayback() == true);

    auto tq = MidiBlockFactory::createBlock("time_quantize");
    tq->setParameterValue(1, 0.8f); // Snap strength
    assert(tq->requiresDawPlayback() == true);
    tq->setParameterValue(1, 0.0f); // Snap strength off
    assert(tq->requiresDawPlayback() == false);

    std::cout << "  -> Randomize Rack, DAW Transport & Visual Status tests passed!" << std::endl;
}

void testScaleProgressionSequencer()
{
    std::cout << "[TEST] Running Scale Progression Sequencer tests..." << std::endl;

    ScaleProgression prog;
    assert(prog.getNumBlocks() == 4);
    assert(std::abs(prog.getTotalBars() - 8.0f) < 0.001f);

    // In 4/4: 1 bar = 4.0 PPQ. 2 bars = 8.0 PPQ.
    // Block 0: C Major, 2 bars (0.0 to 8.0 PPQ)
    // Block 1: G Major, 2 bars (8.0 to 16.0 PPQ)
    // Block 2: A Minor, 2 bars (16.0 to 24.0 PPQ)
    // Block 3: F Major, 2 bars (24.0 to 32.0 PPQ)
    auto st0 = prog.getPlaybackState(0.0, 4, 4);
    assert(st0.activeBlockIndex == 0);
    assert(st0.activeRootKey == 0); // C
    assert(st0.activeScaleType == Scale_Major);
    assert(std::abs(st0.blockProgress - 0.0f) < 0.01f);

    auto st1 = prog.getPlaybackState(4.0, 4, 4); // halfway through Block 0
    assert(st1.activeBlockIndex == 0);
    assert(std::abs(st1.blockProgress - 0.5f) < 0.01f);

    auto st2 = prog.getPlaybackState(8.0, 4, 4); // start of Block 1
    assert(st2.activeBlockIndex == 1);
    assert(st2.activeRootKey == 7); // G
    assert(std::abs(st2.blockProgress - 0.0f) < 0.01f);

    auto st3 = prog.getPlaybackState(16.0, 4, 4); // start of Block 2
    assert(st3.activeBlockIndex == 2);
    assert(st3.activeRootKey == 9); // A
    assert(st3.activeScaleType == Scale_NaturalMinor);

    auto st4 = prog.getPlaybackState(24.0, 4, 4); // start of Block 3
    assert(st4.activeBlockIndex == 3);
    assert(st4.activeRootKey == 5); // F

    // Test loop wrapping at 32.0 PPQ -> back to Block 0
    auto stLoop = prog.getPlaybackState(32.0, 4, 4);
    assert(stLoop.activeBlockIndex == 0);
    assert(stLoop.activeRootKey == 0);

    // Test 1/2 bar duration (0.5 bars in 4/4 = 2.0 PPQ)
    prog.clear();
    assert(prog.getNumBlocks() == 1); // never left empty
    prog.setBlock(0, { 2, Scale_Dorian, 0.5f, "1/2 Bar" });
    auto stHalf = prog.getPlaybackState(1.0, 4, 4);
    assert(stHalf.activeBlockIndex == 0);
    assert(std::abs(stHalf.blockProgress - 0.5f) < 0.02f);

    // Test 16 bars duration (16.0 bars in 4/4 = 64.0 PPQ)
    prog.clear();
    assert(prog.getNumBlocks() == 1); // never left empty
    prog.setBlock(0, { 0, Scale_Major, 16.0f, "16 Bars" });
    auto st16 = prog.getPlaybackState(32.0, 4, 4);
    assert(st16.activeBlockIndex == 0);
    assert(std::abs(st16.blockProgress - 0.5f) < 0.02f);

    // Test 3/4 time signature: beatsPerBar = 3.0 PPQ
    prog.clear();
    assert(prog.getNumBlocks() == 1); // never left empty
    prog.setBlock(0, { 0, Scale_Major, 2.0f, "2 Bars in 3/4" }); // 2 bars * 3 beats = 6.0 PPQ
    auto st34 = prog.getPlaybackState(3.0, 3, 4);
    assert(st34.activeBlockIndex == 0);
    assert(std::abs(st34.blockProgress - 0.5f) < 0.02f);

    // Test non-loop mode clamping to last block
    prog.setLoop(false);
    auto stNoLoop = prog.getPlaybackState(500.0, 4, 4);
    assert(stNoLoop.activeBlockIndex == 0);
    assert(stNoLoop.blockProgress >= 0.99f);

    // Test ValueTree serialization & deserialization
    prog.loadPresetProgression(3); // 12-Bar Blues in E
    assert(prog.getNumBlocks() == 6);
    assert(std::abs(prog.getTotalBars() - 12.0f) < 0.01f);

    auto vt = prog.getState();
    ScaleProgression restoredProg;
    restoredProg.setState(vt);
    assert(restoredProg.getNumBlocks() == 6);
    assert(std::abs(restoredProg.getTotalBars() - 12.0f) < 0.01f);
    assert(restoredProg.getBlock(0).rootKey == 4); // E

    std::cout << "  -> Scale Progression Sequencer tests passed!" << std::endl;
}

void testEditablePresets()
{
    std::cout << "[TEST] Running Editable Presets tests..." << std::endl;

    MidiChainProcessor chain;
    auto& presets = PresetManager::getPresets();
    int initialCount = static_cast<int>(presets.size());
    assert(initialCount >= 7);

    // 1. Add new custom preset
    juce::ValueTree customState("MidiFluxState");
    customState.setProperty("rootKey", 7, nullptr); // G
    customState.setProperty("scaleType", 1, nullptr); // Minor
    PresetManager::addPreset("User Mega Groove", customState);
    assert(static_cast<int>(PresetManager::getPresets().size()) == initialCount + 1);
    assert(PresetManager::getPresets().back().name == "User Mega Groove");

    // 2. Overwrite / Save current preset
    int newIdx = static_cast<int>(PresetManager::getPresets().size()) - 1;
    juce::ValueTree modState("MidiFluxState");
    modState.setProperty("rootKey", 2, nullptr); // D
    PresetManager::saveCurrentPreset(newIdx, modState);
    PresetManager::applyPreset(chain, newIdx);
    assert(chain.getGlobalRootKey() == 2);

    // 3. Delete preset
    assert(!PresetManager::getPresets()[static_cast<size_t>(newIdx)].isFactory && PresetManager::getPresets()[static_cast<size_t>(newIdx)].category == "My presets");
    assert(PresetManager::renamePreset(newIdx, "Another Groove") && PresetManager::find("Another Groove") == newIdx);
    assert(!PresetManager::renamePreset(newIdx, "Trap Hi-Hat Rolls") && !PresetManager::renamePreset(PresetManager::find("Trap Hi-Hat Rolls"), "Mine now"));
    for (const auto& factory : PresetManager::getFactoryPresets())
        assert(factory.isFactory && factory.category.isNotEmpty() && factory.description.isNotEmpty());

    PresetManager::deletePreset(newIdx);
    assert(static_cast<int>(PresetManager::getPresets().size()) == initialCount);

    // 4. Factory reset
    PresetManager::resetToFactoryDefaults();
    assert(static_cast<int>(PresetManager::getPresets().size()) >= 7);

    std::cout << "  -> Editable Presets tests passed!" << std::endl;
}

void testProgressionPresetSavingAndFileIO()
{
    std::cout << "[TEST] Running Progression Presets & File IO tests..." << std::endl;

    ScaleProgression prog;
    prog.clear();
    prog.setBlock(0, { 0, Scale_Major, 4.0f, "C Maj (4b)" });
    prog.addBlock({ 7, Scale_Mixolydian, 4.0f, "G Mixo (4b)" });
    assert(prog.getNumBlocks() == 2);
    assert(std::abs(prog.getTotalBars() - 8.0f) < 0.01f);

    // 1. File export & import
    auto tempFile = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("test_progression.midifluxprog");
    bool saved = prog.saveToFile(tempFile);
    assert(saved);
    assert(tempFile.existsAsFile());

    ScaleProgression loadedProg;
    bool loaded = loadedProg.loadFromFile(tempFile);
    assert(loaded);
    assert(loadedProg.getNumBlocks() == 2);
    assert(loadedProg.getBlock(0).rootKey == 0);
    assert(loadedProg.getBlock(1).rootKey == 7);
    assert(loadedProg.getBlock(1).scaleType == Scale_Mixolydian);

    tempFile.deleteFile();

    // 2. User Progression presets
    int initialUserCount = static_cast<int>(ScaleProgression::getUserProgressions().size());
    ScaleProgression::addUserProgression("Test Progression Alpha", prog.getAllBlocks());
    assert(static_cast<int>(ScaleProgression::getUserProgressions().size()) == initialUserCount + 1);
    assert(ScaleProgression::getUserProgressions().back().name == "Test Progression Alpha");

    ScaleProgression::deleteUserProgression(initialUserCount);
    assert(static_cast<int>(ScaleProgression::getUserProgressions().size()) == initialUserCount);

    std::cout << "  -> Progression Presets & File IO tests passed!" << std::endl;
}

void testMidiLearn()
{
    std::cout << "[TEST] Running MIDI Learn tests..." << std::endl;

    MidiChainProcessor chain;
    chain.addBlock("humanizer"); // block 0
    chain.addBlock("chord");     // block 1

    auto& learnMgr = chain.getMidiLearnManager();
    learnMgr.clearAllMappings();

    // 1. Learn a block parameter
    juce::String paramTarget = "block:0:param:0";
    learnMgr.startLearning(paramTarget);
    assert(learnMgr.isLearning());
    assert(learnMgr.isLearningParam(paramTarget));

    // Send CC 74 on channel 1, value 100
    juce::MidiMessage ccMsg = juce::MidiMessage::controllerEvent(1, 74, 100);
    learnMgr.processMidiController(ccMsg, chain);

    // Learning should now be completed
    assert(!learnMgr.isLearning());
    int boundCC = -1, boundCh = 0;
    assert(learnMgr.getMappingForParam(paramTarget, boundCC, boundCh));
    assert(boundCC == 74);

    // 2. Incoming CC 74 should update parameter
    juce::MidiMessage ccMsg2 = juce::MidiMessage::controllerEvent(1, 74, 127);
    learnMgr.processMidiController(ccMsg2, chain);
    auto* block0 = chain.getBlock(0);
    assert(block0 != nullptr);
    assert(block0->getParameterValue(0) >= 0.99f);

    // 3. Learn module power / bypass toggle
    juce::String powerTarget = "block:0:power";
    learnMgr.setMapping(powerTarget, 80, 0);
    assert(learnMgr.getMappingForParam(powerTarget, boundCC, boundCh));
    assert(boundCC == 80);

    // CC 80 value 0 -> bypass = true
    juce::MidiMessage ccBypass = juce::MidiMessage::controllerEvent(1, 80, 0);
    learnMgr.processMidiController(ccBypass, chain);
    assert(block0->isBypassed());

    // CC 80 value 127 -> bypass = false (enabled)
    juce::MidiMessage ccEnable = juce::MidiMessage::controllerEvent(1, 80, 127);
    learnMgr.processMidiController(ccEnable, chain);
    assert(!block0->isBypassed());

    // 4. Remap when block moves
    learnMgr.remapBlockMoved(0, 1);
    assert(learnMgr.getMappingForParam("block:1:param:0", boundCC, boundCh));
    assert(boundCC == 74);

    // 5. Remap when block removed
    learnMgr.remapBlockRemoved(1);
    assert(!learnMgr.getMappingForParam("block:1:param:0", boundCC, boundCh));

    // 6. Serialization
    learnMgr.setMapping("global:rootKey", 16, 0);
    auto vt = learnMgr.getState();
    MidiLearnManager restoredMgr;
    restoredMgr.setState(vt);
    assert(restoredMgr.getMappingForParam("global:rootKey", boundCC, boundCh));
    assert(boundCC == 16);

    std::cout << "  -> MIDI Learn tests passed!" << std::endl;
}

void testRoutingAndDelayDecayAndQuarterBar()
{
    std::cout << "[TEST] Running Routing, Delay Decay 200%, and 1/4 Bar Progression tests..." << std::endl;

    // -------------------------------------------------------------
    // 1. Parallel vs Series Chain Routing
    // -------------------------------------------------------------
    MidiChainProcessor chain;
    chain.prepare(44100.0, 512);

    // Block 0: Transpose +12 semitones
    chain.addBlock("transpose");
    assert(chain.getBlock(0) != nullptr);
    chain.getBlock(0)->setParameterValue(0, 12.0f); // +12 st
    chain.getBlock(0)->setRoutingMode(RoutingMode::Series);

    // Block 1: Filter block set to Parallel
    chain.addBlock("filter");
    assert(chain.getBlock(1) != nullptr);
    chain.getBlock(1)->setRoutingMode(RoutingMode::Parallel);

    // Verify routing state get/set and serialization
    assert(chain.getBlock(0)->getRoutingMode() == RoutingMode::Series);
    assert(chain.getBlock(1)->getRoutingMode() == RoutingMode::Parallel);

    auto state = chain.getState();
    MidiChainProcessor chainRestored;
    chainRestored.setState(state);
    assert(chainRestored.getBlock(0)->getRoutingMode() == RoutingMode::Series);
    assert(chainRestored.getBlock(1)->getRoutingMode() == RoutingMode::Parallel);

    // Test audio/midi processing in parallel mode
    // Incoming note is 60.
    // In Series, b0 transposes 60 -> 72.
    // In Parallel, b1 receives raw input (note 60) and merges output with b0.
    juce::MidiBuffer inputBuffer;
    inputBuffer.addEvent(juce::MidiMessage::noteOn(1, 60, (uint8_t)100), 0);

    BlockContext ctx;
    ctx.sampleRate = 44100.0;
    ctx.numSamples = 512;
    ctx.isPlaying = true;
    ctx.bpm = 120.0;
    ctx.ppqPosition = 0.0;
    ctx.timeSigNumerator = 4;
    ctx.timeSigDenominator = 4;

    chain.processMidi(inputBuffer, ctx);

    bool hasNote60 = false;
    bool hasNote72 = false;
    for (const auto meta : inputBuffer)
    {
        auto msg = meta.getMessage();
        if (msg.isNoteOn())
        {
            if (msg.getNoteNumber() == 60) hasNote60 = true;
            if (msg.getNoteNumber() == 72) hasNote72 = true;
        }
    }
    assert(hasNote72); // From Transpose block (series)
    assert(hasNote60); // From Filter block (parallel, received raw DAW input note 60!)

    // -------------------------------------------------------------
    // 2. MIDI Delay Decay up to 2.0 (200%) & Growing Echo Velocity
    // -------------------------------------------------------------
    auto delayBlock = MidiBlockFactory::createBlock("delay");
    assert(delayBlock != nullptr);
    delayBlock->prepare(44100.0, 512);

    // Param 2 is decay: test setting 2.0 (200%)
    const auto& decayDef = delayBlock->getParameterDef(2);
    assert(decayDef.maxValue >= 2.0f);

    delayBlock->setParameterValue(0, 2.0f); // 1/16 note delay
    delayBlock->setParameterValue(1, 3.0f); // 3 repeats
    delayBlock->setParameterValue(2, 1.5f); // 150% decay (growing velocity)
    delayBlock->setParameterValue(3, 0.0f); // 0 pitch shift
    delayBlock->setParameterValue(4, 0.0f); // scale snap off
    assert(std::abs(delayBlock->getParameterValue(2) - 1.5f) < 0.01f);

    // Send noteOn at initial velocity 50
    juce::MidiBuffer delayMidi;
    delayMidi.addEvent(juce::MidiMessage::noteOn(1, 60, (uint8_t)50), 0);

    juce::MidiBuffer outBuf;
    delayBlock->processBlock(delayMidi, outBuf, ctx);

    // Initial note passed through at vel 50
    bool foundPassThrough = false;
    for (const auto meta : outBuf)
    {
        auto msg = meta.getMessage();
        if (msg.isNoteOn() && msg.getNoteNumber() == 60 && msg.getVelocity() == 50)
            foundPassThrough = true;
    }
    assert(foundPassThrough);

    // Advance time until the first repeat triggers (1/16 note at 120 BPM = 0.125s = 5512.5 samples ~ 11 blocks of 512)
    int samplesPer16th = static_cast<int>(44100.0 * (60.0 / 120.0) * 0.25);
    int elapsed = 512;
    uint8_t firstEchoVel = 0;

    while (elapsed < samplesPer16th + 1024)
    {
        juce::MidiBuffer emptyIn;
        juce::MidiBuffer stepOut;
        ctx.ppqPosition = (double)elapsed / 44100.0 * 2.0; // 120 bpm = 2 beats/sec
        delayBlock->processBlock(emptyIn, stepOut, ctx);
        for (const auto meta : stepOut)
        {
            auto msg = meta.getMessage();
            if (msg.isNoteOn() && msg.getNoteNumber() == 60)
            {
                firstEchoVel = msg.getVelocity();
                break;
            }
        }
        if (firstEchoVel > 0)
            break;
        elapsed += 512;
    }

    // Velocity grew from 50 to round(50 * 1.5) = 75!
    assert(firstEchoVel > 50);
    assert(firstEchoVel == 75);

    // Test decay = 2.0f max clamp
    delayBlock->setParameterValue(2, 2.0f);
    assert(std::abs(delayBlock->getParameterValue(2) - 2.0f) < 0.01f);

    // -------------------------------------------------------------
    // 3. Scale Progression 1/4 Bar (0.25 Bars) Block Duration
    // -------------------------------------------------------------
    ScaleProgression prog;
    prog.clear();

    prog.setBlock(0, { 0, Scale_Major, 0.25f, "1/4 Bar C" });
    prog.addBlock({ 9, Scale_NaturalMinor, 0.5f, "1/2 Bar Am" });
    prog.setEnabled(true);
    prog.setLoop(true);

    assert(prog.getNumBlocks() == 2);
    assert(std::abs(prog.getBlock(0).bars - 0.25f) < 0.001f);
    assert(std::abs(prog.getTotalBars() - 0.75f) < 0.001f);

    // In 4/4 time, 1 bar = 4.0 PPQ.
    // 0.25 bar = 1.0 PPQ. Total 0.75 bar = 3.0 PPQ.
    // At ppq = 0.5 (within first 1/4 bar):
    auto st0 = prog.getPlaybackState(0.5, 4, 4);
    assert(st0.activeBlockIndex == 0);
    assert(st0.activeRootKey == 0);
    assert(st0.activeScaleType == Scale_Major);

    // At ppq = 1.5 (past 1.0 PPQ, within block 1 which is 1.0 to 3.0 PPQ):
    auto st1 = prog.getPlaybackState(1.5, 4, 4);
    assert(st1.activeBlockIndex == 1);
    assert(st1.activeRootKey == 9);
    assert(st1.activeScaleType == Scale_NaturalMinor);

    // At ppq = 3.2 (loop wrapped back into first block):
    auto stWrap = prog.getPlaybackState(3.2, 4, 4);
    assert(stWrap.activeBlockIndex == 0);

    std::cout << "  -> Routing, Delay Decay 200%, and 1/4 Bar Progression tests passed!" << std::endl;
}

void testMenusMatchWhatIsPlayed()
{
    std::cout << "[TEST] Running menu and factory preset tests..." << std::endl;

    // Every chord in the Type menu, played on C
    const std::vector<std::pair<juce::String, std::set<int>>> chords = {
        { "Major", { 0, 4, 7 } }, { "Minor", { 0, 3, 7 } }, { "Dominant 7", { 0, 4, 7, 10 } }, { "Major 7", { 0, 4, 7, 11 } },
        { "Minor 7", { 0, 3, 7, 10 } }, { "Sus2", { 0, 2, 7 } }, { "Sus4", { 0, 5, 7 } }, { "Diminished", { 0, 3, 6 } },
        { "9th", { 0, 4, 7, 10, 14 } }, { "Power", { 0, 7, 12 } }
    };
    ChordBlock chord;
    chord.prepare(44100.0, 512);
    chord.setParameterValue(3, 0.0f); // no strum
    for (size_t i = 0; i < chords.size(); ++i)
    {
        assert(chord.getParameterDef(0).options[i + 1] == chords[i].first);
        chord.reset();
        chord.setParameterValue(0, static_cast<float>(i + 1));
        juce::MidiBuffer in, out;
        in.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8) 100), 0);
        BlockContext ctx;
        ctx.numSamples = 512;
        chord.processBlock(in, out, ctx);
        std::set<int> played;
        for (const auto meta : out)
            if (meta.getMessage().isNoteOn())
                played.insert(meta.getMessage().getNoteNumber() - 60);
        assert(played == chords[i].second);
    }

    // C# in C major: two neighbours are equally close.
    using Snap = ScaleTheory::SnapDirection;
    assert(ScaleTheory::quantizeToScale(61, 0, Scale_Major, Snap::Closest) == 60);
    assert(ScaleTheory::quantizeToScale(61, 0, Scale_Major, Snap::Up) == 62);
    assert(ScaleTheory::quantizeToScale(61, 0, Scale_Major, Snap::Down) == 60);
    // D in C minor pentatonic (C Eb F G Bb): Eb is closest, C is below
    assert(ScaleTheory::quantizeToScale(62, 0, Scale_PentatonicMinor, Snap::Closest) == 63);
    assert(ScaleTheory::quantizeToScale(62, 0, Scale_PentatonicMinor, Snap::Down) == 60);

    // Every setting in every factory preset exists and is in range, and every preset plays
    for (const auto& preset : PresetManager::getFactoryPresets())
    {
        const auto rack = preset.state.getChildWithName("Blocks");
        assert(rack.getNumChildren() > 0);
        for (const auto& saved : rack)
        {
            auto block = MidiBlockFactory::createBlock(saved["type"].toString());
            assert(block != nullptr);
            for (int p = 0; p < saved.getNumProperties(); ++p)
            {
                const auto id = saved.getPropertyName(p).toString();
                if (id == "type" || id == "bypassed" || id == "routingMode")
                    continue;
                bool found = false;
                for (int i = 0; i < block->getNumParameters(); ++i)
                {
                    const auto& def = block->getParameterDef(i);
                    const float value = static_cast<float>(saved[saved.getPropertyName(p)]);
                    found = found || (def.id == id && value >= def.minValue && value <= def.maxValue);
                }
                if (!found)
                    std::cout << "  - " << preset.name << ": bad setting " << id << std::endl;
                assert(found);
            }
        }

        MidiChainProcessor chain;
        chain.prepare(44100.0, 512);
        chain.setState(preset.state);
        BlockContext ctx;
        ctx.numSamples = 512;
        int notes = 0;
        for (int b = 0; b < 2400; ++b)
        {
            juce::MidiBuffer midi;
            // Several long presses, because some presets drop notes at random
            if (b % 400 == 1)
                midi.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8) 100), 0);
            if (b % 400 == 380)
                midi.addEvent(juce::MidiMessage::noteOff(1, 60), 0);
            chain.processMidi(midi, ctx);
            for (const auto meta : midi)
                notes += meta.getMessage().isNoteOn() ? 1 : 0;
            ctx.ppqPosition += 512.0 / 44100.0 * 2.0;
        }
        std::cout << "  - " << preset.name << ": " << notes << " notes from 6 key presses" << std::endl;
        assert(notes > 0);
    }
    std::cout << "  -> Menus and presets match!" << std::endl;
}

void testControlTextMatchesValue()
{
    std::cout << "[TEST] Control text and typed values..." << std::endl;
    for (const auto& type : MidiBlockFactory::getCatalog())
    {
        auto block = MidiBlockFactory::createBlock(type.typeId);
        for (int i = 0; i < block->getNumParameters(); ++i)
        {
            const auto& def = block->getParameterDef(i);
            if (!def.options.empty())
                continue;
            for (float v : { def.minValue, def.defaultValue, def.maxValue })
                assert(std::abs(def.fromText(def.toText(v)) - v) < 0.0051f);
        }
    }
    const ParameterDefinition gate { "g", "Gate", 0.0f, 1.0f, 0.8f, 0.01f, "%", {} };
    assert(gate.toText(0.8f) == "80 %");
    assert(gate.toText(0.0f) == "0 %");
    assert(std::abs(gate.fromText("35") - 0.35f) < 1.0e-5f);
    std::cout << "  -> Percentages read as percentages!" << std::endl;
}

void testMidiCapture()
{
    std::cout << "[TEST] Capture of the last bars..." << std::endl;
    auto capture = std::make_unique<MidiCapture>();
    assert(capture->getLastBars(4).numNotes == 0);

    // Host at 120 bpm starting on beat 9 (bar 3, second beat): a note on each beat, half a beat long
    constexpr double rate = 48000.0;
    constexpr int block = 480; // 0.02 beats
    double ppq = 9.0;
    int blocksDone = 0;
    const auto play = [&](int blocks, bool playing, bool withNotes)
    {
        for (int b = 0; b < blocks; ++b, ++blocksDone, ppq += 0.02)
        {
            juce::MidiBuffer midi;
            const int position = juce::roundToInt(ppq * 50.0) % 50;
            if (withNotes && position == 0) midi.addEvent(juce::MidiMessage::noteOn(1, 60 + juce::roundToInt(ppq) % 4, (juce::uint8) 100), 0);
            if (withNotes && position == 25) midi.addEvent(juce::MidiMessage::noteOff(1, 60 + (int) ppq % 4), 0);
            int allocations = 0;
            {
                const AllocationCounter counter;
                capture->record(midi, block, rate, 120.0, 4.0, playing, ppq);
                allocations = counter.count();
            }
            assert(allocations == 0);
        }
    };
    play(50 * 23, true, true); // to beat 32
    const auto check = [&](const MidiCapture::Clip& clip, int bars)
    {
        assert(clip.numNotes == bars * 4 && std::abs(clip.lengthInBeats - bars * 4.0) < 1.0e-9);
        int beat = 0;
        for (const auto* e : clip.sequence)
            if (e->message.isNoteOn())
            {
                assert(std::abs(e->message.getTimeStamp() - beat) < 1.0e-3); // lined up with the host's bars
                assert(e->message.getNoteNumber() == 60 + beat % 4);
                assert(e->noteOffObject != nullptr && std::abs(e->noteOffObject->message.getTimeStamp() - beat - 0.5) < 1.0e-3);
                ++beat;
            }
    };
    check(capture->getLastBars(4), 4);
    ppq = 16.0; // the host loops back
    play(200, true, true);
    check(capture->getLastBars(2), 2);
    play(1000, false, false); // stopping does not push the music out
    check(capture->getLastBars(4), 4);

    // The file reads back the same
    const auto file = juce::File::createTempFile(".mid");
    assert(MidiCapture::writeFile(capture->getLastBars(4), file));
    juce::FileInputStream in(file);
    juce::MidiFile read;
    assert(read.readFrom(in) && read.getNumTracks() == 1 && read.getTimeFormat() == 960);
    int notes = 0;
    for (const auto* e : *read.getTrack(0))
        notes += e->message.isNoteOn() ? 1 : 0;
    assert(notes == 16);
    file.deleteFile();

    // More than it can hold: the newest stay
    for (int i = 0; i < 20000; ++i)
    {
        juce::MidiBuffer midi;
        midi.addEvent(i % 2 == 0 ? juce::MidiMessage::noteOn(2, 40, (juce::uint8) 90) : juce::MidiMessage::noteOff(2, 40), 0);
        capture->record(midi, block, rate, 120.0, 4.0, false, 0.0);
    }
    assert(capture->getLastBars(4).numNotes >= 399);
    std::cout << "  -> The last bars are kept in time!" << std::endl;
}

void testNoStuckNotesWhenRackChanges()
{
    std::cout << "[TEST] Running stuck-note tests for rack changes..." << std::endl;

    BlockContext ctx;
    ctx.numSamples = 512;

    // Plays a note through a +12 transpose, makes a change while it is held, then lets go of the key.
    // Every note that was started must have been ended.
    const auto check = [&](const char* name, const std::function<void(MidiChainProcessor&)>& change)
    {
        MidiChainProcessor chain;
        chain.prepare(44100.0, 512);
        chain.addBlock("transpose");
        chain.getBlock(0)->setParameterValue(0, 12.0f);

        std::set<int> sounding;
        const auto run = [&](const juce::MidiMessage* msg)
        {
            juce::MidiBuffer midi;
            if (msg != nullptr) midi.addEvent(*msg, 10);
            chain.processMidi(midi, ctx);
            for (const auto meta : midi)
            {
                const auto m = meta.getMessage();
                if (m.isNoteOn()) sounding.insert(m.getNoteNumber());
                else if (m.isNoteOff()) sounding.erase(m.getNoteNumber());
            }
        };

        run(nullptr);
        const auto on = juce::MidiMessage::noteOn(1, 60, (juce::uint8) 100);
        const auto off = juce::MidiMessage::noteOff(1, 60);
        run(&on);
        assert(sounding.count(72) == 1);
        change(chain);
        run(nullptr);
        run(&off);
        std::cout << "  - " << name << ": " << sounding.size() << " stuck" << std::endl;
        assert(sounding.empty());
    };

    check("master bypass", [](auto& c) { c.setMasterBypassed(true); });
    check("remove block", [](auto& c) { c.removeBlock(0); });
    check("clear rack", [](auto& c) { c.clearAllBlocks(); });
    check("bypass block", [](auto& c) { c.getBlock(0)->setBypassed(true); });
    check("insert transpose", [](auto& c) { c.insertBlock(0, "transpose"); c.getBlock(0)->setParameterValue(0, 7.0f); });
    check("solo another block", [](auto& c) { c.addBlock("filter"); c.getBlock(1)->setSoloed(true); });
    check("load state", [](auto& c) { MidiChainProcessor empty; c.setState(empty.getState()); });

    std::cout << "  -> No stuck notes!" << std::endl;
}

void testEveryBlockUnderStress()
{
    std::cout << "[TEST] Running every block with random settings and random notes..." << std::endl;

    juce::Random random(1);
    int failures = 0;
    for (const int numSamples : { 64, 512 })
    {
        for (const auto& info : MidiBlockFactory::getCatalog())
        {
            MidiChainProcessor chain;
            chain.prepare(44100.0, numSamples);
            chain.addBlock(info.typeId);
            auto* block = chain.getBlock(0);
            chain.getScaleProgression().setEnabled(true);

            BlockContext ctx;
            ctx.numSamples = numSamples;
            ctx.isPlaying = true;

            juce::MidiBuffer midi;
            midi.ensureSize(16384);
            int allocations = 0, outside = 0;
            std::set<int> held, sounding;

            const auto process = [&]
            {
                {
                    const AllocationCounter counter;
                    chain.processMidi(midi, ctx);
                    allocations += counter.count();
                }
                for (const auto meta : midi)
                {
                    const auto msg = meta.getMessage();
                    outside += (meta.samplePosition < 0 || meta.samplePosition >= numSamples) ? 1 : 0;
                    if (msg.isNoteOn())       sounding.insert(msg.getChannel() * 128 + msg.getNoteNumber());
                    else if (msg.isNoteOff()) sounding.erase(msg.getChannel() * 128 + msg.getNoteNumber());
                }
                ctx.ppqPosition += numSamples / 44100.0 * 2.0;
            };

            for (int i = 0; i < 3000; ++i)
            {
                if (i % 40 == 0 && block->getNumParameters() > 0)
                {
                    const int p = random.nextInt(block->getNumParameters());
                    const auto& def = block->getParameterDef(p);
                    block->setParameterValue(p, def.minValue + random.nextFloat() * (def.maxValue - def.minValue));
                }
                midi.clear();
                if (i % 4 == 0)
                {
                    const int note = 40 + random.nextInt(40);
                    if (held.insert(note).second)
                        midi.addEvent(juce::MidiMessage::noteOn(1, note, (juce::uint8) 100), random.nextInt(numSamples));
                    else if (held.erase(note) > 0)
                        midi.addEvent(juce::MidiMessage::noteOff(1, note), random.nextInt(numSamples));
                    midi.addEvent(juce::MidiMessage::controllerEvent(1, 1, random.nextInt(128)), random.nextInt(numSamples));
                }
                process();
            }

            // Let go of every key and wait for echoes and rolls to finish
            if (info.typeId == "arpeggiator")
                block->setParameterValue(9, 0.0f); // Hold off
            midi.clear();
            for (const int note : held)
                midi.addEvent(juce::MidiMessage::noteOff(1, note), 0);
            process();
            for (int i = 0; i < 20 * 44100 / numSamples; ++i)
            {
                midi.clear();
                process();
            }

            if (allocations + outside + (int) sounding.size() > 0)
                std::cout << "  - " << info.typeId << " (" << numSamples << " samples): " << allocations << " allocations, "
                          << outside << " events outside the buffer, " << sounding.size() << " stuck notes" << std::endl;
            failures += (allocations + outside + (int) sounding.size() > 0) ? 1 : 0;
        }
    }
    assert(failures == 0);
    std::cout << "  -> All blocks pass!" << std::endl;
}

//==============================================================================
/** What a host would see: values, names and gestures reported by the plugin */
struct FakeHost : juce::AudioProcessorListener
{
    void audioProcessorParameterChanged(juce::AudioProcessor*, int index, float value) override { edits.push_back({ index, value }); }
    void audioProcessorChanged(juce::AudioProcessor*, const ChangeDetails& d) override { nameChanges += d.parameterInfoChanged ? 1 : 0; }
    void audioProcessorParameterChangeGestureBegin(juce::AudioProcessor*, int) override { ++begins; }
    void audioProcessorParameterChangeGestureEnd(juce::AudioProcessor*, int) override { ++ends; }
    void clear() { edits.clear(); nameChanges = begins = ends = 0; }

    std::vector<std::pair<int, float>> edits;
    int nameChanges = 0, begins = 0, ends = 0;
};

void testHostAutomation()
{
    std::cout << "[TEST] Host Automation..." << std::endl;
    const juce::ScopedJuceInitialiser_GUI juceRuntime;

    MidiFluxAudioProcessor plugin;
    auto& chain = plugin.getChain();
    auto* timer = dynamic_cast<HostParameters*>(chain.getAutomation());
    assert(timer != nullptr);
    plugin.setPlayConfigDetails(2, 2, 44100.0, 256);
    plugin.prepareToPlay(44100.0, 256);
    chain.clearAllBlocks();
    chain.addBlock("transpose");
    chain.addBlock("filter");

    auto param = [&](const juce::String& id)
    {
        for (auto* p : plugin.getParameters())
            if (dynamic_cast<juce::HostedAudioProcessorParameter*>(p)->getParameterID() == id)
                return p;
        assert(false);
        return plugin.getParameters()[0];
    };

    // The list never changes length, and IDs are unique
    const int numParams = plugin.getParameters().size();
    std::set<juce::String> ids;
    for (auto* p : plugin.getParameters())
        ids.insert(dynamic_cast<juce::HostedAudioProcessorParameter*>(p)->getParameterID());
    assert(static_cast<int>(ids.size()) == numParams);

    juce::AudioBuffer<float> audio(2, 256);
    juce::MidiBuffer midi;
    auto process = [&] { plugin.processBlock(audio, midi); };

    FakeHost host;
    plugin.addListener(&host);
    process();
    timer->timerCallback();
    host.clear();

    // Host automation reaches every kind of control, and isn't echoed back
    auto* transpose = chain.getBlock(0);
    int moved = 0;
    for (int i = 0; i < transpose->getNumParameters(); ++i)
    {
        const auto& def = transpose->getParameterDef(i);
        auto* p = param("slot1_p" + juce::String(i + 1));
        assert(p->getName(100) == "Slot 1 " + transpose->getDisplayName() + ": " + def.name);
        for (const float v : { 0.0f, 0.37f, 1.0f })
        {
            p->setValueNotifyingHost(v);
            process();
            float expected = def.minValue + v * (def.maxValue - def.minValue);
            if (def.step > 0.0f)
                expected = def.minValue + std::round((expected - def.minValue) / def.step) * def.step;
            assert(std::abs(transpose->getParameterValue(i) - expected) < 1.0e-3f);
            assert(p->getValue() == (expected - def.minValue) / (def.maxValue - def.minValue));
            assert(std::abs(p->getValueForText(p->getText(v, 100)) * (def.maxValue - def.minValue)
                            - (expected - def.minValue)) < 0.02f);
            ++moved;
        }
    }
    param("slot1_on")->setValue(0.0f);
    param("slot1_solo")->setValue(1.0f);
    param("slot1_parallel")->setValue(1.0f);
    param("root_key")->setValue(7.0f / 11.0f);
    param("scale")->setValue(1.0f);
    param("scale_sequence")->setValue(1.0f);
    process();
    assert(transpose->isBypassed() && transpose->isSoloed() && transpose->getRoutingMode() == RoutingMode::Parallel);
    assert(chain.getGlobalRootKey() == 7 && chain.getGlobalScaleType() == NumScales - 1);
    assert(chain.getScaleProgression().isEnabled());
    host.clear();
    timer->timerCallback();
    assert(host.edits.empty());
    std::cout << "  -> " << moved << " automated values arrive exactly and are not echoed" << std::endl;

    // A change made in the window is reported once, inside a gesture
    chain.getBlock(1)->setParameterValue(0, chain.getBlock(1)->getParameterDef(0).maxValue);
    process();
    timer->timerCallback();
    assert(host.edits.size() == 1 && host.edits[0].second == 1.0f && host.begins == 1 && host.ends == 1);
    host.clear();

    // While a knob is held there is one gesture, however far it moves
    timer->setGestureActive(1, ChainAutomation::FirstModuleControl, true);
    for (const float v : { 0.0f, 1.0f, 0.0f })
    {
        const auto& def = chain.getBlock(1)->getParameterDef(0);
        chain.getBlock(1)->setParameterValue(0, def.minValue + v * (def.maxValue - def.minValue));
        process();
        timer->timerCallback();
    }
    timer->setGestureActive(1, ChainAutomation::FirstModuleControl, false);
    assert(host.edits.size() == 3 && host.begins == 1 && host.ends == 1);
    host.clear();

    // Automation follows a module when it moves, and the freed slot goes to the next one added
    chain.moveBlock(0, 1);
    timer->timerCallback();
    assert(host.nameChanges == 1 && host.edits.empty());
    param("slot1_on")->setValue(1.0f);
    process();
    assert(chain.getBlock(1) == transpose && !transpose->isBypassed());

    param("slot1_p1")->setValue(0.25f); // still waiting when its module goes
    chain.removeBlock(1);
    assert(param("slot1_p1")->getName(100).endsWith("(unused)"));
    chain.addBlock("arpeggiator");
    const float before = chain.getBlock(1)->getParameterValue(0);
    process();
    assert(chain.getBlock(1)->getParameterValue(0) == before);
    assert(param("slot1_p1")->getName(100).startsWith("Slot 1 Arpeggiator"));
    assert(plugin.getParameters().size() == numParams);

    // With no audio running, changes still go both ways
    param("root_key")->setValue(1.0f);
    timer->timerCallback();
    timer->timerCallback();
    assert(chain.getGlobalRootKey() == 11);

    // Projects keep slots, solo and automated values, and loading one isn't reported as edits
    chain.getBlock(0)->setSoloed(true);
    juce::MemoryBlock state;
    plugin.getStateInformation(state);
    MidiFluxAudioProcessor reopened;
    FakeHost otherHost;
    reopened.addListener(&otherHost);
    reopened.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    dynamic_cast<HostParameters*>(reopened.getChain().getAutomation())->timerCallback();
    assert(otherHost.edits.empty());
    assert(reopened.getChain().getBlock(0)->isSoloed());
    assert(reopened.getChain().getBlock(0)->getAutomationSlot() == 1);
    assert(reopened.getChain().getBlock(1)->getAutomationSlot() == 0);
    for (int i = 0; i < numParams; ++i)
        assert(reopened.getParameters()[i]->getName(100) == plugin.getParameters()[i]->getName(100)
               && reopened.getParameters()[i]->getCurrentValueAsText() == plugin.getParameters()[i]->getCurrentValueAsText());

    // Every module type fits, and more modules than slots is fine
    chain.clearAllBlocks();
    for (const auto& info : MidiBlockFactory::getCatalog())
        chain.addBlock(info.typeId);
    for (int i = 0; i < chain.getNumBlocks(); ++i)
    {
        assert(chain.getBlock(i)->getNumParameters() <= ChainAutomation::MaxModuleControls);
        assert(chain.getBlock(i)->getAutomationSlot() == (i < ChainAutomation::NumSlots ? i : -1));
    }
    auto* bypass = plugin.getBypassParameter();
    bypass->setValue(1.0f);

    // The audio thread moves all of this without allocating
    int allocations = 0;
    for (int pass = 0; pass < 50; ++pass)
    {
        const AllocationCounter counter;
        for (auto* p : plugin.getParameters())
            p->setValue(static_cast<float>(pass % 7) / 6.0f);
        process();
        allocations += pass > 0 ? counter.count() : 0; // the first pass sizes this test's own MIDI buffer
        midi.clear();
    }
    std::cout << "  -> " << allocations << " allocations while automating every parameter" << std::endl;
    assert(allocations == 0);
    plugin.removeListener(&host);
    std::cout << "  -> Host automation tests PASS!" << std::endl;
}

/** Runs notes through one block; each step is a list of messages at the start of a 512-sample buffer */
static std::vector<juce::MidiMessage> runSteps(MidiChainProcessor& chain, std::initializer_list<std::vector<juce::MidiMessage>> steps, int buffersPerStep = 20)
{
    std::vector<juce::MidiMessage> result;
    BlockContext ctx;
    ctx.numSamples = 512;
    for (const auto& step : steps)
        for (int i = 0; i < buffersPerStep; ++i)
        {
            juce::MidiBuffer midi;
            if (i == 0)
                for (const auto& m : step)
                    midi.addEvent(m, 0);
            chain.processMidi(midi, ctx);
            for (const auto meta : midi)
                result.push_back(meta.getMessage());
        }
    return result;
}

static juce::MidiMessage noteOn(int note, int channel = 1, int velocity = 100) { return juce::MidiMessage::noteOn(channel, note, (juce::uint8) velocity); }
static juce::MidiMessage noteOff(int note, int channel = 1) { return juce::MidiMessage::noteOff(channel, note); }

static std::vector<int> notesOf(const std::vector<juce::MidiMessage>& messages)
{
    std::vector<int> notes;
    for (const auto& m : messages)
        if (m.isNoteOn())
            notes.push_back(m.getNoteNumber());
    return notes;
}

static void setParam(MidiBlock& block, const juce::String& id, float value)
{
    for (int i = 0; i < block.getNumParameters(); ++i)
        if (block.getParameterDef(i).id == id)
            return block.setParameterValue(i, value);
    assert(false);
}

void testChordFollower()
{
    std::cout << "[TEST] Chord Follower..." << std::endl;
    const auto name = [](std::initializer_list<int> notes)
    {
        uint16_t mask = 0;
        for (const int n : notes) mask = static_cast<uint16_t>(mask | (1 << (n % 12)));
        return DetectedChord::find(mask, *notes.begin() % 12).getName();
    };
    assert(name({ 48, 52, 55 }) == "C");
    assert(name({ 52, 55, 60 }) == "C");        // an inversion keeps its name
    assert(name({ 45, 48, 52 }) == "Am");
    assert(name({ 45, 48, 52, 55 }) == "Am7");  // the same notes as C6...
    assert(name({ 48, 52, 55, 57 }) == "C6");   // ...named after the bass
    assert(name({ 47, 50, 53, 57 }) == "Bm7b5");
    assert(name({ 50, 54, 57, 60, 64 }) == "D9");
    assert(name({ 48, 52, 55, 61 }) == "C");    // an extra note does not hide the chord
    assert(name({ 48 }).isEmpty());

    MidiChainProcessor chain;
    chain.prepare(44100.0, 512);
    chain.addBlock("chord_follow");
    auto& block = *chain.getBlock(0);

    // Without a chord the melody passes; over F major every note lands on F, A or C
    assert(notesOf(runSteps(chain, { { noteOn(74) }, { noteOff(74) } })) == std::vector<int>({ 74 }));
    auto out = runSteps(chain, { { noteOn(41), noteOn(45), noteOn(48) }, { noteOn(74), noteOn(79), noteOn(64) }, { noteOff(74), noteOff(79), noteOff(64) } });
    assert(notesOf(out) == std::vector<int>({ 41, 45, 48, 72, 77, 65 }));
    assert(block.getStatusDescription() == "F");
    assert(out.back().isNoteOff() && out.back().getNoteNumber() == 65);

    // Keep Last: the chord still counts after its keys are released
    assert(notesOf(runSteps(chain, { { noteOff(41), noteOff(45), noteOff(48) }, { noteOn(74) }, { noteOff(74) } })) == std::vector<int>({ 72 }));
    setParam(block, "keepLast", 0.0f);
    assert(notesOf(runSteps(chain, { { noteOn(41) }, { noteOff(41) }, { noteOn(74) }, { noteOff(74) } })) == std::vector<int>({ 41, 74 }));

    // Chord Scale: C major holds an F major chord, so its white keys stay and black ones move. D7 is outside: D mixolydian
    setParam(block, "snapTo", 1.0f);
    setParam(block, "playChord", 0.0f);
    assert(notesOf(runSteps(chain, { { noteOn(41), noteOn(45), noteOn(48) }, { noteOn(74), noteOn(66) }, { noteOff(74), noteOff(66), noteOff(41), noteOff(45), noteOff(48) } })) == std::vector<int>({ 74, 65 }));
    assert(notesOf(runSteps(chain, { { noteOn(38), noteOn(42), noteOn(45), noteOn(48) }, { noteOn(65) }, { noteOff(65), noteOff(38), noteOff(42), noteOff(45), noteOff(48) } })) == std::vector<int>({ 64 }));

    // Chords on their own channel, anywhere on the keyboard
    setParam(block, "chordSource", 1.0f);
    setParam(block, "chordChannel", 5.0f);
    setParam(block, "snapTo", 0.0f);
    assert(notesOf(runSteps(chain, { { noteOn(84, 5), noteOn(88, 5), noteOn(91, 5) }, { noteOn(50) }, { noteOff(50), noteOff(84, 5), noteOff(88, 5), noteOff(91, 5) } })) == std::vector<int>({ 48 }));

    // A melody note on a chord key: letting go of it leaves the chord sounding
    setParam(block, "chordSource", 0.0f);
    setParam(block, "playChord", 1.0f);
    out = runSteps(chain, { { noteOn(59), noteOn(55) }, { noteOn(60) }, { noteOff(60) } });
    assert(notesOf(out) == std::vector<int>({ 59, 55, 59 }));
    assert(out.back().isNoteOn());
    out = runSteps(chain, { { noteOff(59), noteOff(55) } });
    assert(out.size() == 2);
    std::cout << "  -> Chord Follower passed!" << std::endl;
}

void testVoiceLeading()
{
    std::cout << "[TEST] Voice Leading..." << std::endl;
    MidiChainProcessor chain;
    chain.prepare(44100.0, 512);
    chain.addBlock("voice_leading");
    const auto chord = [&](std::initializer_list<int> notes)
    {
        std::vector<juce::MidiMessage> on, off;
        for (const int n : notes) { on.push_back(noteOn(n)); off.push_back(noteOff(n)); }
        auto out = runSteps(chain, { on, off });
        auto played = notesOf(out);
        std::sort(played.begin(), played.end());
        assert(out.size() == notes.size() * 2);
        return played;
    };
    // C, F, G, C in root position become the inversions next to each other
    assert(chord({ 60, 64, 67 }) == std::vector<int>({ 60, 64, 67 }));
    assert(chord({ 65, 69, 72 }) == std::vector<int>({ 60, 65, 69 }));
    assert(chord({ 67, 71, 74 }) == std::vector<int>({ 59, 62, 67 }));
    assert(chord({ 72, 76, 79 }) == std::vector<int>({ 60, 64, 67 }));

    // After a pause it starts over with the keys as played
    runSteps(chain, { {} }, 5 * 44100 / 512);
    assert(chord({ 72, 76, 79 }) == std::vector<int>({ 72, 76, 79 }));

    // The bass can stay where it is played, and nothing leaves the range
    setParam(*chain.getBlock(0), "bassBelow", 48.0f);
    assert(chord({ 29, 65, 69, 72 }).front() == 29);
    for (const int root : { 48, 60, 72, 84, 96 })
        for (const int n : chord({ root, root + 4, root + 7 }))
            assert(n >= 48 && n <= 84);

    // Legato: a note shared by both chords is still sounding after the first chord is released
    auto out = runSteps(chain, { { noteOn(60), noteOn(64), noteOn(67) }, { noteOn(72), noteOn(65), noteOn(69) }, { noteOff(60), noteOff(64), noteOff(67) } });
    std::set<int> sounding;
    for (const auto& m : out)
        if (m.isNoteOn()) sounding.insert(m.getNoteNumber()); else sounding.erase(m.getNoteNumber());
    assert(sounding.size() == 3);
    std::cout << "  -> Voice Leading passed!" << std::endl;
}

void testChannelSpread()
{
    std::cout << "[TEST] Channel Spread..." << std::endl;
    MidiChainProcessor chain;
    chain.prepare(44100.0, 512);
    chain.addBlock("channel_spread");
    auto& block = *chain.getBlock(0);
    const auto channels = [](const std::vector<juce::MidiMessage>& messages)
    {
        std::vector<int> result;
        for (const auto& m : messages) result.push_back(m.getChannel());
        return result;
    };
    // Take turns, skipping channels that are still playing; note-offs follow their notes
    assert(channels(runSteps(chain, { { noteOn(60), noteOn(62) }, { noteOff(62) }, { noteOn(64), noteOn(65) }, { noteOn(67) }, { noteOff(60), noteOff(64), noteOff(65), noteOff(67) } }))
           == std::vector<int>({ 1, 2, 2, 3, 4, 2, 1, 3, 4, 2 }));
    assert(channels(runSteps(chain, { { juce::MidiMessage::controllerEvent(1, 64, 127), juce::MidiMessage::pitchWheel(1, 9000) } })) == std::vector<int>({ 1, 2, 3, 4, 1, 2, 3, 4 }));

    setParam(block, "spreadMode", 1.0f);
    setParam(block, "firstChannel", 10.0f);
    assert(channels(runSteps(chain, { { noteOn(24), noteOn(96) }, { noteOff(24), noteOff(96) } })) == std::vector<int>({ 10, 13, 10, 13 }));
    setParam(block, "spreadMode", 3.0f);
    assert(channels(runSteps(chain, { { noteOn(60, 1, 1), noteOn(61, 1, 127) }, { noteOff(60), noteOff(61) } })) == std::vector<int>({ 10, 13, 10, 13 }));

    // Never past channel 16
    setParam(block, "spreadMode", 0.0f);
    setParam(block, "firstChannel", 15.0f);
    for (const int c : channels(runSteps(chain, { { noteOn(60), noteOn(61), noteOn(62) }, { noteOff(60), noteOff(61), noteOff(62) } })))
        assert(c == 15 || c == 16);
    std::cout << "  -> Channel Spread passed!" << std::endl;
}

void testRandomLock()
{
    std::cout << "[TEST] Locked random choices..." << std::endl;
    MidiChainProcessor chain;
    chain.prepare(44100.0, 512);
    for (const char* type : { "probability", "mutator", "humanizer", "chords", "ratchet" })
        chain.addBlock(type);

    // Sixteenth notes from a given bar on. The buffer size may differ between two playbacks
    const auto play = [&](int firstBar, int numBars, int bufferSize)
    {
        chain.reset();
        BlockContext ctx;
        ctx.numSamples = bufferSize;
        BlockContext stopped = ctx;
        juce::MidiBuffer none;
        chain.processMidi(none, stopped);
        ctx.isPlaying = true;
        std::vector<std::string> result;
        const int samplesPerNote = 11025 / 2, total = numBars * 88200;
        for (int pos = 0; pos < total; pos += bufferSize)
        {
            ctx.ppqPosition = firstBar * 4.0 + pos / 22050.0;
            juce::MidiBuffer midi;
            for (int i = 0; i < bufferSize; ++i)
            {
                const int inBar = (pos + i) % 88200, step = inBar / samplesPerNote, note = 60 + step % 7;
                if (step < 16 && inBar % samplesPerNote == 0)    midi.addEvent(noteOn(note), i);
                if (step < 16 && inBar % samplesPerNote == 4000) midi.addEvent(noteOff(note), i);
            }
            chain.processMidi(midi, ctx);
            for (const auto meta : midi)
                if (meta.getMessage().isNoteOn())
                    result.push_back(std::to_string(meta.getMessage().getNoteNumber()) + "/" + std::to_string(meta.getMessage().getVelocity()));
        }
        return result;
    };
    const auto first = play(0, 4, 512);
    std::cout << "  - " << first.size() << " notes in 4 bars" << std::endl;
    assert(first.size() > 20);
    assert(play(0, 4, 512) != first);

    chain.setRandomLocked(true);
    const auto locked = play(0, 4, 512);
    assert(play(0, 4, 512) == locked);

    // It is part of the project
    const auto state = chain.getState();
    chain.setRandomLocked(false);
    assert(play(0, 4, 512) != locked);
    chain.setRandomLocked(true);
    assert(play(0, 4, 512) != locked);
    chain.setState(state);
    assert(play(0, 4, 512) == locked);

    // Bar 3 is the same wherever playback starts, with a block that keeps nothing from bar to bar
    chain.clearAllBlocks();
    chain.addBlock("mutator");
    const auto whole = play(0, 4, 441), end = play(2, 2, 441);
    assert(end.size() < whole.size());
    assert(std::equal(end.rbegin(), end.rend(), whole.rbegin()));
    std::cout << "  -> Locked random choices passed!" << std::endl;
}

/** What an MPE synth hears: the notes on each channel, and their expression */
struct MpeEar
{
    struct Channel { std::set<int> notes; int bend = 8192, pressure = 0, slide = 64; };
    std::array<Channel, 17> channels;
    int strays = 0, shared = 0;

    void hear(const juce::MidiBuffer& midi)
    {
        for (const auto meta : midi)
        {
            const auto m = meta.getMessage();
            auto& c = channels[(size_t) m.getChannel()];
            if (m.isNoteOn())
            {
                strays += m.getChannel() == 1 ? 1 : 0;
                shared += !c.notes.empty() && count() < 15 ? 1 : 0;
                c.notes.insert(m.getNoteNumber());
            }
            else if (m.isNoteOff()) strays += c.notes.erase(m.getNoteNumber()) == 0 ? 1 : 0;
            else if (m.isPitchWheel()) c.bend = m.getPitchWheelValue();
            else if (m.isChannelPressure()) c.pressure = m.getChannelPressureValue();
            else if (m.isController() && m.getControllerNumber() == 74) c.slide = m.getControllerValue();
        }
    }
    int count() const { int n = 0; for (const auto& c : channels) n += (int) c.notes.size(); return n; }
    const Channel* find(int note) const { for (const auto& c : channels) if (c.notes.count(note) > 0) return &c; return nullptr; }
};

void testMpe()
{
    std::cout << "[TEST] MPE through the rack..." << std::endl;
    using M = juce::MidiMessage;
    const auto run = [](MidiChainProcessor& chain, MpeEar& ear, std::initializer_list<M> messages, int blocks = 1)
    {
        BlockContext ctx;
        ctx.isPlaying = true;
        for (int i = 0; i < blocks; ++i)
        {
            juce::MidiBuffer midi;
            if (i == 0) for (const auto& m : messages) midi.addEvent(m, 0);
            chain.processMidi(midi, ctx);
            ear.hear(midi);
        }
    };

    {
        // Two bent keys through a transposer: each keeps its own bend
        MidiChainProcessor chain;
        chain.prepare(44100.0, 512);
        chain.addBlock("transpose");
        chain.getBlock(0)->setParameterValue(0, 12.0f);
        chain.setMpe(true);
        MpeEar ear;
        run(chain, ear, { M::pitchWheel(2, 9000), M::noteOn(2, 60, (juce::uint8) 90), M::pitchWheel(3, 7000), M::noteOn(3, 64, (juce::uint8) 90) });
        assert(ear.count() == 2);
        std::set<int> bends;
        for (const auto& c : ear.channels) if (!c.notes.empty()) bends.insert(c.bend);
        assert((bends == std::set<int> { 7000, 9000 }));
        run(chain, ear, { M::pitchWheel(2, 10000), M::channelPressureChange(3, 77), M::controllerEvent(2, 74, 99), M::pitchWheel(1, 8000), M::controllerEvent(5, 64, 127) });
        bends.clear();
        for (const auto& c : ear.channels) if (!c.notes.empty()) { bends.insert(c.bend); assert(c.bend == 10000 ? c.slide == 99 && c.pressure == 0 : c.slide == 64 && c.pressure == 77); }
        assert((bends == std::set<int> { 7000, 10000 }));
        assert(ear.channels[1].bend == 8000); // for everyone
        run(chain, ear, { M::noteOff(2, 60), M::noteOff(3, 64) });
        assert(ear.count() == 0 && ear.strays == 0 && ear.shared == 0);
    }
    {
        // A chord from one key: every note on its own channel, all bend together
        MidiChainProcessor chain;
        chain.prepare(44100.0, 512);
        chain.addBlock("chords");
        chain.setMpe(true);
        MpeEar ear;
        run(chain, ear, { M::pitchWheel(4, 9500), M::noteOn(4, 60, (juce::uint8) 90) }, 200);
        assert(ear.count() >= 3 && ear.shared == 0);
        run(chain, ear, { M::pitchWheel(4, 12000) });
        for (const auto& c : ear.channels) assert(c.notes.empty() || c.bend == 12000);
        run(chain, ear, { M::noteOff(4, 60) }, 200);
        assert(ear.count() == 0 && ear.strays == 0);
    }
    {
        // Echoes keep the bend their key had, whatever that channel plays next
        MidiChainProcessor chain;
        chain.prepare(44100.0, 512);
        chain.addBlock("delay");
        chain.setMpe(true);
        MpeEar ear;
        run(chain, ear, { M::pitchWheel(2, 9000), M::noteOn(2, 60, (juce::uint8) 100) }, 2);
        run(chain, ear, { M::noteOff(2, 60), M::pitchWheel(2, 5000), M::noteOn(2, 72, (juce::uint8) 100) });
        int echoes = 0;
        for (int i = 0; i < 300; ++i)
        {
            run(chain, ear, {});
            if (const auto* c = ear.find(72)) assert(c->bend == 5000);
            if (ear.find(60) != nullptr) ++echoes;
        }
        run(chain, ear, { M::noteOff(2, 72) }, 2000);
        std::cout << "  - an echo was heard in " << echoes << " blocks" << std::endl;
        assert(echoes > 0 && ear.count() == 0 && ear.shared == 0);
    }
    {
        // The arpeggiator plays every key with its own expression
        MidiChainProcessor chain;
        chain.prepare(44100.0, 512);
        chain.addBlock("arpeggiator");
        chain.setMpe(true);
        MpeEar ear;
        run(chain, ear, { M::pitchWheel(2, 9000), M::noteOn(2, 60, (juce::uint8) 100), M::pitchWheel(3, 5000), M::noteOn(3, 65, (juce::uint8) 100) });
        std::set<int> heard;
        for (int i = 0; i < 400; ++i)
        {
            run(chain, ear, {});
            for (const auto& c : ear.channels)
                for (const int n : c.notes) { heard.insert(n % 12); assert(c.bend == (n % 12 == 0 ? 9000 : 5000)); }
        }
        assert((heard == std::set<int> { 0, 5 }));
    }

    // Everything at once, and nothing hangs, meets on a channel or allocates memory
    juce::Random random(3);
    int allocations = 0, failures = 0;
    for (const auto& info : MidiBlockFactory::getCatalog())
    {
        MidiChainProcessor chain;
        chain.prepare(44100.0, 256);
        chain.addBlock(info.typeId);
        if (random.nextBool()) chain.addBlock("delay");
        chain.setMpe(true);
        BlockContext ctx;
        ctx.isPlaying = true;
        ctx.numSamples = 256;
        MpeEar ear;
        std::array<int, 17> held {};
        juce::MidiBuffer midi;
        midi.ensureSize(65536);
        const auto process = [&]
        {
            {
                const AllocationCounter counter;
                chain.processMidi(midi, ctx);
                allocations += counter.count();
            }
            ear.hear(midi);
            ctx.ppqPosition += 256 / 44100.0 * 2.0;
        };
        for (int i = 0; i < 1500; ++i)
        {
            midi.clear();
            const int c = 2 + random.nextInt(8);
            if (random.nextInt(3) == 0)
            {
                if (held[(size_t) c] > 0) { midi.addEvent(M::noteOff(c, held[(size_t) c]), 5); held[(size_t) c] = 0; }
                else { held[(size_t) c] = 40 + c * 5 + random.nextInt(5); midi.addEvent(M::noteOn(c, held[(size_t) c], (juce::uint8) 100), 5); }
            }
            midi.addEvent(M::pitchWheel(c, random.nextInt(16384)), random.nextInt(256));
            midi.addEvent(M::channelPressureChange(c, random.nextInt(128)), random.nextInt(256));
            process();
        }
        if (info.typeId == "arpeggiator") chain.getBlock(0)->setParameterValue(9, 0.0f);
        midi.clear();
        for (int c = 2; c < 17; ++c) if (held[(size_t) c] > 0) midi.addEvent(M::noteOff(c, held[(size_t) c]), 0);
        process();
        for (int i = 0; i < 4000; ++i) { midi.clear(); process(); }
        if (ear.count() + ear.shared + ear.strays > 0)
            std::cout << "  - " << info.typeId << ": " << ear.count() << " stuck, " << ear.shared << " on a busy channel, " << ear.strays << " strays" << std::endl;
        failures += ear.count() + ear.shared + ear.strays;
    }
    assert(failures == 0);
    std::cout << "  - " << allocations << " allocations" << std::endl;
    assert(allocations == 0);

    // Switching it while a key is down leaves nothing behind
    {
        MidiChainProcessor chain;
        chain.prepare(44100.0, 512);
        std::set<int> sounding;
        BlockContext ctx;
        const auto play = [&](std::initializer_list<M> messages)
        {
            juce::MidiBuffer midi;
            for (const auto& m : messages) midi.addEvent(m, 0);
            chain.processMidi(midi, ctx);
            for (const auto meta : midi)
            {
                const auto m = meta.getMessage();
                if (m.isNoteOn()) sounding.insert(m.getChannel() * 128 + m.getNoteNumber());
                if (m.isNoteOff()) sounding.erase(m.getChannel() * 128 + m.getNoteNumber());
            }
        };
        for (const bool on : { true, false })
        {
            play({ M::noteOn(5, 60, (juce::uint8) 100) });
            chain.setMpe(on);
            play({ M::noteOn(6, 67, (juce::uint8) 100) });
            play({ M::noteOff(5, 60), M::noteOff(6, 67) });
            assert(sounding.empty());
        }
    }

    // Kept in the project, but not in presets
    MidiFluxAudioProcessor first, second;
    first.getChain().setMpe(true);
    PresetManager::applyPreset(first.getChain(), 1);
    assert(first.getChain().isMpe());
    juce::MemoryBlock data;
    first.getStateInformation(data);
    second.setStateInformation(data.getData(), (int) data.getSize());
    assert(second.getChain().isMpe());
    std::cout << "  -> MPE passed!" << std::endl;
}

/** Settings that were shown but did nothing, or only part of what they say */
void testRepairedControls()
{
    std::cout << "[TEST] Running Swing, Gate Scale, Slip and Ghost Note tests..." << std::endl;
    using M = juce::MidiMessage;
    constexpr double rate = 48000.0;
    constexpr int length = 256;

    struct Played { int note; int start, end; };
    const auto run = [&](const char* type, std::initializer_list<std::pair<int, float>> settings, const std::vector<std::pair<int, M>>& input, int samples)
    {
        MidiChainProcessor chain;
        chain.prepare(rate, length);
        chain.clearAllBlocks();
        chain.addBlock(type);
        for (const auto& [param, value] : settings)
            chain.getBlock(0)->setParameterValue(param, value);
        std::vector<Played> played;
        juce::MidiBuffer midi;
        BlockContext ctx;
        ctx.sampleRate = rate;
        ctx.numSamples = length;
        ctx.isPlaying = true;
        for (int at = 0; at < samples; at += length)
        {
            midi.clear();
            for (const auto& [time, message] : input)
                if (time >= at && time < at + length)
                    midi.addEvent(message, time - at);
            ctx.ppqPosition = at / rate * 2.0;
            chain.processMidi(midi, ctx);
            for (const auto e : midi)
            {
                const auto m = e.getMessage();
                if (m.isNoteOn()) played.push_back({ m.getNoteNumber(), at + e.samplePosition, -1 });
                else if (m.isNoteOff())
                    for (auto& p : played)
                        if (p.note == m.getNoteNumber() && p.end < 0) { p.end = at + e.samplePosition; break; }
            }
        }
        return played;
    };
    const std::vector<std::pair<int, M>> held { { 0, M::noteOn(1, 60, (juce::uint8) 100) } };

    // Swing: every second step comes later, and the steps in between stay
    const auto straight = run("arpeggiator", { { 4, 0.0f } }, held, 96000), swung = run("arpeggiator", { { 4, 0.5f } }, held, 96000);
    assert(straight.size() > 6 && swung.size() > 6);
    const int step = straight[3].start - straight[2].start;
    const int longer = swung[3].start - swung[2].start, shorter = swung[4].start - swung[3].start;
    assert(std::abs((longer + shorter) - 2 * step) <= 2);
    assert(std::abs(std::abs(longer - shorter) - step / 2) <= 2); // 25 % of a step later

    // Gate Scale: a note gets longer
    const std::vector<std::pair<int, M>> one { { 0, M::noteOn(1, 60, (juce::uint8) 100) }, { 12000, M::noteOff(1, 60) } };
    const auto normal = run("transform", { { 5, 1.0f } }, one, 48000), stretched = run("transform", { { 5, 2.0f } }, one, 48000);
    assert(normal.size() == 1 && stretched.size() == 1);
    assert(std::abs(normal[0].end - 12000) <= 1);
    assert(std::abs(stretched[0].end - 24000) <= 300);

    // Slip: later than the end of a buffer, and the note still ends
    std::vector<std::pair<int, M>> many;
    for (int i = 0; i < 40; ++i)
    {
        many.push_back({ i * 9600, M::noteOn(1, 60, (juce::uint8) 100) });
        many.push_back({ i * 9600 + 4800, M::noteOff(1, 60) });
    }
    const auto slipped = run("mutator", { { 0, 0.0f }, { 2, 0.0f }, { 3, 1.0f }, { 4, 100.0f } }, many, 40 * 9600);
    assert(slipped.size() == 40);
    int latest = 0;
    for (const auto& p : slipped)
    {
        latest = std::max(latest, p.start % 9600);
        assert(p.end > p.start);
    }
    assert(latest > 2400 && latest <= 4801); // up to 100 ms

    // Names of notes can be read and typed
    assert(ScaleTheory::noteName(60) == "C4");
    MidiChainProcessor chain;
    chain.addBlock("filter");
    const auto& low = chain.getBlock(chain.getNumBlocks() - 1)->getParameterDef(1);
    for (int n = 0; n < 128; ++n)
        assert(juce::roundToInt(low.fromText(low.toText((float) n))) == n);
    std::cout << "  -> Repaired controls passed!" << std::endl;
}

void testWindow()
{
    std::cout << "[TEST] Running Window tests..." << std::endl;
    int wrong = 0;
    testMidiFluxWindow([&](bool ok, const juce::String& what)
    {
        if (!ok) { ++wrong; std::cout << "  FAIL: " << what << std::endl; }
    });
    assert(wrong == 0);
    std::cout << "  -> Window passed!" << std::endl;
}

int main(int argc, char* argv[])
{
    // --window and --engine run one half, so that both can run at the same time
    const juce::String only(argc > 1 ? argv[1] : "");

    std::cout << "========================================" << std::endl;
    std::cout << "  MidiFlux Automated Verification Suite  " << std::endl;
    std::cout << "========================================" << std::endl;

    // Presets and mappings go to a temporary folder, never to the user's own
    userDataFolder() = juce::File::getSpecialLocation(juce::File::tempDirectory)
                           .getNonexistentChildFile("MidiFluxTests", "");

    // A preset file from the version before the factory presets were extended
    userDataFolder().createDirectory();
    userDataFolder().getChildFile("UserPresets.xml").replaceWithText(
        "<MidiFluxPresets><Preset name=\"Mine\" isFactory=\"0\"><MidiFluxState rootKey=\"3\"/></Preset></MidiFluxPresets>");
    assert(PresetManager::getPresets().front().name == "Mine");
    assert(PresetManager::getPresets().size() == PresetManager::getFactoryPresets().size() + 1);

    if (only == "--window")
    {
        testWindow();
        userDataFolder().deleteRecursively();
        return 0;
    }

    testScaleTheory();
    testChordInversions();
    testUndoRedoManager();
    testBlockCatalog();
    testScaleAndTimingSeparation();
    testArpeggiatorHoldAndSustain();
    testStrummingAndTiming();
    testRandomizeRackAndVisualFeedback();
    testScaleProgressionSequencer();
    testEditablePresets();
    testProgressionPresetSavingAndFileIO();
    testMidiLearn();
    testRoutingAndDelayDecayAndQuarterBar();

    testMenusMatchWhatIsPlayed();
    testControlTextMatchesValue();
    testMidiCapture();
    testNoStuckNotesWhenRackChanges();
    testEveryBlockUnderStress();
    testHostAutomation();
    testChordFollower();
    testVoiceLeading();
    testChannelSpread();
    testRandomLock();
    testMpe();
    testRepairedControls();
    if (only != "--engine")
        testWindow();

    std::cout << "\n>>> ALL 26 TEST SUITES PASSED SUCCESSFULLY! <<<" << std::endl;
    userDataFolder().deleteRecursively();
    return 0;
}


