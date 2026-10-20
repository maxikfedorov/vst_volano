#pragma once

#include <juce_dsp/juce_dsp.h>
#include <array>
#include "dsp/ISaturationModule.h"

namespace volante
{

struct HeadTap
{
    float ratio = 1.0f;          // informational (HeadMatrix owns the live ratio)
    float gainDb = 0.0f;         // ADV_H*_GAIN
    float pan = 0.0f;            // -1 .. +1
    float playGain = 1.0f;       // Off = 0, Half = 0.5, Full = 1
    bool playbackEnabled = true;
    bool feedbackEnabled = false;
    float offsetMs = 0.0f;       // ADV_H*_OFFSET
};

/** Abstraction of the 4-head magnetic delay line. */
class IMultiHeadDelayLine
{
public:
    virtual ~IMultiHeadDelayLine() = default;

    virtual void prepare (const ProcessContext&, double maxDelayMs) = 0;
    virtual void reset() = 0;

    virtual void setTimeMs (double ms) = 0;
    virtual void setSpacing (float spacing01) = 0;
    virtual void setSpeed (int speed) = 0;
    virtual void setHeadOffsets (const std::array<float, 4>& offsetsMs) = 0;
    virtual void setMechanism (float mech, float wowDepth, float wowRate,
                               float flutterDepth, float crinkle) = 0;
    virtual void setAzimuth (float azimuth01) = 0;
    virtual float getHeadPeak (int head) const noexcept = 0;
    virtual float getSpliceVisual() const noexcept = 0;

    /**
        Reads the four heads for a block without advancing the write pointer.
        The read positions use writePos + sampleIndex, so the caller can form
        input + feedback, run the magnetic record chain (saturation + loop
        filters), and then write the processed block at exactly those
        positions. Internal blocks are kept shorter than the minimum head
        delay, so no read can see a sample that has not been written yet.

        `wetPanned` is the audible, gain/pan-applied head sum.
        `feedbackPrePan` is the pre-pan feedback sum of the H_FB-enabled heads.
    */
    virtual void readHeadsBlock (juce::AudioBuffer<float>& wetPanned,
                                 juce::AudioBuffer<float>& feedbackPrePan,
                                 const std::array<HeadTap, 4>& taps) = 0;

    /** Writes the processed record block and advances the ring write pointer. */
    virtual void writeBlock (const juce::dsp::AudioBlock<const float>& record) = 0;
};

} // namespace volante
