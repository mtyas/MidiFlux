#pragma once

#include <juce_core/juce_core.h>

namespace MidiFlux
{

/** Where presets, progressions and MIDI mappings are kept. Tests point it at a temporary folder so that
    running them never touches the user's own files. */
inline juce::File& userDataFolder()
{
    static juce::File folder = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                                   .getChildFile("mtyas").getChildFile("MidiFlux");
    return folder;
}

} // namespace MidiFlux
