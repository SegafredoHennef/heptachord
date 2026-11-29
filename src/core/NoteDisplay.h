#pragma once

#include "core/EngineTypes.h"

#include <array>

namespace heptachord::notedisplay
{

// Pitches der vier Stimmen (Reihenfolge: Thru, H1, H2, H3) fuer einen Step
// sowie ob die Stimme in diesem Step wirklich klingt (maskiert, aktiviert,
// Step nicht im Ruhezustand). Rechenregel identisch zum Signalweg
// (core::voicePitchFor / StepPlanner::planSlot) — ADR 0007: JUCE-frei.
struct StepVoices
{
    std::array<int, kNumVoices> pitches {};
    std::array<bool, kNumVoices> active {};
};

// Stimmen-Pitches fuer einen Step aus den Einstellungen und der Eingangsnote.
// inputNote wird auf 0...127 geklemmt; inputNote <= 0 => 60 (C4-Fallback).
StepVoices stepVoices (const EngineSettings& settings, int stepIndex, int inputNote) noexcept;

// Anzeigebereich der Piano-Roll-Zeile ueber alle klingenden Stimmen aller
// aktiven Steps des Zyklus: tiefster bis hoechster Ton, mindestens eine
// Oktave breit, innerhalb 0...127 geklemmt. Bei keiner klingenden Stimme
// faellt der Bereich auf die Oktave um die Eingangsnote zurueck.
struct PitchRange { int lowest = 60; int highest = 72; };
PitchRange pianoRollRange (const EngineSettings& settings, int inputNote) noexcept;

} // namespace heptachord::notedisplay