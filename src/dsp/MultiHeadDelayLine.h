#pragma once

#include "dsp/IMultiHeadDelayLine.h"
#include "dsp/HeadMatrix.h"
#include "dsp/TapeModulation.h"

namespace volante
{

/**
    5-second power-of-two ring buffer with four modulated Lagrange taps.

    The base delay (P_TIME * spacing ratio * speed + ADV offset) is smoothed by
    a one-pole filter (tau = 70 ms) per head, giving the analogue tape pitch
    glide when Time / Spacing / Speed move. Wow and flutter are added after the
    smoother so the 70 ms filter does not attenuate the fast modulation.

    Feedback is inserted at the write position, before the 4-point Lagrange
    read, and is soft-limited above 95 % repeats to prevent digital runaway.
*/
class MultiHeadDelayLine final : public IMultiHeadDelayLine
{
public:
    void prepare (const ProcessContext& context, double maxDelayMs) override;
    void reset() override;

    void setTimeMs (double ms) override;
    void setSpacing (float spacing01) override;
    void setSpeed (int speed) override;
    void setHeadOffsets (const std::array<float, 4>& offsetsMs) override;
    void setMechanism (float mech, float wowDepth, float wowRate,
                       float flutterDepth, float crinkle) override;

    void readHeadsBlock (juce::AudioBuffer<float>& wetPanned,
                         juce::AudioBuffer<float>& feedbackPrePan,
                         const std::array<HeadTap, 4>& taps) override;
    void writeBlock (const juce::dsp::AudioBlock<const float>& record) override;

    /** 4-point (3rd-order) Lagrange coefficients for frac in [0, 1]. */
    static std::array<float, 4> lagrangeCoefficients (float frac) noexcept;

    int getRingSize() const noexcept { return ringSize; }
    double getSmoothedDelaySamples (int head) const noexcept
    {
        return head >= 0 && head < 4 ? smoothedBaseSamples[(size_t) head] : 0.0;
    }

private:
    void updateBaseTargets() noexcept;
    float readSampleAt (int channel, juce::int64 base, juce::int64 offset) const noexcept;

    ProcessContext ctx;
    HeadMatrix matrix;
    TapeModulation modulation;

    juce::AudioBuffer<float> ring;
    int ringSize = 0;
    int ringMask = 0;
    juce::int64 writePos = 0;

    double timeMs = 500.0;
    std::array<float, 4> headOffsetsMs {};

    double smoothingCoeff = 0.0;
    std::array<float, 4> baseTargetSamples {};
    std::array<float, 4> previousBaseTargetSamples {};
    std::array<float, 4> smoothedBaseSamples {};
    bool snapPending = true;
};

} // namespace volante
