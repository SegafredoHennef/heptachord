#pragma once

#include "core/StepEngine.h"

#include <cstdint>

namespace heptachord
{

// Zuschaltbare Rhythmus-Elemente fuer den Standalone (Entscheidungen 129/130).
// Reine DSP-Schicht ohne JUCE (ADR 0007): Die Elemente werden additiv in den
// Ausgabepuffer gemischt, erzeugen aber kein MIDI - Export und Aufnahme
// bleiben unberuehrt, und der VST3-Bus bleibt still (ADR 0001).
struct MetronomeSettings
{
    bool click = false;         // Klick auf jeden Viertel, Akzent auf 1 und 3
    bool kick = false;          // Sine-Kick (4-to-the-floor)
    bool hihat = false;         // Open HiHat auf den Offbeats
    bool hihatClosed = false;   // Closed HiHat (kuerzer, leichter)
};

class Metronome
{
public:
    // Mischt die Schalter additiv in die Puffer. Es erklingt nur etwas, wenn
    // der Transport laeuft (Sync ab Transport-Start); bei Stopp wird alles
    // hart abgeschnitten. channelCount darf 1 (Tests) oder 2 (Stereo) sein.
    void render (float* const* channels, int channelCount, int numSamples,
                 const HostTimeline& timeline, const MetronomeSettings& settings) noexcept;

private:
    // Monophone Stimme je Element: Der naechste Trigger schneidet den
    // laufenden Ausklang ab.
    struct Voice
    {
        bool active = false;
        int age = 0;              // abgespielte Samples seit dem Trigger
        int length = 0;           // geplante Laenge in Samples
        double phase = 0.0;       // Oszillatorphase (Klick, Kick, Sub-Bass)
        double subPhase = 0.0;    // Sub-Bass-Phase (Kick)
        float gain = 0.0f;        // Startpegel
        float lowpass = 0.0f;     // HiHat: einpoliges Tiefpassglied
        int element = 0;          // 0=Klick, 1=Kick, 2=HiHat-Open, 3=HiHat-Closed
    };

    Voice m_voices[4];
    std::uint32_t m_noise = 0x2545F491u;  // fester Startwert der Rauschquelle
};

} // namespace heptachord