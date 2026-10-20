#include "dsp/SpaceModule.h"

#include <algorithm>
#include <cmath>

namespace volante
{
namespace
{
// Warm Cloud all-pass diffusion times (ms).
constexpr double warmAllPassMs[4] = { 29.7, 37.1, 41.1, 43.7 };
constexpr double warmCrossMs[2] = { 71.3, 79.1 };

// Timeline Smear: mutually prime short delays, L/R deliberately different.
constexpr double smearMsL[4] = { 1.7, 3.1, 5.2, 8.5 };
constexpr double smearMsR[4] = { 2.1, 3.7, 6.2, 10.3 };
constexpr float smearG[4] = { 0.62f, -0.45f, 0.58f, -0.52f };

constexpr float warmDampHz = 3500.0f;
constexpr float warmModHz = 0.31f;
constexpr double smearModHzL = 0.23;
constexpr double smearModHzR = 0.37;
constexpr double smearModDepthMs = 0.15;

int nextPowerOfTwo (int v)
{
    int p = 1;
    while (p < v)
        p <<= 1;
    return p;
}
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

    subRingSize = nextPowerOfTwo ((int) std::ceil (ctx.sampleRate * 0.25));
    subRing.setSize (maxChannels, subRingSize, false, true, false);
    subRing.clear();
    subWrite = 0;
    subPhase0 = 0.0;
    subPhase1 = 0.5;
    subGrainSamples = (float) juce::jlimit (0.060 * ctx.sampleRate,
                                            0.090 * ctx.sampleRate,
                                            0.072 * ctx.sampleRate);

    const auto hpf = juce::dsp::IIR::Coefficients<float>::makeHighPass (ctx.sampleRate, 100.0f, 0.707f);
    const auto lpfIn = juce::dsp::IIR::Coefficients<float>::makeLowPass (ctx.sampleRate, 3500.0f, 0.707f);
    const auto lpfOut = juce::dsp::IIR::Coefficients<float>::makeLowPass (ctx.sampleRate, 2500.0f, 0.707f);
    for (int ch = 0; ch < maxChannels; ++ch)
    {
        subHpf[(size_t) ch].coefficients = hpf;
        subLpfIn[(size_t) ch].coefficients = lpfIn;
        subLpfOut[(size_t) ch].coefficients = lpfOut;
    }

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
    smearPhaseL = 0.0;
    smearPhaseR = 0.0;
    subRing.clear();
    subWrite = 0;
    subPhase0 = 0.0;
    subPhase1 = 0.5;
    subShimmerLevel = 0.0f;
    for (int ch = 0; ch < maxChannels; ++ch)
    {
        subHpf[(size_t) ch].reset();
        subLpfIn[(size_t) ch].reset();
        subLpfOut[(size_t) ch].reset();
    }
}

void SpaceModule::setMode (int mode)
{
    currentMode = juce::jlimit (0, 2, mode);
}

void SpaceModule::process (juce::dsp::AudioBlock<float>& wet,
                           const juce::dsp::AudioBlock<const float>& dry,
                           float amount01, float smear01, float ducking01,
                           juce::AudioBuffer<float>* feedbackInjection)
{
    if (wet.getNumSamples() == 0 || wet.getNumChannels() == 0)
        return;

    amountSmoothed.setTargetValue (juce::jlimit (0.0f, 1.0f, amount01));
    smearSmoothed.setTargetValue (juce::jlimit (0.0f, 1.0f, smear01));
    duckingSmoothed.setTargetValue (juce::jlimit (0.0f, 1.0f, ducking01));

    const int mode = juce::jlimit (0, 2, currentMode);
    if (mode == 1)
        processSmear (wet, dry, amountSmoothed.getTargetValue(),
                      smearSmoothed.getTargetValue(), duckingSmoothed.getTargetValue());
    else if (mode == 2)
        processSubShimmer (wet, dry, amountSmoothed.getTargetValue(),
                           smearSmoothed.getTargetValue(), duckingSmoothed.getTargetValue(),
                           feedbackInjection);
    else
        processWarmCloud (wet, dry, amountSmoothed.getTargetValue(),
                          smearSmoothed.getTargetValue(), duckingSmoothed.getTargetValue());
}

void SpaceModule::processWarmCloud (juce::dsp::AudioBlock<float>& wet,
                                    const juce::dsp::AudioBlock<const float>& dry,
                                    float amountTarget, float smearTarget, float duckingTarget)
{
    const int numSamples = (int) wet.getNumSamples();
    const int wetChannels = (int) wet.getNumChannels();
    const double sr = ctx.sampleRate > 0.0 ? ctx.sampleRate : 48000.0;

    dampCoeff = (float) (1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi
                                        * (double) warmDampHz / sr));
    const double modInc = (double) warmModHz / sr;
    const double modDepth = 0.0005 * sr;
    const int maxCross = crossDelay.getMaximumDelayInSamples() - 4;
    const int maxAllPass = allPasses[0].getMaximumDelayInSamples() - 4;

    for (int i = 0; i < numSamples; ++i)
    {
        const float amount = amountSmoothed.getNextValue();
        const float ducking = duckingSmoothed.getNextValue();
        const float smear = smearSmoothed.getNextValue();

        const float g = 0.54f + 0.12f * smear;
        const float crossG = 0.78f + 0.06f * smear;

        float xL = wet.getSample (0, (size_t) i);
        float xR = wetChannels > 1 ? wet.getSample (1, (size_t) i) : xL;

        for (int ap = 0; ap < numAllPasses; ++ap)
        {
            const double base = warmAllPassMs[ap] * sr / 1000.0;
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

        const double crossBaseL = warmCrossMs[0] * sr / 1000.0;
        const double crossBaseR = warmCrossMs[1] * sr / 1000.0;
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

void SpaceModule::processSmear (juce::dsp::AudioBlock<float>& wet,
                                const juce::dsp::AudioBlock<const float>& dry,
                                float amountTarget, float smearTarget, float duckingTarget)
{
    juce::ignoreUnused (duckingTarget);
    const int numSamples = (int) wet.getNumSamples();
    const int wetChannels = (int) wet.getNumChannels();
    const double sr = ctx.sampleRate > 0.0 ? ctx.sampleRate : 48000.0;
    const double lfoIncL = smearModHzL / sr;
    const double lfoIncR = smearModHzR / sr;
    const double depthSamples = smearModDepthMs * 0.001 * sr;

    for (int i = 0; i < numSamples; ++i)
    {
        const float amount = amountSmoothed.getNextValue();
        const float ducking = duckingSmoothed.getNextValue();
        const float smear = smearSmoothed.getNextValue();
        const float dryL = dry.getNumChannels() > 0 ? dry.getSample (0, (size_t) i) : 0.0f;
        const float dryR = dry.getNumChannels() > 1 ? dry.getSample (1, (size_t) i) : dryL;
        const float envTarget = juce::jmax (std::abs (dryL), std::abs (dryR));
        const float envCoeff = envTarget > envelope ? attackCoeff : releaseCoeff;
        envelope += envCoeff * (envTarget - envelope);

        float xL = wet.getSample (0, (size_t) i);
        float xR = wetChannels > 1 ? wet.getSample (1, (size_t) i) : xL;
        const float inL = xL;
        const float inR = xR;

        const float lfoL = (float) std::sin (2.0 * juce::MathConstants<double>::pi * smearPhaseL);
        const float lfoR = (float) std::sin (2.0 * juce::MathConstants<double>::pi * smearPhaseR);
        smearPhaseL += lfoIncL;
        smearPhaseR += lfoIncR;
        if (smearPhaseL >= 1.0) smearPhaseL -= 1.0;
        if (smearPhaseR >= 1.0) smearPhaseR -= 1.0;

        for (int ap = 0; ap < numAllPasses; ++ap)
        {
            const double baseL = smearMsL[ap] * 0.001 * sr;
            const double baseR = smearMsR[ap] * 0.001 * sr;
            const float dL = (float) (baseL + lfoL * depthSamples);
            const float dR = (float) (baseR + lfoR * depthSamples);

            const float delayedL = allPasses[(size_t) ap].popSample (0, dL, true);
            const float delayedR = allPasses[(size_t) ap].popSample (1, dR, true);

            const float g = smearG[ap] * (0.58f + 0.42f * smear);
            const float yL = delayedL - g * xL;
            const float yR = delayedR - g * xR;

            allPasses[(size_t) ap].pushSample (0, xL + g * yL);
            allPasses[(size_t) ap].pushSample (1, xR + g * yR);

            xL = yL;
            xR = yR;
        }

        const float duckGain = 1.0f - ducking * 0.85f
                             * juce::jlimit (0.0f, 1.0f, envelope * 3.0f);
        const float diffusion = amount * (0.35f + 0.65f * smear);
        float outL = (inL + diffusion * (xL - inL)) * duckGain;
        float outR = (inR + diffusion * (xR - inR)) * duckGain;

        wet.setSample (0, (size_t) i, outL);
        if (wetChannels > 1)
            wet.setSample (1, (size_t) i, outR);
    }
}

float SpaceModule::hermite (float xm1, float x0, float xp1, float xp2, float frac) noexcept
{
    const float c0 = x0;
    const float c1 = 0.5f * (xp1 - xm1);
    const float c2 = xm1 - 2.5f * x0 + 2.0f * xp1 - 0.5f * xp2;
    const float c3 = 0.5f * (xp2 - xm1) + 1.5f * (x0 - xp1);
    return ((c3 * frac + c2) * frac + c1) * frac + c0;
}

float SpaceModule::readSubHead (int channel, int head, float delaySamples) const noexcept
{
    const int ch = juce::jlimit (0, 1, channel);
    const int maxDelay = subRingSize - 4;
    const float d = juce::jlimit (2.0f, (float) maxDelay, delaySamples);
    const int intDelay = (int) std::floor (d);
    const float frac = d - (float) intDelay;
    auto at = [this, ch] (int offset)
    {
        int index = (subWrite - offset) & (subRingSize - 1);
        return subRing.getSample (ch, index);
    };
    juce::ignoreUnused (head);
    return hermite (at (intDelay + 1), at (intDelay), at (intDelay - 1), at (intDelay - 2), frac);
}

void SpaceModule::processSubShimmer (juce::dsp::AudioBlock<float>& wet,
                                     const juce::dsp::AudioBlock<const float>& dry,
                                     float amountTarget, float smearTarget, float duckingTarget,
                                     juce::AudioBuffer<float>* feedbackInjection)
{
    juce::ignoreUnused (smearTarget);
    const int numSamples = (int) wet.getNumSamples();
    const int wetChannels = (int) wet.getNumChannels();
    const double sr = ctx.sampleRate > 0.0 ? ctx.sampleRate : 48000.0;
    const float phaseInc = (float) (0.5 / (double) subGrainSamples); // ratio 0.5
    float blockPeak = 0.0f;

    if (feedbackInjection != nullptr)
        feedbackInjection->clear (0, juce::jmin (numSamples, feedbackInjection->getNumSamples()));

    for (int i = 0; i < numSamples; ++i)
    {
        const float amount = amountSmoothed.getNextValue();
        const float ducking = duckingSmoothed.getNextValue();
        const float dryL = dry.getNumChannels() > 0 ? dry.getSample (0, (size_t) i) : 0.0f;
        const float dryR = dry.getNumChannels() > 1 ? dry.getSample (1, (size_t) i) : dryL;
        const float envTarget = juce::jmax (std::abs (dryL), std::abs (dryR));
        const float envCoeff = envTarget > envelope ? attackCoeff : releaseCoeff;
        envelope += envCoeff * (envTarget - envelope);

        float inL = wet.getSample (0, (size_t) i);
        float inR = wetChannels > 1 ? wet.getSample (1, (size_t) i) : inL;

        // Dark input band: HPF 100 Hz, LPF 3.5 kHz.
        inL = subLpfIn[0].processSample (subHpf[0].processSample (inL));
        inR = subLpfIn[1].processSample (subHpf[1].processSample (inR));

        subRing.setSample (0, subWrite, inL);
        subRing.setSample (1, subWrite, inR);

        const float w0 = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) subPhase0);
        const float w1 = 1.0f - w0;

        const float d0 = 2.0f + (float) subPhase0 * subGrainSamples;
        const float d1 = 2.0f + (float) subPhase1 * subGrainSamples;
        float subL = w0 * readSubHead (0, 0, d0) + w1 * readSubHead (0, 1, d1);
        float subR = w0 * readSubHead (1, 0, d0) + w1 * readSubHead (1, 1, d1);

        subL = subLpfOut[0].processSample (subL);
        subR = subLpfOut[1].processSample (subR);

        subPhase0 += phaseInc;
        subPhase1 += phaseInc;
        if (subPhase0 >= 1.0) subPhase0 -= 1.0;
        if (subPhase1 >= 1.0) subPhase1 -= 1.0;

        const float duckGain = 1.0f - ducking * 0.85f
                             * juce::jlimit (0.0f, 1.0f, envelope * 3.0f);
        const float subMix = amount * 0.95f * duckGain;
        float outL = inL * (1.0f - 0.55f * amount) + subL * subMix;
        float outR = inR * (1.0f - 0.55f * amount) + subR * subMix;

        wet.setSample (0, (size_t) i, outL);
        if (wetChannels > 1)
            wet.setSample (1, (size_t) i, outR);

        blockPeak = juce::jmax (blockPeak, std::abs (subL), std::abs (subR));

        if (feedbackInjection != nullptr && i < feedbackInjection->getNumSamples())
        {
            feedbackInjection->setSample (0, i, subL * amount * subFeedbackAmount);
            if (feedbackInjection->getNumChannels() > 1)
                feedbackInjection->setSample (1, i, subR * amount * subFeedbackAmount);
        }

        subWrite = (subWrite + 1) & (subRingSize - 1);
    }

    subShimmerLevel = blockPeak;
}

} // namespace volante
