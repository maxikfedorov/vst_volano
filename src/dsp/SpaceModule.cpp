#include "dsp/SpaceModule.h"

namespace volante
{

void SpaceModule::prepare (const ProcessContext& context)
{
    ctx = context;
}

void SpaceModule::reset() {}

void SpaceModule::setMode (int mode)
{
    currentMode = juce::jlimit (0, 2, mode);
}

void SpaceModule::process (juce::dsp::AudioBlock<float>& wet,
                           float amount01, float smear01)
{
    juce::ignoreUnused (wet, amount01, smear01, currentMode, ctx);
}

} // namespace volante
