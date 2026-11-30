#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_core/juce_core.h>
#include <iostream>
#include <iomanip>
#include <vector>
#include <algorithm>
#include <cmath>

#include "dsp/VolanteEngine.h"
#include "dsp/MultiHeadDelayLine.h"
#include "processor/ParameterIDs.h"
#include "dsp/TempoSync.h"

namespace
{
void printUsage()
{
    std::cout
        << "volante_cli - offline VolanteClone renderer\n\n"
        << "Usage:\n"
        << "  volante_cli --input in.wav --output out.wav [options]\n\n"
        << "Options:\n"
        << "  --block N             processing block size (default 512)\n"
        << "  --bypass              start with FS_ON = false (soft bypass)\n"
        << "  --bits 24|32          output bit depth (default 24)\n"
        << "  --param ID=VALUE      set any APVTS parameter (repeatable)\n"
        << "  --sweep ID=START:END  linear parameter sweep across the output\n"
        << "  --event SEC ID=VALUE  apply a parameter change at an exact time\n"
        << "  --tail SECONDS        append a silent tail for delay/feedback decay\n"
        << "  --warmup SECONDS      process silence before the input (settle smoothers)\n"
        << "  --bpm BPM             host tempo for SYS_TEMPO_SYNC (default 120)\n"
        << "  --selftest-lagrange   print Lagrange coefficient self-test and exit\n"
        << "  --quiet               only print the JSON summary\n\n"
        << "Examples:\n"
        << "  volante_cli --input impulse.wav --output out.wav \\\n"
        << "      --param P_TIME=400 --param P_SPACING=2 --param P_REPEATS=0 \\\n"
        << "      --param P_ECHO_LVL=0 --param P_MIX=100 --param SYS_KILL_DRY=1 --tail 2\n";
}

bool applyParameter (volante::ParameterSnapshot& s, const juce::String& id, float v)
{
    using namespace volante::params;

    auto clamp = [] (float x, float lo, float hi) { return juce::jlimit (lo, hi, x); };

    if (id == P_REC_LVL)  { s.recLevel = clamp (v, 0.0f, 10.0f); return true; }
    if (id == P_MECH)     { s.mech = clamp (v, 0.0f, 10.0f); return true; }
    if (id == P_WEAR)     { s.wear = clamp (v, 0.0f, 10.0f); return true; }
    if (id == P_LOW_CUT)  { s.lowCut = clamp (v, 0.0f, 10.0f); return true; }
    if (id == P_TIME)     { s.timeMs = clamp (v, 50.0f, 2000.0f); return true; }
    if (id == P_SPACING)  { s.spacing = clamp (v, 0.0f, 3.0f); return true; }
    if (id == P_SPEED)    { s.speed = juce::jlimit (0, 2, juce::roundToInt (v)); return true; }
    if (id == P_TYPE)     { s.type = juce::jlimit (0, 2, juce::roundToInt (v)); return true; }
    if (id == P_REPEATS)  { s.repeatsPct = clamp (v, 0.0f, 120.0f); return true; }
    if (id == P_SPRING)   { s.spring = clamp (v, 0.0f, 10.0f); return true; }
    if (id == P_ECHO_LVL) { s.echoLevel = clamp (v, -12.0f, 6.0f); return true; }
    if (id == P_MIX)      { s.mixPct = clamp (v, 0.0f, 100.0f); return true; }
    if (id == P_OUTPUT)   { s.outputDb = clamp (v, -24.0f, 12.0f); return true; }
    if (id == P_SYNC_DIV) { s.syncDivision = juce::jlimit (0, volante::tempo::numDivisions - 1, juce::roundToInt (v)); return true; }
    if (id == P_WARP_ON)  { s.warpOn = v > 0.5f; return true; }
    if (id == P_WARP_AMOUNT) { s.warpAmount = clamp (v, 0.0f, 10.0f); return true; }
    if (id == P_WARP_SPEED)  { s.warpSpeed = clamp (v, 0.05f, 2.0f); return true; }
    if (id == P_WARP_MODE)   { s.warpMode = juce::jlimit (0, 2, juce::roundToInt (v)); return true; }
    if (id == P_WARP_SYNC_DIV) { s.warpSyncDivision = juce::jlimit (0, volante::tempo::numDivisions - 1, juce::roundToInt (v)); return true; }
    if (id == P_PPONG_MODE)    { s.ppongMode = juce::jlimit (0, 2, juce::roundToInt (v)); return true; }

    if (id == H_PB_1) { s.headPlayMode[0] = juce::jlimit (0, 2, juce::roundToInt (v)); return true; }
    if (id == H_PB_2) { s.headPlayMode[1] = juce::jlimit (0, 2, juce::roundToInt (v)); return true; }
    if (id == H_PB_3) { s.headPlayMode[2] = juce::jlimit (0, 2, juce::roundToInt (v)); return true; }
    if (id == H_PB_4) { s.headPlayMode[3] = juce::jlimit (0, 2, juce::roundToInt (v)); return true; }

    if (id == H_FB_1) { s.headFeedback[0] = v > 0.5f; return true; }
    if (id == H_FB_2) { s.headFeedback[1] = v > 0.5f; return true; }
    if (id == H_FB_3) { s.headFeedback[2] = v > 0.5f; return true; }
    if (id == H_FB_4) { s.headFeedback[3] = v > 0.5f; return true; }

    if (id == H_PAN_1) { s.headPan[0] = clamp (v, -1.0f, 1.0f); return true; }
    if (id == H_PAN_2) { s.headPan[1] = clamp (v, -1.0f, 1.0f); return true; }
    if (id == H_PAN_3) { s.headPan[2] = clamp (v, -1.0f, 1.0f); return true; }
    if (id == H_PAN_4) { s.headPan[3] = clamp (v, -1.0f, 1.0f); return true; }

    if (id == FS_ON)  { s.fsOn = v > 0.5f; return true; }
    if (id == FS_FAV) { s.fsFav = v > 0.5f; return true; }
    if (id == FS_TAP) { return true; } // trigger only, no persistent DSP state

    if (id == ADV_SAT_TOPOLOGY) { s.satTopology = juce::jlimit (0, 2, juce::roundToInt (v)); return true; }
    if (id == ADV_SAT_ASYM)     { s.satAsym = clamp (v, 0.0f, 1.0f); return true; }
    if (id == ADV_PRE_TIGHT)    { s.preTightHz = clamp (v, 20.0f, 300.0f); return true; }
    if (id == ADV_POST_BUMP)    { s.postBumpDb = clamp (v, 0.0f, 12.0f); return true; }
    if (id == ADV_FIZZ_TAME)    { s.fizzHz = clamp (v, 3000.0f, 16000.0f); return true; }

    if (id == ADV_WOW_DEPTH)     { s.wowDepth = clamp (v, 0.0f, 10.0f); return true; }
    if (id == ADV_WOW_RATE)      { s.wowRate = clamp (v, 0.2f, 2.0f); return true; }
    if (id == ADV_FLUTTER_DEPTH) { s.flutterDepth = clamp (v, 0.0f, 10.0f); return true; }
    if (id == ADV_CRINKLE)       { s.crinkle = clamp (v, 0.0f, 10.0f); return true; }
    if (id == ADV_AZIMUTH)       { s.azimuth = clamp (v, 0.0f, 10.0f); return true; }

    if (id == ADV_H1_GAIN) { s.headGainDb[0] = clamp (v, -24.0f, 6.0f); return true; }
    if (id == ADV_H2_GAIN) { s.headGainDb[1] = clamp (v, -24.0f, 6.0f); return true; }
    if (id == ADV_H3_GAIN) { s.headGainDb[2] = clamp (v, -24.0f, 6.0f); return true; }
    if (id == ADV_H4_GAIN) { s.headGainDb[3] = clamp (v, -24.0f, 6.0f); return true; }

    if (id == ADV_H1_OFFSET) { s.headOffsetMs[0] = clamp (v, -25.0f, 25.0f); return true; }
    if (id == ADV_H2_OFFSET) { s.headOffsetMs[1] = clamp (v, -25.0f, 25.0f); return true; }
    if (id == ADV_H3_OFFSET) { s.headOffsetMs[2] = clamp (v, -25.0f, 25.0f); return true; }
    if (id == ADV_H4_OFFSET) { s.headOffsetMs[3] = clamp (v, -25.0f, 25.0f); return true; }

    if (id == ADV_SPACE_MODE) { s.spaceMode = juce::jlimit (0, 2, juce::roundToInt (v)); return true; }
    if (id == ADV_SMEAR)      { s.smear = clamp (v, 0.0f, 10.0f); return true; }
    if (id == ADV_DUCKING)    { s.ducking = clamp (v, 0.0f, 10.0f); return true; }

    if (id == SYS_OVERSAMPLE) { s.oversample = juce::jlimit (0, 3, juce::roundToInt (v)); return true; }
    if (id == SYS_KILL_DRY)   { s.killDry = v > 0.5f; return true; }
    if (id == SYS_TEMPO_SYNC) { s.tempoSync = v > 0.5f; return true; }

    return false;
}

struct ParameterSpec
{
    juce::String id;
    float value = 0.0f;
};

struct SweepSpec
{
    juce::String id;
    float start = 0.0f;
    float end = 0.0f;
};

struct EventSpec
{
    double timeSeconds = 0.0;
    juce::String id;
    float value = 0.0f;
};

void printLagrangeSelfTest()
{
    using volante::MultiHeadDelayLine;

    std::cout << std::setprecision (12);
    std::cout << "{\n  \"coefficients\": [\n";

    for (int i = 0; i <= 10; ++i)
    {
        const float frac = (float) i / 10.0f;
        const auto c = MultiHeadDelayLine::lagrangeCoefficients (frac);
        const float sum = c[0] + c[1] + c[2] + c[3];
        std::cout << "    { \"frac\": " << frac
                  << ", \"c\": [" << c[0] << ", " << c[1] << ", " << c[2] << ", " << c[3] << "]"
                  << ", \"sum\": " << sum << " }"
                  << (i == 10 ? "" : ",") << "\n";
    }

    const auto zero = MultiHeadDelayLine::lagrangeCoefficients (0.0f);
    std::cout << "  ],\n"
              << "  \"zero_frac\": [" << zero[0] << ", " << zero[1] << ", " << zero[2] << ", " << zero[3] << "],\n"
              << "  \"zero_is_exact\": " << ((zero[0] == 0.0f && zero[1] == 1.0f
                                               && zero[2] == 0.0f && zero[3] == 0.0f) ? "true" : "false")
              << "\n}\n";
}
} // namespace

int main (int argc, char** argv)
{
    juce::String inputPath, outputPath;
    int blockSize = 512;
    int bits = 24;
    bool bypass = false;
    bool quiet = false;
    bool lagrangeSelfTest = false;
    double tailSeconds = 0.0;
    double warmupSeconds = 0.0;
    double hostBpm = 120.0;
    std::vector<ParameterSpec> parameterSpecs;
    std::vector<SweepSpec> sweepSpecs;
    std::vector<EventSpec> events;

    for (int i = 1; i < argc; ++i)
    {
        const juce::String arg (argv[i]);
        auto next = [&]() -> juce::String { return i + 1 < argc ? juce::String (argv[++i]) : juce::String(); };

        if (arg == "--input")        inputPath = next();
        else if (arg == "--output")  outputPath = next();
        else if (arg == "--block")   blockSize = juce::jlimit (16, 8192, next().getIntValue());
        else if (arg == "--bits")    bits = next().getIntValue() == 32 ? 32 : 24;
        else if (arg == "--bypass")  bypass = true;
        else if (arg == "--quiet")   quiet = true;
        else if (arg == "--tail")    tailSeconds = juce::jmax (0.0, next().getDoubleValue());
        else if (arg == "--warmup")  warmupSeconds = juce::jmax (0.0, next().getDoubleValue());
        else if (arg == "--bpm")     hostBpm = juce::jlimit (20.0, 400.0, next().getDoubleValue());
        else if (arg == "--selftest-lagrange") lagrangeSelfTest = true;
        else if (arg == "--param")
        {
            const auto spec = next();
            const int eq = spec.indexOfChar ('=');
            if (eq <= 0)
            {
                std::cerr << "Bad --param (expected ID=VALUE): " << spec << "\n";
                return 2;
            }
            parameterSpecs.push_back ({ spec.substring (0, eq), spec.substring (eq + 1).getFloatValue() });
        }
        else if (arg == "--event")
        {
            const auto time = next().getDoubleValue();
            const auto spec = next();
            const int eq = spec.indexOfChar ('=');
            if (eq <= 0)
            {
                std::cerr << "Bad --event (expected ID=VALUE): " << spec << "\n";
                return 2;
            }
            events.push_back ({ time, spec.substring (0, eq), spec.substring (eq + 1).getFloatValue() });
        }
        else if (arg == "--sweep")
        {
            const auto spec = next();
            const int eq = spec.indexOfChar ('=');
            const int colon = spec.indexOfChar (':');
            if (eq <= 0 || colon <= eq)
            {
                std::cerr << "Bad --sweep (expected ID=START:END): " << spec << "\n";
                return 2;
            }
            SweepSpec sw;
            sw.id = spec.substring (0, eq);
            sw.start = spec.substring (eq + 1, colon).getFloatValue();
            sw.end = spec.substring (colon + 1).getFloatValue();
            sweepSpecs.push_back (sw);
        }
        else if (arg == "--help" || arg == "-h") { printUsage(); return 0; }
        else { std::cerr << "Unknown argument: " << arg << "\n"; printUsage(); return 2; }
    }

    if (lagrangeSelfTest)
    {
        printLagrangeSelfTest();
        return 0;
    }

    if (inputPath.isEmpty() || outputPath.isEmpty())
    {
        printUsage();
        return 2;
    }

    juce::AudioFormatManager formats;
    formats.registerBasicFormats();

    auto inFile = juce::File::getCurrentWorkingDirectory().getChildFile (inputPath);
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (inFile));
    if (reader == nullptr)
    {
        std::cerr << "Cannot read input: " << inFile.getFullPathName() << "\n";
        return 3;
    }

    const int sourceChannels = (int) reader->numChannels;
    const juce::int64 inputFrames = reader->lengthInSamples;
    const double sampleRate = reader->sampleRate;

    if (sourceChannels <= 0 || inputFrames <= 0)
    {
        std::cerr << "Empty input: " << inFile.getFullPathName() << "\n";
        return 3;
    }

    // The pedal is a stereo effect. Mono test signals are up-mixed so the
    // constant-power head panning is exercised in the offline renderer too.
    const int channels = juce::jmax (2, sourceChannels);

    juce::AudioBuffer<float> source (sourceChannels, (int) inputFrames);
    reader->read (&source, 0, (int) inputFrames, 0, true, true);

    const juce::int64 tailFrames = (juce::int64) std::llround (tailSeconds * sampleRate);
    const juce::int64 outputFrames = inputFrames + tailFrames;

    juce::AudioBuffer<float> buffer (channels, (int) outputFrames);
    buffer.clear();

    for (int ch = 0; ch < channels; ++ch)
        buffer.copyFrom (ch, 0, source, juce::jmin (ch, sourceChannels - 1), 0, (int) inputFrames);

    volante::VolanteEngine engine;
    engine.prepare (sampleRate, blockSize, channels);

    volante::ParameterSnapshot snapshot;
    snapshot.fsOn = ! bypass;
    snapshot.hostBpm = (float) hostBpm;

    for (const auto& p : parameterSpecs)
    {
        if (! applyParameter (snapshot, p.id, p.value))
        {
            std::cerr << "Unknown parameter: " << p.id << "\n";
            return 2;
        }
    }

    for (const auto& sw : sweepSpecs)
    {
        if (! applyParameter (snapshot, sw.id, sw.start))
        {
            std::cerr << "Unknown sweep parameter: " << sw.id << "\n";
            return 2;
        }
    }

    std::sort (events.begin(), events.end(),
               [] (const EventSpec& a, const EventSpec& b) { return a.timeSeconds < b.timeSeconds; });

    engine.setParameters (snapshot);

    const auto startMs = juce::Time::getMillisecondCounterHiRes();

    // Optional silence pre-roll: settles feedback/smoothing without polluting
    // the rendered file.
    const juce::int64 warmupFrames = (juce::int64) std::llround (warmupSeconds * sampleRate);
    if (warmupFrames > 0)
    {
        juce::AudioBuffer<float> warm (channels, blockSize);
        warm.clear();

        for (juce::int64 start = 0; start < warmupFrames; start += blockSize)
        {
            const int n = (int) juce::jmin ((juce::int64) blockSize, warmupFrames - start);
            juce::AudioBuffer<float> block (warm.getArrayOfWritePointers(), channels, 0, n);
            engine.process (block);
        }
    }

    size_t nextEvent = 0;
    for (juce::int64 start = 0; start < outputFrames; start += blockSize)
    {
        const int n = (int) juce::jmin ((juce::int64) blockSize, outputFrames - start);
        const double nowSeconds = (double) start / sampleRate;

        while (nextEvent < events.size() && events[nextEvent].timeSeconds <= nowSeconds)
        {
            applyParameter (snapshot, events[nextEvent].id, events[nextEvent].value);
            engine.setParameters (snapshot);
            ++nextEvent;
        }

        if (! sweepSpecs.empty())
        {
            const float progress = (float) ((double) start / (double) juce::jmax ((juce::int64) 1, outputFrames));
            for (const auto& sw : sweepSpecs)
                applyParameter (snapshot, sw.id, sw.start + (sw.end - sw.start) * progress);
            engine.setParameters (snapshot);
        }

        juce::AudioBuffer<float> block (buffer.getArrayOfWritePointers(), channels, (int) start, n);
        engine.process (block);
    }

    const auto elapsedMs = juce::Time::getMillisecondCounterHiRes() - startMs;

    auto outFile = juce::File::getCurrentWorkingDirectory().getChildFile (outputPath);
    outFile.getParentDirectory().createDirectory();
    outFile.deleteFile();

    auto stream = outFile.createOutputStream();
    if (stream == nullptr)
    {
        std::cerr << "Cannot create output: " << outFile.getFullPathName() << "\n";
        return 4;
    }

    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> writer (
        wav.createWriterFor (stream.get(), sampleRate, (unsigned int) channels, bits, {}, 0));
    if (writer == nullptr)
    {
        std::cerr << "Cannot create WAV writer\n";
        return 5;
    }

    // The writer owns the stream from this point.
    stream.release();
    writer->writeFromAudioSampleBuffer (buffer, 0, (int) outputFrames);
    writer.reset();

    float peak = 0.0f;
    double sumSq = 0.0;
    int clipped = 0;
    int nonFinite = 0;
    for (int ch = 0; ch < channels; ++ch)
    {
        const auto* data = buffer.getReadPointer (ch);
        for (int i = 0; i < (int) outputFrames; ++i)
        {
            const float v = data[i];
            if (! std::isfinite (v))
                ++nonFinite;
            peak = juce::jmax (peak, std::abs (v));
            sumSq += (double) v * (double) v;
            if (std::abs (v) > 1.0f)
                ++clipped;
        }
    }

    const double rms = std::sqrt (sumSq / (double) juce::jmax (1, (int) (outputFrames * channels)));
    const double duration = (double) outputFrames / sampleRate;

    if (! quiet)
        std::cout << "Rendered " << inFile.getFileName() << " -> " << outFile.getFileName() << "\n";

    std::cout << "{\n"
              << "  \"input\": \"" << inFile.getFullPathName().replace ("\\", "\\\\") << "\",\n"
              << "  \"output\": \"" << outFile.getFullPathName().replace ("\\", "\\\\") << "\",\n"
              << "  \"sample_rate\": " << sampleRate << ",\n"
              << "  \"channels\": " << channels << ",\n"
              << "  \"frames\": " << outputFrames << ",\n"
              << "  \"duration_s\": " << juce::String (duration, 6) << ",\n"
              << "  \"tail_seconds\": " << juce::String (tailSeconds, 3) << ",\n"
              << "  \"warmup_seconds\": " << juce::String (warmupSeconds, 3) << ",\n"
              << "  \"block_size\": " << blockSize << ",\n"
              << "  \"bits\": " << bits << ",\n"
              << "  \"bypass\": " << (bypass ? "true" : "false") << ",\n"
              << "  \"render_ms\": " << juce::String (elapsedMs, 3) << ",\n"
              << "  \"realtime_factor\": " << juce::String (elapsedMs / (duration * 1000.0), 4) << ",\n"
              << "  \"latency_samples\": " << engine.getLatencySamples() << ",\n"
              << "  \"sleep_seconds\": " << juce::String (engine.getSleepSeconds(), 6) << ",\n"
              << "  \"host_bpm\": " << juce::String (hostBpm, 4) << ",\n"
              << "  \"effective_time_ms\": " << juce::String (engine.getEffectiveTimeMs(), 6) << ",\n"
              << "  \"head_delays_ms\": [" << engine.getHeadDelayMs (0) << ", "
              << engine.getHeadDelayMs (1) << ", " << engine.getHeadDelayMs (2) << ", "
              << engine.getHeadDelayMs (3) << "],\n"
              << "  \"peak_dbfs\": " << (peak > 0.0f ? juce::String (20.0 * std::log10 (peak), 3) : juce::String ("null")) << ",\n"
              << "  \"rms_dbfs\": " << (rms > 0.0 ? juce::String (20.0 * std::log10 (rms), 3) : juce::String ("null")) << ",\n"
              << "  \"non_finite_samples\": " << nonFinite << ",\n"
              << "  \"clipped_samples\": " << clipped << "\n"
              << "}" << std::endl;

    return nonFinite == 0 ? 0 : 6;
}
