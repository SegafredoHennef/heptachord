#include "core/Metronome.h"

#include <algorithm>
#include <cmath>

namespace heptachord
{
namespace
{
constexpr int kClick = 0;
constexpr int kKick = 1;
constexpr int kHiHat = 2;

constexpr double kTwoPi = 6.28318530717958647692;

// Klick: 30 ms Sine, normal leiser als der Akzent (Takte 1 und 3 in 4/4).
constexpr double kClickSeconds = 0.030;
constexpr double kClickHz = 1000.0;
constexpr float kClickNormal = 0.30f;
constexpr float kClickAccent = 0.60f;

// Kick: 70 ms Sine-Sweep von 110 Hz auf 45 Hz.
constexpr double kKickSeconds = 0.070;
constexpr double kKickHzStart = 110.0;
constexpr double kKickHzEnd = 45.0;
constexpr double kKickSweepSeconds = 0.018;
constexpr float kKickGain = 0.55f;

// HiHat: 150 ms Rauschen; das einpolige Tiefpassglied wird vom Rauschen
// abgezogen (Hochpass), damit das Rauschen offen und dumpflos klingt.
constexpr double kHiHatSeconds = 0.150;
constexpr float kHiHatGain = 0.22f;
constexpr float kLowpassCoefficient = 0.2f;  // Grenzfrequenz ca. 1,6 kHz

// Gemeinsamer Ausklang: sauber auf Null, damit kein Klick am Ende entsteht.
double envelope (int age, int length) noexcept
{
    if (length <= 0)
        return 0.0;

    return std::exp (-5.0 * static_cast<double> (age) / static_cast<double> (length));
}

// Akzent auf den Taekten 1 und 3 (Viertel-Zaehlung ab ppq 0, 4/4).
bool isAccent (double ppq) noexcept
{
    const auto beat = static_cast<long long> (std::llround (ppq));
    const auto inBar = ((beat % 4) + 4) % 4;
    return inBar == 0 || inBar == 2;
}
} // namespace

void Metronome::render (float* const* channels, int channelCount, int numSamples,
                        const HostTimeline& timeline, const MetronomeSettings& settings) noexcept
{
    if (channels == nullptr || channelCount <= 0 || numSamples <= 0)
        return;

    const bool enabled[3] = { settings.click, settings.kick, settings.hihat };

    // Ohne laufenden Transport oder mit allen Schaltern aus ist es still;
    // laufende Ausklaenge werden hart abgeschnitten.
    if (! timeline.isPlaying || (! enabled[kClick] && ! enabled[kKick] && ! enabled[kHiHat]))
    {
        for (auto& voice : m_voices)
            voice.active = false;

        return;
    }

    const double sampleRate = timeline.sampleRate > 0.0 ? timeline.sampleRate : 44100.0;
    const double bpm = timeline.bpm > 0.0 ? timeline.bpm : 120.0;
    const double samplesPerQuarter = 60.0 * sampleRate / bpm;
    const double ppq0 = timeline.ppqPosition;
    const double eps = 1e-9;

    // Gitter: Klick und Kick auf den Vierteln, HiHat auf den Offbeats (0.5).
    // Der erste Trigger liegt auf dem naechsten Gitterpunkt ab ppq0; bei ppq0
    // auf einem Gitterpunkt selbst ist das der Sample 0 (Transport-Start).
    const double phase[3] = { 0.0, 0.0, 0.5 };
    double triggerPpq[3];
    double triggerSample[3];

    for (int element = 0; element < 3; ++element)
    {
        triggerPpq[element] = std::ceil (ppq0 - phase[element] - eps) + phase[element];
        triggerSample[element] = (triggerPpq[element] - ppq0) * samplesPerQuarter;
    }

    const auto start = [&] (int element, bool accent) noexcept
    {
        auto& voice = m_voices[element];
        voice.active = true;
        voice.age = 0;
        voice.phase = 0.0;
        voice.lowpass = 0.0f;
        voice.length = 1;

        switch (element)
        {
            case kClick:
                voice.length = static_cast<int> (kClickSeconds * sampleRate);
                voice.gain = accent ? kClickAccent : kClickNormal;
                break;
            case kKick:
                voice.length = static_cast<int> (kKickSeconds * sampleRate);
                voice.gain = kKickGain;
                break;
            default:
                voice.length = static_cast<int> (kHiHatSeconds * sampleRate);
                voice.gain = kHiHatGain;
                break;
        }

        voice.length = std::max (voice.length, 1);
    };

    // Erzeugt das naechste Sample der Stimme und laesst sie altern.
    const auto advance = [&] (int element) noexcept -> float
    {
        auto& voice = m_voices[element];

        if (! voice.active)
            return 0.0f;

        float value = 0.0f;

        if (element == kHiHat)
        {
            m_noise = m_noise * 1664525u + 1013904223u;
            const float white = static_cast<float> (static_cast<int> (m_noise >> 16)) / 32768.0f - 1.0f;
            voice.lowpass += kLowpassCoefficient * (white - voice.lowpass);
            value = white - voice.lowpass;
        }
        else
        {
            double hz = kClickHz;

            if (element == kKick)
            {
                const double t = static_cast<double> (voice.age) / sampleRate;
                hz = kKickHzEnd + (kKickHzStart - kKickHzEnd) * std::exp (-t / kKickSweepSeconds);
            }

            voice.phase += kTwoPi * hz / sampleRate;

            if (voice.phase >= kTwoPi)
                voice.phase -= kTwoPi;

            value = static_cast<float> (std::sin (voice.phase));
        }

        const float result = voice.gain * static_cast<float> (envelope (voice.age, voice.length)) * value;

        ++voice.age;

        if (voice.age >= voice.length)
            voice.active = false;

        return result;
    };

    for (int i = 0; i < numSamples; ++i)
    {
        for (int element = 0; element < 3; ++element)
        {
            if (! enabled[element])
                continue;

            if (triggerSample[element] <= static_cast<double> (i) + 1.0e-6)
            {
                start (element, element == kClick && isAccent (triggerPpq[element]));
                triggerPpq[element] += 1.0;
                triggerSample[element] = (triggerPpq[element] - ppq0) * samplesPerQuarter;
            }
        }

        float mixed = 0.0f;

        for (int element = 0; element < 3; ++element)
            mixed += advance (element);

        if (mixed != 0.0f)
            for (int channel = 0; channel < channelCount; ++channel)
                channels[channel][i] += mixed;
    }
}

} // namespace heptachord
