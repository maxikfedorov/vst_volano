#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_core/juce_core.h>
#include <iostream>

#include "dsp/VolanteEngine.h"

namespace
{
void printUsage()
{
    std::cout
        << "volante_cli - offline VolanteClone renderer\n\n"
        << "Usage:\n"
        << "  volante_cli --input in.wav --output out.wav [options]\n\n"
        << "Options:\n"
        << "  --block N        processing block size (default 512)\n"
        << "  --bypass         start with FS_ON = false (soft bypass)\n"
        << "  --bits 24|32     output bit depth (default 24)\n"
        << "  --quiet          only print the JSON summary\n";
}
} // namespace

int main (int argc, char** argv)
{
    juce::String inputPath, outputPath;
    int blockSize = 512;
    int bits = 24;
    bool bypass = false;
    bool quiet = false;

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
        else if (arg == "--help" || arg == "-h") { printUsage(); return 0; }
        else { std::cerr << "Unknown argument: " << arg << "\n"; printUsage(); return 2; }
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

    const int channels = (int) reader->numChannels;
    const juce::int64 totalFrames = reader->lengthInSamples;
    const double sampleRate = reader->sampleRate;

    juce::AudioBuffer<float> buffer (channels, (int) totalFrames);
    reader->read (&buffer, 0, (int) totalFrames, 0, true, true);

    volante::VolanteEngine engine;
    engine.prepare (sampleRate, blockSize, channels);

    volante::ParameterSnapshot snapshot;
    snapshot.fsOn = ! bypass;
    engine.setParameters (snapshot);

    const auto startMs = juce::Time::getMillisecondCounterHiRes();

    for (int start = 0; start < (int) totalFrames; start += blockSize)
    {
        const int n = juce::jmin (blockSize, (int) totalFrames - start);
        juce::AudioBuffer<float> block (buffer.getArrayOfWritePointers(), channels, start, n);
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
    writer->writeFromAudioSampleBuffer (buffer, 0, (int) totalFrames);
    writer.reset();

    // Summary metrics.
    float peak = 0.0f;
    double sumSq = 0.0;
    int clipped = 0;
    int nonFinite = 0;
    for (int ch = 0; ch < channels; ++ch)
    {
        const auto* data = buffer.getReadPointer (ch);
        for (int i = 0; i < (int) totalFrames; ++i)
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
    const double rms = std::sqrt (sumSq / (double) juce::jmax (1, (int) totalFrames * channels));
    const double duration = (double) totalFrames / sampleRate;

    if (! quiet)
        std::cout << "Rendered " << inFile.getFileName() << " -> " << outFile.getFileName() << "\n";

    std::cout << "{\n"
              << "  \"input\": \"" << inFile.getFullPathName().replace ("\\", "\\\\") << "\",\n"
              << "  \"output\": \"" << outFile.getFullPathName().replace ("\\", "\\\\") << "\",\n"
              << "  \"sample_rate\": " << sampleRate << ",\n"
              << "  \"channels\": " << channels << ",\n"
              << "  \"frames\": " << totalFrames << ",\n"
              << "  \"duration_s\": " << juce::String (duration, 6) << ",\n"
              << "  \"block_size\": " << blockSize << ",\n"
              << "  \"bits\": " << bits << ",\n"
              << "  \"bypass\": " << (bypass ? "true" : "false") << ",\n"
              << "  \"render_ms\": " << juce::String (elapsedMs, 3) << ",\n"
              << "  \"realtime_factor\": " << juce::String (elapsedMs / (duration * 1000.0), 4) << ",\n"
              << "  \"peak_dbfs\": " << (peak > 0.0f ? juce::String (20.0 * std::log10 (peak), 3) : "-inf") << ",\n"
              << "  \"rms_dbfs\": " << (rms > 0.0 ? juce::String (20.0 * std::log10 (rms), 3) : "-inf") << ",\n"
              << "  \"non_finite_samples\": " << nonFinite << ",\n"
              << "  \"clipped_samples\": " << clipped << "\n"
              << "}" << std::endl;

    return nonFinite == 0 ? 0 : 6;
}
