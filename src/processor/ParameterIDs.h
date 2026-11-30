#pragma once

namespace volante::params
{

// ---------------------------------------------------------------- CORE_PEDAL
inline constexpr const char* P_REC_LVL   = "P_REC_LVL";
inline constexpr const char* P_MECH      = "P_MECH";
inline constexpr const char* P_WEAR      = "P_WEAR";
inline constexpr const char* P_LOW_CUT   = "P_LOW_CUT";
inline constexpr const char* P_TIME      = "P_TIME";
inline constexpr const char* P_SPACING   = "P_SPACING";
inline constexpr const char* P_SPEED     = "P_SPEED";
inline constexpr const char* P_TYPE      = "P_TYPE";
inline constexpr const char* P_REPEATS   = "P_REPEATS";
inline constexpr const char* P_SPRING    = "P_SPRING";
inline constexpr const char* P_ECHO_LVL  = "P_ECHO_LVL";
inline constexpr const char* P_MIX       = "P_MIX";
inline constexpr const char* P_OUTPUT    = "P_OUTPUT";
inline constexpr const char* P_SYNC_DIV  = "P_SYNC_DIV";
inline constexpr const char* P_WARP_ON    = "P_WARP_ON";
inline constexpr const char* P_WARP_AMOUNT= "P_WARP_AMOUNT";
inline constexpr const char* P_WARP_SPEED = "P_WARP_SPEED";
inline constexpr const char* P_WARP_MODE  = "P_WARP_MODE";
inline constexpr const char* P_WARP_SYNC_DIV = "P_WARP_SYNC_DIV";
inline constexpr const char* P_PPONG_MODE = "P_PPONG_MODE";

inline constexpr const char* H_PB_1      = "H_PB_1";
inline constexpr const char* H_PB_2      = "H_PB_2";
inline constexpr const char* H_PB_3      = "H_PB_3";
inline constexpr const char* H_PB_4      = "H_PB_4";
inline constexpr const char* H_FB_1      = "H_FB_1";
inline constexpr const char* H_FB_2      = "H_FB_2";
inline constexpr const char* H_FB_3      = "H_FB_3";
inline constexpr const char* H_FB_4      = "H_FB_4";
inline constexpr const char* H_PAN_1     = "H_PAN_1";
inline constexpr const char* H_PAN_2     = "H_PAN_2";
inline constexpr const char* H_PAN_3     = "H_PAN_3";
inline constexpr const char* H_PAN_4     = "H_PAN_4";

inline constexpr const char* FS_ON       = "FS_ON";
inline constexpr const char* FS_FAV      = "FS_FAV";
inline constexpr const char* FS_TAP      = "FS_TAP";

// ---------------------------------------------------------------- ADV drawer
inline constexpr const char* ADV_SAT_TOPOLOGY = "ADV_SAT_TOPOLOGY";
inline constexpr const char* ADV_SAT_ASYM     = "ADV_SAT_ASYM";
inline constexpr const char* ADV_PRE_TIGHT    = "ADV_PRE_TIGHT";
inline constexpr const char* ADV_POST_BUMP    = "ADV_POST_BUMP";
inline constexpr const char* ADV_FIZZ_TAME    = "ADV_FIZZ_TAME";

inline constexpr const char* ADV_WOW_DEPTH    = "ADV_WOW_DEPTH";
inline constexpr const char* ADV_WOW_RATE     = "ADV_WOW_RATE";
inline constexpr const char* ADV_FLUTTER_DEPTH= "ADV_FLUTTER_DEPTH";
inline constexpr const char* ADV_CRINKLE      = "ADV_CRINKLE";
inline constexpr const char* ADV_AZIMUTH      = "ADV_AZIMUTH";

inline constexpr const char* ADV_H1_GAIN      = "ADV_H1_GAIN";
inline constexpr const char* ADV_H2_GAIN      = "ADV_H2_GAIN";
inline constexpr const char* ADV_H3_GAIN      = "ADV_H3_GAIN";
inline constexpr const char* ADV_H4_GAIN      = "ADV_H4_GAIN";
inline constexpr const char* ADV_H1_OFFSET    = "ADV_H1_OFFSET";
inline constexpr const char* ADV_H2_OFFSET    = "ADV_H2_OFFSET";
inline constexpr const char* ADV_H3_OFFSET    = "ADV_H3_OFFSET";
inline constexpr const char* ADV_H4_OFFSET    = "ADV_H4_OFFSET";

inline constexpr const char* ADV_SPACE_MODE   = "ADV_SPACE_MODE";
inline constexpr const char* ADV_SMEAR        = "ADV_SMEAR";
inline constexpr const char* ADV_DUCKING      = "ADV_DUCKING";

// ---------------------------------------------------------------- SYS_SETTINGS
inline constexpr const char* SYS_OVERSAMPLE   = "SYS_OVERSAMPLE";
inline constexpr const char* SYS_KILL_DRY     = "SYS_KILL_DRY";
inline constexpr const char* SYS_TEMPO_SYNC   = "SYS_TEMPO_SYNC";

} // namespace volante::params
