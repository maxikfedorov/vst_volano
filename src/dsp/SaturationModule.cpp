#include "dsp/SaturationModule.h"

namespace volante
{

void SaturationModule::prepare (const ProcessContext& context)
{
    ctx = context;
}

void SaturationModule::reset() {}

void SaturationModule::setOversamplingFactor (int factor)
{
    oversamplingFactor = juce::jlimit (1, 8, factor);
}

void SaturationModule::process (juce::dsp::AudioBlock<float>& block,
                                const SatParams& params)
{
    // 1B: deliberately transparent. Kept as a real interface call so the
    // plugin graph, latency reporting and buffer hand-off are already tested.
    juce::ignoreUnused (block, params, oversamplingFactor, ctx);
}

int SaturationModule::getLatencySamples() const noexcept
{
    return 0;
}

} // namespace volante
