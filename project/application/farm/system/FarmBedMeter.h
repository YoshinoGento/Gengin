#pragma once

#include "farm/core/FarmGrid.h"
#include "farm/system/FarmEconomySystem.h"
#include "farm/system/FarmGrowthSystem.h"
#include "farm/system/FarmToolActionSystem.h"

#include <cmath>
#include <optional>

namespace farm {

struct FarmBedMeter {
    static constexpr int kFullStep = 20;
    float moisture = 0.0f;
    bool excess = false;
    int growthStep = -1; // Measured growth, independent of whether the harvest can be stored.
    bool harvestable = false;
    bool lowMoisture = false;
    bool storageBlocked = false;
};

[[nodiscard]] inline std::optional<FarmBedMeter> ReadBedMeter(const FarmGrid& grid, int index,
    const FarmGrowthSystem& growth, const FarmToolActionSystem& tools, const FarmEconomySystem& economy,
    int harvestedDay) noexcept
{
    const auto* tile = grid.GetTile(index);
    if (!tile || tile->repellentPlant || tile->feature != FarmTileFeature::None) return std::nullopt;
    const auto unit = [](float v) { return std::isfinite(v) && v >= 0.0f && v <= 1.0f; };
    if (!unit(tile->moisture) || !unit(tile->growth)) return std::nullopt;

    FarmBedMeter meter{tile->moisture};
    if (tile->state == FarmTileState::Empty || tile->state == FarmTileState::Tilled ||
        tile->state == FarmTileState::Watered) return meter;
    if (tile->state != FarmTileState::Planted || !IsPlantableCrop(tile->crop)) return std::nullopt;

    const auto status = growth.Evaluate(*tile).moistureStatus;
    meter.excess = status == FarmMoistureStatus::Excess;
    meter.lowMoisture = status == FarmMoistureStatus::Dry || status == FarmMoistureStatus::Low;
    meter.growthStep = static_cast<int>(tile->growth * FarmBedMeter::kFullStep);
    // The product can round up one float before a representable 5% boundary.
    if (tile->growth < static_cast<float>(meter.growthStep) / FarmBedMeter::kFullStep)
        --meter.growthStep;
    if (!IsHarvestReady(*tile)) return meter;

    const auto preview = tools.EvaluateTool(grid, index, FarmTool::Harvest, tile->crop, &economy);
    // HarvestBehavior commits one specimen per bed; storage also checks ID and aggregate limits.
    meter.harvestable = preview.status == FarmToolActionStatus::Harvested &&
        economy.CanAddHarvest(preview.harvestQuality, 1, harvestedDay);
    meter.storageBlocked = preview.status == FarmToolActionStatus::InventoryFull ||
        (harvestedDay >= 0 && preview.status == FarmToolActionStatus::Harvested && !meter.harvestable);
    return meter;
}

[[nodiscard]] inline std::optional<FarmBedMeter> ReadBedMeter(const FarmGrid& grid, int index,
    const FarmGrowthSystem& growth, const FarmToolActionSystem& tools, const FarmEconomySystem& economy) noexcept
{
    return ReadBedMeter(grid, index, growth, tools, economy, 0); // Undated, as in ApplyToolDetailed.
}

} // namespace farm
