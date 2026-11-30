#pragma once

#include "dsp/ISaturationModule.h"

#include <array>
#include <memory>

namespace volante
{

/**
    Iteration 4 - loop-safe, clickless Zero-Fizz saturation.

    Signal flow inside one topology slot (all nonlinear/tone stages run in the
    oversampled domain):

        Pre-Tight HPF (12 dB/oct, 85..130 Hz)
        -> Pre-Mid Push (+2..+4 dB @ 450..850 Hz)
        -> topology waveshaper
        -> 10 Hz DC blocker (per topology, before the crossfade)
        -> Post Sub-Harmonic / Head Bump
        -> nonlinear Moog-style 4-pole ladder LPF
        -> loop normalisation (small-signal gain <= 1)
        -> optional -0.5 dBFS soft ceiling

    Iteration 4 key changes:
      * Every topology owns independent filter/state/DC-blocker storage. A
        `TopologySwitcher` warms the new topology for 15 ms on live audio and
        then performs a 20 ms linear crossfade. The old topology keeps playing
        during the warm-up, so a P_TYPE change cannot click.
      * Rec Level is smoothed per sample over 30 ms.
      * The internal stage is strictly dissipative: `loopNorm` is derived from
        the worst-case small-signal gain of the shaper + loop EQ, so the
        feedback loop cannot run away. The musical makeup is reported to the
        engine through `getWetMakeupGain()` and applied AFTER the feedback tap.
*/
class SaturationModule final : public ISaturationModule
{
public:
    void prepare (const ProcessContext& context) override;
    void reset() override;
    void setOversamplingFactor (int factor) override;
    void process (juce::dsp::AudioBlock<float>& block, const SatParams& params) override;
    int getLatencySamples() const noexcept override;

    /** Output-only makeup. Never applied inside the feedback loop. */
    float getWetMakeupGain() const noexcept override { return lastWetMakeup; }

    int getOversamplingFactor() const noexcept { return requestedFactor; }
    bool isTransitioning() const noexcept { return incomingSlot >= 0; }

private:
    static constexpr int maxChannels = 2;
    static constexpr int slots = 2;

    struct ChannelState
    {
        float jaMagnetisation = 0.0f;
        float jaPreviousH = 0.0f;
        bool jaInitialised = false;

        float dcX1 = 0.0f;
        float dcY1 = 0.0f;

        std::array<float, 4> ladder {};
        float compEnvelope = 0.0f;

        /** Fast input envelope used by the zero-signal bias gate. */
        float inputEnvelope = 0.0f;
    };

    struct TopologySlot
    {
        int type = 0;
        bool prepared = false;
        bool primed = false;

        std::array<juce::dsp::IIR::Filter<float>, maxChannels> preHighPass;
        std::array<juce::dsp::IIR::Filter<float>, maxChannels> preMidPush;
        std::array<juce::dsp::IIR::Filter<float>, maxChannels> postBump;
        std::array<juce::dsp::IIR::Filter<float>, maxChannels> studioLow1;
        std::array<juce::dsp::IIR::Filter<float>, maxChannels> studioLow2;
        std::array<juce::dsp::IIR::Filter<float>, maxChannels> studioHigh1;
        std::array<juce::dsp::IIR::Filter<float>, maxChannels> studioHigh2;
        std::array<ChannelState, maxChannels> channels {};
        std::array<juce::dsp::SIMDRegister<float>, 4> ladderSimd {};

        float dcCoeff = 0.999f;
        float ladderG = 0.2f;
        float ladderFeedback = 0.18f;
        float compAttackCoeff = 0.01f;
        float compReleaseCoeff = 0.0002f;
        float loopNorm = 1.0f;
        float wetMakeup = 1.0f;
        float oldMakeup = 1.0f;

        float cachedRate = -1.0f;
        float cachedPreTightHz = -1.0f;
        float cachedMidGainDb = -999.0f;
        float cachedBumpDb = -999.0f;
        float cachedBumpHz = -1.0f;
        float cachedLadderHz = -1.0f;
        float cachedType = -1.0f;
    };

    void prepareSlot (TopologySlot& slot, const ProcessContext& context);
    void resetSlot (TopologySlot& slot);
    void updateFilters (TopologySlot& slot, const SatParams& params, double rate);
    void startTransition (int newType, double oversampledRate, const SatParams& params);
    void primeSlotDc (TopologySlot& slot, const SatParams& params);
    void processShaper (juce::dsp::AudioBlock<float>& block, const SatParams& params,
                        double oversampledRate);
    float shapeTape (float x, float drive, float bias, ChannelState& state) noexcept;
    float shapeDrum (float x, float drive, float bias, float asym) noexcept;
    static float shapeTapeRaw (float x, float drive, float bias, ChannelState& state) noexcept;
    static float shapeDrumRaw (float x, float drive, float bias, float asym) noexcept;
    static float biasGateFor (float inputEnvelope) noexcept;
    float processLadder (float x, TopologySlot& slot, ChannelState& state) noexcept;
    static float fastTanh (float x) noexcept;
    static float langevin (float x) noexcept;
    static juce::dsp::SIMDRegister<float> fastTanhVec (
        juce::dsp::SIMDRegister<float> x) noexcept;
    juce::dsp::SIMDRegister<float> processLadderStereo (
        juce::dsp::SIMDRegister<float> x, TopologySlot& slot) noexcept;

    ProcessContext ctx;
    int requestedFactor = 4;
    bool prepared = false;

    std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, 4> oversamplers;
    std::array<TopologySlot, slots> topologySlots;
    int activeSlot = 0;
    int incomingSlot = -1;
    int warmupRemaining = 0;
    int fadeRemaining = 0;
    int fadeLength = 1;

    juce::SmoothedValue<float> recSmoothed;
    float lastWetMakeup = 1.0f;
    int lastEffectiveType = 0;
    double lastSmoothedRate = 0.0;
};

} // namespace volante
