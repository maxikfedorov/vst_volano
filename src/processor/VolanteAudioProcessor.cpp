#include "processor/VolanteAudioProcessor.h"
#include "processor/ParameterLayout.h"
#include "processor/ParameterIDs.h"
#include "processor/VolanteAudioProcessorEditor.h"
#include <cmath>

namespace volante
{

VolanteAudioProcessor::VolanteAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, &undoManager, "PARAMETERS", createParameterLayout())
{
}

void VolanteAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock, getTotalNumOutputChannels());
    engine.setParameters (readParameterSnapshot());
    setLatencySamples (engine.getLatencySamples());

    currentSampleRate = sampleRate > 0.0 ? sampleRate : 48000.0;
    const double blockSeconds = juce::jmax (1, samplesPerBlock) / currentSampleRate;
    meterAttackCoeff = (float) (1.0 - std::exp (-blockSeconds / 0.001));
    meterReleaseCoeff = (float) (1.0 - std::exp (-blockSeconds / 0.300));
    meterRmsCoeff = (float) (1.0 - std::exp (-blockSeconds / 0.300));

    inputPeakEnv = outputPeakEnv = inputRmsEnv = outputRmsEnv = 0.0f;
    inputMeterDb.store (-100.0f, std::memory_order_relaxed);
    outputMeterDb.store (-100.0f, std::memory_order_relaxed);
    inputRmsDb.store (-100.0f, std::memory_order_relaxed);
    outputRmsDb.store (-100.0f, std::memory_order_relaxed);
}

void VolanteAudioProcessor::releaseResources()
{
    engine.reset();
}

void VolanteAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                          juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    juce::ignoreUnused (midi);

    const int totalOut = getTotalNumOutputChannels();
    for (int ch = getTotalNumInputChannels(); ch < totalOut; ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    auto snapshot = readParameterSnapshot();
    if (auto* playHead = getPlayHead())
        if (auto position = playHead->getPosition())
        {
            if (auto bpm = position->getBpm())
                snapshot.hostBpm = (float) juce::jlimit (20.0, 400.0, *bpm);

            if (auto ppq = position->getPpqPosition())
            {
                snapshot.hostPpq = *ppq;
                snapshot.hostPpqValid = position->getIsPlaying();
            }
        }

    engine.setParameters (snapshot);

    const int latency = engine.getLatencySamples();
    if (latency != getLatencySamples())
        setLatencySamples (latency);

    const int numSamples = buffer.getNumSamples();
    const int meterChannels = juce::jmin (2, buffer.getNumChannels());

    float inPeak = 0.0f;
    double inSumSq = 0.0;
    for (int ch = 0; ch < meterChannels; ++ch)
    {
        const auto* data = buffer.getReadPointer (ch);
        for (int i = 0; i < numSamples; ++i)
        {
            const float v = data[i];
            inPeak = juce::jmax (inPeak, std::abs (v));
            inSumSq += (double) v * (double) v;
        }
    }
    const float inRms = (float) std::sqrt (inSumSq / (double) juce::jmax (1, numSamples * meterChannels));

    engine.process (buffer);

    float outPeak = 0.0f;
    double outSumSq = 0.0;
    for (int ch = 0; ch < meterChannels; ++ch)
    {
        const auto* data = buffer.getReadPointer (ch);
        for (int i = 0; i < numSamples; ++i)
        {
            const float v = data[i];
            outPeak = juce::jmax (outPeak, std::abs (v));
            outSumSq += (double) v * (double) v;
        }
    }
    const float outRms = (float) std::sqrt (outSumSq / (double) juce::jmax (1, numSamples * meterChannels));

    updateMeter (inPeak, inRms, false);
    updateMeter (outPeak, outRms, true);
}

void VolanteAudioProcessor::updateMeter (float blockPeak, float blockRms, bool output)
{
    auto smooth = [] (float& env, float target, float attack, float release, float rmsCoeff)
    {
        const float coeff = target > env ? attack : release;
        env += coeff * (target - env);
        juce::ignoreUnused (rmsCoeff);
    };

    if (output)
    {
        smooth (outputPeakEnv, blockPeak, meterAttackCoeff, meterReleaseCoeff, meterRmsCoeff);
        smooth (outputRmsEnv, blockRms, meterAttackCoeff, meterRmsCoeff, meterRmsCoeff);
        outputMeterDb.store (juce::Decibels::gainToDecibels (outputPeakEnv, -100.0f),
                             std::memory_order_relaxed);
        outputRmsDb.store (juce::Decibels::gainToDecibels (outputRmsEnv, -100.0f),
                           std::memory_order_relaxed);
    }
    else
    {
        smooth (inputPeakEnv, blockPeak, meterAttackCoeff, meterReleaseCoeff, meterRmsCoeff);
        smooth (inputRmsEnv, blockRms, meterAttackCoeff, meterRmsCoeff, meterRmsCoeff);
        inputMeterDb.store (juce::Decibels::gainToDecibels (inputPeakEnv, -100.0f),
                            std::memory_order_relaxed);
        inputRmsDb.store (juce::Decibels::gainToDecibels (inputRmsEnv, -100.0f),
                          std::memory_order_relaxed);
    }
}

juce::AudioProcessorEditor* VolanteAudioProcessor::createEditor()
{
    return new VolanteAudioProcessorEditor (*this);
}

void VolanteAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void VolanteAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

float VolanteAudioProcessor::getParameterValue (const char* id) const
{
    if (auto* p = apvts.getRawParameterValue (id))
        return p->load();
    return 0.0f;
}

ParameterSnapshot VolanteAudioProcessor::readParameterSnapshot() const
{
    using namespace params;
    ParameterSnapshot s;

    s.recLevel  = getParameterValue (P_REC_LVL);
    s.mech      = getParameterValue (P_MECH);
    s.wear      = getParameterValue (P_WEAR);
    s.lowCut    = getParameterValue (P_LOW_CUT);
    s.timeMs    = getParameterValue (P_TIME);
    s.spacing   = getParameterValue (P_SPACING);
    s.repeatsPct= getParameterValue (P_REPEATS);
    s.spring    = getParameterValue (P_SPRING);
    s.echoLevel = getParameterValue (P_ECHO_LVL);
    s.mixPct     = getParameterValue (P_MIX);
    s.outputDb   = getParameterValue (P_OUTPUT);
    s.syncDivision = juce::roundToInt (getParameterValue (P_SYNC_DIV));
    s.warpOn     = getParameterValue (P_WARP_ON) > 0.5f;
    s.warpAmount = getParameterValue (P_WARP_AMOUNT);
    s.warpSpeed  = getParameterValue (P_WARP_SPEED);
    s.warpMode   = juce::roundToInt (getParameterValue (P_WARP_MODE));
    s.warpSyncDivision = juce::roundToInt (getParameterValue (P_WARP_SYNC_DIV));
    s.ppongMode  = juce::roundToInt (getParameterValue (P_PPONG_MODE));

    s.speed = juce::roundToInt (getParameterValue (P_SPEED));
    s.type  = juce::roundToInt (getParameterValue (P_TYPE));

    s.headPlayMode = {
        juce::roundToInt (getParameterValue (H_PB_1)),
        juce::roundToInt (getParameterValue (H_PB_2)),
        juce::roundToInt (getParameterValue (H_PB_3)),
        juce::roundToInt (getParameterValue (H_PB_4))
    };
    s.headFeedback = {
        getParameterValue (H_FB_1) > 0.5f,
        getParameterValue (H_FB_2) > 0.5f,
        getParameterValue (H_FB_3) > 0.5f,
        getParameterValue (H_FB_4) > 0.5f
    };
    s.headPan = {
        getParameterValue (H_PAN_1),
        getParameterValue (H_PAN_2),
        getParameterValue (H_PAN_3),
        getParameterValue (H_PAN_4)
    };

    s.fsOn  = getParameterValue (FS_ON) > 0.5f;
    s.fsFav = getParameterValue (FS_FAV) > 0.5f;

    s.satTopology = juce::roundToInt (getParameterValue (ADV_SAT_TOPOLOGY));
    s.satAsym     = getParameterValue (ADV_SAT_ASYM);
    s.preTightHz  = getParameterValue (ADV_PRE_TIGHT);
    s.postBumpDb  = getParameterValue (ADV_POST_BUMP);
    s.fizzHz      = getParameterValue (ADV_FIZZ_TAME);

    s.wowDepth     = getParameterValue (ADV_WOW_DEPTH);
    s.wowRate      = getParameterValue (ADV_WOW_RATE);
    s.flutterDepth = getParameterValue (ADV_FLUTTER_DEPTH);
    s.crinkle      = getParameterValue (ADV_CRINKLE);
    s.azimuth      = getParameterValue (ADV_AZIMUTH);

    s.headGainDb = {
        getParameterValue (ADV_H1_GAIN),
        getParameterValue (ADV_H2_GAIN),
        getParameterValue (ADV_H3_GAIN),
        getParameterValue (ADV_H4_GAIN)
    };
    s.headOffsetMs = {
        getParameterValue (ADV_H1_OFFSET),
        getParameterValue (ADV_H2_OFFSET),
        getParameterValue (ADV_H3_OFFSET),
        getParameterValue (ADV_H4_OFFSET)
    };

    s.spaceMode = juce::roundToInt (getParameterValue (ADV_SPACE_MODE));
    s.smear     = getParameterValue (ADV_SMEAR);
    s.ducking   = getParameterValue (ADV_DUCKING);

    s.oversample = juce::roundToInt (getParameterValue (SYS_OVERSAMPLE));
    s.killDry    = getParameterValue (SYS_KILL_DRY) > 0.5f;
    s.tempoSync  = getParameterValue (SYS_TEMPO_SYNC) > 0.5f;

    return s;
}

} // namespace volante
