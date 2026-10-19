#include "dsp/VolanteEngine.h"
#include "dsp/SaturationModule.h"
#include "dsp/MultiHeadDelayLine.h"
#include "dsp/SpaceModule.h"

namespace volante
{

VolanteEngine::VolanteEngine()
    : saturation (std::make_unique<SaturationModule>()),
      delayLine (std::make_unique<MultiHeadDelayLine>()),
      space (std::make_unique<SpaceModule>())
{
}

VolanteEngine::~VolanteEngine() = default;

void VolanteEngine::prepare (double sampleRate, int maxBlockSize, int numChannels)
{
    context.sampleRate = sampleRate > 0.0 ? sampleRate : 48000.0;
    context.blockSize = juce::jmax (16, maxBlockSize);
    context.numChannels = juce::jlimit (1, 2, numChannels);

    saturation->prepare (context);
    delayLine->prepare (context, 2000.0);
    space->prepare (context);

    wetBuffer.setSize (context.numChannels, context.blockSize, false, true, false);
    wetBuffer.clear();

    driveGain.reset (context.sampleRate, 0.02);
    bypassMix.reset (context.sampleRate, 0.02);
    driveGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain ((parameters.recLevel - 3.0f) * 1.5f));
    bypassMix.setCurrentAndTargetValue (parameters.fsOn ? 1.0f : 0.0f);

    prepared = true;
}

void VolanteEngine::reset()
{
    if (! prepared)
        return;

    saturation->reset();
    delayLine->reset();
    space->reset();
    wetBuffer.clear();
    driveGain.setCurrentAndTargetValue (driveGain.getTargetValue());
    bypassMix.setCurrentAndTargetValue (bypassMix.getTargetValue());
}

void VolanteEngine::setParameters (const ParameterSnapshot& snapshot)
{
    parameters = snapshot;

    if (! prepared)
        return;

    driveGain.setTargetValue (juce::Decibels::decibelsToGain ((parameters.recLevel - 3.0f) * 1.5f));
    bypassMix.setTargetValue (parameters.fsOn ? 1.0f : 0.0f);

    saturation->setOversamplingFactor (1 << juce::jlimit (0, 3, parameters.oversample));

    delayLine->setTimeMs (parameters.timeMs);
    delayLine->setSpacing (parameters.spacing, true);
    space->setMode (parameters.spaceMode);
}

void VolanteEngine::process (juce::AudioBuffer<float>& buffer)
{
    const int numChannels = buffer.getNumChannels();
    const int numSamples  = buffer.getNumSamples();

    if (! prepared || numChannels == 0 || numSamples == 0)
        return;

    if (wetBuffer.getNumChannels() < numChannels || wetBuffer.getNumSamples() < numSamples)
        wetBuffer.setSize (numChannels, numSamples, false, true, false);

    // Dry tap and wet-path initial copy.
    for (int ch = 0; ch < numChannels; ++ch)
        wetBuffer.copyFrom (ch, 0, buffer, ch, 0, numSamples);

    auto wetBlock = juce::dsp::AudioBlock<float> (wetBuffer).getSubBlock (0, (size_t) numSamples);

    // Drive gain + exact compensation keeps the stub mathematically transparent
    // while exercising the same smoothed path the saturation stage will use.
    for (int i = 0; i < numSamples; ++i)
    {
        const float g = juce::jmax (1.0e-6f, driveGain.getNextValue());
        const float inv = 1.0f / g;
        for (int ch = 0; ch < numChannels; ++ch)
            wetBlock.setSample (ch, i, wetBlock.getSample (ch, i) * g * inv);
    }

    SatParams sat;
    sat.recLevel = parameters.recLevel;
    sat.asym = parameters.satAsym;
    sat.preTightHz = parameters.preTightHz;
    sat.postBumpDb = parameters.postBumpDb;
    sat.fizzHz = parameters.fizzHz;
    sat.topology = parameters.satTopology;
    saturation->process (wetBlock, sat);

    delayLine->write (wetBlock);

    std::array<HeadTap, 4> taps {};
    static constexpr float ratios[4] = { 0.25f, 0.5f, 0.75f, 1.0f };
    for (int h = 0; h < 4; ++h)
    {
        taps[(size_t) h].ratio = ratios[h];
        taps[(size_t) h].gainDb = parameters.headGainDb[(size_t) h];
        taps[(size_t) h].pan = parameters.headPan[(size_t) h];
        taps[(size_t) h].enabled = parameters.headPlayMode[(size_t) h] != 0;
    }
    delayLine->readHeads (wetBuffer, taps);

    space->process (wetBlock, parameters.spring / 10.0f, parameters.smear / 10.0f);

    // Final dry/wet and soft-bypass mix. At default parameters the wet path is
    // bit-identical to the dry path, so the null test resolves to digital zero.
    for (int i = 0; i < numSamples; ++i)
    {
        const float mix = bypassMix.getNextValue();
        const float dryGain = parameters.killDry ? 0.0f : (1.0f - mix);
        const float wetGain = mix;

        for (int ch = 0; ch < numChannels; ++ch)
        {
            const float dry = buffer.getSample (ch, i);
            const float wet = wetBuffer.getSample (ch, i);
            buffer.setSample (ch, i, dry * dryGain + wet * wetGain);
        }
    }
}

int VolanteEngine::getLatencySamples() const noexcept
{
    return saturation != nullptr ? saturation->getLatencySamples() : 0;
}

} // namespace volante
