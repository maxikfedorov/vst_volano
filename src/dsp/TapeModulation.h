#pragma once

#include <array>
#include <juce_core/juce_core.h>

namespace volante
{

/**
    Mechanical tape modulation: slow quasi-periodic wow, fast flutter and a
    stochastic friction component. The generator produces time offsets in
    samples, one value per head and sample.

    The four heads receive slightly different LFO phases because the tape
    reaches them at different physical moments. This avoids a perfectly
    correlated "chorus" and gives the four taps their own drift.
*/
class TapeModulation
{
public:
    static constexpr int numHeads = 4;

    void prepare (double sampleRate) noexcept;
    void reset() noexcept;

    void setParameters (float mech,
                        float wowDepth,
                        float wowRate,
                        float flutterDepth,
                        float crinkle) noexcept;

    /** Advances all LFOs by one sample and returns the head offsets in samples. */
    std::array<float, numHeads> advance() noexcept;

    /** Amplitude modulation produced by the same crinkle process (1.0 = unity). */
    float getAmplitudeModulation() const noexcept { return amplitudeModulation; }

private:
    double sampleRate = 48000.0;

    float mechValue = 0.0f;
    float wowDepthValue = 0.0f;
    float wowRateValue = 0.6f;
    float flutterDepthValue = 0.0f;
    float crinkleValue = 0.0f;

    double wowHz = 0.65;
    double wowHz2 = 0.58;
    double flutterHz = 8.75;
    double wowScaleMs = 0.0;
    double flutterScaleMs = 0.0;
    double crinkleScaleMs = 0.0;

    double wowPhase1 = 0.0;
    double wowPhase2 = 0.0;
    double flutterPhase = 0.0;

    float noiseState = 0.0f;
    float crinkleNoiseState = 0.0f;
    float noiseCoeff = 0.01f;
    float crinkleCoeff = 0.002f;
    float amplitudeModulation = 1.0f;

    juce::Random random { 0x5EED1234 };
};

} // namespace volante
