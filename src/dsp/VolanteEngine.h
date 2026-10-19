#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <memory>

#include "dsp/ParameterSnapshot.h"
#include "dsp/ISaturationModule.h"
#include "dsp/IMultiHeadDelayLine.h"
#include "dsp/ISpaceModule.h"

namespace volante
{

/**
    Realtime-safe orchestration of the DSP graph.

    Iteration 1B uses transparent module stubs, but the full graph and the
    parameter smoothing contract are already in place:
        input -> drive compensation -> saturation -> delay -> space -> mix
    The engine is shared by VolanteAudioProcessor and volante_cli, which keeps
    the offline null test honest.
*/
class VolanteEngine
{
public:
    VolanteEngine();
    ~VolanteEngine();

    void prepare (double sampleRate, int maxBlockSize, int numChannels);
    void reset();
    void setParameters (const ParameterSnapshot& snapshot);
    void process (juce::AudioBuffer<float>& buffer);
    int getLatencySamples() const noexcept;

    const ParameterSnapshot& getParameters() const noexcept { return parameters; }

private:
    std::unique_ptr<ISaturationModule> saturation;
    std::unique_ptr<IMultiHeadDelayLine> delayLine;
    std::unique_ptr<ISpaceModule> space;

    ParameterSnapshot parameters;
    ProcessContext context;
    juce::AudioBuffer<float> wetBuffer;
    juce::SmoothedValue<float> driveGain;
    juce::SmoothedValue<float> bypassMix;
    bool prepared = false;
};

} // namespace volante
