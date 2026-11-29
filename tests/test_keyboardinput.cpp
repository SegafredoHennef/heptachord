#include "plugin/KeyboardInput.h"

#include <catch2/catch_test_macros.hpp>

using heptachord::mergeKeyboardAndFindInputNote;

TEST_CASE("Keyboard-Note wird als Eingangsnote erkannt")
{
    juce::MidiBuffer input;
    juce::MidiBuffer keyboard;
    keyboard.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);

    const int note = mergeKeyboardAndFindInputNote (input, keyboard, true, 0);

    REQUIRE (note == 60);
    REQUIRE (input.getNumEvents() == 1);
    REQUIRE (keyboard.getNumEvents() == 0);
}

TEST_CASE("Externe Note bleibt Eingangsnote, Keyboard im VST3 unberuehrt")
{
    juce::MidiBuffer input;
    input.addEvent (juce::MidiMessage::noteOn (2, 64, (juce::uint8) 90), 0);
    juce::MidiBuffer keyboard;
    keyboard.addEvent (juce::MidiMessage::noteOn (1, 72, (juce::uint8) 100), 0);

    const int note = mergeKeyboardAndFindInputNote (input, keyboard, false, 0);

    REQUIRE (note == 64);
    REQUIRE (input.getNumEvents() == 1);
    REQUIRE (keyboard.getNumEvents() == 1);
}

TEST_CASE("Letzte Note-On nach dem Merge gewinnt")
{
    juce::MidiBuffer input;
    input.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
    juce::MidiBuffer keyboard;
    keyboard.addEvent (juce::MidiMessage::noteOn (1, 67, (juce::uint8) 100), 0);

    REQUIRE (mergeKeyboardAndFindInputNote (input, keyboard, true, 0) == 67);
}

TEST_CASE("Block ohne Note-On loescht die Eingangsnote nicht")
{
    juce::MidiBuffer empty;
    juce::MidiBuffer noKeyboard;

    REQUIRE (mergeKeyboardAndFindInputNote (empty, noKeyboard, true, 60) == 60);
    REQUIRE (mergeKeyboardAndFindInputNote (empty, noKeyboard, false, 62) == 62);
}
