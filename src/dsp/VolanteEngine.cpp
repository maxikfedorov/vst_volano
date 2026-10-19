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

float VolanteEngine::echoLevelToGain (float echoLevel) noexcept
{
    const float level = juce::jlimit (0.0f, 10.0f, echoLevel);

    if (level <= 7.0f)
        return level / 7.0f;

    return 1.0f + (level - 7.0f) / 3.0f;
}

void VolanteEngine::prepare (double sampleRate, int maxBlockSize, int numChannels)
{
    context.sampleRate = sampleRate > 0.0 ? sampleRate : 48000.0;
    context.blockSize = juce::jmax (16, maxBlockSize);
    context.numChannels = juce::jlimit (1, 2, numChannels);

    saturation->prepare (context);
    delayLine->prepare (context, 5000.0);
    space->prepare (context);

    wetBuffer.setSize (context.numChannels, context.blockSize, false, true, false);
    wetBuffer.clear();

    delayBuffer.setSize (context.numChannels, context.blockSize, false, true, false);
    delayBuffer.clear();

    driveGain.reset (context.sampleRate, 0.02);
    inputSend.reset (context.sampleRate, 0.02);
    echoGain.reset (context.sampleRate, 0.02);

    driveGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain ((parameters.recLevel - 3.0f) * 1.5f));
    inputSend.setCurrentAndTargetValue (parameters.fsOn ? 1.0f : 0.0f);
    echoGain.setCurrentAndTargetValue (echoLevelToGain (parameters.echoLevel));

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
    delayBuffer.clear();
    driveGain.setCurrentAndTargetValue (driveGain.getTargetValue());
    inputSend.setCurrentAndTargetValue (inputSend.getTargetValue());
    echoGain.setCurrentAndTargetValue (echoGain.getTargetValue());
}

void VolanteEngine::setParameters (const ParameterSnapshot& snapshot)
{
    parameters = snapshot;

    if (! prepared)
        return;

    driveGain.setTargetValue (juce::Decibels::decibelsToGain ((parameters.recLevel - 3.0f) * 1.5f));
    inputSend.setTargetValue (parameters.fsOn ? 1.0f : 0.0f);
    echoGain.setTargetValue (echoLevelToGain (parameters.echoLevel));

    saturation->setOversamplingFactor (1 << juce::jlimit (0, 3, parameters.oversample));

    delayLine->setTimeMs ((double) parameters.timeMs);
    delayLine->setSpacing (parameters.spacing);
    delayLine->setSpeed (parameters.speed);
    delayLine->setHeadOffsets (parameters.headOffsetMs);
    delayLine->setMechanism (parameters.mech, parameters.wowDepth, parameters.wowRate,
                             parameters.flutterDepth, parameters.crinkle);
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
    if (delayBuffer.getNumChannels() < numChannels || delayBuffer.getNumSamples() < numSamples)
        delayBuffer.setSize (numChannels, numSamples, false, true, false);

    // The dry signal stays in `buffer`; the wet path gets its own copy.
    for (int ch = 0; ch < numChannels; ++ch)
        wetBuffer.copyFrom (ch, 0, buffer, ch, 0, numSamples);

    auto wetBlock = juce::dsp::AudioBlock<float> (wetBuffer).getSubBlock (0, (size_t) numSamples);

    // Drive gain + exact compensation keeps the non-saturating stub transparent
    // while exercising the same smoothed path the saturation stage will use.
    for (int i = 0; i < numSamples; ++i)
    {
        const float g = juce::jmax (1.0e-6f, driveGain.getNextValue());
        const float inv = 1.0f / g;
        for (int ch = 0; ch < numChannels; ++ch)
            wetBlock.setSample (ch, i, wetBlock.getSample (ch, i) * g * inv);

        // Soft bypass closes the input to the tape, but the feedback loop and
        // the four read heads keep running until the tail decays naturally.
        const float send = inputSend.getNextValue();
        for (int ch = 0; ch < numChannels; ++ch)
            wetBlock.setSample (ch, i, wetBlock.getSample (ch, i) * send);
    }

    SatParams sat;
    sat.recLevel = parameters.recLevel;
    sat.asym = parameters.satAsym;
    sat.preTightHz = parameters.preTightHz;
    sat.postBumpDb = parameters.postBumpDb;
    sat.fizzHz = parameters.fizzHz;
    sat.topology = parameters.satTopology;
    saturation->process (wetBlock, sat);

    std::array<HeadTap, 4> taps {};
    static constexpr float playGains[3] = { 0.0f, 0.5f, 1.0f };

    for (int h = 0; h < 4; ++h)
    {
        const int mode = juce::jlimit (0, 2, parameters.headPlayMode[(size_t) h]);
        taps[(size_t) h].ratio = 1.0f;
        taps[(size_t) h].gainDb = parameters.headGainDb[(size_t) h];
        taps[(size_t) h].pan = parameters.headPan[(size_t) h];
        taps[(size_t) h].playGain = playGains[mode];
        taps[(size_t) h].playbackEnabled = mode != 0;
        taps[(size_t) h].feedbackEnabled = parameters.headFeedback[(size_t) h];
        taps[(size_t) h].offsetMs = parameters.headOffsetMs[(size_t) h];
    }

    const float feedbackAmount = parameters.repeatsPct / 100.0f;
    delayLine->process (wetBlock, delayBuffer, taps, feedbackAmount);

    auto delayBlock = juce::dsp::AudioBlock<float> (delayBuffer).getSubBlock (0, (size_t) numSamples);
    space->process (delayBlock, parameters.spring / 10.0f, parameters.smear / 10.0f);

    // Authentic Volante mix: dry is always unity (0 with Kill Dry), the echo
    // level is an additive wet gain (0 = -inf, 7 = 0 dB, 10 = +6 dB).
    const float dryGain = parameters.killDry ? 0.0f : 1.0f;

    for (int i = 0; i < numSamples; ++i)
    {
        const float wetGain = echoGain.getNextValue();

        for (int ch = 0; ch < numChannels; ++ch)
        {
            const float dry = buffer.getSample (ch, i);
            const float wet = ch < delayBuffer.getNumChannels() ? delayBuffer.getSample (ch, i) : 0.0f;
            buffer.setSample (ch, i, dry * dryGain + wet * wetGain);
        }
    }
}

int VolanteEngine::getLatencySamples() const noexcept
{
    return saturation != nullptr ? saturation->getLatencySamples() : 0;
}

} // namespace volante
