#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

namespace heptachord
{
// Mischt die Keyboard-Noten des Standalones in den Eingangspuffer und
// bestimmt daraus die letzte Eingangsnote. Die Reihenfolge ist bewusst:
// erst mergen, dann scannen. Vorher wurde der Scan vor dem Merge ausgefuehrt,
// wodurch Keyboard-Noten in der Notenanzeige nie ankamen (Entscheidung 115).
// Im VST3 (standalone == false) bleibt der Keyboard-Puffer unberuehrt.
int mergeKeyboardAndFindInputNote (juce::MidiBuffer& input,
                                   juce::MidiBuffer& keyboard,
                                   bool standalone,
                                   int latchedNote);
} // namespace heptachord
