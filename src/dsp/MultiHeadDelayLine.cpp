#include "dsp/MultiHeadDelayLine.h"

namespace volante
{

void MultiHeadDelayLine::prepare (const ProcessContext& context, double maxDelayMs)
{
    ctx = context;
    maxDelay = maxDelayMs;
    storage.setSize (juce::jmax (2, ctx.numChannels),
                     juce::jmax (16, ctx.blockSize), false, true, false);
    storage.clear();
}

void MultiHeadDelayLine::reset()
{
    storage.clear();
}

void MultiHeadDelayLine::write (const juce::dsp::AudioBlock<const float>& input)
{
    const auto numChannels = juce::jmin ((int) input.getNumChannels(), storage.getNumChannels());
    const auto numSamples  = juce::jmin ((int) input.getNumSamples(), storage.getNumSamples());

    for (int ch = 0; ch < numChannels; ++ch)
        storage.copyFrom (ch, 0, input.getChannelPointer (ch), (int) numSamples);
}

void MultiHeadDelayLine::setTimeMs (double ms)
{
    timeMs = juce::jlimit (0.0, maxDelay, ms);
}

void MultiHeadDelayLine::setSpacing (float spacing01, bool)
{
    spacing = juce::jlimit (0.0f, 3.0f, spacing01);
}

void MultiHeadDelayLine::readHeads (juce::AudioBuffer<float>& wet,
                                    const std::array<HeadTap, 4>& taps)
{
    juce::ignoreUnused (taps, timeMs, spacing);

    const auto numChannels = juce::jmin (wet.getNumChannels(), storage.getNumChannels());
    const auto numSamples  = juce::jmin (wet.getNumSamples(), storage.getNumSamples());

    wet.clear();
    for (int ch = 0; ch < numChannels; ++ch)
        wet.copyFrom (ch, 0, storage, ch, 0, numSamples);
}

} // namespace volante
