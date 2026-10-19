#include "dsp/MultiHeadDelayLine.h"

#include <algorithm>
#include <cmath>

namespace volante
{
namespace
{
int nextPowerOfTwoAtLeast (juce::int64 value) noexcept
{
    int p = 1;
    while ((juce::int64) p < value)
        p <<= 1;
    return p;
}
} // namespace

void MultiHeadDelayLine::prepare (const ProcessContext& context, double maxDelayMs)
{
    ctx = context;
    juce::ignoreUnused (maxDelayMs);

    const double sr = ctx.sampleRate > 0.0 ? ctx.sampleRate : 48000.0;
    ringSize = nextPowerOfTwoAtLeast ((juce::int64) std::ceil (sr * 5.0));
    ringMask = ringSize - 1;

    ring.setSize (juce::jmax (1, ctx.numChannels), ringSize, false, true, false);
    ring.clear();

    writePos = 0;
    smoothingCoeff = 1.0 - std::exp (-1.0 / (0.070 * sr));

    modulation.prepare (sr);
    matrix.setSpacing (0.0f);
    matrix.setSpeed (1);
    updateBaseTargets();

    smoothedBaseSamples = baseTargetSamples;
    previousBaseTargetSamples = baseTargetSamples;
    snapPending = true;
}

void MultiHeadDelayLine::reset()
{
    ring.clear();
    writePos = 0;
    modulation.reset();
    smoothedBaseSamples = baseTargetSamples;
    previousBaseTargetSamples = baseTargetSamples;
    snapPending = true;
}

void MultiHeadDelayLine::setTimeMs (double ms)
{
    timeMs = juce::jlimit (1.0, 5000.0, ms);
    updateBaseTargets();
}

void MultiHeadDelayLine::setSpacing (float spacing01)
{
    matrix.setSpacing (spacing01);
    updateBaseTargets();
}

void MultiHeadDelayLine::setSpeed (int speed)
{
    matrix.setSpeed (speed);
    updateBaseTargets();
}

void MultiHeadDelayLine::setHeadOffsets (const std::array<float, 4>& offsetsMs)
{
    for (int h = 0; h < 4; ++h)
        headOffsetsMs[(size_t) h] = juce::jlimit (-100.0f, 100.0f, offsetsMs[(size_t) h]);
    updateBaseTargets();
}

void MultiHeadDelayLine::setMechanism (float mech, float wowDepth, float wowRate,
                                       float flutterDepth, float crinkle)
{
    modulation.setParameters (mech, wowDepth, wowRate, flutterDepth, crinkle);
}

void MultiHeadDelayLine::updateBaseTargets() noexcept
{
    if (ringSize <= 0)
        return;

    const double sr = ctx.sampleRate > 0.0 ? ctx.sampleRate : 48000.0;
    const auto& ratios = matrix.getRatios();
    const double speedScale = (double) matrix.getSpeedScale();
    const double maxSamples = (double) ringSize - 8.0;

    for (int h = 0; h < 4; ++h)
    {
        const double ms = timeMs * (double) ratios[(size_t) h] * speedScale
                        + (double) headOffsetsMs[(size_t) h];
        const double samples = ms * sr / 1000.0;
        baseTargetSamples[(size_t) h] = (float) juce::jlimit (4.0, maxSamples, samples);
    }
}

std::array<float, 4> MultiHeadDelayLine::lagrangeCoefficients (float frac) noexcept
{
    const float f = juce::jlimit (0.0f, 1.0f, frac);

    // 3rd-order Lagrange through the points at t = -1, 0, 1, 2, evaluated at
    // t = -f. The tap reads x[n-K-1], x[n-K], x[n-K+1], x[n-K+2], so the
    // result is x[n-K-f] (the wanted fractional delay).
    // frac = 0 -> { 0, 1, 0, 0 } exactly; frac -> 1 -> { 1, 0, 0, 0 }.
    return
    {
         f * (f + 1.0f) * (f + 2.0f) / 6.0f,
         (1.0f - f) * (f + 1.0f) * (f + 2.0f) / 2.0f,
        -f * (1.0f - f) * (f + 2.0f) / 2.0f,
         f * (1.0f - f) * (f + 1.0f) / 6.0f
    };
}

float MultiHeadDelayLine::readSample (int channel, juce::int64 offset) const noexcept
{
    if (ringSize <= 0 || ring.getNumChannels() <= 0)
        return 0.0f;

    const int ch = juce::jlimit (0, ring.getNumChannels() - 1, channel);
    const juce::int64 index = (writePos - offset) & (juce::int64) ringMask;
    return ring.getSample (ch, (int) index);
}

void MultiHeadDelayLine::process (const juce::dsp::AudioBlock<const float>& input,
                                  juce::AudioBuffer<float>& wet,
                                  const std::array<HeadTap, 4>& taps,
                                  float feedbackAmount)
{
    const int numSamples = juce::jmin ((int) input.getNumSamples(), wet.getNumSamples());

    if (numSamples <= 0 || wet.getNumChannels() <= 0)
        return;

    wet.clear (0, numSamples);

    if (ringSize <= 0 || ring.getNumChannels() <= 0)
        return;

    const int inputChannels = (int) input.getNumChannels();
    const int ringChannels = juce::jmin (2, ring.getNumChannels());
    const int wetChannels = wet.getNumChannels();

    if (snapPending)
    {
        smoothedBaseSamples = baseTargetSamples;
        previousBaseTargetSamples = baseTargetSamples;
        snapPending = false;
    }

    const float invNumSamples = 1.0f / (float) juce::jmax (1, numSamples);
    const float fbAmount = juce::jlimit (0.0f, 1.25f, feedbackAmount);

    for (int i = 0; i < numSamples; ++i)
    {
        const auto modSamples = modulation.advance();

        std::array<std::array<float, 2>, 4> headSamples {};

        for (int h = 0; h < 4; ++h)
        {
            const double delay = (double) smoothedBaseSamples[(size_t) h]
                               + (double) modSamples[(size_t) h];
            const double clamped = juce::jlimit (2.0, (double) ringSize - 4.0, delay);
            const juce::int64 integerDelay = (juce::int64) std::floor (clamped);
            const float frac = (float) (clamped - (double) integerDelay);
            const auto c = lagrangeCoefficients (frac);

            for (int ch = 0; ch < ringChannels; ++ch)
            {
                const int dst = juce::jmin (ch, 1);

                // read(ch, offset) = x[n - offset]
                const float xm1 = readSample (ch, integerDelay + 1);
                const float x0  = readSample (ch, integerDelay);
                const float xp1 = readSample (ch, integerDelay - 1);
                const float xp2 = readSample (ch, integerDelay - 2);

                headSamples[(size_t) h][(size_t) dst] =
                    c[0] * xm1 + c[1] * x0 + c[2] * xp1 + c[3] * xp2;
            }

            const auto& tap = taps[(size_t) h];
            const float gain = tap.playbackEnabled
                                 ? tap.playGain * juce::Decibels::decibelsToGain (tap.gainDb)
                                 : 0.0f;
            const auto pan = HeadMatrix::constantPowerPan (tap.pan);

            for (int outCh = 0; outCh < wetChannels; ++outCh)
            {
                float source = headSamples[(size_t) h][0];
                if (ringChannels > 1)
                {
                    source = wetChannels == 1
                               ? 0.5f * (headSamples[(size_t) h][0] + headSamples[(size_t) h][1])
                               : headSamples[(size_t) h][(size_t) juce::jmin (outCh, 1)];
                }

                const float panGain = wetChannels == 1 ? 1.0f : pan[(size_t) juce::jmin (outCh, 1)];
                wet.addSample (outCh, i, source * gain * panGain);
            }
        }

        std::array<float, 2> feedback {};
        for (int h = 0; h < 4; ++h)
        {
            const auto& tap = taps[(size_t) h];
            if (! tap.feedbackEnabled)
                continue;

            const float gain = juce::Decibels::decibelsToGain (tap.gainDb);
            for (int ch = 0; ch < ringChannels; ++ch)
                feedback[(size_t) juce::jmin (ch, 1)] += headSamples[(size_t) h][(size_t) juce::jmin (ch, 1)] * gain;
        }

        for (int ch = 0; ch < ringChannels; ++ch)
        {
            const int srcCh = inputChannels == 1 ? 0 : juce::jmin (ch, inputChannels - 1);
            float fb = feedback[(size_t) juce::jmin (ch, 1)] * fbAmount;

            // Above 95 % the loop may self-oscillate. A soft limiter keeps the
            // oscillation warm and bounded instead of exploding numerically.
            if (fbAmount > 0.95f)
                fb = std::tanh (fb);
            else
                fb = juce::jlimit (-8.0f, 8.0f, fb);

            const float in = input.getSample ((size_t) srcCh, (size_t) i);
            ring.setSample (ch, (int) (writePos & (juce::int64) ringMask), in + fb);
        }

        ++writePos;

        // Ramp the parameter target across the block before the one-pole
        // smoother. This removes the block-rate staircase sidebands that a
        // constant-per-block target would otherwise imprint on a time sweep.
        const float progress = (float) (i + 1) * invNumSamples;
        for (int h = 0; h < 4; ++h)
        {
            const float target = previousBaseTargetSamples[(size_t) h]
                + (baseTargetSamples[(size_t) h] - previousBaseTargetSamples[(size_t) h]) * progress;
            smoothedBaseSamples[(size_t) h] += (float) smoothingCoeff
                * (target - smoothedBaseSamples[(size_t) h]);
        }
    }

    previousBaseTargetSamples = baseTargetSamples;
}

} // namespace volante
