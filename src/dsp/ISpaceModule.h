#pragma once

#include <juce_dsp/juce_dsp.h>
#include "dsp/ISaturationModule.h"

namespace volante
{

/** Abstraction of the Warm Cloud / Smear / Sub-Shimmer space stage. */
class ISpaceModule
{
public:
    virtual ~ISpaceModule() = default;

    virtual void prepare (const ProcessContext&) = 0;
    virtual void reset() = 0;
    virtual void setMode (int mode) = 0;
    virtual void process (juce::dsp::AudioBlock<float>& wet,
                          const juce::dsp::AudioBlock<const float>& dry,
                          float amount01, float smear01, float ducking01,
                          juce::AudioBuffer<float>* feedbackInjection = nullptr) = 0;
};

} // namespace volante
