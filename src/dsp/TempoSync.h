#pragma once

#include <cmath>

namespace volante::tempo
{

inline constexpr int numDivisions = 11;

inline constexpr const char* divisionNames[numDivisions] =
{
    "1/16", "1/8T", "1/8", "1/8D", "1/4T", "1/4",
    "1/4D", "1/2T", "1/2", "1/2D", "1/1"
};

// Length of each division in quarter-note beats.
inline constexpr double divisionBeats[numDivisions] =
{
    0.25,        // 1/16
    1.0 / 3.0,   // 1/8 triplet
    0.5,         // 1/8
    0.75,        // 1/8 dotted
    2.0 / 3.0,   // 1/4 triplet
    1.0,         // 1/4
    1.5,         // 1/4 dotted
    4.0 / 3.0,   // 1/2 triplet
    2.0,         // 1/2
    3.0,         // 1/2 dotted
    4.0          // 1/1
};

inline double millisecondsForDivision (int index, double bpm) noexcept
{
    const double safeBpm = bpm > 1.0 ? bpm : 120.0;
    const int i = index >= 0 && index < numDivisions ? index : 5;
    return divisionBeats[i] * 60000.0 / safeBpm;
}

inline const char* nameForDivision (int index) noexcept
{
    const int i = index >= 0 && index < numDivisions ? index : 5;
    return divisionNames[i];
}

} // namespace volante::tempo
