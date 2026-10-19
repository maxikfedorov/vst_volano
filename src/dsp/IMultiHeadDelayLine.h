#pragma once

#include <juce_dsp/juce_dsp.h>
#include <array>
#include "dsp/ISaturationModule.h"

namespace volante
{

struct HeadTap
{
    float ratio = 1.0f;
    float gainDb = 0.0f;
    float pan = 0.0f;
    bool enabled = true;
    float modulationSamples = 0.0f;
};

/** Abstraction of the 4-head magnetic delay line. */
class IMultiHeadDelayLine
{
public:
    virtual ~IMultiHeadDelayLine() = default;

    virtual void prepare (const ProcessContext&, double maxDelayMs) = 0;
    virtual void reset() = 0;
    virtual void write (const juce::dsp::AudioBlock<const float>& input) = 0;
    virtual void setTimeMs (double ms) = 0;
    virtual void setSpacing (float spacing01, bool snap) = 0;
    virtual void readHeads (juce::AudioBuffer<float>& wet,
                            const std::array<HeadTap, 4>& taps) = 0;
};

} // namespace volante
