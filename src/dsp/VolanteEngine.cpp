#include "dsp/VolanteEngine.h"
#include "dsp/SaturationModule.h"
#include "dsp/MultiHeadDelayLine.h"
#include "dsp/SpaceModule.h"
#include "dsp/TempoSync.h"
#include "dsp/LoopGainCalibration.h"
#include <cmath>

namespace volante
{
namespace
{
constexpr int internalBlockSize = 64;
}

VolanteEngine::VolanteEngine()
    : saturation (std::make_unique<SaturationModule>()),
      delayLine (std::make_unique<MultiHeadDelayLine>()),
      space (std::make_unique<SpaceModule>())
{
}

VolanteEngine::~VolanteEngine() = default;

float VolanteEngine::echoLevelToGain (float echoLevel) noexcept
{
    return juce::Decibels::decibelsToGain (juce::jlimit (-12.0f, 6.0f, echoLevel));
}

float VolanteEngine::getEffectiveTimeMs() const noexcept
{
    if (parameters.tempoSync)
        return (float) tempo::millisecondsForDivision (parameters.syncDivision,
                                                       (double) parameters.hostBpm);

    return parameters.timeMs;
}

float VolanteEngine::getHeadDelayMs (int head) const noexcept
{
    if (head < 0 || head >= 4)
        return 0.0f;

    const auto ratios = HeadMatrix::ratiosForSpacing (parameters.spacing);
    const float speedScale = HeadMatrix::speedScaleFor (parameters.speed);
    return getEffectiveTimeMs() * ratios[(size_t) head] * speedScale
         + parameters.headOffsetMs[(size_t) head];
}

float VolanteEngine::getHeadPeak (int head) const noexcept
{
    return delayLine != nullptr ? delayLine->getHeadPeak (head) : 0.0f;
}

float VolanteEngine::getSpliceVisual() const noexcept
{
    return delayLine != nullptr ? delayLine->getSpliceVisual() : 0.0f;
}

void VolanteEngine::prepare (double sampleRate, int maxBlockSize, int numChannels)
{
    context.sampleRate = sampleRate > 0.0 ? sampleRate : 48000.0;
    context.blockSize = juce::jmax (16, maxBlockSize);
    context.numChannels = juce::jlimit (1, 2, numChannels);

    saturation->prepare (context);
    delayLine->prepare (context, 5000.0);
    loopFilters.prepare (context);
    space->prepare (context);
    energyGuard.prepare (context.sampleRate);

    const int bufferSize = juce::jmax (internalBlockSize, context.blockSize);

    wetBuffer.setSize (context.numChannels, bufferSize, false, true, false);
    feedbackBuffer.setSize (context.numChannels, bufferSize, false, true, false);
    recordBuffer.setSize (context.numChannels, bufferSize, false, true, false);
    delayBuffer.setSize (context.numChannels, bufferSize, false, true, false);
    subFeedbackBuffer.setSize (context.numChannels, bufferSize, false, true, false);
    wetBuffer.clear();
    feedbackBuffer.clear();
    recordBuffer.clear();
    delayBuffer.clear();
    subFeedbackBuffer.clear();

    inputSend.reset (context.sampleRate, 0.02);
    echoGain.reset (context.sampleRate, 0.02);
    mixSmoothed.reset (context.sampleRate, 0.02);
    outputGainSmoothed.reset (context.sampleRate, 0.03);
    repeatsGain.reset (context.sampleRate, 0.02);
    holdRamp.reset (context.sampleRate, 0.40);
    wetMakeupSmoothed.reset (context.sampleRate, 0.03);
    for (auto& pan : panSmoothed)
        pan.reset (context.sampleRate, 0.020);

    inputSend.setCurrentAndTargetValue (parameters.fsOn ? 1.0f : 0.0f);
    echoGain.setCurrentAndTargetValue (echoLevelToGain (parameters.echoLevel));
    mixSmoothed.setCurrentAndTargetValue (juce::jlimit (0.0f, 1.0f, parameters.mixPct / 100.0f));
    outputGainSmoothed.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (parameters.outputDb));
    repeatsGain.setCurrentAndTargetValue (juce::jlimit (0.0f, 1.2f, parameters.repeatsPct / 100.0f));
    holdRamp.setCurrentAndTargetValue (parameters.fsFav ? 1.0f : 0.0f);
    wetMakeupSmoothed.setCurrentAndTargetValue (1.0f);
    for (int h = 0; h < 4; ++h)
        panSmoothed[(size_t) h].setCurrentAndTargetValue (
            parameters.ppongMode > 0
                ? (parameters.ppongMode == 1 ? (h % 2 == 0 ? 0.85f : -0.85f)
                                             : (h % 2 == 0 ? -0.85f : 0.85f))
                : parameters.headPan[(size_t) h]);
    sleeping = false;
    sleepFrames = 0;
    silenceSeconds = 0.0;
    tailPeak = 0.0f;
    warpPhase = 0.0;
    warpEnvelope = 0.0f;
    warpSnapTimer = 0.0;
    warpSnapOffsetMs = 0.0f;
    warpSnapSign = 1.0f;
    warpLastGridIndex = std::numeric_limits<juce::int64>::min();
    warpRandomState = 0x9e3779b9u;

    prepared = true;
}

void VolanteEngine::reset()
{
    if (! prepared)
        return;

    saturation->reset();
    delayLine->reset();
    loopFilters.reset();
    space->reset();
    wetBuffer.clear();
    feedbackBuffer.clear();
    recordBuffer.clear();
    delayBuffer.clear();
    subFeedbackBuffer.clear();

    inputSend.setCurrentAndTargetValue (inputSend.getTargetValue());
    echoGain.setCurrentAndTargetValue (echoGain.getTargetValue());
    mixSmoothed.setCurrentAndTargetValue (mixSmoothed.getTargetValue());
    outputGainSmoothed.setCurrentAndTargetValue (outputGainSmoothed.getTargetValue());
    repeatsGain.setCurrentAndTargetValue (repeatsGain.getTargetValue());
    holdRamp.setCurrentAndTargetValue (holdRamp.getTargetValue());
    wetMakeupSmoothed.setCurrentAndTargetValue (1.0f);
    for (auto& pan : panSmoothed)
        pan.setCurrentAndTargetValue (pan.getTargetValue());
    sleeping = false;
    sleepFrames = 0;
    silenceSeconds = 0.0;
    tailPeak = 0.0f;
    energyGuard.reset();
    warpPhase = 0.0;
    warpEnvelope = 0.0f;
    warpSnapTimer = 0.0;
    warpSnapOffsetMs = 0.0f;
    warpSnapSign = 1.0f;
    warpLastGridIndex = std::numeric_limits<juce::int64>::min();
}

void VolanteEngine::setParameters (const ParameterSnapshot& snapshot)
{
    parameters = snapshot;

    if (! prepared)
        return;

    inputSend.setTargetValue (parameters.fsOn ? 1.0f : 0.0f);
    echoGain.setTargetValue (echoLevelToGain (parameters.echoLevel));
    mixSmoothed.setTargetValue (juce::jlimit (0.0f, 1.0f, parameters.mixPct / 100.0f));
    outputGainSmoothed.setTargetValue (juce::Decibels::decibelsToGain (parameters.outputDb));
    repeatsGain.setTargetValue (juce::jlimit (0.0f, 1.2f, parameters.repeatsPct / 100.0f));
    holdRamp.setTargetValue (parameters.fsFav ? 1.0f : 0.0f);

    saturation->setOversamplingFactor (1 << juce::jlimit (0, 3, parameters.oversample));

    delayLine->setTimeMs ((double) getEffectiveTimeMs());
    delayLine->setSpacing (parameters.spacing);
    delayLine->setSpeed (parameters.speed);
    delayLine->setHeadOffsets (parameters.headOffsetMs);
    delayLine->setMechanism (parameters.mech, parameters.wowDepth, parameters.wowRate,
                             parameters.flutterDepth, parameters.crinkle);
    delayLine->setAzimuth (juce::jlimit (0.0f, 1.0f, parameters.azimuth / 10.0f));

    loopFilters.setParameters (parameters.lowCut, parameters.wear, parameters.speed);
    space->setMode (parameters.spaceMode);
}

void VolanteEngine::process (juce::AudioBuffer<float>& buffer)
{
    const int numChannels = buffer.getNumChannels();
    const int numSamples  = buffer.getNumSamples();

    if (! prepared || numChannels == 0 || numSamples == 0)
        return;

    if (wetBuffer.getNumChannels() < numChannels || wetBuffer.getNumSamples() < numSamples)
    {
        wetBuffer.setSize (numChannels, numSamples, false, true, false);
        feedbackBuffer.setSize (numChannels, numSamples, false, true, false);
        recordBuffer.setSize (numChannels, numSamples, false, true, false);
        delayBuffer.setSize (numChannels, numSamples, false, true, false);
        subFeedbackBuffer.setSize (numChannels, numSamples, false, true, false);
    }

    // ---------------------------------------------------------------- idle gate
    // -110 dBFS is the sleep threshold, -100 dBFS the wake threshold. The block
    // is analysed *before* processing, so the very first transient of a waking
    // block is rendered normally: zero samples of extra latency.
    constexpr float idleLinear = 0.00000316227766f; // -110 dBFS
    constexpr float wakeLinear = 0.00001f;          // -100 dBFS
    const double blockSecondsIn = (double) numSamples / juce::jmax (1.0, context.sampleRate);

    float inputPeakNow = 0.0f;
    for (int ch = 0; ch < numChannels; ++ch)
        inputPeakNow = juce::jmax (inputPeakNow, buffer.getMagnitude (ch, 0, numSamples));

    if (! parameters.fsFav)
    {
        if (sleeping)
        {
            if (inputPeakNow > wakeLinear)
            {
                sleeping = false;
                silenceSeconds = 0.0;
            }
            else
            {
                sleepFrames += numSamples;
                buffer.clear();
                return;
            }
        }

        if (inputPeakNow < idleLinear && tailPeak < idleLinear)
        {
            silenceSeconds += blockSecondsIn;
            if (silenceSeconds >= 2.0)
            {
                sleeping = true;
                tailPeak = 0.0f;
                sleepFrames += numSamples;
                buffer.clear();
                return;
            }
        }
        else
        {
            silenceSeconds = 0.0;
        }
    }
    else
    {
        sleeping = false;
        silenceSeconds = 0.0;
    }

    std::array<HeadTap, 4> taps {};
    static constexpr float playGains[3] = { 0.0f, 0.5f, 1.0f };

    for (int h = 0; h < 4; ++h)
    {
        const int mode = juce::jlimit (0, 2, parameters.headPlayMode[(size_t) h]);
        taps[(size_t) h].ratio = 1.0f;
        taps[(size_t) h].gainDb = parameters.headGainDb[(size_t) h];

        // Ping-Pong is a hard musical cross-pan, but it is smoothed over 20 ms
        // so clicking the icon while audio is playing cannot produce a zipper.
        const float panTarget = parameters.ppongMode == 1
            ? (h % 2 == 0 ? 0.85f : -0.85f)
            : parameters.ppongMode == 2
                ? (h % 2 == 0 ? -0.85f : 0.85f)
                : parameters.headPan[(size_t) h];
        panSmoothed[(size_t) h].setTargetValue (panTarget);
        taps[(size_t) h].pan = panSmoothed[(size_t) h].getCurrentValue();
        taps[(size_t) h].playGain = playGains[mode];
        taps[(size_t) h].playbackEnabled = mode != 0;
        taps[(size_t) h].feedbackEnabled = parameters.headFeedback[(size_t) h];
        taps[(size_t) h].offsetMs = parameters.headOffsetMs[(size_t) h];
    }

    int activeFeedbackHeads = 0;
    for (int h = 0; h < 4; ++h)
        if (taps[(size_t) h].feedbackEnabled)
            ++activeFeedbackHeads;
    const float feedbackHeadNorm = 1.0f / std::sqrt (
        (float) juce::jmax (1, activeFeedbackHeads));
    SatParams sat;
    sat.recLevel = parameters.recLevel;
    sat.asym = parameters.satAsym;
    sat.preTightHz = parameters.preTightHz;
    sat.postBumpDb = parameters.postBumpDb;
    sat.fizzHz = parameters.fizzHz;
    sat.topology = parameters.satTopology;
    sat.type = parameters.type;

    const float spring = parameters.spring / 10.0f;
    const float smear = parameters.smear / 10.0f;
    const float ducking = parameters.ducking / 10.0f;
    float blockTailPeak = 0.0f;

    for (int start = 0; start < numSamples; start += internalBlockSize)
    {
        const int n = juce::jmin (internalBlockSize, numSamples - start);

        // Time Warp. Mode 0 is the classic slow LFO. Mode 1/2 perform a
        // sudden delay-time jump (alternating or random direction) followed by
        // a smooth exponential "snap back" to the base tape time.
        if (parameters.warpOn && parameters.warpAmount > 0.001f)
        {
            float peak = 0.0f;
            for (int ch = 0; ch < numChannels; ++ch)
                peak = juce::jmax (peak, buffer.getMagnitude (ch, start, n));

            if (peak > 0.020f)
                warpEnvelope = juce::jmin (1.0f, warpEnvelope + 0.18f);
            else
                warpEnvelope *= 0.997f;

            const double speed = juce::jlimit (0.05f, 2.0f, parameters.warpSpeed);
            const double blockSeconds = (double) n / juce::jmax (1.0, context.sampleRate);
            const float amount = juce::jlimit (0.0f, 10.0f, parameters.warpAmount) / 10.0f;
            const float depthMs = (15.0f + 6.5f * parameters.warpAmount) * 1.35f;
            const int mode = juce::jlimit (0, 2, parameters.warpMode);
            const bool synced = parameters.tempoSync;
            const int division = juce::jlimit (0, tempo::numDivisions - 1,
                                               parameters.warpSyncDivision);
            const double divisionMs = tempo::millisecondsForDivision (division,
                                                                      (double) parameters.hostBpm);
            const double effectiveRate = synced ? (1000.0 / juce::jmax (10.0, divisionMs))
                                                : speed;

            if (mode == 0)
            {
                // In note mode the LFO completes exactly one cycle per selected
                // division, so the dive lands on the same grid as TIME.
                warpPhase += 2.0 * juce::MathConstants<double>::pi * effectiveRate * blockSeconds;
                if (warpPhase >= 2.0 * juce::MathConstants<double>::pi)
                    warpPhase -= 2.0 * juce::MathConstants<double>::pi;

                const float lfo = (float) std::sin (warpPhase);
                const float offset = depthMs * amount * (0.65f * lfo + 0.35f * warpEnvelope);
                delayLine->setTimeMs ((double) (getEffectiveTimeMs() + offset));
            }
            else
            {
                bool trigger = false;
                double interval = 1.0 / juce::jmax (0.05, effectiveRate);

                if (synced && parameters.hostPpqValid)
                {
                    // Host-locked grid: jump exactly when a new note division
                    // starts, so every strong beat is aligned with the DAW.
                    const double beatsPerDivision = tempo::divisionBeats[division];
                    const auto gridIndex = (juce::int64) std::floor (
                        parameters.hostPpq / beatsPerDivision);

                    if (warpLastGridIndex == std::numeric_limits<juce::int64>::min())
                        warpLastGridIndex = gridIndex;
                    else if (gridIndex != warpLastGridIndex)
                    {
                        warpLastGridIndex = gridIndex;
                        trigger = true;

                        // Random Snap stays on the musical grid but may skip a
                        // step, producing syncopated jumps without drifting.
                        if (mode == 2)
                        {
                            warpRandomState = warpRandomState * 1664525u + 1013904223u;
                            const float chance = (float) ((warpRandomState >> 8) & 0xffffu) / 65535.0f;
                            trigger = chance > 0.25f;
                        }
                    }
                }
                else
                {
                    warpSnapTimer += blockSeconds;
                    if (warpSnapTimer >= interval)
                    {
                        warpSnapTimer -= interval;
                        trigger = true;
                    }
                }

                if (trigger)
                {
                    if (mode == 1)
                    {
                        warpSnapSign = -warpSnapSign;
                    }
                    else
                    {
                        warpRandomState = warpRandomState * 1664525u + 1013904223u;
                        warpSnapSign = (warpRandomState & 0x80000000u) != 0 ? 1.0f : -1.0f;
                    }

                    // Jump depth is a fraction of the current delay time:
                    // 2 % at Amount 0 up to 32 % at Amount 10, capped at 180 ms.
                    const float jumpMs = juce::jlimit (3.0f, 180.0f,
                        getEffectiveTimeMs() * (0.02f + 0.030f * amount));
                    warpSnapOffsetMs = warpSnapSign * jumpMs;

                    if (mode == 2 && ! (synced && parameters.hostPpqValid))
                    {
                        warpRandomState = warpRandomState * 1664525u + 1013904223u;
                        const float jitter = (float) ((warpRandomState >> 8) & 0xffffu) / 65535.0f;
                        warpSnapTimer -= interval * 0.45 * (double) jitter;
                    }
                }

                const double returnMs = juce::jlimit (80.0, 950.0,
                                                      interval * 1000.0 * (synced ? 0.34 : 0.42));
                const float decay = (float) std::exp (-blockSeconds * 1000.0 / returnMs);
                warpSnapOffsetMs *= decay;

                delayLine->setTimeMs ((double) (getEffectiveTimeMs() + warpSnapOffsetMs));
            }
        }

        // 1. Input copy and soft-bypass send ramp.
        for (int ch = 0; ch < numChannels; ++ch)
            wetBuffer.copyFrom (ch, 0, buffer, ch, start, n);

        for (int i = 0; i < n; ++i)
        {
            const float send = inputSend.getNextValue();
            for (int ch = 0; ch < numChannels; ++ch)
                wetBuffer.setSample (ch, i, wetBuffer.getSample (ch, i) * send);
        }

        // 2. Read the four heads at the current (not yet advanced) write
        //    positions. The inner block is shorter than the minimum head delay.
        for (int h = 0; h < 4; ++h)
        {
            panSmoothed[(size_t) h].skip (n);
            taps[(size_t) h].pan = panSmoothed[(size_t) h].getCurrentValue();
        }

        juce::AudioBuffer<float> wetView (delayBuffer.getArrayOfWritePointers(),
                                         numChannels, 0, n);
        juce::AudioBuffer<float> feedbackView (feedbackBuffer.getArrayOfWritePointers(),
                                               numChannels, 0, n);
        delayLine->readHeadsBlock (wetView, feedbackView, taps);

        // 3. Record chain: saturated input. Feedback is injected *after* the
        //    non-linear stage (Iteration 7), so REPEATS is governed by a stable
        //    linear loop gain instead of the level-dependent shaper gain.
        for (int ch = 0; ch < numChannels; ++ch)
            recordBuffer.copyFrom (ch, 0, wetBuffer, ch, 0, n);

        auto recordBlock = juce::dsp::AudioBlock<float> (recordBuffer).getSubBlock (0, (size_t) n);
        saturation->process (recordBlock, sat);
        loopFilters.process (recordBlock);

        // 3b. Post-saturation feedback injection. The 0.96 loop gain is flat for
        //     every topology and REC LEVEL; repeats 65 % therefore decay at
        //     ~0.62 per pass, 95 % gives a long tail and 115 % gently blooms.
        for (int i = 0; i < n; ++i)
        {
            const float normal = repeatsGain.getNextValue();
            const float hold = holdRamp.getNextValue();
            const float feedback = normal + hold * juce::jmax (0.0f, 1.06f - normal);

            for (int ch = 0; ch < numChannels; ++ch)
            {
                float fb = (feedbackBuffer.getSample (ch, i)
                            + subFeedbackBuffer.getSample (ch, i))
                         * feedback * LoopGainCalibration::target * feedbackHeadNorm;

                // Soft ceiling only in the >95 % / Hold region; transparent for
                // the normal 52..95 % musical range.
                if (feedback > 0.95f)
                    fb = std::tanh (fb);

                recordBuffer.addSample (ch, i, fb);
            }
        }
        subFeedbackBuffer.clear (0, n);

        // Emergency guard lives inside the feedback loop, after saturation and
        // loop EQ but before the ring-buffer write. It can never affect the dry
        // path; it only catches a runaway or a non-finite sample.
        energyGuard.process (recordBuffer, n);

        // The musical makeup is deliberately outside the loop: it is applied
        // to the wet tap below, after the feedback has already been taken.
        wetMakeupSmoothed.setTargetValue (saturation->getWetMakeupGain());

        juce::dsp::AudioBlock<const float> constRecord = recordBlock;
        delayLine->writeBlock (constRecord);

        // 4. Space on the panned head output, then dry + echo-level mix.
        auto delayBlock = juce::dsp::AudioBlock<float> (delayBuffer).getSubBlock (0, (size_t) n);
        auto dryBlock = juce::dsp::AudioBlock<const float> (buffer).getSubBlock ((size_t) start, (size_t) n);
        juce::AudioBuffer<float> subFbView (subFeedbackBuffer.getArrayOfWritePointers(),
                                            numChannels, 0, n);
        space->process (delayBlock, dryBlock, spring, smear, ducking, &subFbView);

        for (int ch = 0; ch < numChannels; ++ch)
        {
            blockTailPeak = juce::jmax (blockTailPeak, delayBuffer.getMagnitude (ch, 0, n));
            blockTailPeak = juce::jmax (blockTailPeak, feedbackBuffer.getMagnitude (ch, 0, n));
            blockTailPeak = juce::jmax (blockTailPeak, recordBuffer.getMagnitude (ch, 0, n));
        }

        for (int i = 0; i < n; ++i)
        {
            const float mix = mixSmoothed.getNextValue();
            const float makeup = wetMakeupSmoothed.getNextValue();
            const float master = outputGainSmoothed.getNextValue();
            const float dryGain = parameters.killDry ? 0.0f
                                                      : std::cos (mix * juce::MathConstants<float>::halfPi);
            const float wetGain = std::sin (mix * juce::MathConstants<float>::halfPi)
                                * echoGain.getNextValue() * makeup;

            for (int ch = 0; ch < numChannels; ++ch)
            {
                const float dry = buffer.getSample (ch, start + i);
                const float wet = delayBuffer.getSample (ch, i);
                float out = (dry * dryGain + wet * wetGain) * master;

                // Final -0.1 dBFS safety limiter. The knee is linear up to
                // 0.80 and then bends smoothly to 0.988553, so the plug-in can
                // never clip a DAW master bus even at Output +12 dB.
                constexpr float ceiling = 0.9885531f; // -0.1 dBFS
                constexpr float knee = 0.80f;
                const float magnitude = std::abs (out);
                if (magnitude > knee)
                {
                    const float shaped = knee + (ceiling - knee)
                        * std::tanh ((magnitude - knee) / (ceiling - knee));
                    out = (out < 0.0f ? -1.0f : 1.0f) * shaped;
                }

                buffer.setSample (ch, start + i, out);
            }
        }
    }

    tailPeak = blockTailPeak;
}

int VolanteEngine::getLatencySamples() const noexcept
{
    return saturation != nullptr ? saturation->getLatencySamples() : 0;
}

} // namespace volante
