#pragma once

#include <juce_dsp/juce_dsp.h>

namespace volante
{

struct ProcessContext
{
    double sampleRate = 48000.0;
    int blockSize = 512;
    int numChannels = 2;
};

struct SatParams
{
    float recLevel = 3.0f;
    float asym = 0.2f;
    float preTightHz = 40.0f;
    float postBumpDb = 0.0f;
    float fizzHz = 12000.0f;
    int topology = 0;
    int type = 0; // 0 Studio, 1 Drum, 2 Tape
};

/** Abstraction of the oversampled drive / hysteresis / tone-shaping stage. */
class ISaturationModule
{
public:
    virtual ~ISaturationModule() = default;

    virtual void prepare (const ProcessContext&) = 0;
    virtual void reset() = 0;
    virtual void setOversamplingFactor (int factor) = 0;
    virtual void process (juce::dsp::AudioBlock<float>& block,
                          const SatParams& params) = 0;
    virtual int getLatencySamples() const noexcept = 0;

    /** Positive output makeup that must be applied outside the feedback loop. */
    virtual float getWetMakeupGain() const noexcept = 0;
};

} // namespace volante
