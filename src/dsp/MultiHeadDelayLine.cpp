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
    hfState.fill ({});
    azimuthState.fill (0.0f);
    for (auto& peak : headPeaks)
        peak.store (0.0f, std::memory_order_relaxed);
    spliceVisual.store (0.0f, std::memory_order_relaxed);
}

void MultiHeadDelayLine::setTimeMs (double ms)
{
    timeMs = juce::jlimit (1.0, 5000.0, ms);
    updateBaseTargets();
    modulation.setTransport ((float) timeMs, matrix.getSpeed());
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
    modulation.setTransport ((float) timeMs, matrix.getSpeed());
}

void MultiHeadDelayLine::setAzimuth (float azimuth01)
{
    azimuth = juce::jlimit (0.0f, 1.0f, azimuth01);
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
    modulation.setTransport ((float) timeMs, matrix.getSpeed());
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

float MultiHeadDelayLine::readSampleAt (int channel, juce::int64 base, juce::int64 offset) const noexcept
{
    if (ringSize <= 0 || ring.getNumChannels() <= 0)
        return 0.0f;

    const int ch = juce::jlimit (0, ring.getNumChannels() - 1, channel);
    const juce::int64 index = (base - offset) & (juce::int64) ringMask;
    return ring.getSample (ch, (int) index);
}

void MultiHeadDelayLine::readHeadsBlock (juce::AudioBuffer<float>& wetPanned,
                                         juce::AudioBuffer<float>& feedbackPrePan,
                                         const std::array<HeadTap, 4>& taps)
{
    const int numSamples = juce::jmin (wetPanned.getNumSamples(), feedbackPrePan.getNumSamples());

    if (numSamples <= 0 || wetPanned.getNumChannels() <= 0 || feedbackPrePan.getNumChannels() <= 0)
        return;

    wetPanned.clear (0, numSamples);
    feedbackPrePan.clear (0, numSamples);

    if (ringSize <= 0 || ring.getNumChannels() <= 0)
        return;

    const int ringChannels = juce::jmin (2, ring.getNumChannels());
    const int wetChannels = wetPanned.getNumChannels();
    const int fbChannels = feedbackPrePan.getNumChannels();

    const double sr = ctx.sampleRate > 0.0 ? ctx.sampleRate : 48000.0;
    const float azSamples = azimuth * 45.0e-6f * (float) sr; // 0..45 us
    const float azToneHz = 16000.0f - 9000.0f * azimuth;
    azimuthCoeff = (float) (1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi
                                            * (double) azToneHz / sr));
    const float dropoutToneHz = modulation.getDropoutToneHz();
    dropoutCoeff = (float) (1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi
                                            * (double) dropoutToneHz / sr));
    const bool dropoutActive = modulation.getDropoutGain() < 0.9995f;

    std::array<float, 4> blockPeaks {};

    if (snapPending)
    {
        smoothedBaseSamples = baseTargetSamples;
        previousBaseTargetSamples = baseTargetSamples;
        snapPending = false;
    }

    const float invNumSamples = 1.0f / (float) juce::jmax (1, numSamples);

    for (int i = 0; i < numSamples; ++i)
    {
        const auto modSamples = modulation.advance();
        const float amplitudeModulation = modulation.getAmplitudeModulation();
        const float spliceChirp = modulation.getSpliceVisual() * 0.0006f * (float) sr;
        const juce::int64 base = writePos + (juce::int64) i;
        std::array<std::array<float, 2>, 4> headSamples {};

        for (int h = 0; h < 4; ++h)
        {
            const double delay = (double) smoothedBaseSamples[(size_t) h]
                               + (double) modSamples[(size_t) h]
                               + (double) spliceChirp;

            for (int ch = 0; ch < ringChannels; ++ch)
            {
                const int dst = juce::jmin (ch, 1);
                const double chDelay = juce::jlimit (2.0, (double) ringSize - 4.0,
                                                     delay + (ch == 1 ? (double) azSamples : 0.0));
                const juce::int64 integerDelay = (juce::int64) std::floor (chDelay);
                const float frac = (float) (chDelay - (double) integerDelay);
                const auto c = lagrangeCoefficients (frac);

                // readAt(base, offset) = x[base - offset]
                const float xm1 = readSampleAt (ch, base, integerDelay + 1);
                const float x0  = readSampleAt (ch, base, integerDelay);
                const float xp1 = readSampleAt (ch, base, integerDelay - 1);
                const float xp2 = readSampleAt (ch, base, integerDelay - 2);

                float sample = c[0] * xm1 + c[1] * x0 + c[2] * xp1 + c[3] * xp2;

                // Azimuth: the right channel loses highs as the head tilts.
                if (ch == 1 && azimuth > 0.001f)
                {
                    azimuthState[0] += azimuthCoeff * (sample - azimuthState[0]);
                    sample = azimuthState[0];
                }

                // Random dropout: high frequencies vanish before the level dip.
                if (dropoutActive)
                {
                    hfState[(size_t) h][(size_t) dst] += dropoutCoeff
                        * (sample - hfState[(size_t) h][(size_t) dst]);
                    sample = hfState[(size_t) h][(size_t) dst];
                }

                headSamples[(size_t) h][(size_t) dst] = sample;
                blockPeaks[(size_t) h] = juce::jmax (blockPeaks[(size_t) h], std::abs (sample));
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
                wetPanned.addSample (outCh, i, source * gain * panGain * amplitudeModulation);
            }

            if (tap.feedbackEnabled)
            {
                const float fbGain = juce::Decibels::decibelsToGain (tap.gainDb);
                for (int outCh = 0; outCh < fbChannels; ++outCh)
                {
                    const int srcCh = ringChannels == 1 ? 0 : juce::jmin (outCh, 1);
                    feedbackPrePan.addSample (outCh, i,
                        headSamples[(size_t) h][(size_t) srcCh] * fbGain * amplitudeModulation);
                }
            }
        }

        // Ramp the parameter target across the block before the one-pole
        // smoother. This removes block-rate staircase sidebands on a sweep.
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

    for (int h = 0; h < 4; ++h)
        headPeaks[(size_t) h].store (blockPeaks[(size_t) h], std::memory_order_relaxed);
    spliceVisual.store (modulation.getSpliceVisual(), std::memory_order_relaxed);
}

void MultiHeadDelayLine::writeBlock (const juce::dsp::AudioBlock<const float>& record)
{
    if (ringSize <= 0 || ring.getNumChannels() <= 0)
        return;

    const int numSamples = (int) record.getNumSamples();
    const int recordChannels = (int) record.getNumChannels();

    if (numSamples <= 0 || recordChannels <= 0)
        return;

    for (int i = 0; i < numSamples; ++i)
    {
        for (int ch = 0; ch < ring.getNumChannels(); ++ch)
        {
            const int srcCh = recordChannels == 1 ? 0 : juce::jmin (ch, recordChannels - 1);
            const juce::int64 index = (writePos + (juce::int64) i) & (juce::int64) ringMask;
            ring.setSample (ch, (int) index, record.getSample ((size_t) srcCh, (size_t) i));
        }
    }

    writePos += numSamples;
}

} // namespace volante
