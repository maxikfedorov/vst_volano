#pragma once

#include "dsp/IMultiHeadDelayLine.h"

namespace volante
{

/**
    Iteration 1B pass-through stub for the 4-head delay line.

    `write()` stores the block and `readHeads()` returns it unchanged, so the
    full host -> saturation -> delay -> space -> output graph can be validated
    with a null test before the modulated taps are implemented in 2B.
*/
class MultiHeadDelayLine final : public IMultiHeadDelayLine
{
public:
    void prepare (const ProcessContext& context, double maxDelayMs) override;
    void reset() override;
    void write (const juce::dsp::AudioBlock<const float>& input) override;
    void setTimeMs (double ms) override;
    void setSpacing (float spacing01, bool snap) override;
    void readHeads (juce::AudioBuffer<float>& wet,
                    const std::array<HeadTap, 4>& taps) override;

private:
    ProcessContext ctx;
    double maxDelay = 0.0;
    double timeMs = 500.0;
    float spacing = 0.0f;
    juce::AudioBuffer<float> storage;
};

} // namespace volante
