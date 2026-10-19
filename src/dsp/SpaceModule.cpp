#include "dsp/SpaceModule.h"

#include <algorithm>
#include <cmath>

namespace volante
{
namespace
{
// All-pass diffusion times (ms). Different L/R offsets are added per channel.
constexpr double allPassMs[3][4] =
{
    { 29.7, 37.1, 41.1, 43.7 },   // Warm Cloud
    { 33.1, 41.3, 45.7, 49.9 },   // Timeline Smear
    { 27.3, 31.1, 39.7, 47.3 }    // Dark Sub-Shimmer
};

constexpr double crossMs[3][2] =
{
    { 71.3, 79.1 },
    { 83.7, 89.3 },
    { 63.1, 71.7 }
};

constexpr float dampHz[3] = { 3500.0f, 4500.0f, 2500.0f };
constexpr float modHz[3]  = { 0.31f, 0.23f, 0.37f };
} // namespace

void SpaceModule::prepare (const ProcessContext& context)
{
    ctx = context;

    juce::dsp::ProcessSpec spec;
    spec.sampleRate = ctx.sampleRate;
    spec.maximumBlockSize = (juce::uint32) juce::jmax (16, ctx.blockSize);
    spec.numChannels = (juce::uint32) juce::jlimit (1, maxChannels, ctx.numChannels);

    const int maxAllPass = (int) std::ceil (ctx.sampleRate * 0.08);
    const int maxCross = (int) std::ceil (ctx.sampleRate * 0.20);

    for (auto& ap : allPasses)
    {
        ap.setMaximumDelayInSamples (maxAllPass);
        ap.prepare (spec);
    }

    crossDelay.setMaximumDelayInSamples (maxCross);
    crossDelay.prepare (spec);

    attackCoeff = (float) (1.0 - std::exp (-1.0 / (0.010 * ctx.sampleRate)));
    releaseCoeff = (float) (1.0 - std::exp (-1.0 / (0.200 * ctx.sampleRate)));

    amountSmoothed.reset (ctx.sampleRate, 0.02);
    smearSmoothed.reset (ctx.sampleRate, 0.05);
    duckingSmoothed.reset (ctx.sampleRate, 0.05);
    amountSmoothed.setCurrentAndTargetValue (0.0f);
    smearSmoothed.setCurrentAndTargetValue (0.0f);
    duckingSmoothed.setCurrentAndTargetValue (0.0f);

    reset();
}

void SpaceModule::reset()
{
    for (auto& ap : allPasses)
        ap.reset();
    crossDelay.reset();

    dampState.fill (0.0f);
    envelope = 0.0f;
    modPhase = 0.0;
}

void SpaceModule::setMode (int mode)
{
    currentMode = juce::jlimit (0, 2, mode);
}

void SpaceModule::process (juce::dsp::AudioBlock<float>& wet,
                           const juce::dsp::AudioBlock<const float>& dry,
                           float amount01, float smear01, float ducking01)
{
    const int numSamples = (int) wet.getNumSamples();
    const int wetChannels = (int) wet.getNumChannels();

    if (numSamples <= 0 || wetChannels <= 0)
        return;

    amountSmoothed.setTargetValue (juce::jlimit (0.0f, 1.0f, amount01));
    smearSmoothed.setTargetValue (juce::jlimit (0.0f, 1.0f, smear01));
    duckingSmoothed.setTargetValue (juce::jlimit (0.0f, 1.0f, ducking01));

    const double sr = ctx.sampleRate > 0.0 ? ctx.sampleRate : 48000.0;
    const int mode = juce::jlimit (0, 2, currentMode);

    dampCoeff = (float) (1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi
                                        * (double) dampHz[mode] / sr));
    const double modInc = (double) modHz[mode] / sr;
    const double modDepth = 0.0005 * sr; // +-0.5 ms
    const int maxCross = crossDelay.getMaximumDelayInSamples() - 4;
    const int maxAllPass = allPasses[0].getMaximumDelayInSamples() - 4;

    for (int i = 0; i < numSamples; ++i)
    {
        const float amount = amountSmoothed.getNextValue();
        const float smear = smearSmoothed.getNextValue();
        const float ducking = duckingSmoothed.getNextValue();

        const float g = juce::jlimit (0.30f, 0.78f,
                                      0.58f + 0.12f * smear + (mode == 1 ? 0.03f : 0.0f));
        const float crossG = juce::jlimit (0.30f, 0.92f,
                                           0.82f + 0.05f * smear + (mode == 1 ? 0.03f : 0.0f));

        float xL = wet.getSample (0, (size_t) i);
        float xR = wetChannels > 1 ? wet.getSample (1, (size_t) i) : xL;

        for (int ap = 0; ap < numAllPasses; ++ap)
        {
            const double base = allPassMs[mode][ap] * sr / 1000.0;
            const float dL = (float) juce::jlimit (4.0, (double) maxAllPass, base);
            const float dR = (float) juce::jlimit (4.0, (double) maxAllPass, base + 5.0);

            const float delayedL = allPasses[(size_t) ap].popSample (0, dL, true);
            const float delayedR = allPasses[(size_t) ap].popSample (1, dR, true);

            const float yL = delayedL - g * xL;
            const float yR = delayedR - g * xR;

            allPasses[(size_t) ap].pushSample (0, xL + g * yL);
            allPasses[(size_t) ap].pushSample (1, xR + g * yR);

            xL = yL;
            xR = yR;
        }

        modPhase += modInc;
        if (modPhase >= 1.0)
            modPhase -= 1.0;

        const float modL = (float) (std::sin (2.0 * juce::MathConstants<double>::pi * modPhase) * modDepth);
        const float modR = (float) (std::sin (2.0 * juce::MathConstants<double>::pi * (modPhase + 0.17)) * modDepth);

        const double crossBaseL = crossMs[mode][0] * sr / 1000.0;
        const double crossBaseR = crossMs[mode][1] * sr / 1000.0;
        const float dCrossL = (float) juce::jlimit (4.0, (double) maxCross, crossBaseL + modL);
        const float dCrossR = (float) juce::jlimit (4.0, (double) maxCross, crossBaseR + modR);

        const float crossL = crossDelay.popSample (0, dCrossL, true);
        const float crossR = crossDelay.popSample (1, dCrossR, true);

        dampState[0] += dampCoeff * (crossL - dampState[0]);
        dampState[1] += dampCoeff * (crossR - dampState[1]);

        const float writeL = xL + dampState[1] * crossG;
        const float writeR = xR + dampState[0] * crossG;
        crossDelay.pushSample (0, writeL);
        crossDelay.pushSample (1, writeR);

        const float tailL = xL * 0.55f + dampState[0] * 0.75f;
        const float tailR = xR * 0.55f + dampState[1] * 0.75f;

        float outL = wet.getSample (0, (size_t) i) + amount * (tailL - wet.getSample (0, (size_t) i));
        float outR = wetChannels > 1
                       ? wet.getSample (1, (size_t) i) + amount * (tailR - wet.getSample (1, (size_t) i))
                       : outL;

        // Ducking: an envelope follower from the untouched dry input.
        const float dryL = dry.getNumChannels() > 0 ? dry.getSample (0, (size_t) i) : 0.0f;
        const float dryR = dry.getNumChannels() > 1 ? dry.getSample (1, (size_t) i) : dryL;
        const float envTarget = juce::jmax (std::abs (dryL), std::abs (dryR));
        const float envCoeff = envTarget > envelope ? attackCoeff : releaseCoeff;
        envelope += envCoeff * (envTarget - envelope);

        const float duckGain = 1.0f - ducking * 0.85f
                             * juce::jlimit (0.0f, 1.0f, envelope * 3.0f);
        outL *= duckGain;
        outR *= duckGain;

        wet.setSample (0, (size_t) i, outL);
        if (wetChannels > 1)
            wet.setSample (1, (size_t) i, outR);
    }
}

} // namespace volante
