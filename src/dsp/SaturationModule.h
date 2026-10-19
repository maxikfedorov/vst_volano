#pragma once

#include "dsp/ISaturationModule.h"

namespace volante
{

/**
    Iteration 1B pass-through stub.

    The real oversampled asymmetric hysteresis / Moog-ladder stage lands in
    iteration 3.  The interface and latency contract are already final.
*/
class SaturationModule final : public ISaturationModule
{
public:
    void prepare (const ProcessContext& context) override;
    void reset() override;
    void setOversamplingFactor (int factor) override;
    void process (juce::dsp::AudioBlock<float>& block, const SatParams& params) override;
    int getLatencySamples() const noexcept override;

private:
    ProcessContext ctx;
    int oversamplingFactor = 4;
};

} // namespace volante
