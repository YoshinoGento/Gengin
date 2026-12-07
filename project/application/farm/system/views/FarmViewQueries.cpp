#include "farm/system/FarmRuntimeContext.h"
#include "farm/system/FarmProgressionSystem.h"
#include "farm/system/FarmDateSystem.h"
#include "farm/system/views/FarmViewQueries.h"
#include "farm/system/FarmToolActionSystem.h"

namespace farm::presentation {
std::optional<FarmHarvestWeightReview> LatestWeight(const FarmRuntimeContext &s) {
    const auto &economy = s.farmEconomySystem;
    const auto *last = economy.GetLastStoredHarvest();
    if (!last || !s.farmProgressionSystem.IsContestSeason())
        return {};
    return FarmContestComparisonSystem::CompareHarvest(
        last, economy.GetContestResults(), s.farmProgressionSystem.StagePolicy().enabled,
        s.farmToolActionSystem.MaximumHarvestSize(last->quality.crop), s.farmDateSystem.GetDay(),
        economy.LastHarvestFollowedSameDayContest());
}
} // namespace farm::presentation
