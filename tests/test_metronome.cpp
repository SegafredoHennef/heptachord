// Tests fuer das Standalone-Metronom (Entscheidung 129/130).
#include "core/Metronome.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

using namespace heptachord;

namespace
{
constexpr double kSampleRate = 48000.0;
constexpr double kBpm = 120.0;
constexpr int kQuarter = 24000;  // Samples je Viertel bei 120 BPM / 48 kHz

HostTimeline makeTimeline (double ppq, bool playing, int numSamples)
{
    HostTimeline timeline;
    timeline.sampleRate = kSampleRate;
    timeline.numSamples = numSamples;
    timeline.bpm = kBpm;
    timeline.isPlaying = playing;
    timeline.positionValid = true;
    timeline.ppqPosition = ppq;
    return timeline;
}

std::vector<float> renderBlock (Metronome& metronome, double ppq, bool playing,
                                int numSamples, const MetronomeSettings& settings)
{
    std::vector<float> buffer (static_cast<std::size_t> (numSamples), 0.0f);
    float* channels[] = { buffer.data() };
    metronome.render (channels, 1, numSamples, makeTimeline (ppq, playing, numSamples), settings);
    return buffer;
}

double energy (const std::vector<float>& buffer, int from, int to)
{
    double sum = 0.0;
    const int end = std::min (to, static_cast<int> (buffer.size()));

    for (int i = from; i < end; ++i)
        sum += static_cast<double> (buffer[static_cast<std::size_t> (i)])
             * static_cast<double> (buffer[static_cast<std::size_t> (i)]);

    return sum;
}
} // namespace

TEST_CASE ("Metronom bleibt still ohne Transport oder ohne Schalter", "[metronom]")
{
    Metronome metronome;
    const MetronomeSettings all { true, true, true, true };
    const MetronomeSettings none { false, false, false, false };

    const auto stopped = renderBlock (metronome, 0.0, false, 48000, all);
    REQUIRE (energy (stopped, 0, 48000) == 0.0);

    const auto silent = renderBlock (metronome, 0.0, true, 48000, none);
    REQUIRE (energy (silent, 0, 48000) == 0.0);

    // Gestoppt schneidet auch laufende Ausklaenge hart ab.
    const auto running = renderBlock (metronome, 0.0, true, 1000, all);
    REQUIRE (energy (running, 0, 1000) > 0.0);

    const auto stoppedAgain = renderBlock (metronome, 0.0, false, 48000, all);
    REQUIRE (energy (stoppedAgain, 0, 48000) == 0.0);
}

TEST_CASE ("Klick trifft die Viertel, nicht die Offbeats", "[metronom]")
{
    Metronome metronome;
    MetronomeSettings settings;
    settings.click = true;

    // Zwei Viertel: Traeger bei Sample 0 und 24000, Offbeats bei 12000/36000.
    const auto buffer = renderBlock (metronome, 0.0, true, 48000, settings);

    REQUIRE (energy (buffer, 0, 500) > 1.0e-4);
    REQUIRE (energy (buffer, 24000, 24500) > 1.0e-4);
    REQUIRE (energy (buffer, 12000, 13000) == 0.0);
    REQUIRE (energy (buffer, 36000, 37000) == 0.0);
}

TEST_CASE ("Klick akzentuiert Takt 1 und 3", "[metronom]")
{
    Metronome metronome;
    MetronomeSettings settings;
    settings.click = true;

    // Ein voller Takt (4 Viertel): Akzent auf dem ersten und dritten Viertel.
    const auto buffer = renderBlock (metronome, 0.0, true, 4 * kQuarter, settings);

    const double beat1 = energy (buffer, 0, 500);
    const double beat2 = energy (buffer, kQuarter, kQuarter + 500);
    const double beat3 = energy (buffer, 2 * kQuarter, 2 * kQuarter + 500);
    const double beat4 = energy (buffer, 3 * kQuarter, 3 * kQuarter + 500);

    REQUIRE (beat1 > beat2 * 2.0);   // 0.60 Pegel gegen 0.30 -> vierfache Energie
    REQUIRE (beat3 > beat4 * 2.0);
    REQUIRE (std::abs (beat1 - beat3) < 1.0e-9);
    REQUIRE (std::abs (beat2 - beat4) < 1.0e-9);
}

TEST_CASE ("Kick auf den Vierteln, HiHat auf den Offbeats", "[metronom]")
{
    MetronomeSettings kickSettings;
    kickSettings.kick = true;

    Metronome kickMetronome;
    const auto kick = renderBlock (kickMetronome, 0.0, true, 48000, kickSettings);

    REQUIRE (energy (kick, 0, 500) > 1.0e-4);
    // Kick-Ausklang (70 ms) endet weit vor dem Offbeat bei 12000.
    REQUIRE (energy (kick, 10000, 14000) == 0.0);

    MetronomeSettings hihatSettings;
    hihatSettings.hihat = true;

    Metronome hihatMetronome;
    const auto hihat = renderBlock (hihatMetronome, 0.0, true, 48000, hihatSettings);

    REQUIRE (energy (hihat, 12000, 14000) > 1.0e-6);  // Offbeat klingt
    REQUIRE (energy (hihat, 0, 200) == 0.0);           // Viertel bleibt still
}

TEST_CASE ("Erster Klick am naechsten Viertel nach einem Start mitten im Takt", "[metronom]")
{
    Metronome metronome;
    MetronomeSettings settings;
    settings.click = true;

    // Start bei ppq 0.25 -> der naechste Viertel liegt bei ppq 1.0 = Sample 18000.
    const auto buffer = renderBlock (metronome, 0.25, true, 48000, settings);

    REQUIRE (energy (buffer, 0, 17000) == 0.0);
    REQUIRE (energy (buffer, 18000, 18500) > 1.0e-4);
}

TEST_CASE ("Trigger und Energie haengen nicht von der Blockgroesse ab", "[metronom]")
{
    MetronomeSettings settings;
    settings.click = true;
    settings.kick = true;
    settings.hihat = true;

    Metronome whole;
    const auto single = renderBlock (whole, 0.0, true, 48000, settings);

    Metronome piecewise;
    std::vector<float> combined (48000, 0.0f);
    constexpr int blockSize = 512;

    for (int position = 0; position < 48000; position += blockSize)
    {
        const int count = std::min (blockSize, 48000 - position);
        const double ppq = static_cast<double> (position) * kBpm / (60.0 * kSampleRate);
        const auto part = renderBlock (piecewise, ppq, true, count, settings);
        std::copy (part.begin(), part.end(), combined.begin() + position);
    }

    for (int quarter = 0; quarter < 2; ++quarter)
    {
        const double singleEnergy = energy (single, quarter * kQuarter, (quarter + 1) * kQuarter);
        const double splitEnergy = energy (combined, quarter * kQuarter, (quarter + 1) * kQuarter);

        REQUIRE (std::abs (singleEnergy - splitEnergy) <= singleEnergy * 0.02);
    }
}

TEST_CASE ("Closed HiHat ist kuerzer als Open HiHat", "[metronom]")
{
    MetronomeSettings openSettings;
    openSettings.hihat = true;

    Metronome openMetronome;
    const auto open = renderBlock (openMetronome, 0.0, true, 48000, openSettings);

    MetronomeSettings closedSettings;
    closedSettings.hihatClosed = true;

    Metronome closedMetronome;
    const auto closed = renderBlock (closedMetronome, 0.0, true, 48000, closedSettings);

    // Open HiHat klingt laenger (150 ms vs 30 ms).
    const double openEnergy = energy (open, 12000, 20000);
    const double closedEnergy = energy (closed, 12000, 20000);

    REQUIRE (openEnergy > closedEnergy);
    // Closed HiHat ist nach 30 ms (1440 Samples) still.
    REQUIRE (energy (closed, 1440 + 12000, 1440 + 12000 + 500) == 0.0);
}
