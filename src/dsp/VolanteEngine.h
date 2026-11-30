#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <limits>
#include <memory>

#include "dsp/ParameterSnapshot.h"
#include "dsp/ISaturationModule.h"
#include "dsp/IMultiHeadDelayLine.h"
#include "dsp/ISpaceModule.h"
#include "dsp/LoopFilters.h"
#include "dsp/EnergyGuard.h"
#include "dsp/HeadMatrix.h"

namespace volante
{

/**
    Realtime-safe orchestration of the DSP graph.

    Signal flow (2A):
        input -> drive compensation -> saturation -> 4-head delay
              -> space -> dry + echo-level wet

    The dry signal always passes at 1.0 (0.0 with SYS_KILL_DRY). P_ECHO_LVL is
    an additive wet level: 0 = silence, 7 = 0 dB, 10 = +6 dB.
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

    /** Returns the free-run time or the host-synced note length, in ms. */
    float getEffectiveTimeMs() const noexcept;

    /** Four head delay times in ms, used by the tape visualiser. */
    float getHeadDelayMs (int head) const noexcept;
    float getHeadPeak (int head) const noexcept;
    float getSpliceVisual() const noexcept;

    /** P_ECHO_LVL is a dB master/boost for the echo section (-12 .. +6 dB). */
    static float echoLevelToGain (float echoLevel) noexcept;

    /** Iteration 6 zero-idle hibernation state (for tests and diagnostics). */
    bool isSleeping() const noexcept { return sleeping; }
    double getIdleSeconds() const noexcept { return silenceSeconds; }
    double getSleepSeconds() const noexcept
    {
        return context.sampleRate > 0.0 ? (double) sleepFrames / context.sampleRate : 0.0;
    }

private:
    std::unique_ptr<ISaturationModule> saturation;
    std::unique_ptr<IMultiHeadDelayLine> delayLine;
    std::unique_ptr<ISpaceModule> space;

    ParameterSnapshot parameters;
    ProcessContext context;
    juce::AudioBuffer<float> wetBuffer;       // input copy / record send
    juce::AudioBuffer<float> feedbackBuffer;  // pre-pan H_FB sum
    juce::AudioBuffer<float> recordBuffer;    // input + feedback + saturation
    juce::AudioBuffer<float> delayBuffer;     // panned head output
    juce::AudioBuffer<float> subFeedbackBuffer; // sub-shimmer return for next block
    LoopFilters loopFilters;
    EnergyGuard energyGuard;
    juce::SmoothedValue<float> inputSend;
    juce::SmoothedValue<float> echoGain;
    juce::SmoothedValue<float> mixSmoothed;
    juce::SmoothedValue<float> outputGainSmoothed;
    juce::SmoothedValue<float> repeatsGain;
    juce::SmoothedValue<float> holdRamp;
    juce::SmoothedValue<float> wetMakeupSmoothed;
    std::array<juce::SmoothedValue<float>, 4> panSmoothed;
    bool sleeping = false;
    juce::int64 sleepFrames = 0;
    double silenceSeconds = 0.0;
    float tailPeak = 0.0f;
    double warpPhase = 0.0;
    float warpEnvelope = 0.0f;
    double warpSnapTimer = 0.0;
    float warpSnapOffsetMs = 0.0f;
    float warpSnapSign = 1.0f;
    juce::int64 warpLastGridIndex = std::numeric_limits<juce::int64>::min();
    juce::uint32 warpRandomState = 0x9e3779b9u;
    bool prepared = false;
};

} // namespace volante
