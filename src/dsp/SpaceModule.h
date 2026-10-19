#pragma once

#include "dsp/ISpaceModule.h"

namespace volante
{

/** Iteration 1B pass-through stub for Warm Cloud / Smear / Sub-Shimmer. */
class SpaceModule final : public ISpaceModule
{
public:
    void prepare (const ProcessContext& context) override;
    void reset() override;
    void setMode (int mode) override;
    void process (juce::dsp::AudioBlock<float>& wet,
                  float amount01, float smear01) override;

private:
    ProcessContext ctx;
    int currentMode = 0;
};

} // namespace volante
