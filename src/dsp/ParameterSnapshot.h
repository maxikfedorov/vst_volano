#pragma once

#include <array>

namespace volante
{

/** Plain, allocation-free snapshot of all APVTS values used by the DSP core. */
struct ParameterSnapshot
{
    // CORE_PEDAL
    float recLevel = 3.0f;
    float mech = 2.5f;
    float wear = 4.0f;
    float lowCut = 2.0f;
    float timeMs = 500.0f;
    float spacing = 0.0f;      // 0..3 continuous, UI snaps to integers
    float repeatsPct = 45.0f;
    float spring = 2.0f;
    float echoLevel = 0.0f;    // dB, -12 .. +6
    float mixPct = 50.0f;      // 0 = dry, 100 = wet
    float outputDb = 0.0f;     // final master output trim, -24 .. +12 dB
    int syncDivision = 5;      // index into volante::tempo::divisionNames (1/4)
    float hostBpm = 120.0f;
    bool warpOn = false;
    float warpAmount = 6.5f;   // 0..10
    float warpSpeed = 0.28f;
    int warpMode = 0;          // 0 Smooth LFO, 1 Snap Back, 2 Random Snap
    int warpSyncDivision = 5;  // note division when tempo sync is active
    int ppongMode = 0;         // 0 Off, 1 R-L-R-L, 2 L-R-L-R
    double hostPpq = 0.0;
    bool hostPpqValid = false;

    int speed = 1;             // 0 Half, 1 Norm, 2 Double
    int type = 0;              // 0 Studio, 1 Drum, 2 Tape

    std::array<int, 4> headPlayMode { 2, 2, 2, 2 }; // 0 Off, 1 Half, 2 Full
    std::array<bool, 4> headFeedback { false, false, false, false };
    std::array<float, 4> headPan { 0.0f, 0.0f, 0.0f, 0.0f };

    bool fsOn = true;
    bool fsFav = false;

    // ADV_DRIVE_FAT
    int satTopology = 0;
    float satAsym = 0.2f;
    float preTightHz = 95.0f;
    float postBumpDb = 0.0f;
    float fizzHz = 12000.0f;

    // ADV_TAPE_WOW
    float wowDepth = 2.0f;
    float wowRate = 0.6f;
    float flutterDepth = 1.5f;
    float crinkle = 0.0f;
    float azimuth = 0.0f;

    // ADV_HEAD_MATRIX
    std::array<float, 4> headGainDb { 0.0f, 0.0f, 0.0f, 0.0f };
    std::array<float, 4> headOffsetMs { 0.0f, 0.0f, 0.0f, 0.0f };

    // ADV_SPACE_DYNAMICS
    int spaceMode = 0;
    float smear = 0.0f;
    float ducking = 0.0f;

    // SYS_SETTINGS
    int oversample = 2;        // 0 1x, 1 2x, 2 4x, 3 8x
    bool killDry = false;
    bool tempoSync = false;
};

} // namespace volante
