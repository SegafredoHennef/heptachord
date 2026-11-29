#include "core/NoteDisplay.h"

#include "core/StepPlanner.h"

#include <algorithm>

namespace heptachord::notedisplay
{

namespace
{
int clampInput (int inputNote) noexcept
{
    if (inputNote <= 0)
        return 60;
    return std::clamp (inputNote, 0, 127);
}
} // namespace

StepVoices stepVoices (const EngineSettings& settings, int stepIndex, int inputNote) noexcept
{
    StepVoices result {};

    if (stepIndex < 0 || stepIndex >= kNumSteps)
        return result;

    const auto& step = settings.steps[static_cast<std::size_t> (stepIndex)];
    if (! step.active || step.mode == StepMode::Rest)
        return result;

    const int note = clampInput (inputNote);
    const int baseGrad = baseDegree (note, settings.root, settings.scale);

    for (int voiceIndex = 0; voiceIndex < kNumVoices; ++voiceIndex)
    {
        const bool masked = (step.voiceMask & (1u << voiceIndex)) != 0;
        const bool enabled = (voiceIndex == kVoiceThru)
                                 ? settings.thru.enable
                                 : settings.harmony[static_cast<std::size_t> (voiceIndex - 1)].enable;

        if (! (masked && enabled))
            continue;

        result.active[static_cast<std::size_t> (voiceIndex)] = true;
        result.pitches[static_cast<std::size_t> (voiceIndex)] =
            voicePitchFor (settings, voiceIndex, step, baseGrad, note);
    }

    return result;
}

PitchRange pianoRollRange (const EngineSettings& settings, int inputNote) noexcept
{
    PitchRange range {};
    bool any = false;
    int lowest = 127;
    int highest = 0;

    for (int stepIndex = 0; stepIndex < kNumSteps; ++stepIndex)
    {
        const auto voices = stepVoices (settings, stepIndex, inputNote);
        for (int voiceIndex = 0; voiceIndex < kNumVoices; ++voiceIndex)
        {
            if (! voices.active[static_cast<std::size_t> (voiceIndex)])
                continue;

            const int pitch = voices.pitches[static_cast<std::size_t> (voiceIndex)];
            lowest = std::min (lowest, pitch);
            highest = std::max (highest, pitch);
            any = true;
        }
    }

    if (! any)
    {
        const int note = clampInput (inputNote);
        lowest = note;
        highest = note + 12;
    }

    if (highest - lowest < 12)
        highest = lowest + 12;

    // Klemmen auf 0...127, Breite erhalten wenn moeglich.
    if (highest > 127)
    {
        highest = 127;
        lowest = std::max (0, highest - 12);
    }
    if (lowest < 0)
    {
        lowest = 0;
        highest = std::min (127, lowest + 12);
    }

    range.lowest = lowest;
    range.highest = highest;
    return range;
}

} // namespace heptachord::notedisplay