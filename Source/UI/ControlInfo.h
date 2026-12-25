#pragma once

#include "../Common/MidiBlock.h"

namespace MidiFlux
{

/** What a control does, in plain words */
juce::String getControlHelp(const juce::String& typeId, int index);

/** What a module does, in one sentence */
juce::String getModuleHelp(const juce::String& typeId);

/** False while another setting takes a control out of play, so that the window can draw it faintly */
bool isControlInUse(const MidiBlock& block, int index);

} // namespace MidiFlux
