#include "dsp/TapeModulation.h"

#include <algorithm>
#include <cmath>

namespace volante
{
namespace
{
constexpr double twoPi = juce::MathConstants<double>::twoPi;

double wrapPhase (double p) noexcept
{
    return p - std::floor (p);
}

float clampUnit (float v) noexcept
{
    return std::clamp (v, -1.0f, 1.0f);
}
} // namespace

void TapeModulation::prepare (double sr) noexcept
{
    sampleRate = sr > 0.0 ? sr : 48000.0;
    noiseCoeff = (float) (1.0 - std::exp (-twoPi * 18.0 / sampleRate));
    crinkleCoeff = (float) (1.0 - std::exp (-twoPi * 2.6 / sampleRate));
    reset();
}

void TapeModulation::reset() noexcept
{
    wowPhase1 = 0.0;
    wowPhase2 = 0.0;
    flutterPhase = 0.0;
    noiseState = 0.0f;
    crinkleNoiseState = 0.0f;
    amplitudeModulation = 1.0f;
    loopPhase = 0.0;
    loopPeriodSeconds = 1.0;
    spliceRemaining = 0;
    spliceGain = 1.0f;
    spliceVisual = 0.0f;
    dropoutCountdown = 2.0 + 4.0 * (double) random.nextFloat();
    dropoutRemaining = 0;
    dropoutGain = 1.0f;
    dropoutToneHz = 16000.0f;
    random.setSeed (0x5EED1234);
}

void TapeModulation::setTransport (float delayTimeMs, int speed) noexcept
{
    // The splice is tied to the virtual tape loop: four delay periods per
    // revolution, scaled by the transport speed, with a 1.5 s floor.
    const double speedScale = speed == 0 ? 2.0 : speed == 2 ? 0.5 : 1.0;
    const double loopMs = juce::jmax (1500.0, 4.0 * (double) delayTimeMs * speedScale);
    loopPeriodSeconds = juce::jlimit (0.5, 20.0, loopMs / 1000.0);
}

void TapeModulation::setParameters (float mech,
                                    float wowDepth,
                                    float wowRate,
                                    float flutterDepth,
                                    float crinkle) noexcept
{
    mechValue = std::clamp (mech, 0.0f, 10.0f);
    wowDepthValue = std::clamp (wowDepth, 0.0f, 10.0f);
    wowRateValue = std::clamp (wowRate, 0.2f, 2.0f);
    flutterDepthValue = std::clamp (flutterDepth, 0.0f, 10.0f);
    crinkleValue = std::clamp (crinkle, 0.0f, 10.0f);

    const float m = mechValue / 10.0f;

    // The UI rate control spans 0.2..2.0 Hz; the authentic slow-wow region is
    // 0.5..1.2 Hz. The second tone is deliberately non-harmonic.
    wowHz = 0.5 + ((double) wowRateValue - 0.2) / 1.8 * 0.7;
    wowHz2 = wowHz * 0.573 + 0.21;

    flutterHz = 7.0 + 7.0 * (double) m; // 7..14 Hz

    wowScaleMs = (double) m * (double) wowDepthValue / 10.0 * 6.3;      // +-6.3 ms max
    flutterScaleMs = (double) m * (double) flutterDepthValue / 10.0 * 0.85; // +-0.85 ms max
    crinkleScaleMs = (double) m * (double) crinkleValue / 10.0 * 0.55;
}

std::array<float, TapeModulation::numHeads> TapeModulation::advance() noexcept
{
    // Stochastic friction: white noise through a 18 Hz one-pole. It is mixed
    // with the flutter sine so the high-frequency wobble never sounds periodic.
    const float white = random.nextFloat() * 2.0f - 1.0f;
    noiseState += noiseCoeff * (white - noiseState);

    // Slow irregular crinkle: smooth random tape creases with occasional
    // deeper dips. It modulates both pitch and amplitude.
    const float crinkleWhite = random.nextFloat() * 2.0f - 1.0f;
    crinkleNoiseState += crinkleCoeff * (crinkleWhite - crinkleNoiseState);

    const double sr = sampleRate;
    wowPhase1 = wrapPhase (wowPhase1 + wowHz / sr);
    wowPhase2 = wrapPhase (wowPhase2 + wowHz2 / sr);
    flutterPhase = wrapPhase (flutterPhase + flutterHz / sr);

    const float noise = clampUnit (noiseState * 3.0f);
    const float crinkleNoise = clampUnit (crinkleNoiseState * 2.6f);
    const float crinkleAmount = juce::jlimit (0.0f, 10.0f, crinkleValue) / 10.0f
                              * juce::jlimit (0.0f, 1.0f, mechValue / 7.0f);
    const float crinkleEvent = crinkleAmount * (0.35f + 0.65f * std::abs (crinkleNoise));

    // --- Tape splice: a short level dip and tiny speed chirp once per loop ---
    if (spliceRemaining <= 0)
    {
        loopPhase += 1.0 / sampleRate;
        if (loopPhase >= loopPeriodSeconds)
        {
            loopPhase -= loopPeriodSeconds;
            spliceLength = juce::jmax (1, juce::roundToInt ((0.002 + 0.003 * random.nextFloat()) * sampleRate));
            spliceRemaining = spliceLength;
            spliceDepth = 0.10f + 0.24f * random.nextFloat();
        }
    }
    else
    {
        --spliceRemaining;
    }

    if (spliceLength > 0 && spliceRemaining > 0)
    {
        const float progress = 1.0f - (float) spliceRemaining / (float) spliceLength;
        const float window = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * progress);
        spliceGain = 1.0f - spliceDepth * window;
        spliceVisual = window;
    }
    else
    {
        spliceGain = 1.0f;
        spliceVisual *= 0.92f;
    }

    // --- Random dropout: Poisson process, high frequencies go first. ---
    if (dropoutRemaining <= 0)
    {
        dropoutCountdown -= 1.0 / sampleRate;
        dropoutGain = 1.0f;
        dropoutToneHz = 16000.0f;
        if (dropoutCountdown <= 0.0)
        {
            dropoutLength = juce::jmax (1, juce::roundToInt ((0.015 + 0.020 * random.nextFloat()) * sampleRate));
            dropoutRemaining = dropoutLength;
            dropoutDepth = 0.20f + 0.58f * random.nextFloat(); // -2 .. -8 dB
            dropoutCountdown = -std::log (juce::jmax (0.01f, random.nextFloat())) / 0.12;
            dropoutCountdown = juce::jlimit (2.0, 18.0, dropoutCountdown);
        }
    }
    else
    {
        --dropoutRemaining;
        const float progress = 1.0f - (float) dropoutRemaining / (float) dropoutLength;
        const float window = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * progress);
        dropoutGain = 1.0f - dropoutDepth * window;
        dropoutToneHz = 16000.0f + (3000.0f - 16000.0f) * window;
    }

    amplitudeModulation = juce::jlimit (0.12f, 1.18f,
                                         (1.0f - 0.16f * crinkleEvent * (0.4f + 0.6f * crinkleNoise))
                                         * spliceGain * dropoutGain);

    std::array<float, numHeads> offsets {};

    for (int h = 0; h < numHeads; ++h)
    {
        const double hd = (double) h;

        // Different physical arrival times -> different phases per head.
        const double wow = 0.65 * std::sin (twoPi * (wowPhase1 + 0.137 * hd))
                         + 0.35 * std::sin (twoPi * (wowPhase2 + 0.291 * hd));

        const double flutter = 0.75 * std::sin (twoPi * (flutterPhase + 0.173 * hd))
                             + 0.25 * (double) noise;

        const double modMs = wowScaleMs * wow
                           + flutterScaleMs * flutter
                           + crinkleScaleMs * (double) noise
                           + crinkleScaleMs * 0.85 * (double) crinkleNoise;

        offsets[(size_t) h] = (float) (modMs * sr / 1000.0);
    }

    return offsets;
}

} // namespace volante
