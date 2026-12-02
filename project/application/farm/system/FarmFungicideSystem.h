#pragma once
#include "farm/core/FarmGrid.h"
#include "farm/system/FarmEconomySystem.h"

class FarmFungicideSystem final {
public:
    enum class Status { Ready, NoStock, NoGrowingCrop, Sick, Protected };
    static float ProtectionRemaining(const farm::FarmTile* tile) noexcept {
        return IsGrowing(tile) && !tile->mold.sick ? tile->mold.protectedSeconds : 0.f;
    }
    static Status Inspect(const farm::FarmTile* tile, const FarmEconomySystem& economy) noexcept {
        if (!IsGrowing(tile)) return Status::NoGrowingCrop;
        if (tile->mold.sick) return Status::Sick;
        if (tile->mold.protectedSeconds > 0) return Status::Protected;
        return economy.GetFungicideCount() > 0 ? Status::Ready : Status::NoStock;
    }
    static bool Apply(farm::FarmGrid& grid, int index, FarmEconomySystem& economy) noexcept {
        const auto* tile = grid.GetTile(index);
        if (Inspect(tile, economy) != Status::Ready) return false;
        auto next = *tile;
        next.mold = {};
        next.mold.protectedSeconds = farm::FarmMoldState::kProtectionSeconds;
        // Only a committed bed may consume inventory; both mutations run on the simulation thread.
        if (!grid.SetTile(index, next)) return false;
        economy.ConsumeFungicide();
        return true;
    }
private:
    static bool IsGrowing(const farm::FarmTile* tile) noexcept {
        return tile && tile->state==farm::FarmTileState::Planted && tile->feature==farm::FarmTileFeature::None &&
            farm::ToCropSlot(tile->crop)>0 && !farm::IsHarvestReady(*tile);
    }
};
