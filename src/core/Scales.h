#pragma once

#include <array>
#include <span>

namespace heptachord
{

// Anzahl der Skalen-Choices: 8 diatonisch + 2 Pentatonik (ADR 0011).
// Indices 0-7 sind eingefroren und unveraendert; Pentatonik liegt danach.
inline constexpr int kNumScales = 10;
inline constexpr int kDegreesPerOctave = 7;   // diatonische Tabellen
inline constexpr int kPentatonicDegrees = 5;  // Pentatonik (ADR 0011)

enum class Scale : int
{
    Dur = 0,
    Moll,
    HarmonischMoll,
    MelodischMoll,
    Dorisch,
    Phrygisch,
    Lydisch,
    Mixolydisch,
    PentatonikDur,   // Dur ohne 4. und 7. Stufe: {0,2,4,7,9}
    PentatonikMoll   // Moll ohne 2. und 6. Stufe: {0,3,5,7,10}
};

// Stufentabelle einer Skala. Diatonische Tabellen fuellen alle
// kDegreesPerOctave = 7 Eintraege; Pentatonik-Tabellen nur die ersten
// kPentatonicDegrees = 5 (die Restplaetze tragen -1 und sind ungueltig).
// Gueltig ist immer genau der Bereich [0, degreesPerOctave(scale)).
using ScaleTable = std::array<int, kDegreesPerOctave>;

std::span<const ScaleTable> scaleTables() noexcept;
const ScaleTable& scaleTable (Scale scale) noexcept;

// Stufen pro Oktave der gewaehlten Skala: 7 diatonisch, 5 pentatonisch.
// Das ist die Gradbasis von degreeToSemitone/baseDegree (ADR 0011).
int degreesPerOctave (Scale scale) noexcept;

int floorDiv (int a, int b) noexcept;

// Grad-Abstand (Skalenschritte der gewaehlten Skala) -> Halbton-Offset
// gegenueber dem Grundton. Kann negativ sein, wird nicht geklemmt.
int degreeToSemitone (int degree, Scale scale) noexcept;

// Grundton (0...11) + Grad -> MIDI-Note, geklemmt auf 0...127.
int degreeToNote (int root, int degree, Scale scale) noexcept;

// Chromatischer Ton -> naechster Skalenton (Rasterung). Die Skala ist am
// Grundton verankert: Kandidaten sind root + 12*k + skala[i]. Bei Gleichstand
// gewinnt der tiefere Kandidat. Ergebnis 0...127.
int snapToScale (int note, Scale scale, int root) noexcept;

// Diatonischer Grad einer Note, bezogen auf den Grundton (0...11).
// Der Grad zaehlt vom tiefsten Vorkommen des Grundtons (MIDI root ... root+11):
// Grad 0 ist der Grundton, Grad degreesPerOctave eine Oktave hoeher
// (7 diatonisch, 5 pentatonisch). Die Note wird dabei auf den naechsten
// Skalenton gerastet (Gleichstand -> tieferer Ton).
int baseDegree (int note, int root, Scale scale) noexcept;

} // namespace heptachord
