#pragma once

namespace farm {
#if defined(FARM_TERRACE_WORKSHOP)
inline constexpr int kHighestTerrainLevel = 5;
#elif defined(FARM_TERRACE_TRIAL)
inline constexpr int kHighestTerrainLevel = 4;
#else
inline constexpr int kHighestTerrainLevel = 2;
#endif
}
