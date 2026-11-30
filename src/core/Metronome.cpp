#include "core/Metronome.h"

#include <algorithm>
#include <cmath>

namespace heptachord
{
namespace
{
constexpr int kClick = 0;
constexpr int kKick = 1;
constexpr int kHiHatOpen = 2;
constexpr int kHiHatClosed = 3;

constexpr double kTwoPi = 6.28318530717958647692;

// --- Klick (Metronom) --------------------------------------------------------
constexpr double kClickSeconds = 0.030;
constexpr double kClickHz = 1000.0;
constexpr float kClickNormal = 0.30f;
constexpr float kClickAccent = 0.60f;

// --- Kick (4-to-the-floor, elektronisch-realistisch) -------------------------
constexpr double kKickSeconds = 0.120;
constexpr double kKickPitchStart = 150.0;
constexpr double kKickPitchEnd = 40.0;
constexpr double kKickPitchTau = 0.020;
constexpr double kKickBodyTau = 0.030;
constexpr double kKickSubHz = 60.0;
constexpr double kKickSubTau = 0.120;
constexpr double kKickClickSeconds = 0.005;
constexpr float kKickBodyGain = 0.50f;
constexpr float kKickSubGain = 0.35f;
constexpr float kKickClickGain = 0.25f;

// --- HiHat (Open / Closed) ---------------------------------------------------
constexpr double kHiHatOpenSeconds = 0.150;
constexpr double kHiHatClosedSeconds = 0.030;
constexpr float kHiHatOpenGain = 0.22f;
constexpr float kHiHatClosedGain = 0.18f;
constexpr float kHiHatLowpassCoeff = 0.5f;      // Hochpass ~5.3 kHz
constexpr double kHiHatAttackSeconds = 0.002;

double envelope (int age, int length) noexcept
{
    if (length <= 0)
        return 0.0;

    return std::exp (-5.0 * static_cast<double> (age) / static_cast<double> (length));
}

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

    const bool enabled[4] = { settings.click, settings.kick, settings.hihat, settings.hihatClosed };

    if (! timeline.isPlaying || (! enabled[kClick] && ! enabled[kKick] &&
                                 ! enabled[kHiHatOpen] && ! enabled[kHiHatClosed]))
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

    const double phase[4] = { 0.0, 0.0, 0.5, 0.5 };
    double triggerPpq[4];
    double triggerSample[4];

    for (int element = 0; element < 4; ++element)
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
        voice.subPhase = 0.0;
        voice.lowpass = 0.0f;
        voice.element = element;
        voice.length = 1;

        switch (element)
        {
            case kClick:
                voice.length = static_cast<int> (kClickSeconds * sampleRate);
                voice.gain = accent ? kClickAccent : kClickNormal;
                break;
            case kKick:
                voice.length = static_cast<int> (kKickSeconds * sampleRate);
                voice.gain = 1.0f;
                break;
            case kHiHatOpen:
                voice.length = static_cast<int> (kHiHatOpenSeconds * sampleRate);
                voice.gain = kHiHatOpenGain;
                break;
            default:
                voice.length = static_cast<int> (kHiHatClosedSeconds * sampleRate);
                voice.gain = kHiHatClosedGain;
                break;
        }

        voice.length = std::max (voice.length, 1);
    };

    const auto advance = [&] (int element) noexcept -> float
    {
        auto& voice = m_voices[element];

        if (! voice.active)
            return 0.0f;

        float output = 0.0f;

        if (element == kHiHatOpen || element == kHiHatClosed)
        {
            m_noise = m_noise * 1664525u + 1013904223u;
            const float white = static_cast<float> (static_cast<int> (m_noise >> 16)) / 32768.0f - 1.0f;

            voice.lowpass += kHiHatLowpassCoeff * (white - voice.lowpass);
            const float hp = white - voice.lowpass;

            const double attackSamples = kHiHatAttackSeconds * sampleRate;
            double ampEnv = 1.0;

            if (static_cast<double> (voice.age) < attackSamples)
                ampEnv = static_cast<double> (voice.age) / attackSamples;
            else
            {
                const int decayLength = voice.length - static_cast<int> (attackSamples);
                const int decayAge = voice.age - static_cast<int> (attackSamples);
                ampEnv = std::exp (-5.0 * static_cast<double> (decayAge) / static_cast<double> (std::max (decayLength, 1)));
            }

            output = voice.gain * hp * static_cast<float> (ampEnv);
        }
        else if (element == kKick)
        {
            const double t = static_cast<double> (voice.age) / sampleRate;

            // Pitch-Envelope: schneller Sweep 150 -> 40 Hz.
            const double freq = kKickPitchEnd + (kKickPitchStart - kKickPitchEnd)
                              * std::exp (-t / kKickPitchTau);

            voice.phase += kTwoPi * freq / sampleRate;
            if (voice.phase >= kTwoPi)
                voice.phase -= kTwoPi;

            // Body: Sine mit exponentiellem Decay.
            const double bodyEnv = std::exp (-t / kKickBodyTau);
            const float body = static_cast<float> (std::sin (voice.phase)) * static_cast<float> (bodyEnv);

            // Sub-Bass: 60 Hz Sine mit laengerem Decay.
            voice.subPhase += kTwoPi * kKickSubHz / sampleRate;
            if (voice.subPhase >= kTwoPi)
                voice.subPhase -= kTwoPi;

            const double subEnv = std::exp (-t / kKickSubTau);
            const float sub = static_cast<float> (std::sin (voice.subPhase)) * static_cast<float> (subEnv);

            // Transient-Click: Rauschen-Burst fuer die ersten 5 ms.
            float click = 0.0f;

            if (static_cast<double> (voice.age) < kKickClickSeconds * sampleRate)
            {
                m_noise = m_noise * 1664525u + 1013904223u;
                const float white = static_cast<float> (static_cast<int> (m_noise >> 16)) / 32768.0f - 1.0f;
                const double clickEnv = 1.0 - static_cast<double> (voice.age) / (kKickClickSeconds * sampleRate);
                click = white * static_cast<float> (clickEnv);
            }

            output = kKickBodyGain * body + kKickSubGain * sub + kKickClickGain * click;
        }
        else
        {
            // Klick: Sine 1000 Hz, 30 ms.
            voice.phase += kTwoPi * kClickHz / sampleRate;
            if (voice.phase >= kTwoPi)
                voice.phase -= kTwoPi;

            const double env = envelope (voice.age, voice.length);
            output = voice.gain * static_cast<float> (std::sin (voice.phase)) * static_cast<float> (env);
        }

        ++voice.age;

        if (voice.age >= voice.length)
            voice.active = false;

        return output;
    };

    for (int i = 0; i < numSamples; ++i)
    {
        for (int element = 0; element < 4; ++element)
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

        for (int element = 0; element < 4; ++element)
            mixed += advance (element);

        if (mixed != 0.0f)
            for (int channel = 0; channel < channelCount; ++channel)
                channels[channel][i] += mixed;
    }
}

} // namespace heptachord