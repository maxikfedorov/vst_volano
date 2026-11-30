#include "processor/ParameterLayout.h"
#include "processor/ParameterIDs.h"
#include "dsp/TempoSync.h"

namespace volante
{
namespace
{
using APF = juce::AudioParameterFloat;
using APC = juce::AudioParameterChoice;
using APB = juce::AudioParameterBool;
using NR  = juce::NormalisableRange<float>;
using Attr = juce::AudioParameterFloatAttributes;

std::unique_ptr<APF> f (const char* id, const char* name, NR range, float def,
                        const char* label = "", const char* suffix = "")
{
    return std::make_unique<APF> (
        juce::ParameterID { id, 1 }, name, range, def,
        Attr().withLabel (label).withStringFromValueFunction (
            [suffix] (float v, int) { return juce::String (v, 2) + suffix; }));
}

std::unique_ptr<APC> c (const char* id, const char* name,
                        juce::StringArray choices, int def)
{
    return std::make_unique<APC> (juce::ParameterID { id, 1 }, name,
                                  std::move (choices), def);
}

std::unique_ptr<APB> b (const char* id, const char* name, bool def)
{
    return std::make_unique<APB> (juce::ParameterID { id, 1 }, name, def);
}
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    using namespace params;

    auto core = std::make_unique<juce::AudioProcessorParameterGroup> (
        "CORE_PEDAL", "Core Pedal", " | ",
        f (P_REC_LVL,  "Rec Level",  NR (0.0f, 10.0f, 0.01f), 3.0f),
        f (P_MECH,     "Mechanics",  NR (0.0f, 10.0f, 0.01f), 2.5f),
        f (P_WEAR,     "Wear",       NR (0.0f, 10.0f, 0.01f), 4.0f),
        f (P_LOW_CUT,  "Low Cut",    NR (0.0f, 10.0f, 0.01f), 2.0f),
        f (P_TIME,     "Time",       NR (50.0f, 2000.0f, 0.1f, 0.5f), 500.0f, "ms", " ms"),
        f (P_SPACING,  "Spacing",    NR (0.0f, 3.0f, 0.001f), 0.0f),
        c (P_SPEED,    "Speed",      { "Half", "Norm", "Double" }, 1),
        c (P_TYPE,     "Type",       { "Studio", "Drum", "Tape" }, 0),
        f (P_REPEATS,  "Repeats",    NR (0.0f, 120.0f, 0.1f), 45.0f, "%", " %"),
        f (P_SPRING,   "Spring",     NR (0.0f, 10.0f, 0.01f), 2.0f),
        f (P_ECHO_LVL, "Echo Level", NR (-12.0f, 6.0f, 0.1f), 0.0f, "dB", " dB"),
        f (P_MIX,      "Mix",        NR (0.0f, 100.0f, 0.1f), 50.0f, "%", " %"),
        f (P_OUTPUT,   "Output",     NR (-24.0f, 12.0f, 0.1f), 0.0f, "dB", " dB"),
        c (P_SYNC_DIV, "Sync Division", { "1/16", "1/8T", "1/8", "1/8D", "1/4T", "1/4",
                                          "1/4D", "1/2T", "1/2", "1/2D", "1/1" }, 5),
        b (P_WARP_ON,  "Time Warp", false),
        f (P_WARP_AMOUNT, "Warp Amount", NR (0.0f, 10.0f, 0.01f), 6.5f),
        f (P_WARP_SPEED,  "Warp Speed",  NR (0.05f, 2.0f, 0.001f, 0.5f), 0.28f, "Hz", " Hz"),
        c (P_WARP_MODE,   "Warp Mode",
           { "Smooth LFO", "Snap Back", "Random Snap" }, 0),
        c (P_WARP_SYNC_DIV, "Warp Sync Division",
           { "1/16", "1/8T", "1/8", "1/8D", "1/4T", "1/4",
             "1/4D", "1/2T", "1/2", "1/2D", "1/1" }, 5),
        c (P_PPONG_MODE, "Ping-Pong Mode", { "Off", "R-L-R-L", "L-R-L-R" }, 0),
        c (H_PB_1, "Head 1 Play", { "Off", "Half", "Full" }, 2),
        c (H_PB_2, "Head 2 Play", { "Off", "Half", "Full" }, 2),
        c (H_PB_3, "Head 3 Play", { "Off", "Half", "Full" }, 2),
        c (H_PB_4, "Head 4 Play", { "Off", "Half", "Full" }, 2),
        b (H_FB_1, "Head 1 Feedback", false),
        b (H_FB_2, "Head 2 Feedback", false),
        b (H_FB_3, "Head 3 Feedback", false),
        b (H_FB_4, "Head 4 Feedback", false),
        f (H_PAN_1, "Head 1 Pan", NR (-1.0f, 1.0f, 0.001f), 0.0f),
        f (H_PAN_2, "Head 2 Pan", NR (-1.0f, 1.0f, 0.001f), 0.0f),
        f (H_PAN_3, "Head 3 Pan", NR (-1.0f, 1.0f, 0.001f), 0.0f),
        f (H_PAN_4, "Head 4 Pan", NR (-1.0f, 1.0f, 0.001f), 0.0f),
        b (FS_ON,  "On / Bypass", true),
        b (FS_FAV, "Hold / Infinite", false),
        b (FS_TAP, "Tap Tempo", false)
    );

    auto drive = std::make_unique<juce::AudioProcessorParameterGroup> (
        "ADV_DRIVE_FAT", "Drive & Fat", " | ",
        c (ADV_SAT_TOPOLOGY, "Sat Topology",
           { "El Cap Tape Hysteresis", "Moog Ladder Warm Fat", "Thall Tight Low-Dist" }, 0),
        f (ADV_SAT_ASYM,   "Even Harmonics / Asymmetry", NR (0.0f, 1.0f, 0.001f), 0.2f),
        f (ADV_PRE_TIGHT,  "Pre-Drive Tight Cut", NR (20.0f, 300.0f, 0.1f, 0.5f), 95.0f, "Hz", " Hz"),
        f (ADV_POST_BUMP,  "Post Sub-Weight", NR (0.0f, 12.0f, 0.01f), 0.0f, "dB", " dB"),
        f (ADV_FIZZ_TAME,  "Ladder Fizz Filter", NR (3000.0f, 16000.0f, 1.0f, 0.5f), 12000.0f, "Hz", " Hz")
    );

    auto tape = std::make_unique<juce::AudioProcessorParameterGroup> (
        "ADV_TAPE_WOW", "Tape & Wow", " | ",
        f (ADV_WOW_DEPTH,     "Wow Depth", NR (0.0f, 10.0f, 0.01f), 2.0f),
        f (ADV_WOW_RATE,      "Wow Rate", NR (0.2f, 2.0f, 0.001f), 0.6f, "Hz", " Hz"),
        f (ADV_FLUTTER_DEPTH, "Flutter Depth", NR (0.0f, 10.0f, 0.01f), 1.5f),
        f (ADV_CRINKLE,       "Crinkle", NR (0.0f, 10.0f, 0.01f), 0.0f),
        f (ADV_AZIMUTH,       "Azimuth", NR (0.0f, 10.0f, 0.01f), 0.0f)
    );

    auto heads = std::make_unique<juce::AudioProcessorParameterGroup> (
        "ADV_HEAD_MATRIX", "Head Matrix", " | ",
        f (ADV_H1_GAIN,   "Head 1 Gain", NR (-24.0f, 6.0f, 0.01f), 0.0f, "dB", " dB"),
        f (ADV_H2_GAIN,   "Head 2 Gain", NR (-24.0f, 6.0f, 0.01f), 0.0f, "dB", " dB"),
        f (ADV_H3_GAIN,   "Head 3 Gain", NR (-24.0f, 6.0f, 0.01f), 0.0f, "dB", " dB"),
        f (ADV_H4_GAIN,   "Head 4 Gain", NR (-24.0f, 6.0f, 0.01f), 0.0f, "dB", " dB"),
        f (ADV_H1_OFFSET, "Head 1 Offset", NR (-25.0f, 25.0f, 0.01f), 0.0f, "ms", " ms"),
        f (ADV_H2_OFFSET, "Head 2 Offset", NR (-25.0f, 25.0f, 0.01f), 0.0f, "ms", " ms"),
        f (ADV_H3_OFFSET, "Head 3 Offset", NR (-25.0f, 25.0f, 0.01f), 0.0f, "ms", " ms"),
        f (ADV_H4_OFFSET, "Head 4 Offset", NR (-25.0f, 25.0f, 0.01f), 0.0f, "ms", " ms")
    );

    auto space = std::make_unique<juce::AudioProcessorParameterGroup> (
        "ADV_SPACE_DYNAMICS", "Space & Dynamics", " | ",
        c (ADV_SPACE_MODE, "Space Mode",
           { "Warm Cloud (Diffuser)", "Timeline Smear", "Dark Sub-Shimmer" }, 0),
        f (ADV_SMEAR,   "Smear", NR (0.0f, 10.0f, 0.01f), 0.0f),
        f (ADV_DUCKING, "Ducking", NR (0.0f, 10.0f, 0.01f), 0.0f)
    );

    auto sys = std::make_unique<juce::AudioProcessorParameterGroup> (
        "SYS_SETTINGS", "System Settings", " | ",
        c (SYS_OVERSAMPLE, "Oversampling", { "1x (Off)", "2x", "4x", "8x (Ultra)" }, 2),
        b (SYS_KILL_DRY,   "Kill Dry", false),
        b (SYS_TEMPO_SYNC, "Tempo Sync", true)
    );

    return { std::move (core), std::move (drive), std::move (tape),
             std::move (heads), std::move (space), std::move (sys) };
}

} // namespace volante
