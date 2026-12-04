#pragma once

#include "farm/system/FarmNextGoalSystem.h"
#include "farm/ui/FarmRuntimeUI.h"

#include <optional>

namespace farmui {
struct FarmNextGoalCopy {
    Label title;
    std::optional<Label> detail{};
};
inline constexpr float kWaterEntryAfter=8.f, kWaterOutlineAfter=16.f;
[[nodiscard]] constexpr Label WaterRoutePrompt(float seconds) noexcept {
    return seconds>=kWaterEntryAfter ? Label::PracticalWaterEntry : Label::PracticalWaterGoal;
}
[[nodiscard]] constexpr bool WaterRouteNeedsOutline(float seconds) noexcept {
    return seconds>=kWaterOutlineAfter;
}

[[nodiscard]] inline std::optional<FarmNextGoalCopy> DescribeFarmNextGoal(FarmNextGoalKind kind) noexcept {
    using Kind = FarmNextGoalKind;
    switch (kind) {
    case Kind::PestWarning: return FarmNextGoalCopy{Label::PestWarning, Label::PestWarningDetail};
    case Kind::PestActive: return FarmNextGoalCopy{Label::PestActive, Label::PestActiveDetail};
    case Kind::Submit: return FarmNextGoalCopy{Label::GoalSubmit, Label::GoalWhyContest};
    case Kind::ProtectAndReserve: return FarmNextGoalCopy{Label::GoalProtectReserve, Label::GoalWhyContest};
    case Kind::Reserve: return FarmNextGoalCopy{Label::GoalReserve, Label::GoalWhyContest};
    case Kind::Reserved: return FarmNextGoalCopy{Label::GoalReserved, Label::GoalWhyContest};
    case Kind::SelectSoil: return FarmNextGoalCopy{Label::GoalSoil};
    case Kind::Till: return FarmNextGoalCopy{Label::GoalTill};
    case Kind::Plant: return FarmNextGoalCopy{Label::GoalPlant};
    case Kind::ChooseCrop: return FarmNextGoalCopy{Label::GoalChooseCrop, Label::GoalWhySeeds};
    case Kind::BuySeed: return FarmNextGoalCopy{Label::GoalBuy, Label::GoalWhySeeds};
    case Kind::SellForSeeds: return FarmNextGoalCopy{Label::GoalSell, Label::GoalWhyFunds};
    case Kind::NeedFunds: return FarmNextGoalCopy{Label::RecoveryHelp, Label::GoalWhyFunds};
    case Kind::CheckWater: return FarmNextGoalCopy{Label::GoalCheckWater, Label::GoalWhyWater};
    case Kind::Water: return FarmNextGoalCopy{Label::GoalWater, Label::GoalWhyWater};
    case Kind::StopIrrigation: return FarmNextGoalCopy{Label::GoalStopIrrigation, Label::GoalWhyWater};
    case Kind::ReduceWater: return FarmNextGoalCopy{Label::GoalReduceWater, Label::GoalWhyWater};
    case Kind::Grow: return FarmNextGoalCopy{Label::GoalGrow};
    case Kind::ResumeGrowth: return FarmNextGoalCopy{Label::GoalResumeGrowth};
    case Kind::Harvest: return FarmNextGoalCopy{Label::GoalHarvest};
    case Kind::InventoryFull: return FarmNextGoalCopy{Label::GoalFull, Label::GoalWhyHarvest};
    case Kind::StoredHarvest: return FarmNextGoalCopy{Label::StoreReceipt, Label::StoreHint};
    default: return std::nullopt;
    }
}

inline void BuildFarmNextGoalView(View& view, const FarmNextGoal& goal, bool details, bool firstDayGuide = false,
    std::optional<Label> selectedBed = {}, bool firstBag = false, bool canOpenStore = false, bool firstShop = false) {
    const auto copy = DescribeFarmNextGoal(goal.kind);
    if (!copy || goal.pestTile >= 0) return;
    view.shortGoal = true;
    if (goal.contestDay > 0) {
        const auto before=view.count;
        view.Metric(copy->title, HUDLayout::shortGoal, 316, "D" + std::to_string(goal.contestDay));
        if (view.count>before) view.items[before].request=goal.kind==FarmNextGoalKind::ProtectAndReserve ?
            Request{Action::HarvestInventory} : Request{Action::ContestPreview,1};
    } else {
        Label title = copy->title;
        if (firstDayGuide) switch (goal.kind) {
        case FarmNextGoalKind::Till: title = Label::MainTill; break;
        case FarmNextGoalKind::BuySeed: title = Label::MainBuy; break;
        case FarmNextGoalKind::Plant: title = Label::MainPlant; break;
        case FarmNextGoalKind::Water: title = Label::MainWater; break;
        case FarmNextGoalKind::Harvest: title = Label::MainHarvest; break;
        default: break;
        }
        if (firstBag && goal.kind==FarmNextGoalKind::Plant) title=Label::SowOwnBed;
        if (selectedBed && (goal.kind == FarmNextGoalKind::CheckWater || goal.kind == FarmNextGoalKind::Water ||
            goal.kind == FarmNextGoalKind::Grow)) title = *selectedBed;
        if (goal.kind == FarmNextGoalKind::Harvest && selectedBed == Label::BedRipe) title = Label::BedRipe;
        const bool buy=goal.kind==FarmNextGoalKind::BuySeed && canOpenStore;
        const bool pointToShop=buy && firstShop && view.Outline(Action::OpenSeedShop,HUDIcon::Shop);
        view.Add(pointToShop ? Label::FirstShopGoal : buy ? Label::PracticalSeedShop : title,HUDLayout::shortGoal,
            {buy ? Action::OpenSeedShop : goal.kind==FarmNextGoalKind::StoredHarvest ? Action::HarvestInventory :
                goal.kind==FarmNextGoalKind::NeedFunds ? Action::Recovery : Action::None});
    }
    if (details && copy->detail) {
        view.shortGoalDetail = true;
        view.Add(*copy->detail, HUDLayout::shortGoalDetail);
    }
}

#ifdef _DEBUG
[[nodiscard]] inline const char* FarmGoalDebugText(Label label) noexcept {
    const auto index = static_cast<std::size_t>(label) - static_cast<std::size_t>(Label::PestWarning);
    return index < kGoalDebugText.size() ? reinterpret_cast<const char*>(kGoalDebugText[index].data()) : "";
}
#endif
}
