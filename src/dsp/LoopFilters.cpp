#include "dsp/LoopFilters.h"

#include <cmath>

namespace volante
{
namespace
{
float speedFactor (int speed) noexcept
{
    switch (speed)
    {
        case 0:  return 0.65f;   // Half: darker, slower tape.
        case 2:  return 1.35f;   // Double: brighter, faster tape.
        default: return 1.0f;
    }
}
} // namespace

float LoopFilters::lowCutHz (float lowCut) noexcept
{
    const float v = juce::jlimit (0.0f, 10.0f, lowCut);
    return 20.0f * std::pow (380.0f / 20.0f, v / 10.0f);
}

float LoopFilters::wearHz (float wear, int speed) noexcept
{
    const float v = juce::jlimit (0.0f, 10.0f, wear);
    const float base = 14000.0f * std::pow (1200.0f / 14000.0f, v / 10.0f);
    return base * speedFactor (speed);
}

void LoopFilters::prepare (const ProcessContext& context)
{
    ctx = context;

    juce::dsp::ProcessSpec spec;
    spec.sampleRate = ctx.sampleRate;
    spec.maximumBlockSize = (juce::uint32) juce::jmax (1, ctx.blockSize);
    spec.numChannels = (juce::uint32) juce::jmax (1, ctx.numChannels);

    highPass.prepare (spec);
    lowPass.prepare (spec);
    highPass.setType (juce::dsp::StateVariableTPTFilterType::highpass);
    lowPass.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
    highPass.setResonance (0.707f);
    lowPass.setResonance (0.88f);
    reset();
}

void LoopFilters::reset()
{
    highPass.reset();
    lowPass.reset();
}

void LoopFilters::setParameters (float lowCut, float wear, int speed)
{
    const double nyquist = ctx.sampleRate * 0.45;

    bypass = lowCut <= 0.001f && wear <= 0.001f;

    highPass.setCutoffFrequency ((float) juce::jlimit (20.0, nyquist, (double) lowCutHz (lowCut)));
    lowPass.setCutoffFrequency ((float) juce::jlimit (40.0, nyquist, (double) wearHz (wear, speed)));

    // A small, musical resonance around the magnetic-head turnover.
    lowPass.setResonance (juce::jmap (juce::jlimit (0.0f, 10.0f, wear), 0.85f, 0.92f));
}

void LoopFilters::process (juce::dsp::AudioBlock<float>& block)
{
    if (bypass)
        return;

    juce::dsp::ProcessContextReplacing<float> context (block);
    highPass.process (context);
    lowPass.process (context);
}

} // namespace volante
