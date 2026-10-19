#include "dsp/SaturationModule.h"

#include <algorithm>
#include <cmath>

namespace volante
{
namespace
{
int indexForFactor (int factor) noexcept
{
    switch (factor)
    {
        case 2:  return 1;
        case 4:  return 2;
        case 8:  return 3;
        default: return 0;
    }
}
} // namespace

void SaturationModule::prepare (const ProcessContext& context)
{
    ctx = context;
    prepared = false;

    juce::dsp::ProcessSpec spec;
    spec.sampleRate = ctx.sampleRate;
    spec.maximumBlockSize = (juce::uint32) juce::jmax (16, ctx.blockSize);
    spec.numChannels = (juce::uint32) juce::jlimit (1, maxChannels, ctx.numChannels);

    preTight.prepare (spec);
    fizz.prepare (spec);
    preTight.setType (juce::dsp::StateVariableTPTFilterType::highpass);
    fizz.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
    preTight.setResonance (0.707f);
    fizz.setResonance (0.707f);

    for (auto& os : oversamplers)
        os.reset();

    for (int factor : { 2, 4, 8 })
    {
        const int index = indexForFactor (factor);
        auto os = std::make_unique<juce::dsp::Oversampling<float>> (
            (size_t) spec.numChannels,
            (size_t) index,
            juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple,
            true,
            true);
        os->initProcessing ((size_t) spec.maximumBlockSize);
        oversamplers[(size_t) index] = std::move (os);
    }

    for (int ch = 0; ch < maxChannels; ++ch)
    {
        postBump[(size_t) ch].reset();
        midFocus[(size_t) ch].reset();
    }

    dcX1.fill (0.0f);
    dcY1.fill (0.0f);
    cachedPreTightHz = -1.0f;
    cachedFizzHz = -1.0f;
    cachedBumpDb = -999.0f;
    cachedType = -1;
    prepared = true;
}

void SaturationModule::reset()
{
    for (auto& os : oversamplers)
        if (os != nullptr)
            os->reset();

    preTight.reset();
    fizz.reset();

    for (auto& f : postBump)
        f.reset();
    for (auto& f : midFocus)
        f.reset();

    dcX1.fill (0.0f);
    dcY1.fill (0.0f);
}

void SaturationModule::setOversamplingFactor (int factor)
{
    requestedFactor = (factor == 2 || factor == 4 || factor == 8) ? factor : 1;
}

int SaturationModule::getLatencySamples() const noexcept
{
    if (! prepared || requestedFactor <= 1)
        return 0;

    const auto& os = oversamplers[(size_t) indexForFactor (requestedFactor)];
    return os != nullptr ? juce::roundToInt (os->getLatencyInSamples()) : 0;
}

void SaturationModule::updateFilters (const SatParams& params)
{
    const double sr = ctx.sampleRate > 0.0 ? ctx.sampleRate : 48000.0;
    const double nyquist = sr * 0.45;

    const float pre = (float) juce::jlimit (20.0, nyquist, (double) params.preTightHz);
    if (std::abs (pre - cachedPreTightHz) > 0.01f)
    {
        preTight.setCutoffFrequency (pre);
        cachedPreTightHz = pre;
    }

    float fizzHz = params.fizzHz;
    if (params.type == 1) fizzHz *= 0.95f;   // Drum: slightly smoother top.
    if (params.type == 2) fizzHz *= 0.75f;   // Tape: softer, darker top.
    fizzHz = (float) juce::jlimit (3000.0, juce::jmin (16000.0, nyquist), (double) fizzHz);
    if (std::abs (fizzHz - cachedFizzHz) > 0.01f)
    {
        fizz.setCutoffFrequency (fizzHz);
        cachedFizzHz = fizzHz;
    }

    float bumpDb = params.postBumpDb;
    if (params.type == 2)
        bumpDb += 3.5f;          // Tape head bump.
    else if (params.type == 1)
        bumpDb += 0.5f;          // A little extra weight for Drum.
    bumpDb = juce::jlimit (0.0f, 15.0f, bumpDb);

    if (params.type != cachedType || std::abs (bumpDb - cachedBumpDb) > 0.001f)
    {
        const float bumpGain = juce::Decibels::decibelsToGain (bumpDb);
        const auto bumpCoeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter (
            sr, 75.0, 1.0, bumpGain);

        const float midGain = params.type == 1
                                ? juce::Decibels::decibelsToGain (2.5f)
                                : 1.0f;
        const auto midCoeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter (
            sr, 900.0, 0.8, midGain);

        for (int ch = 0; ch < maxChannels; ++ch)
        {
            postBump[(size_t) ch].coefficients = bumpCoeffs;
            midFocus[(size_t) ch].coefficients = midCoeffs;
        }

        cachedType = params.type;
        cachedBumpDb = bumpDb;
    }
}

void SaturationModule::processShaper (juce::dsp::AudioBlock<float>& block,
                                      const SatParams& params,
                                      double oversampledRate)
{
    const int channels = juce::jmin ((int) block.getNumChannels(), maxChannels);
    const int numSamples = (int) block.getNumSamples();

    const float rec = juce::jlimit (0.0f, 10.0f, params.recLevel);

    float typeDrive = 1.0f;
    float baseBias = 0.18f;

    if (params.type == 1)      { typeDrive = 1.25f; baseBias = 0.38f; }
    else if (params.type == 2) { typeDrive = 1.10f; baseBias = 0.25f; }

    const float driveDb = rec * 1.8f;
    const float drive = std::pow (10.0f, driveDb / 20.0f) * typeDrive;
    const float makeup = 1.0f / juce::jmax (1.0f, drive);

    const float recScale = juce::jlimit (0.0f, 1.0f, rec / 3.0f);
    const float bias = juce::jlimit (0.0f, 0.8f,
                                     (baseBias + 0.12f * juce::jlimit (0.0f, 1.0f, params.asym)) * recScale);
    const float biasOffset = std::tanh (bias);

    dcCoeff = (float) std::exp (-2.0 * juce::MathConstants<double>::pi * 10.0
                                / juce::jmax (1.0, oversampledRate));

    const bool bypassShaper = rec <= 0.001f;

    for (int i = 0; i < numSamples; ++i)
    {
        for (int ch = 0; ch < channels; ++ch)
        {
            float x = block.getSample ((size_t) ch, (size_t) i);
            float y = x;

            if (! bypassShaper)
            {
                const float shaped = std::tanh (x * drive + bias) - biasOffset;
                y = shaped * makeup;
            }

            // DC blocker at ~10 Hz removes the bias/even-harmonic DC component.
            const float dc = y - dcX1[(size_t) ch] + dcCoeff * dcY1[(size_t) ch];
            dcX1[(size_t) ch] = y;
            dcY1[(size_t) ch] = dc;
            block.setSample ((size_t) ch, (size_t) i, dc);
        }
    }
}

void SaturationModule::processPostFilters (juce::dsp::AudioBlock<float>& block)
{
    const int channels = juce::jmin ((int) block.getNumChannels(), maxChannels);
    const int numSamples = (int) block.getNumSamples();

    for (int i = 0; i < numSamples; ++i)
    {
        for (int ch = 0; ch < channels; ++ch)
        {
            float x = block.getSample ((size_t) ch, (size_t) i);
            x = postBump[(size_t) ch].processSample (x);
            x = midFocus[(size_t) ch].processSample (x);
            block.setSample ((size_t) ch, (size_t) i, x);
        }
    }

    juce::dsp::ProcessContextReplacing<float> context (block);
    fizz.process (context);
}

void SaturationModule::processBaseRate (juce::dsp::AudioBlock<float>& block,
                                        const SatParams& params)
{
    updateFilters (params);

    {
        juce::dsp::ProcessContextReplacing<float> context (block);
        preTight.process (context);
    }

    if (requestedFactor <= 1)
    {
        processShaper (block, params, ctx.sampleRate);
        processPostFilters (block);
        return;
    }

    const int index = indexForFactor (requestedFactor);
    auto& os = oversamplers[(size_t) index];

    if (os == nullptr)
    {
        processShaper (block, params, ctx.sampleRate);
        processPostFilters (block);
        return;
    }

    auto upsampled = os->processSamplesUp (block);
    processShaper (upsampled, params, ctx.sampleRate * (double) requestedFactor);
    os->processSamplesDown (block);
    processPostFilters (block);
}

void SaturationModule::process (juce::dsp::AudioBlock<float>& block, const SatParams& params)
{
    if (! prepared || block.getNumSamples() == 0 || block.getNumChannels() == 0)
        return;

    // Rec Level 0 is the clean setting: bypass the entire drive tone-shaping
    // stage, including its filters and oversampling latency.
    if (params.recLevel <= 0.001f)
        return;

    processBaseRate (block, params);
}

} // namespace volante
