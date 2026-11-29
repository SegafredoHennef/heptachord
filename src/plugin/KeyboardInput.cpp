#include "plugin/KeyboardInput.h"

namespace heptachord
{
int mergeKeyboardAndFindInputNote (juce::MidiBuffer& input,
                                   juce::MidiBuffer& keyboard,
                                   bool standalone,
                                   int latchedNote)
{
    if (standalone)
    {
        // Der Zeitstempel waechst pro Ereignis, damit die Reihenfolge
        // (Note-Off vor Note-On) erhalten bleibt.
        int sample = 0;
        for (const auto metadata : keyboard)
        {
            input.addEvent (metadata.getMessage(), sample);
            ++sample;
        }

        keyboard.clear();
    }

    int note = 0;
    for (const auto metadata : input)
        if (metadata.getMessage().isNoteOn())
            note = metadata.getMessage().getNoteNumber();

    // Latch: ein Block ohne Note-On darf die letzte Eingangsnote nicht
    // loeschen - sonst verschwindet eine kurze Keyboard-Note sofort wieder.
    return note > 0 ? note : latchedNote;
}
} // namespace heptachord
