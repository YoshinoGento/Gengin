#pragma once
#include "farm/system/FarmIrrigationSystem.h"
#include "farm/system/FarmPondBank.h"
#include "farm/system/FarmEconomySystem.h"
#include "farm/system/FarmToolActionSystem.h"

namespace farm::home {
enum class Step { None, Source, Bank, Canal, Till, Ready, BuySeed, Sow };
[[nodiscard]] constexpr bool IsWaterStep(Step step) noexcept {
    return step == Step::Source || step == Step::Bank || step == Step::Canal;
}
struct Hint {
    Step step = Step::None;
    int tile = -1;
    CropType crop = CropType::None;
    std::uint64_t generation = 0;
    bool operator==(const Hint&) const = default;
};

// Keep the actual bed across the shop visit, not the next tilled tile found in scan order.
inline Hint SeedForBed(const FarmGrid& grid,int tile,std::uint64_t generation,
    const FarmToolActionSystem& tools,const FarmEconomySystem& economy,CropType preferred) {
    if (generation!=grid.GetGeneration() || !grid.GetTile(tile)) return {};
    Hint buy{};
    for (int i=-1;i<kPlayableCropCount;++i) {
        const auto crop=i<0 ? preferred : PlayableCrop(i);
        if (!IsPlantableCrop(crop) || (i>=0 && crop==preferred)) continue;
        const auto status=tools.EvaluateTool(grid,tile,FarmTool::Seed,crop,&economy).status;
        if (status==FarmToolActionStatus::Applied) return {Step::Sow,tile,crop,generation};
        if (status==FarmToolActionStatus::NoSeed && buy.tile<0 &&
            economy.GetSeedPrice(crop)>0 && economy.GetMoney()>=economy.GetSeedPrice(crop))
            buy={Step::BuySeed,tile,crop,generation};
    }
    return buy;
}

// Read the live supply network after Rebuild. A suggestion never owns or edits a tile.
inline Hint Inspect(const FarmGrid& grid, const FarmIrrigationSystem& water) {
    using F = FarmTileFeature;
    using S = FarmTileState;
    const int w=grid.GetWidth(), h=grid.GetHeight();
    if (w<=0 || h<=0) return {};
    const auto neighbors=[&](int i) {
        return std::array<int,4>{i%w+1<w ? i+1:-1, i%w>0 ? i-1:-1,
            i/w+1<h ? i+w:-1, i/w>0 ? i-w:-1};
    };
    const auto bed=[](const FarmTile& t) {
        return t.feature==F::None && !t.repellentPlant && t.crop==CropType::None &&
            t.irrigationEnabled && (t.state==S::Empty || t.state==S::Tilled);
    };
    const auto hasBed=[&](int ditch,int exclude) {
        for (int j:neighbors(ditch)) {
            const auto* t=grid.GetTile(j);
            if (j!=exclude && t && bed(*t) && t->heightLevel<=grid.GetTile(ditch)->heightLevel) return true;
        }
        return false;
    };
    Hint till{};
    bool supplied=false;
    for (int i=0;i<grid.GetTileCount();++i) {
        supplied |= water.IsSupplied(i);
        const auto& t=*grid.GetTile(i);
        if (!bed(t) || water.GetSupplyingCanalIndex(i)<0) continue;
        if (t.state==S::Tilled) return {Step::Ready,i};
        if (till.tile<0) till={Step::Till,i};
    }
    if (till.tile>=0) return till;
    const auto nextDitch=[&](int source) {
        for (int j:neighbors(source)) {
            const auto* t=grid.GetTile(j);
            if (t && CanStartCanal(*t) && t->heightLevel<=grid.GetTile(source)->heightLevel && hasBed(j,source))
                return j;
        }
        return -1;
    };
    if (supplied) {
        for (int i:water.GetSupplyOrder()) {
            const int j=nextDitch(i);
            if (j>=0) return {Step::Canal,j};
        }
        return {};
    }
    if (grid.HasPondBank()) {
        Hint fallback{};
        for (int i=0;i<grid.GetTileCount();++i) {
            const auto& t=*grid.GetTile(i);
            if (!pond::IsBank(grid,i) || t.heightLevel>pond::bankLevel || t.retainsPondBank || !CanStartCanal(t)) continue;
            const auto* inland=grid.GetTile(i-1);
            if (i%w>0 && inland && inland->feature==F::Canal && inland->heightLevel<=t.heightLevel)
                return {Step::Bank,i};
            if (fallback.tile<0 && hasBed(i,-1)) fallback={Step::Bank,i};
        }
        return fallback;
    }
    // Start at the field edge, but only where a downhill/level ditch and an irrigable bed will fit.
    for (int dy=0;dy<h;++dy) for (int x=0;x<w;++x) {
        const int i=((h/2+dy)%h)*w+x;
        if (CanStartCanal(*grid.GetTile(i)) && nextDitch(i)>=0) return {Step::Source,i};
    }
    return {};
}
}
