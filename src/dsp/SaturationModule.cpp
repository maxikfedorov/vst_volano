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

    for (int ch = 0; ch < maxChannels; ++ch)
    {
        preHighPass[(size_t) ch].reset();
        preMidPush[(size_t) ch].reset();
        postBump[(size_t) ch].reset();
        studioLow1[(size_t) ch].reset();
        studioLow2[(size_t) ch].reset();
        studioHigh1[(size_t) ch].reset();
        studioHigh2[(size_t) ch].reset();
    }

    channels.fill ({});
    cachedRate = -1.0f;
    cachedPreTightHz = -1.0f;
    cachedMidGainDb = -999.0f;
    cachedBumpDb = -999.0f;
    cachedBumpHz = -1.0f;
    cachedLadderHz = -1.0f;
    cachedType = -1;
    prepared = true;
}

void SaturationModule::reset()
{
    for (auto& os : oversamplers)
        if (os != nullptr)
            os->reset();

    for (int ch = 0; ch < maxChannels; ++ch)
    {
        preHighPass[(size_t) ch].reset();
        preMidPush[(size_t) ch].reset();
        postBump[(size_t) ch].reset();
        studioLow1[(size_t) ch].reset();
        studioLow2[(size_t) ch].reset();
        studioHigh1[(size_t) ch].reset();
        studioHigh2[(size_t) ch].reset();
    }

    channels.fill ({});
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

float SaturationModule::langevin (float x) noexcept
{
    const float ax = std::abs (x);
    if (ax < 1.0e-4f)
        return x / 3.0f;

    const float coth = 1.0f / std::tanh (x);
    return coth - 1.0f / x;
}

void SaturationModule::updateFilters (const SatParams& params, double rate)
{
    const float sr = (float) juce::jmax (8000.0, rate);
    const int effectiveType = (params.topology == 0 && params.type != 0)
                                ? params.type
                                : juce::jlimit (0, 2, params.topology);

    // Tight low cut before the nonlinearity: 85..130 Hz, 12 dB/oct.
    float preHz = params.preTightHz;
    if (effectiveType == 1) preHz += 6.0f;
    if (effectiveType == 2) preHz -= 5.0f;
    preHz = juce::jlimit (85.0f, 130.0f, preHz);

    // Musical mid push: 450..850 Hz, +2..+4 dB.
    const float midHz = effectiveType == 2 ? 760.0f
                      : effectiveType == 1 ? 620.0f
                                           : 700.0f;
    const float midDb = juce::jlimit (2.0f, 4.0f,
                                      2.0f + 0.9f * juce::jlimit (0.0f, 1.0f, params.asym)
                                      + (effectiveType == 1 ? 0.8f : effectiveType == 2 ? 0.3f : 0.5f));

    // Post-drive sub-harmonic / head bump, scaled by drive and ADV_POST_BUMP.
    const float rec = juce::jlimit (0.0f, 10.0f, params.recLevel);
    const float bumpHz = effectiveType == 2 ? 78.0f
                       : effectiveType == 1 ? 70.0f
                                            : 74.0f;
    const float bumpDb = juce::jlimit (4.0f, 12.0f,
                                       3.2f + 0.53f * rec
                                       + 0.35f * juce::jlimit (0.0f, 12.0f, params.postBumpDb)
                                       + (effectiveType == 2 ? 0.8f : 0.0f));

    // Moog-style ladder cutoff collapses with drive: 4.5..9.5 kHz.
    const float fizz = juce::jlimit (3000.0f, 16000.0f, params.fizzHz);
    float ladderHz = fizz * (1.0f - 0.045f * rec);
    if (effectiveType == 2) ladderHz *= 0.55f;
    else if (effectiveType == 1) ladderHz *= 0.61f;
    else ladderHz = juce::jmin (ladderHz, 5200.0f);
    ladderHz = juce::jlimit (4500.0f, juce::jmin (9500.0f, sr * 0.42f), ladderHz);

    const float resonance = effectiveType == 1 ? 0.16f + 0.018f * rec
                                               : 0.12f + 0.012f * rec;
    ladderFeedback = juce::jlimit (0.08f, 0.34f, resonance);
    const float g = std::tan (juce::MathConstants<float>::pi * ladderHz / sr);
    ladderG = g / (1.0f + g);

    dcCoeff = (float) std::exp (-2.0 * juce::MathConstants<double>::pi * 10.0
                                / juce::jmax (1.0, (double) sr));

    const float attackMs = 4.0f;
    const float releaseMs = 120.0f;
    compAttackCoeff = (float) (1.0 - std::exp (-1.0 / (0.001 * attackMs * sr)));
    compReleaseCoeff = (float) (1.0 - std::exp (-1.0 / (0.001 * releaseMs * sr)));

    const bool rateOrTypeChanged = std::abs (sr - cachedRate) > 0.5f
                                || effectiveType != cachedType;

    if (rateOrTypeChanged || std::abs (preHz - cachedPreTightHz) > 0.01f)
    {
        const auto coeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass (sr, preHz, 0.707f);
        for (int ch = 0; ch < maxChannels; ++ch)
            preHighPass[(size_t) ch].coefficients = coeffs;
        cachedPreTightHz = preHz;
    }

    if (rateOrTypeChanged || std::abs (midDb - cachedMidGainDb) > 0.001f)
    {
        const auto coeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter (
            sr, midHz, 0.85f, juce::Decibels::decibelsToGain (midDb));
        for (int ch = 0; ch < maxChannels; ++ch)
            preMidPush[(size_t) ch].coefficients = coeffs;
        cachedMidGainDb = midDb;
    }

    if (rateOrTypeChanged || std::abs (bumpDb - cachedBumpDb) > 0.001f
        || std::abs (bumpHz - cachedBumpHz) > 0.01f)
    {
        const auto coeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter (
            sr, bumpHz, 1.05f, juce::Decibels::decibelsToGain (bumpDb));
        for (int ch = 0; ch < maxChannels; ++ch)
            postBump[(size_t) ch].coefficients = coeffs;
        cachedBumpDb = bumpDb;
        cachedBumpHz = bumpHz;
    }

    if (rateOrTypeChanged || std::abs (ladderHz - cachedLadderHz) > 0.01f)
    {
        const float crossover = 160.0f;
        const auto lowCoeffs = juce::dsp::IIR::Coefficients<float>::makeLowPass (
            sr, crossover, 0.707f);
        const auto highCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass (
            sr, crossover, 0.707f);

        for (int ch = 0; ch < maxChannels; ++ch)
        {
            studioLow1[(size_t) ch].coefficients = lowCoeffs;
            studioLow2[(size_t) ch].coefficients = lowCoeffs;
            studioHigh1[(size_t) ch].coefficients = highCoeffs;
            studioHigh2[(size_t) ch].coefficients = highCoeffs;
        }

        cachedLadderHz = ladderHz;
    }

    cachedRate = sr;
    cachedType = effectiveType;
}

float SaturationModule::shapeTape (float x, float drive, float bias, ChannelState& state) noexcept
{
    // Jiles-Atherton style magnetic domain model. Man is the anhysteretic
    // Langevin curve; Mirr follows it with a direction-dependent lag, which is
    // exactly what produces the visible B/H hysteresis loop and the soft
    // de-spiking of pick attacks.
    constexpr float a = 0.55f;
    constexpr float alpha = 0.42f;
    constexpr float k = 0.16f;
    constexpr float c = 0.18f;

    const float H = drive * (x + 1.35f * bias);
    const float Man = langevin (H / a);

    if (! state.jaInitialised)
    {
        // Cold start: begin on the anhysteretic curve instead of jumping from
        // zero, so the first audio sample cannot produce a switching click.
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

float SaturationModule::shapeDrum (float x, float drive, float bias, float asym) noexcept
{
    // Two-stage asymmetric tube / diode cascade with strong even harmonics.
    const float gain1 = drive * 0.80f;
    const float t1 = std::tanh (bias);
    const float norm1 = juce::jmax (0.35f, 1.0f - t1 * t1);
    const float y1 = (std::tanh (gain1 * (x + 0.55f * bias) + bias) - t1) / norm1;

    const float gain2 = 1.55f + 1.30f * asym;
    const float bias2 = 0.20f + 0.34f * asym;
    const float t2 = std::tanh (bias2);
    const float norm2 = juce::jmax (0.40f, 1.0f - t2 * t2);
    const float y2 = (std::tanh (gain2 * y1 + bias2) - t2) / norm2;

    return y2 * 0.82f;
}

float SaturationModule::processLadder (float x, ChannelState& state) noexcept
{
    // Stilson/Smith style 4-pole ladder with a soft feedback path.
    float input = std::tanh (x - ladderFeedback * state.ladder[3]);

    for (int pole = 0; pole < 4; ++pole)
    {
        auto& z = state.ladder[(size_t) pole];
        const float v = (input - z) * ladderG;
        const float out = v + z;
        z = out + v;
        input = out;
    }

    // Resonant ladders lose low-end as feedback rises. Compensate the DC
    // loss so the sub-bump stays monolithic instead of thinning out.
    return input * (1.0f + 0.80f * ladderFeedback);
}

void SaturationModule::processShaper (juce::dsp::AudioBlock<float>& block,
                                      const SatParams& params,
                                      double oversampledRate)
{
    const int channelsToProcess = juce::jmin ((int) block.getNumChannels(), maxChannels);
    const int numSamples = (int) block.getNumSamples();

    updateFilters (params, oversampledRate);

    const int effectiveType = (params.topology == 0 && params.type != 0)
                                ? params.type
                                : juce::jlimit (0, 2, params.topology);

    const float rec = juce::jlimit (0.0f, 10.0f, params.recLevel);
    const float asym = juce::jlimit (0.0f, 1.0f, params.asym);

    float typeDrive = 1.0f;
    float baseBias = 0.16f + 0.16f * asym;
    if (effectiveType == 1)
    {
        typeDrive = 1.25f;
        baseBias = 0.42f + 0.30f * asym;
    }
    else if (effectiveType == 2)
    {
        typeDrive = 1.10f;
        baseBias = 0.28f + 0.10f * asym;
    }

    const float drive = std::pow (10.0f, rec * 1.8f / 20.0f) * typeDrive;
    // The classic drive^-0.78 peak compensation plus a drive^0.58 density
    // lift. The lift is what keeps the body and sustain growing as Rec Level
    // rises, instead of shrinking the signal under strict peak normalisation.
    const float driveLift = std::pow (juce::jmax (0.10f, rec) / 3.0f, -0.17f);
    const float makeup = std::pow (juce::jmax (1.0f, drive), -0.78f)
                       * std::pow (juce::jmax (1.0f, drive), 0.70f)
                       * 0.80f
                       * driveLift;
    const float recScale = juce::jlimit (0.35f, 1.0f, rec / 2.0f);
    const float bias = juce::jlimit (0.0f, 0.80f, baseBias * recScale);

    for (int i = 0; i < numSamples; ++i)
    {
        for (int ch = 0; ch < channelsToProcess; ++ch)
        {
            auto& state = channels[(size_t) ch];

            float x = block.getSample ((size_t) ch, (size_t) i);
            x = preHighPass[(size_t) ch].processSample (x);
            x = preMidPush[(size_t) ch].processSample (x);

            float y = 0.0f;
            if (effectiveType == 2)
            {
                y = shapeTape (x, drive, bias, state);
            }
            else if (effectiveType == 1)
            {
                y = shapeDrum (x, drive, bias, asym);
            }
            else
            {
                // Studio filters are per channel; temporarily bind this
                // channel's filters through a small local lambda-free path.
                const float low = studioLow2[(size_t) ch].processSample (
                                      studioLow1[(size_t) ch].processSample (x));
                const float high = studioHigh2[(size_t) ch].processSample (
                                       studioHigh1[(size_t) ch].processSample (x));

                const float level = std::abs (low);
                if (level > state.compEnvelope)
                    state.compEnvelope += compAttackCoeff * (level - state.compEnvelope);
                else
                    state.compEnvelope += compReleaseCoeff * (level - state.compEnvelope);

                float compGain = 1.0f;
                constexpr float threshold = 0.18f;
                if (state.compEnvelope > threshold)
                    compGain = std::pow (threshold / state.compEnvelope, 0.75f);

                const float lowOut = low * compGain;
                const float octave = std::tanh (lowOut * 2.4f) * (0.28f + 0.16f * asym);

                const float t = std::tanh (bias);
                const float norm = juce::jmax (0.40f, 1.0f - t * t);
                const float highSat = (std::tanh (high * drive * 0.90f
                                                  + 0.70f * bias * drive * 0.90f
                                                  + bias) - t) / norm;
                const float tight = std::tanh (1.55f * highSat + 0.12f);

                y = lowOut + octave + tight * 0.90f;
            }

            // 10 Hz DC blocker after the nonlinearity.
            const float dc = y - state.dcX1 + dcCoeff * state.dcY1;
            state.dcX1 = y;
            state.dcY1 = dc;
            y = dc;

            // Post-drive monolithic low end.
            y = postBump[(size_t) ch].processSample (y);

            // 24 dB/oct nonlinear ladder: slurs the upper fizz into velvet.
            y = processLadder (y, state);

            // Musical auto-gain and a transparent -0.5 dBFS ceiling.
            y *= makeup;
            y = dcCeiling * std::tanh (y / dcCeiling);

            block.setSample ((size_t) ch, (size_t) i, y);
        }
    }
}

void SaturationModule::process (juce::dsp::AudioBlock<float>& block, const SatParams& params)
{
    if (! prepared || block.getNumSamples() == 0 || block.getNumChannels() == 0)
        return;

    // Rec Level 0 is the clean setting: bypass the entire drive tone-shaping
    // stage, including its filters and oversampling latency.
    if (params.recLevel <= 0.001f)
        return;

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

} // namespace volante
