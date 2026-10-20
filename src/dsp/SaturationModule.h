#pragma once

#include "dsp/ISaturationModule.h"

#include <array>
#include <memory>

namespace volante
{

/**
    Iteration 3 - Zero-Fizz Fat Saturation.

    Signal flow (all nonlinear/tone stages run inside the oversampled domain):

        Pre-Tight HPF (12 dB/oct, 85..130 Hz)
        -> Pre-Mid Push (+2..+4 dB @ 450..850 Hz)
        -> topology waveshaper
             Tape:   Jiles-Atherton magnetic hysteresis + bias
             Drum:   two-stage asymmetric tube / diode waveshaper
             Studio: 160 Hz crossover, compressed low band + tight high band
        -> DC blocker (10 Hz)
        -> Post Sub-Harmonic / Head Bump (68..82 Hz, +4..+8.5 dB)
        -> nonlinear Moog-style 4-pole ladder LPF (4.5..9.5 kHz)
        -> auto-gain drive^-0.78 + -0.5 dBFS soft ceiling

    P_TYPE selects both the character and the topology:
        0 Studio -> Thall tight low-dist / sub weight
        1 Drum   -> Moog / tube asymmetric even-harmonic fat
        2 Tape   -> El Capistan magnetic hysteresis

    ADV_SAT_TOPOLOGY remains an explicit override of the same three physical
    models (0/1/2); P_TYPE wins when the advanced topology is left at default.
*/
class SaturationModule final : public ISaturationModule
{
public:
    void prepare (const ProcessContext& context) override;
    void reset() override;
    void setOversamplingFactor (int factor) override;
    void process (juce::dsp::AudioBlock<float>& block, const SatParams& params) override;
    int getLatencySamples() const noexcept override;

    int getOversamplingFactor() const noexcept { return requestedFactor; }

private:
    static constexpr int maxChannels = 2;

    struct ChannelState
    {
        // Jiles-Atherton magnetic domain state.
        float jaMagnetisation = 0.0f;
        float jaPreviousH = 0.0f;
        bool jaInitialised = false;

        // DC blocker.
        float dcX1 = 0.0f;
        float dcY1 = 0.0f;

        // Moog-style 4-pole ladder integrator states.
        std::array<float, 4> ladder {};

        // Studio band compressor envelope.
        float compEnvelope = 0.0f;
    };

    void processShaper (juce::dsp::AudioBlock<float>& block, const SatParams& params, double oversampledRate);
    void updateFilters (const SatParams& params, double rate);
    float shapeTape (float x, float drive, float bias, ChannelState& state) noexcept;
    float shapeDrum (float x, float drive, float bias, float asym) noexcept;
    float processLadder (float x, ChannelState& state) noexcept;
    static float langevin (float x) noexcept;

    ProcessContext ctx;
    int requestedFactor = 4;
    bool prepared = false;

    std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, 4> oversamplers;

    std::array<juce::dsp::IIR::Filter<float>, maxChannels> preHighPass;
    std::array<juce::dsp::IIR::Filter<float>, maxChannels> preMidPush;
    std::array<juce::dsp::IIR::Filter<float>, maxChannels> postBump;
    std::array<juce::dsp::IIR::Filter<float>, maxChannels> studioLow1;
    std::array<juce::dsp::IIR::Filter<float>, maxChannels> studioLow2;
    std::array<juce::dsp::IIR::Filter<float>, maxChannels> studioHigh1;
    std::array<juce::dsp::IIR::Filter<float>, maxChannels> studioHigh2;

    std::array<ChannelState, maxChannels> channels {};

    float dcCoeff = 0.999f;
    float ladderG = 0.2f;
    float ladderFeedback = 0.18f;
    float compAttackCoeff = 0.01f;
    float compReleaseCoeff = 0.0002f;

    float cachedRate = -1.0f;
    float cachedPreTightHz = -1.0f;
    float cachedMidGainDb = -999.0f;
    float cachedBumpDb = -999.0f;
    float cachedBumpHz = -1.0f;
    float cachedLadderHz = -1.0f;
    int cachedType = -1;
};

} // namespace volante
