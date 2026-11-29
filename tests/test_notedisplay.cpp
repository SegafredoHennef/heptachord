#include "core/NoteDisplay.h"
#include "core/NoteNames.h"
#include "core/SettingsFromValues.h"
#include "core/StepPlanner.h"

#include <catch2/catch_test_macros.hpp>

#include <array>

using namespace heptachord;
using namespace heptachord::notedisplay;

TEST_CASE ("T26: Anzeige zeigt die Tasten der aktiven Stimmen", "[notedisplay]")
{
    // Defaults: C-Dur, H1-Grad 2, H2 4, H3 6, Oktave 0, alle Steps aktiv,
    // alle Masken an, Thru nicht gesnappt.
    const auto settings = settingsFromValues (defaultParameterValues());

    // Schritt 0 (Play, alle Stimmen maskiert).
    const auto voices = stepVoices (settings, 0, 60);

    for (int v = 0; v < kNumVoices; ++v)
        REQUIRE (voices.active[static_cast<std::size_t> (v)]);

    // Thru roh (nicht gesnappt) = Eingangsnote 60.
    CHECK (voices.pitches[0] == 60);
    // H1: baseGrad 35 + 2 + 0 = 37 -> 64 (E4); H2 -> 67 (G4); H3 -> 71 (H4).
    CHECK (voices.pitches[1] == 64);
    CHECK (voices.pitches[2] == 67);
    CHECK (voices.pitches[3] == 71);

    // Ruhestimmen (Masken aus) zeigen sich als inaktiv.
    auto masked = settings;
    masked.steps[0].voiceMask = kMaskThru | kMaskH2; // H1 und H3 aus
    const auto v2 = stepVoices (masked, 0, 60);
    CHECK (v2.active[0] == true);
    CHECK (v2.active[1] == false);
    CHECK (v2.active[2] == true);
    CHECK (v2.active[3] == false);

    // Rest-Step: keine Stimme klingt.
    auto rested = settings;
    rested.steps[0].mode = StepMode::Rest;
    const auto v3 = stepVoices (rested, 0, 60);
    for (int v = 0; v < kNumVoices; ++v)
        REQUIRE (v3.active[static_cast<std::size_t> (v)] == false);

    // Ungueltiger Step-Index: leer.
    const auto v4 = stepVoices (settings, -1, 60);
    for (int v = 0; v < kNumVoices; ++v)
        REQUIRE (v4.active[static_cast<std::size_t> (v)] == false);
}

TEST_CASE ("T26b: Tokens sind ASCII und roundtrippen zum Pitch", "[notedisplay]")
{
    const auto settings = settingsFromValues (defaultParameterValues());
    const auto voices = stepVoices (settings, 0, 60);

    for (int v = 0; v < kNumVoices; ++v)
    {
        if (! voices.active[static_cast<std::size_t> (v)])
            continue;

        const int pitch = voices.pitches[static_cast<std::size_t> (v)];
        const std::string token = notenames::noteToken (pitch, 0);

        // Reiner ASCII-Token (T24).
        for (const char character : token)
        {
            const bool allowed = (character >= 'A' && character <= 'Z')
                              || (character >= 'a' && character <= 'z')
                              || (character >= '0' && character <= '9')
                              || character == '#' || character == '-';
            REQUIRE (allowed);
        }

        // Roundtrip (T25): 12 * (octave + 1) + rootIndex == pitch.
        const std::size_t octaveStart = token.find_first_of ("-0123456789");
        REQUIRE (octaveStart != std::string::npos);
        REQUIRE (octaveStart > 0);
        const int octave = std::stoi (token.substr (octaveStart));
        const std::string rootPart = token.substr (0, octaveStart);

        int rootIndex = -1;
        for (int candidate = 0; candidate < 12; ++candidate)
            if (rootPart == notenames::rootDisplayLabel (candidate, 0))
                rootIndex = candidate;
        REQUIRE (rootIndex >= 0);
        REQUIRE (12 * (octave + 1) + rootIndex == pitch);
    }
}

TEST_CASE ("T27: Piano-Roll-Bereich deckt alle angezeigten Tasten ab", "[notedisplay]")
{
    const auto settings = settingsFromValues (defaultParameterValues());

    const auto range = pianoRollRange (settings, 60);
    CHECK (range.lowest >= 0);
    CHECK (range.highest <= 127);
    CHECK (range.highest - range.lowest >= 12);

    // Alle klingenden Stimmen aller aktiven Steps liegen im Bereich.
    for (int stepIndex = 0; stepIndex < kNumSteps; ++stepIndex)
    {
        const auto voices = stepVoices (settings, stepIndex, 60);
        for (int v = 0; v < kNumVoices; ++v)
        {
            if (! voices.active[static_cast<std::size_t> (v)])
                continue;
            const int pitch = voices.pitches[static_cast<std::size_t> (v)];
            CHECK (pitch >= range.lowest);
            CHECK (pitch <= range.highest);
        }
    }

    // Leerer Zyklus (alle Steps Rest): Bereich faellt auf eine Oktave um die
    // Eingangsnote zurueck.
    auto empty = settings;
    for (int s = 0; s < kNumSteps; ++s)
        empty.steps[static_cast<std::size_t> (s)].mode = StepMode::Rest;
    const auto emptyRange = pianoRollRange (empty, 72);
    CHECK (emptyRange.highest - emptyRange.lowest >= 12);
    CHECK (emptyRange.lowest >= 0);
    CHECK (emptyRange.highest <= 127);
    CHECK (emptyRange.lowest <= 72);
    CHECK (emptyRange.highest >= 72);

    // Klemmung: sehr tiefe Eingangsnote haelt den Bereich im 0...127-Rahmen.
    const auto lowRange = pianoRollRange (settings, 1);
    CHECK (lowRange.lowest >= 0);
    CHECK (lowRange.highest <= 127);

    const auto highRange = pianoRollRange (settings, 127);
    CHECK (highRange.lowest >= 0);
    CHECK (highRange.highest <= 127);
}