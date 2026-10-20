#pragma once

#include "dsp/ISpaceModule.h"

#include <array>
#include <vector>

namespace volante
{

/**
    Iteration 4 space stage.

    Mode 0 - Warm Cloud: the original four Schroeder all-passes feeding a
             cross-feedback stereo pair with dark damping.
    Mode 1 - Timeline Smear: four very short, mutually prime all-passes with
             micro-LFO and per-channel decorrelation. It diffuses transients
             without building a long reverb tail.
    Mode 2 - Dark Sub-Shimmer: the Warm Cloud is joined by a dual-head
             time-domain octave-down shifter. The sub tail is dark, phase-safe
             and can be mixed back into the delay feedback at a low level.
*/
class SpaceModule final : public ISpaceModule
{
public:
    void prepare (const ProcessContext& context) override;
    void reset() override;
    void setMode (int mode) override;
    void process (juce::dsp::AudioBlock<float>& wet,
                  const juce::dsp::AudioBlock<const float>& dry,
                  float amount01, float smear01, float ducking01,
                  juce::AudioBuffer<float>* feedbackInjection = nullptr) override;

    /** Level of the last sub-shimmer block (validation/visualiser). */
    float getSubShimmerLevel() const noexcept { return subShimmerLevel; }

private:
    static constexpr int numAllPasses = 4;
    static constexpr int maxChannels = 2;

    void processWarmCloud (juce::dsp::AudioBlock<float>& wet,
                           const juce::dsp::AudioBlock<const float>& dry,
                           float amount, float smear, float ducking);
    void processSmear (juce::dsp::AudioBlock<float>& wet,
                       const juce::dsp::AudioBlock<const float>& dry,
                       float amount, float smear, float ducking);
    void processSubShimmer (juce::dsp::AudioBlock<float>& wet,
                            const juce::dsp::AudioBlock<const float>& dry,
                            float amount, float smear, float ducking,
                            juce::AudioBuffer<float>* feedbackInjection);

    float readSubHead (int channel, int head, float delaySamples) const noexcept;
    static float hermite (float xm1, float x0, float xp1, float xp2, float frac) noexcept;

    ProcessContext ctx;
    int currentMode = 0;

    std::array<juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear>,
               numAllPasses> allPasses;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> crossDelay;

    std::array<float, maxChannels> dampState {};
    float dampCoeff = 0.2f;
    double modPhase = 0.0;
    double smearPhaseL = 0.0;
    double smearPhaseR = 0.0;

    juce::SmoothedValue<float> amountSmoothed;
    juce::SmoothedValue<float> smearSmoothed;
    juce::SmoothedValue<float> duckingSmoothed;
    float envelope = 0.0f;
    float attackCoeff = 0.01f;
    float releaseCoeff = 0.0005f;

    // --- Dark Sub-Shimmer ------------------------------------------------
    juce::AudioBuffer<float> subRing;
    int subRingSize = 0;
    int subWrite = 0;
    double subPhase0 = 0.0;
    double subPhase1 = 0.5;
    float subGrainSamples = 2880.0f;
    std::array<juce::dsp::IIR::Filter<float>, maxChannels> subHpf;
    std::array<juce::dsp::IIR::Filter<float>, maxChannels> subLpfIn;
    std::array<juce::dsp::IIR::Filter<float>, maxChannels> subLpfOut;
    float subShimmerLevel = 0.0f;
    float subFeedbackAmount = 0.08f;
};

} // namespace volante
