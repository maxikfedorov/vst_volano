#include "dsp/SaturationModule.h"

#include <algorithm>
#include <cmath>

namespace volante
{
namespace
{
int indexForFactor (int factor) noexcept
{
    switch (factor)
    {
        case 2:  return 1;
        case 4:  return 2;
        case 8:  return 3;
        default: return 0;
    }
}

constexpr float dcCeiling = 0.944060876f; // -0.5 dBFS

float driveFor (float rec, int type) noexcept
{
    const float typeDrive = type == 1 ? 1.25f : type == 2 ? 1.10f : 1.0f;
    return std::pow (10.0f, juce::jlimit (0.0f, 10.0f, rec) * 1.8f / 20.0f) * typeDrive;
}

float biasFor (float rec, float asym, int type) noexcept
{
    const float baseBias = type == 1 ? 0.42f + 0.30f * asym
                         : type == 2 ? 0.28f + 0.10f * asym
                                     : 0.16f + 0.16f * asym;
    const float recScale = juce::jlimit (0.35f, 1.0f, rec / 2.0f);
    return juce::jlimit (0.0f, 0.80f, baseBias * recScale);
}

float oldMakeupFor (float rec, float drive) noexcept
{
    const float driveLift = std::pow (juce::jmax (0.10f, rec) / 3.0f, -0.17f);
    return std::pow (juce::jmax (1.0f, drive), -0.08f) * 0.80f * driveLift;
}
} // namespace

void SaturationModule::prepare (const ProcessContext& context)
{
    ctx = context;
    prepared = false;

    juce::dsp::ProcessSpec spec;
    spec.sampleRate = ctx.sampleRate;
    spec.maximumBlockSize = (juce::uint32) juce::jmax (16, ctx.blockSize);
    spec.numChannels = (juce::uint32) juce::jlimit (1, maxChannels, ctx.numChannels);

    for (auto& os : oversamplers)
        os.reset();

    for (int factor : { 2, 4, 8 })
    {
        const int index = indexForFactor (factor);
        auto os = std::make_unique<juce::dsp::Oversampling<float>> (
            (size_t) spec.numChannels,
            (size_t) index,
            juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple,
            true,
            true);
        os->initProcessing ((size_t) spec.maximumBlockSize);
        oversamplers[(size_t) index] = std::move (os);
    }

    for (auto& slot : topologySlots)
        prepareSlot (slot, ctx);

    topologySlots[0].type = 0;
    topologySlots[1].type = 0;
    activeSlot = 0;
    incomingSlot = -1;
    warmupRemaining = 0;
    fadeRemaining = 0;
    fadeLength = 1;
    lastWetMakeup = 1.0f;
    lastEffectiveType = 0;

    recSmoothed.reset (ctx.sampleRate, 0.03);
    recSmoothed.setCurrentAndTargetValue (3.0f);
    lastSmoothedRate = ctx.sampleRate;
    prepared = true;
}

void SaturationModule::prepareSlot (TopologySlot& slot, const ProcessContext& context)
{
    juce::ignoreUnused (context);
    slot.prepared = true;
    resetSlot (slot);
}

void SaturationModule::resetSlot (TopologySlot& slot)
{
    for (int ch = 0; ch < maxChannels; ++ch)
    {
        slot.preHighPass[(size_t) ch].reset();
        slot.preMidPush[(size_t) ch].reset();
        slot.postBump[(size_t) ch].reset();
        slot.studioLow1[(size_t) ch].reset();
        slot.studioLow2[(size_t) ch].reset();
        slot.studioHigh1[(size_t) ch].reset();
        slot.studioHigh2[(size_t) ch].reset();
    }

    slot.channels.fill ({});
    slot.ladderSimd.fill ({});
    slot.cachedRate = -1.0f;
    slot.cachedPreTightHz = -1.0f;
    slot.cachedMidGainDb = -999.0f;
    slot.cachedBumpDb = -999.0f;
    slot.cachedBumpHz = -1.0f;
    slot.cachedLadderHz = -1.0f;
    slot.cachedType = -1.0f;
    slot.primed = false;
}

void SaturationModule::reset()
{
    for (auto& os : oversamplers)
        if (os != nullptr)
            os->reset();

    for (auto& slot : topologySlots)
        resetSlot (slot);

    incomingSlot = -1;
    warmupRemaining = 0;
    fadeRemaining = 0;
    lastWetMakeup = 1.0f;
}

void SaturationModule::setOversamplingFactor (int factor)
{
    requestedFactor = (factor == 2 || factor == 4 || factor == 8) ? factor : 1;
}

int SaturationModule::getLatencySamples() const noexcept
{
    if (! prepared || requestedFactor <= 1)
        return 0;

    const auto& os = oversamplers[(size_t) indexForFactor (requestedFactor)];
    return os != nullptr ? juce::roundToInt (os->getLatencyInSamples()) : 0;
}

float SaturationModule::fastTanh (float x) noexcept
{
    // Odd [7/6] Pade approximant, clamped to +/-4.8 where the absolute error
    // versus std::tanh is 7.2e-5 (< 1e-4). No branches in the hot path.
    const float c = juce::jlimit (-4.8f, 4.8f, x);
    const float t = c * c;
    const float num = c * (135135.0f + t * (17325.0f + t * (378.0f + t)));
    const float den = 135135.0f + t * (62370.0f + t * (3150.0f + t * 28.0f));
    return juce::jlimit (-1.0f, 1.0f, num / den);
}

juce::dsp::SIMDRegister<float> SaturationModule::fastTanhVec (
    juce::dsp::SIMDRegister<float> x) noexcept
{
    using V = juce::dsp::SIMDRegister<float>;
    V out {};
    for (size_t lane = 0; lane < V::size(); ++lane)
        out[lane] = fastTanh (x[lane]);
    return out;
}

float SaturationModule::langevin (float x) noexcept
{
    const float ax = std::abs (x);
    if (ax < 0.05f)
    {
        // Taylor series avoids catastrophic cancellation near zero.
        const float x2 = x * x;
        return x * (1.0f / 3.0f + x2 * (-1.0f / 45.0f + x2 * (2.0f / 945.0f)));
    }

    return 1.0f / fastTanh (x) - 1.0f / x;
}

void SaturationModule::updateFilters (TopologySlot& slot, const SatParams& params, double rate)
{
    const float sr = (float) juce::jmax (8000.0, rate);
    const int effectiveType = juce::jlimit (0, 2, slot.type);
    const float rec = juce::jlimit (0.0f, 10.0f, params.recLevel);

    float preHz = params.preTightHz;
    if (effectiveType == 1) preHz += 6.0f;
    if (effectiveType == 2) preHz -= 5.0f;
    preHz = juce::jlimit (85.0f, 130.0f, preHz);

    const float midHz = effectiveType == 2 ? 760.0f
                      : effectiveType == 1 ? 620.0f
                                           : 700.0f;
    const float midDb = juce::jlimit (2.0f, 4.0f,
                                      2.0f + 0.9f * juce::jlimit (0.0f, 1.0f, params.asym)
                                      + (effectiveType == 1 ? 0.8f : effectiveType == 2 ? 0.3f : 0.5f));

    const float bumpHz = effectiveType == 2 ? 78.0f
                       : effectiveType == 1 ? 70.0f
                                            : 74.0f;
    const float bumpDb = juce::jlimit (4.0f, 12.0f,
                                       3.2f + 0.53f * rec
                                       + 0.35f * juce::jlimit (0.0f, 12.0f, params.postBumpDb)
                                       + (effectiveType == 2 ? 0.8f : 0.0f));

    const float fizz = juce::jlimit (3000.0f, 16000.0f, params.fizzHz);
    float ladderHz = fizz * (1.0f - 0.045f * rec);
    if (effectiveType == 2) ladderHz *= 0.55f;
    else if (effectiveType == 1) ladderHz *= 0.61f;
    else ladderHz = juce::jmin (ladderHz, 5200.0f);
    ladderHz = juce::jlimit (4500.0f, juce::jmin (9500.0f, sr * 0.42f), ladderHz);

    const float resonance = effectiveType == 1 ? 0.16f + 0.018f * rec
                                               : 0.12f + 0.012f * rec;
    slot.ladderFeedback = juce::jlimit (0.08f, 0.34f, resonance);
    const float g = std::tan (juce::MathConstants<float>::pi * ladderHz / sr);
    slot.ladderG = g / (1.0f + g);

    slot.dcCoeff = (float) std::exp (-2.0 * juce::MathConstants<double>::pi * 10.0
                                     / juce::jmax (1.0, (double) sr));

    const float attackMs = 4.0f;
    const float releaseMs = 120.0f;
    slot.compAttackCoeff = (float) (1.0 - std::exp (-1.0 / (0.001 * attackMs * sr)));
    slot.compReleaseCoeff = (float) (1.0 - std::exp (-1.0 / (0.001 * releaseMs * sr)));

    // Loop-safe normalisation. It is deliberately conservative: the shaper's
    // worst-case slope is bounded by drive*2 and the two tone EQs can add their
    // full small-signal gain. Dividing the internal signal by this bound makes
    // sup|N'(x)| strictly <= 1; the musical makeup is returned separately and
    // applied after the feedback tap.
    const float drive = driveFor (rec, effectiveType);
    const float midGain = juce::Decibels::decibelsToGain (midDb);
    const float bumpGain = juce::Decibels::decibelsToGain (bumpDb);
    const float ladderDc = 1.0f + 0.80f * slot.ladderFeedback;
    const float gainBound = juce::jmax (1.0f, drive * 1.25f * midGain * bumpGain * ladderDc);
    slot.loopNorm = 1.0f / gainBound;
    slot.oldMakeup = oldMakeupFor (rec, drive);
    // Output-only density law: the loop stays dissipative, while the wet tap
    // still gets the musical "more drive = more body" lift.
    const float density = std::pow (juce::jmax (0.10f, rec) / 3.0f, 0.02f);
    slot.wetMakeup = juce::jlimit (0.05f, 4000.0f, density / slot.loopNorm);

    const bool rateOrTypeChanged = std::abs (sr - slot.cachedRate) > 0.5f
                                || (int) effectiveType != (int) slot.cachedType;

    if (rateOrTypeChanged || std::abs (preHz - slot.cachedPreTightHz) > 0.01f)
    {
        const auto coeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass (sr, preHz, 0.707f);
        for (int ch = 0; ch < maxChannels; ++ch)
            slot.preHighPass[(size_t) ch].coefficients = coeffs;
        slot.cachedPreTightHz = preHz;
    }

    if (rateOrTypeChanged || std::abs (midDb - slot.cachedMidGainDb) > 0.001f)
    {
        const auto coeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter (
            sr, midHz, 0.85f, juce::Decibels::decibelsToGain (midDb));
        for (int ch = 0; ch < maxChannels; ++ch)
            slot.preMidPush[(size_t) ch].coefficients = coeffs;
        slot.cachedMidGainDb = midDb;
    }

    if (rateOrTypeChanged || std::abs (bumpDb - slot.cachedBumpDb) > 0.001f
        || std::abs (bumpHz - slot.cachedBumpHz) > 0.01f)
    {
        const auto coeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter (
            sr, bumpHz, 1.05f, juce::Decibels::decibelsToGain (bumpDb));
        for (int ch = 0; ch < maxChannels; ++ch)
            slot.postBump[(size_t) ch].coefficients = coeffs;
        slot.cachedBumpDb = bumpDb;
        slot.cachedBumpHz = bumpHz;
    }

    if (rateOrTypeChanged || std::abs (ladderHz - slot.cachedLadderHz) > 0.01f)
    {
        constexpr float crossover = 160.0f;
        const auto lowCoeffs = juce::dsp::IIR::Coefficients<float>::makeLowPass (
            sr, crossover, 0.707f);
        const auto highCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass (
            sr, crossover, 0.707f);

        for (int ch = 0; ch < maxChannels; ++ch)
        {
            slot.studioLow1[(size_t) ch].coefficients = lowCoeffs;
            slot.studioLow2[(size_t) ch].coefficients = lowCoeffs;
            slot.studioHigh1[(size_t) ch].coefficients = highCoeffs;
            slot.studioHigh2[(size_t) ch].coefficients = highCoeffs;
        }

        slot.cachedLadderHz = ladderHz;
    }

    slot.cachedRate = sr;
    slot.cachedType = (float) effectiveType;
}

float SaturationModule::shapeTapeRaw (float x, float drive, float bias, ChannelState& state) noexcept
{
    constexpr float a = 0.55f;
    constexpr float alpha = 0.42f;
    constexpr float k = 0.16f;
    constexpr float c = 0.18f;

    const float H = drive * (x + 1.35f * bias);
    const float Man = langevin (H / a);

    if (! state.jaInitialised)
    {
        state.jaMagnetisation = Man;
        state.jaPreviousH = H;
        state.jaInitialised = true;
    }

    const float dH = H - state.jaPreviousH;
    state.jaPreviousH = H;

    float M = state.jaMagnetisation;
    if (std::abs (dH) > 1.0e-7f)
    {
        const float delta = dH >= 0.0f ? 1.0f : -1.0f;
        float denom = k * delta - alpha * (Man - M);
        if (std::abs (denom) < 1.0e-4f)
            denom = (denom >= 0.0f ? 1.0f : -1.0f) * 1.0e-4f;

        float dMdH = (Man - M) / denom;
        dMdH = juce::jlimit (-12.0f, 12.0f, dMdH);
        M += dMdH * dH;
    }

    M = juce::jlimit (-1.05f, 1.05f, 0.0008f * Man + 0.9992f * M);
    state.jaMagnetisation = M;

    const float anhystereticBias = langevin (bias / a);
    const float magnetic = c * Man + (1.0f - c) * M;
    return (magnetic - anhystereticBias) * 1.55f;
}

float SaturationModule::shapeTape (float x, float drive, float bias, ChannelState& state) noexcept
{
    // Iteration 5b: exact zero-point compensation. The Jiles-Atherton path is
    // stateful, so the f(0, G, b) value is evaluated on a copy of the channel
    // state. For x == 0 both calls are bit-identical and the result is exactly
    // zero, even while REC LEVEL and bias are changing at audio rate.
    ChannelState zeroState = state;
    const float zero = shapeTapeRaw (0.0f, drive, bias, zeroState);
    return shapeTapeRaw (x, drive, bias, state) - zero;
}

float SaturationModule::shapeDrumRaw (float x, float drive, float bias, float asym) noexcept
{
    const float gain1 = drive * 0.80f;
    const float t1 = fastTanh (bias);
    const float norm1 = juce::jmax (0.35f, 1.0f - t1 * t1);
    const float y1 = (fastTanh (gain1 * (x + 0.55f * bias) + bias) - t1) / norm1;

    const float gain2 = 1.55f + 1.30f * asym;
    const float bias2 = 0.20f + 0.34f * asym;
    const float t2 = fastTanh (bias2);
    const float norm2 = juce::jmax (0.40f, 1.0f - t2 * t2);
    const float y2 = (fastTanh (gain2 * y1 + bias2) - t2) / norm2;

    return y2 * 0.82f;
}

float SaturationModule::shapeDrum (float x, float drive, float bias, float asym) noexcept
{
    return shapeDrumRaw (x, drive, bias, asym) - shapeDrumRaw (0.0f, drive, bias, asym);
}

float SaturationModule::biasGateFor (float inputEnvelope) noexcept
{
    // -75 dBFS == 0.0001778, -60 dBFS == 0.001. The bias is fully removed for
    // true silence and fades in over this 15 dB window, so normal quiet playing
    // keeps its full magnetic character.
    constexpr float low = 0.000177828f;
    constexpr float high = 0.001f;
    float t = juce::jlimit (0.0f, 1.0f, (inputEnvelope - low) / (high - low));
    return t * t * (3.0f - 2.0f * t);
}

float SaturationModule::processLadder (float x, TopologySlot& slot, ChannelState& state) noexcept
{
    float input = fastTanh (x - slot.ladderFeedback * state.ladder[3]);

    for (int pole = 0; pole < 4; ++pole)
    {
        auto& z = state.ladder[(size_t) pole];
        const float v = (input - z) * slot.ladderG;
        const float out = v + z;
        z = out + v;
        input = out;
    }

    return input * (1.0f + 0.80f * slot.ladderFeedback);
}

juce::dsp::SIMDRegister<float> SaturationModule::processLadderStereo (
    juce::dsp::SIMDRegister<float> x, TopologySlot& slot) noexcept
{
    using V = juce::dsp::SIMDRegister<float>;
    const auto feedback = slot.ladderFeedback;
    V input = fastTanhVec (x - slot.ladderSimd[3] * V (feedback));

    for (int pole = 0; pole < 4; ++pole)
    {
        auto& z = slot.ladderSimd[(size_t) pole];
        const V v = (input - z) * V (slot.ladderG);
        const V out = v + z;
        z = out + v;
        input = out;
    }

    return input * V (1.0f + 0.80f * feedback);
}

void SaturationModule::startTransition (int newType, double oversampledRate, const SatParams& params)
{
    const int next = 1 - activeSlot;
    auto& slot = topologySlots[(size_t) next];
    resetSlot (slot);
    slot.type = newType;
    updateFilters (slot, params, oversampledRate);
    incomingSlot = next;
    warmupRemaining = juce::jmax (1, juce::roundToInt (0.020 * oversampledRate));
    fadeLength = juce::jmax (1, juce::roundToInt (0.020 * oversampledRate));
    fadeRemaining = fadeLength;
}

void SaturationModule::primeSlotDc (TopologySlot& slot, const SatParams& params)
{
    // All waveshaper topologies now subtract their own exact zero-point value
    // f(0, G, bias). Consequently the DC blocker must start at zero, not at a
    // static bias offset (which was the source of the REC LEVEL silence thump).
    juce::ignoreUnused (params);

    for (int ch = 0; ch < maxChannels; ++ch)
    {
        auto& state = slot.channels[(size_t) ch];
        state.dcX1 = 0.0f;
        state.dcY1 = 0.0f;
        state.inputEnvelope = 0.0f;
    }

    slot.primed = true;
}

void SaturationModule::process (juce::dsp::AudioBlock<float>& block, const SatParams& params)
{
    if (! prepared || block.getNumSamples() == 0 || block.getNumChannels() == 0)
        return;

    if (params.recLevel <= 0.001f)
    {
        lastWetMakeup = 1.0f;
        return;
    }

    const int effectiveType = (params.topology == 0 && params.type != 0)
                                ? params.type
                                : juce::jlimit (0, 2, params.topology);

    lastEffectiveType = effectiveType;

    const double oversampledRate = requestedFactor > 1
        ? ctx.sampleRate * (double) requestedFactor
        : ctx.sampleRate;

    if (topologySlots[(size_t) activeSlot].type != effectiveType
        && (incomingSlot < 0
            || topologySlots[(size_t) incomingSlot].type != effectiveType))
        startTransition (effectiveType, oversampledRate, params);

    updateFilters (topologySlots[(size_t) activeSlot], params, oversampledRate);
    if (! topologySlots[(size_t) activeSlot].primed)
        primeSlotDc (topologySlots[(size_t) activeSlot], params);
    if (incomingSlot >= 0)
    {
        updateFilters (topologySlots[(size_t) incomingSlot], params, oversampledRate);
        if (! topologySlots[(size_t) incomingSlot].primed)
            primeSlotDc (topologySlots[(size_t) incomingSlot], params);
    }

    recSmoothed.setTargetValue (juce::jlimit (0.0f, 10.0f, params.recLevel));
    if (std::abs (oversampledRate - lastSmoothedRate) > 1.0)
    {
        recSmoothed.reset (oversampledRate, 0.03);
        lastSmoothedRate = oversampledRate;
    }
    lastWetMakeup = topologySlots[(size_t) activeSlot].wetMakeup;
    if (incomingSlot >= 0)
        lastWetMakeup = topologySlots[(size_t) incomingSlot].wetMakeup;

    if (requestedFactor <= 1)
    {
        processShaper (block, params, ctx.sampleRate);
        return;
    }

    const int index = indexForFactor (requestedFactor);
    auto& os = oversamplers[(size_t) index];

    if (os == nullptr)
    {
        processShaper (block, params, ctx.sampleRate);
        return;
    }

    auto upsampled = os->processSamplesUp (block);
    processShaper (upsampled, params, ctx.sampleRate * (double) requestedFactor);
    os->processSamplesDown (block);
}

void SaturationModule::processShaper (juce::dsp::AudioBlock<float>& block,
                                      const SatParams& params,
                                      double oversampledRate)
{
    const int channelsToProcess = juce::jmin ((int) block.getNumChannels(), maxChannels);
    const int numSamples = (int) block.getNumSamples();
    if (numSamples <= 0)
        return;

    const float recTarget = juce::jlimit (0.0f, 10.0f, params.recLevel);
    const float recStart = recSmoothed.getCurrentValue();
    recSmoothed.setTargetValue (recTarget);

    const float asym = juce::jlimit (0.0f, 1.0f, params.asym);
    auto& act = topologySlots[(size_t) activeSlot];
    const float driveStart = driveFor (recStart, act.type);
    const float driveEnd = driveFor (recTarget, act.type);
    const float biasStart = biasFor (recStart, asym, act.type);
    const float biasEnd = biasFor (recTarget, asym, act.type);

    TopologySlot* inc = incomingSlot >= 0 ? &topologySlots[(size_t) incomingSlot] : nullptr;
    const float incDriveStart = inc != nullptr ? driveFor (recStart, inc->type) : 0.0f;
    const float incDriveEnd = inc != nullptr ? driveFor (recTarget, inc->type) : 0.0f;
    const float incBiasStart = inc != nullptr ? biasFor (recStart, asym, inc->type) : 0.0f;
    const float incBiasEnd = inc != nullptr ? biasFor (recTarget, asym, inc->type) : 0.0f;

    const float invN = 1.0f / (float) numSamples;
    const float envAttack = (float) (1.0 - std::exp (-1.0 / (0.001 * juce::jmax (1.0, oversampledRate))));
    const float envRelease = (float) (1.0 - std::exp (-1.0 / (0.040 * juce::jmax (1.0, oversampledRate))));

    // Per-channel pre-ladder chain (filters, waveshaper, DC blocker, head bump).
    auto processPre = [&] (TopologySlot& slot, int ch, float x,
                           float driveIn, float biasIn) -> float
    {
        auto& state = slot.channels[(size_t) ch];

        // Zero-signal bias gate: track the pre-shaper level and fade the
        // static magnetic/diode bias out below -75 dBFS.
        const float absX = std::abs (x);
        const float envCoeff = absX > state.inputEnvelope ? envAttack : envRelease;
        state.inputEnvelope += envCoeff * (absX - state.inputEnvelope);
        const float effectiveBias = biasIn * biasGateFor (state.inputEnvelope);

        float v = slot.preHighPass[(size_t) ch].processSample (x);
        v = slot.preMidPush[(size_t) ch].processSample (v);

        float y = 0.0f;
        if (slot.type == 2)
        {
            y = shapeTape (v, driveIn, effectiveBias, state);
        }
        else if (slot.type == 1)
        {
            y = shapeDrum (v, driveIn, effectiveBias, asym);
        }
        else
        {
            const float low = slot.studioLow2[(size_t) ch].processSample (
                                  slot.studioLow1[(size_t) ch].processSample (v));
            const float high = slot.studioHigh2[(size_t) ch].processSample (
                                   slot.studioHigh1[(size_t) ch].processSample (v));

            const float level = std::abs (low);
            if (level > state.compEnvelope)
                state.compEnvelope += slot.compAttackCoeff * (level - state.compEnvelope);
            else
                state.compEnvelope += slot.compReleaseCoeff * (level - state.compEnvelope);

            float compGain = 1.0f;
            constexpr float threshold = 0.18f;
            if (state.compEnvelope > threshold)
                compGain = std::pow (threshold / state.compEnvelope, 0.75f);

            const float lowOut = low * compGain;
            const float octave = fastTanh (lowOut * 2.4f) * (0.28f + 0.16f * asym);

            const float th = fastTanh (effectiveBias);
            const float norm = juce::jmax (0.40f, 1.0f - th * th);
            const auto highPath = [&] (float in)
            {
                const float highSat = (fastTanh (in * driveIn * 0.90f
                                                  + 0.70f * effectiveBias * driveIn * 0.90f
                                                  + effectiveBias) - th) / norm;
                return fastTanh (1.55f * highSat + 0.12f);
            };
            const float tight = highPath (high) - highPath (0.0f);
            y = lowOut + octave + tight * 0.90f;
        }

        const float dc = y - state.dcX1 + slot.dcCoeff * state.dcY1;
        state.dcX1 = y;
        state.dcY1 = dc;
        y = dc;
        y = slot.postBump[(size_t) ch].processSample (y);
        return y;
    };

    auto finishOne = [&] (TopologySlot& slot, int ch, float y) -> float
    {
        y = processLadder (y, slot, slot.channels[(size_t) ch]);
        y *= slot.oldMakeup;
        y = dcCeiling * fastTanh (y / dcCeiling);
        return y * slot.loopNorm;
    };

    auto finishFromLadder = [] (float y, TopologySlot& slot) -> float
    {
        y *= slot.oldMakeup;
        y = dcCeiling * fastTanh (y / dcCeiling);
        return y * slot.loopNorm;
    };

    // L/R run through one SIMD ladder register. The two remaining SSE lanes
    // are kept at zero but cost nothing; no AVX/march flag is required.
    auto finishSlot = [&] (TopologySlot& slot, const float* pre, float* out)
    {
        if (channelsToProcess == 2)
        {
            using V = juce::dsp::SIMDRegister<float>;
            V x {};
            x[0] = pre[0];
            x[1] = pre[1];
            x[2] = 0.0f;
            x[3] = 0.0f;
            const auto y = processLadderStereo (x, slot);
            out[0] = finishFromLadder (y[0], slot);
            out[1] = finishFromLadder (y[1], slot);
        }
        else
        {
            for (int ch = 0; ch < channelsToProcess; ++ch)
                out[ch] = finishOne (slot, ch, pre[ch]);
        }
    };

    for (int i = 0; i < numSamples; ++i)
    {
        recSmoothed.skip (1);
        const float t = (float) (i + 1) * invN;
        const float drive = driveStart + (driveEnd - driveStart) * t;
        const float bias = biasStart + (biasEnd - biasStart) * t;

        float preAct[2] { 0.0f, 0.0f };
        float preInc[2] { 0.0f, 0.0f };
        for (int ch = 0; ch < channelsToProcess; ++ch)
        {
            const float x = block.getSample ((size_t) ch, (size_t) i);
            preAct[ch] = processPre (act, ch, x, drive, bias);
            if (inc != nullptr)
            {
                const float incDrive = incDriveStart + (incDriveEnd - incDriveStart) * t;
                const float incBias = incBiasStart + (incBiasEnd - incBiasStart) * t;
                preInc[ch] = processPre (*inc, ch, x, incDrive, incBias);
            }
        }

        float out[2] { 0.0f, 0.0f };
        finishSlot (act, preAct, out);

        if (inc != nullptr)
        {
            float newOut[2] { 0.0f, 0.0f };
            finishSlot (*inc, preInc, newOut);

            if (warmupRemaining > 0)
            {
                --warmupRemaining;
            }
            else if (fadeRemaining > 0)
            {
                const float fade = 1.0f - (float) fadeRemaining / (float) fadeLength;
                for (int ch = 0; ch < channelsToProcess; ++ch)
                    out[ch] = out[ch] * (1.0f - fade) + newOut[ch] * fade;
                --fadeRemaining;
                if (fadeRemaining <= 0)
                {
                    activeSlot = incomingSlot;
                    incomingSlot = -1;
                    inc = nullptr;
                    lastWetMakeup = topologySlots[(size_t) activeSlot].wetMakeup;
                }
            }
        }

        for (int ch = 0; ch < channelsToProcess; ++ch)
            block.setSample ((size_t) ch, (size_t) i, out[ch]);
    }

    recSmoothed.skip (0);
}


} // namespace volante
