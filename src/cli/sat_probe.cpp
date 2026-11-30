#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <cmath>
#include <iostream>
#include <iomanip>

#include "dsp/SaturationModule.h"

namespace
{
float rms (const juce::AudioBuffer<float>& b, int start, int n, int ch)
{
    double sum = 0.0;
    const auto* d = b.getReadPointer (ch);
    for (int i = start; i < start + n; ++i)
        sum += (double) d[i] * (double) d[i];
    return (float) std::sqrt (sum / (double) juce::jmax (1, n));
}
}

int main (int argc, char** argv)
{
    const double probeHz = argc > 1 ? juce::String (argv[1]).getDoubleValue() : 1000.0;
    const double probeDbfs = argc > 2 ? juce::String (argv[2]).getDoubleValue() : -30.0;
    const bool impulseMode = argc > 3 && juce::String (argv[3]) == "impulse";
    constexpr double sr = 48000.0;
    constexpr int blockSize = 512;
    constexpr int total = (int) (sr * 1.5);
    const float amp = juce::Decibels::decibelsToGain ((float) probeDbfs);

    std::cout << std::setprecision (6) << "{\n  \"probe\": \"saturation_loop_gain\",\n  \"frequency_hz\": " << probeHz << ",\n  \"input_dbfs\": " << probeDbfs << ",\n  \"results\": [\n";

    bool first = true;
    for (int type = 0; type < 3; ++type)
    {
        for (int ri = 0; ri <= 20; ++ri)
        {
            const float rec = (float) ri * 0.5f;
            volante::ProcessContext ctx;
            ctx.sampleRate = sr;
            ctx.blockSize = blockSize;
            ctx.numChannels = 2;

            volante::SaturationModule sat;
            sat.prepare (ctx);
            sat.setOversamplingFactor (4);

            volante::SatParams p;
            p.recLevel = rec;
            p.type = type;
            p.topology = 0;
            p.asym = 0.2f;
            p.preTightHz = 95.0f;
            p.postBumpDb = 0.0f;
            p.fizzHz = 12000.0f;

            juce::AudioBuffer<float> buf (2, total);
            buf.clear();
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < total; ++i)
                    buf.setSample (ch, i, impulseMode
                        ? (i == 0 ? amp : 0.0f)
                        : amp * std::sin (2.0 * juce::MathConstants<double>::pi
                                          * probeHz * (double) i / sr));

            for (int start = 0; start < total; start += blockSize)
            {
                const int n = juce::jmin (blockSize, total - start);
                juce::AudioBuffer<float> view (buf.getArrayOfWritePointers(), 2, start, n);
                juce::dsp::AudioBlock<float> block (view);
                sat.process (block, p);
                if (! first)
                {
                    // keep the same latency compensation as the real engine
                }
            }

            const int measureStart = impulseMode ? 0 : (int) (sr * 1.0);
            const int measureN = impulseMode ? (int) (sr * 0.25) : (int) (sr * 0.4);
            const float out = impulseMode
                ? juce::jmax (buf.getMagnitude (0, measureStart, measureN),
                              buf.getMagnitude (1, measureStart, measureN))
                : 0.5f * (rms (buf, measureStart, measureN, 0)
                        + rms (buf, measureStart, measureN, 1));
            const float gain = out / amp;
            std::cout << (first ? "" : ",\n")
                      << "    {\"type\": " << type << ", \"rec\": " << rec
                      << ", \"loop_gain_linear\": " << gain
                      << ", \"loop_gain_sine\": " << gain * juce::MathConstants<float>::sqrt2
                      << ", \"loop_gain_db\": " << 20.0f * std::log10 (juce::jmax (1.0e-9f, gain * juce::MathConstants<float>::sqrt2))
                      << ", \"wet_makeup\": " << sat.getWetMakeupGain() << "}";
            first = false;
        }
    }

    std::cout << "\n  ]\n}\n";
    return 0;
}
