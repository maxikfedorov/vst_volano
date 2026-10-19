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

    /**
        Writes input + feedback into the ring and returns the panned sum of the
        four heads. This is a per-sample operation because feedback must be
        inserted at the same sample position as the dry input.
    */
    virtual void process (const juce::dsp::AudioBlock<const float>& input,
                          juce::AudioBuffer<float>& wet,
                          const std::array<HeadTap, 4>& taps,
                          float feedbackAmount) = 0;
};

} // namespace volante
