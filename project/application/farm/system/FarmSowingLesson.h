#pragma once
#include "farm/core/FarmGrid.h"
#include "farm/system/FarmEconomySystem.h"
#include "farm/system/FarmToolActionTypes.h"
#include "farm/system/FarmToolSystem.h"
#include <array>

namespace farm {
// Session evidence, not farm progress. Never restore this from plants or inventory after loading.
class FarmSowingLesson {
public:
    bool Bind(std::uint64_t generation) noexcept {
        if (generation_==generation) return false;
        *this={}; generation_=generation; return true;
    }
    void ForgetChoices() noexcept { chosenTile_=-1; choseBag_=false; }
    void AfterExpansion(std::uint64_t generation) noexcept { generation_=generation; bed_=-1; ForgetChoices(); }
    bool Used(CropType crop) const noexcept {
        const int i=ToCropSlot(crop); return i>=0 && (crops_[i].purchased || crops_[i].sown);
    }
    void ChooseTile(int index) noexcept { chosenTile_=index; }
    bool NeedsShopIntroduction() const noexcept {
        for (const auto& crop:crops_) if (crop.purchased || crop.sown) return false;
        return true;
    }
    void ChooseTool(FarmTool tool) noexcept { choseBag_=tool==FarmTool::Seed; }
    void Bought(const FarmPurchaseResult& result) noexcept {
        const int i=ToCropSlot(result.crop);
        if (i>=0 && result.Succeeded()) crops_[i].purchased=true;
    }
    void Sown(const FarmToolActionResult& result,const FarmGrid& grid) noexcept {
        if (grid.GetGeneration()!=generation_ || result.tool!=FarmTool::Seed || !result.Succeeded()) return;
        const auto* t=grid.GetTile(result.tileIndex);
        if (!t || t->state!=FarmTileState::Planted || !IsPlantableCrop(t->crop)) return;
        auto& evidence=crops_[ToCropSlot(t->crop)];
        evidence.sown=true;
        evidence.independent |= choseBag_ && chosenTile_==result.tileIndex;
    }
    void GuidedSow(const FarmGrid& grid,int index,CropType crop) noexcept {
        const auto* t=grid.GetTile(index);
        if (grid.GetGeneration()==generation_ && t && t->state==FarmTileState::Planted &&
            t->crop==crop && IsPlantableCrop(crop)) crops_[ToCropSlot(crop)].sown=true;
    }
    bool NeedsBagHint(CropType crop) const noexcept {
        const int i=ToCropSlot(crop); return i>=0 && crops_[i].purchased && !crops_[i].sown;
    }
    bool Independent(CropType crop) const noexcept {
        const int i=ToCropSlot(crop); return i>=0 && crops_[i].independent;
    }
    void BeginFirstCrop(const FarmGrid& grid) noexcept {
        Bind(grid.GetGeneration());
        firstCrop_=true;
        bed_=-1;
    }
    bool GrowingFirstCrop(const FarmGrid& grid) const noexcept {
        return firstCrop_ && grid.GetGeneration()==generation_;
    }
    int FirstBed(const FarmGrid& grid) const noexcept {
        const auto* tile=GrowingFirstCrop(grid) ? grid.GetTile(bed_) : nullptr;
        return tile && tile->feature==FarmTileFeature::None && tile->state==FarmTileState::Tilled && !tile->repellentPlant ? bed_ : -1;
    }
    void ObserveWork(const FarmToolActionResult& result,const FarmGrid& grid) noexcept {
        Sown(result,grid);
        if (!GrowingFirstCrop(grid) || !result.Succeeded()) return;
        const auto* tile=grid.GetTile(result.tileIndex);
        if (!tile) return;
        if (result.tool==FarmTool::Hoe && tile->state==FarmTileState::Tilled) bed_=result.tileIndex;
        if (result.tool==FarmTool::Seed && tile->state==FarmTileState::Planted && IsPlantableCrop(tile->crop)) firstCrop_=false;
    }
private:
    struct Evidence { bool purchased{}, sown{}, independent{}; };
    std::array<Evidence,kFarmCropTypeCount> crops_{};
    std::uint64_t generation_{};
    bool firstCrop_{};
    int bed_=-1;
    int chosenTile_=-1;
    bool choseBag_{};
};
}
