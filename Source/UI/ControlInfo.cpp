#include "ControlInfo.h"
#include <map>

namespace MidiFlux
{

namespace
{
struct Info
{
    juce::String module;
    std::vector<juce::String> controls; // in the order of the module's parameters
};

const std::map<juce::String, Info>& table()
{
    static const std::map<juce::String, Info> info = {
        { "probability", { "Lets some notes through and holds others back, varies how hard they are played, and adds quiet ghost notes.", {
            "The chance that a note gets through",
            "The softest velocity that Vel Random can give",
            "The hardest velocity that Vel Random can give",
            "How much of each velocity is random, between Min Vel and Max Vel. At 0 % notes keep the velocity they were played with",
            "The chance that a quiet note an octave up or down follows a note",
            "Lets only certain notes through, counted as they come: every second one, for example" } } },
        { "mutator", { "Changes some of the notes at random: another pitch, an octave jump, or a little late.", {
            "The chance that a note gets another pitch",
            "The furthest a changed pitch can move, up or down",
            "The chance that a note jumps an octave up or down",
            "The chance that a note comes late",
            "The latest a note can come",
            "Keeps changed notes in the scale" } } },
        { "arpeggiator", { "Plays the keys you hold one after the other, in time.", {
            "The order in which the held keys are played",
            "The length of a step",
            "How many octaves the pattern climbs through",
            "How long each note sounds, compared with a step. Above 100 % notes overlap",
            "Delays every second step for a shuffled feel",
            "How many of the Euclid Steps are played, spread as evenly as possible",
            "The length of the rhythm, in steps",
            "The chance that a step stays silent",
            "The chance that a step plays a neighbouring note of the pattern",
            "Keeps playing after you let go of the keys",
            "Key Pressed starts with the first key. DAW Sync plays only while your DAW is playing" } } },
        { "ratchet", { "Turns single notes into quick rolls.", {
            "The chance that a note becomes a roll",
            "How many notes a roll has",
            "How fast the notes of a roll follow each other",
            "Below zero a roll fades out, above zero it gets louder" } } },
        { "euclidean", { "Plays the keys you hold in a rhythm whose hits are spread as evenly as possible.", {
            "How many steps are played",
            "The length of the rhythm, in steps",
            "Turns the rhythm, so that it starts at another step",
            "The length of a step",
            "How long each hit sounds, compared with a step" } } },
        { "chords", { "Turns each note into a chord.", {
            "The kind of chord. Diatonic Auto builds the chord that fits the current key",
            "Which note of the chord is at the bottom",
            "How far apart the notes of the chord are",
            "The time between the notes of the chord, like a guitar strum",
            "Which end of the chord comes first",
            "Makes the notes louder or softer along the strum",
            "The chance that a note of the chord is left out" } } },
        { "scale_quantize", { "Moves notes that are outside the scale onto it.", {
            "How many of the notes are corrected",
            "Global Scale follows the key at the top of the window or the timeline. Custom uses the key and scale of this module",
            "The key of this module's own scale",
            "This module's own scale",
            "Where notes outside the scale go: to the closest note, or always up or down",
            "Moves every note up or down by steps of the scale" } } },
        { "harmonizer", { "Adds one or two voices to every note.", {
            "What the first voice plays. Diat follows the scale",
            "What the second voice plays. Diat follows the scale",
            "How loud the first voice is, compared with the note",
            "How loud the second voice is, compared with the note",
            "The chance that a voice joins in" } } },
        { "transpose", { "Moves all notes up or down.", {
            "Moves notes by semitones",
            "Moves notes by steps of the scale",
            "Moves notes by octaves",
            "The chance that a note jumps further, up or down",
            "How far such a jump is" } } },
        { "chord_follow", { "Listens to the chords you play in one place and moves all other notes onto them.", {
            "Where the chords are played: on the keys below the split, or on a MIDI channel",
            "Keys below this note are chords",
            "The MIDI channel that chords come from",
            "Chord Notes allows only the notes of the chord. Chord Scale allows the scale that goes with it",
            "Lets the chord itself be heard as well",
            "Remembers the chord after you let go of it" } } },
        { "voice_leading", { "Puts each note of a new chord close to a note of the chord before, as a pianist would.", {
            "The lowest note that chords can use",
            "The highest note that chords can use",
            "Notes below this one stay where they are, for a bass line",
            "After this long without notes, the next chord is played as it is" } } },
        { "time_quantize", { "Moves notes onto the beat. Notes can only be delayed, not played early.", {
            "The grid that notes are moved to",
            "How far notes move towards the grid",
            "Delays every second line of the grid for a shuffled feel",
            "Only notes this close to the grid are moved" } } },
        { "humanizer", { "Makes notes less exact, like a person playing.", {
            "How much the timing varies",
            "Plays everything later. Notes cannot be early, so below zero it only takes away delay",
            "How much the velocity varies",
            "How much the length of notes varies",
            "The character of the timing. Laid-Back is always late, Loose wanders the most" } } },
        { "delay", { "Repeats every note as echoes.", {
            "The time between echoes",
            "How many echoes there are",
            "How loud each echo is, compared with the one before. Above 100 % they get louder",
            "Moves each echo up or down from the one before",
            "Keeps the echoes in the scale" } } },
        { "filter", { "Lets only notes through that are inside a range.", {
            "The MIDI channel that gets through",
            "The lowest note that gets through",
            "The highest note that gets through",
            "The softest velocity that gets through",
            "The hardest velocity that gets through",
            "Lets controllers through, such as the modulation wheel",
            "Lets pitch bend through" } } },
        { "mapper", { "Reshapes how hard notes are played, and can turn one controller into another.", {
            "How the velocity you play becomes the velocity that goes out",
            "The velocity at the bottom of the curve",
            "The velocity at the top of the curve",
            "Turns one controller into another",
            "The controller that comes in. Double-click the number to type it",
            "The controller that goes out",
            "How strongly it is passed on. Below zero it works the other way round" } } },
        { "transform", { "Mirrors melodies: up becomes down.", {
            "Turns the melody upside down around the pivot note",
            "The note that stays where it is",
            "Keeps the mirrored notes in the scale",
            "Makes soft notes loud and loud notes soft",
            "Keeps notes within this distance of the pivot note",
            "Makes notes longer or shorter. Shorter notes go by the length of the note before" } } },
        { "lfo", { "Moves a controller up and down by itself.", {
            "The controller that moves",
            "Follow the tempo, or run at a speed in Hz",
            "The length of one wave",
            "The number of waves in a second",
            "The shape of the wave",
            "How far the controller moves",
            "The value it moves around",
            "On Note starts the wave again with every note" } } },
        { "channel_spread", { "Sends notes to several MIDI channels, so that they can play different instruments.", {
            "How a note gets its channel",
            "The first channel that is used",
            "How many channels are used",
            "To All sends pedals, wheels and bends to every channel that is used" } } },
    };
    return info;
}
}

juce::String getControlHelp(const juce::String& typeId, int index)
{
    const auto found = table().find(typeId);
    return found != table().end() && juce::isPositiveAndBelow(index, (int) found->second.controls.size()) ? found->second.controls[(size_t) index] : juce::String();
}

juce::String getModuleHelp(const juce::String& typeId)
{
    const auto found = table().find(typeId);
    return found != table().end() ? found->second.module : juce::String();
}

bool isControlInUse(const MidiBlock& block, int i)
{
    const auto type = block.getTypeId();
    const auto is = [&](int index, int value) { return juce::roundToInt(block.getParameterValue(index)) == value; };
    const auto zero = [&](int index) { return std::abs(block.getParameterValue(index)) < 0.001f; };
    if (type == "probability")    return !(i == 1 || i == 2) || !zero(3);
    if (type == "mutator")        return i == 1 ? !zero(0) : i == 4 ? !zero(3) : i == 5 ? !zero(0) : true;
    if (type == "arpeggiator")    return (i != 8 || !is(0, 7)) && (i != 6 || block.getParameterValue(5) < block.getParameterValue(6));
    if (type == "ratchet")        return i == 0 || !zero(0);
    if (type == "euclidean")      return i != 2 || block.getParameterValue(0) < block.getParameterValue(1);
    if (type == "chords")         return i != 4 || !zero(3) || !zero(5);
    if (type == "scale_quantize") return i == 2 || i == 3 ? is(1, 0) : i != 4 || !zero(0);
    if (type == "harmonizer")     return i == 2 ? !is(0, 0) : i == 3 ? !is(1, 0) : i != 4 || !is(0, 0) || !is(1, 0);
    if (type == "transpose")      return i != 4 || !zero(3);
    if (type == "chord_follow")   return i == 1 ? is(0, 0) : i != 2 || is(0, 1);
    if (type == "time_quantize")  return i == 1 || !zero(1);
    if (type == "mapper")         return i < 4 || is(3, 1);
    if (type == "transform")      return i != 1 || is(0, 1) || !is(4, 0);
    if (type == "lfo")            return i == 2 ? is(1, 0) : i != 3 || is(1, 1);
    return true;
}

} // namespace MidiFlux
