// Tests fuer den Bezeichnungsmodus (Decision 83): Anzeige-Labels fuer
// Grundtoene und Skalen in drei Konventionen, mit Klemmung.
#include "core/NoteNames.h"

#include <catch2/catch_test_macros.hpp>

#include <string>

using namespace heptachord;
using namespace heptachord::notenames;

TEST_CASE ("Deutsch liest die Choice-Tabellen der Parameter-Tabelle", "[notenames]")
{
    CHECK (std::string (rootDisplayLabel (0, kNameModeDeutsch)) == "C");
    CHECK (std::string (rootDisplayLabel (1, kNameModeDeutsch)) == "Cis");
    CHECK (std::string (rootDisplayLabel (3, kNameModeDeutsch)) == "Dis");
    CHECK (std::string (rootDisplayLabel (6, kNameModeDeutsch)) == "Fis");
    CHECK (std::string (rootDisplayLabel (10, kNameModeDeutsch)) == "Ais");
    CHECK (std::string (rootDisplayLabel (11, kNameModeDeutsch)) == "H");

    CHECK (std::string (scaleDisplayLabel (0, kNameModeDeutsch)) == "Dur");
    CHECK (std::string (scaleDisplayLabel (1, kNameModeDeutsch)) == "Moll");
    CHECK (std::string (scaleDisplayLabel (2, kNameModeDeutsch)) == "Harmonisch Moll");
    CHECK (std::string (scaleDisplayLabel (7, kNameModeDeutsch)) == "Mixolydisch");
}

TEST_CASE ("International (b) liefert die vereinbarten Tabellen", "[notenames]")
{
    CHECK (std::string (rootDisplayLabel (0, kNameModeInternationalFlat)) == "C");
    CHECK (std::string (rootDisplayLabel (1, kNameModeInternationalFlat)) == "Db");
    CHECK (std::string (rootDisplayLabel (3, kNameModeInternationalFlat)) == "Eb");
    CHECK (std::string (rootDisplayLabel (6, kNameModeInternationalFlat)) == "Gb");
    CHECK (std::string (rootDisplayLabel (10, kNameModeInternationalFlat)) == "Bb");
    CHECK (std::string (rootDisplayLabel (11, kNameModeInternationalFlat)) == "B");

    CHECK (std::string (scaleDisplayLabel (0, kNameModeInternationalFlat)) == "Major");
    CHECK (std::string (scaleDisplayLabel (1, kNameModeInternationalFlat)) == "Minor");
    CHECK (std::string (scaleDisplayLabel (2, kNameModeInternationalFlat)) == "Harmonic Minor");
    CHECK (std::string (scaleDisplayLabel (3, kNameModeInternationalFlat)) == "Melodic Minor");
    CHECK (std::string (scaleDisplayLabel (7, kNameModeInternationalFlat)) == "Mixolydian");
}

TEST_CASE ("International (#) liefert die vereinbarten Tabellen", "[notenames]")
{
    CHECK (std::string (rootDisplayLabel (0, kNameModeInternationalSharp)) == "C");
    CHECK (std::string (rootDisplayLabel (1, kNameModeInternationalSharp)) == "C#");
    CHECK (std::string (rootDisplayLabel (3, kNameModeInternationalSharp)) == "D#");
    CHECK (std::string (rootDisplayLabel (6, kNameModeInternationalSharp)) == "F#");
    CHECK (std::string (rootDisplayLabel (10, kNameModeInternationalSharp)) == "A#");
    CHECK (std::string (rootDisplayLabel (11, kNameModeInternationalSharp)) == "B");

    CHECK (std::string (scaleDisplayLabel (0, kNameModeInternationalSharp)) == "Major");
    CHECK (std::string (scaleDisplayLabel (4, kNameModeInternationalSharp)) == "Dorian");
    CHECK (std::string (scaleDisplayLabel (6, kNameModeInternationalSharp)) == "Lydian");
}

TEST_CASE ("Index-Klemmung fuer Toene, Skalen und Modus", "[notenames]")
{
    CHECK (std::string (rootDisplayLabel (-5, kNameModeInternationalSharp)) == "C");
    CHECK (std::string (rootDisplayLabel (99, kNameModeInternationalSharp)) == "B");
    CHECK (std::string (scaleDisplayLabel (-1, kNameModeInternationalFlat)) == "Major");
    CHECK (std::string (scaleDisplayLabel (42, kNameModeInternationalFlat)) == "Pentatonik Moll");

    // Modus wird geklemmt: zu hoch -> International (#), zu niedrig -> Deutsch.
    CHECK (std::string (rootDisplayLabel (0, 7)) == "C");
    CHECK (std::string (rootDisplayLabel (1, 7)) == "C#");
    CHECK (std::string (rootDisplayLabel (0, -3)) == "C");
    CHECK (std::string (rootDisplayLabel (1, -3)) == "Cis");
}

TEST_CASE ("Pentatonik-Labels bleiben in allen Bezeichnungsmodi gleich", "[notenames][pentatonic]")
{
    // Entscheidung 105: die zwei Pentatonik-Choices tragen in jedem Modus
    // denselben Namen - sie enthalten keinen Notenamen.
    for (int mode = kNameModeDeutsch; mode < kNumNameModes; ++mode)
    {
        CHECK (std::string (scaleDisplayLabel (8, mode)) == "Pentatonik Dur");
        CHECK (std::string (scaleDisplayLabel (9, mode)) == "Pentatonik Moll");
    }
}

TEST_CASE ("T24: noteToken liefert ein ASCII-AlphaToken", "[notenames][token]")
{
    for (int mode = kNameModeDeutsch; mode < kNumNameModes; ++mode)
    {
        for (int pitch = 0; pitch <= 127; ++pitch)
        {
            const std::string token = noteToken (pitch, mode);
            REQUIRE (token.empty() == false);

            for (const char character : token)
            {
                const bool allowed = (character >= 'A' && character <= 'Z')
                                  || (character >= 'a' && character <= 'z')
                                  || (character >= '0' && character <= '9')
                                  || character == '#'    // International (#)
                                  || character == '-';  // negative Oktave
                REQUIRE (allowed);
            }
        }
    }
}

TEST_CASE ("T25: Pitch -> Token -> Pitch roundtrip", "[notenames][token]")
{
    for (int mode = kNameModeDeutsch; mode < kNumNameModes; ++mode)
    {
        for (int pitch = 0; pitch <= 127; ++pitch)
        {
            const std::string token = noteToken (pitch, mode);

            // Erste Ziffer (bzw. '-' bei Oktave -1) beginnt die Oktavangabe.
            const std::size_t octaveStart = token.find_first_of ("-0123456789");
            REQUIRE (octaveStart != std::string::npos);
            REQUIRE (octaveStart > 0);

            const std::string rootPart = token.substr (0, octaveStart);
            const int octave = std::stoi (token.substr (octaveStart));

            // Notenname zurueck auf den Pitch-Klasse-Index abbilden.
            int rootIndex = -1;
            for (int candidate = 0; candidate < 12; ++candidate)
                if (rootPart == rootDisplayLabel (candidate, mode))
                    rootIndex = candidate;
            REQUIRE (rootIndex >= 0);

            REQUIRE (12 * (octave + 1) + rootIndex == pitch);
        }
    }
}

TEST_CASE ("noteToken: feste Stichproben (Oktave 60 = C4)", "[notenames][token]")
{
    CHECK (noteToken (60, kNameModeDeutsch) == "C4");
    CHECK (noteToken (61, kNameModeDeutsch) == "Cis4");
    CHECK (noteToken (59, kNameModeDeutsch) == "H3");
    CHECK (noteToken (61, kNameModeInternationalFlat) == "Db4");
    CHECK (noteToken (61, kNameModeInternationalSharp) == "C#4");
    CHECK (noteToken (0, kNameModeDeutsch) == "C-1");
    CHECK (noteToken (127, kNameModeDeutsch) == "G9");

    // Klemmung ausserhalb 0...127.
    CHECK (noteToken (-5, kNameModeDeutsch) == "C-1");
    CHECK (noteToken (999, kNameModeDeutsch) == "G9");
}
