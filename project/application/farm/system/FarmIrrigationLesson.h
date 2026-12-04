#pragma once
#include "farm/core/FarmGrid.h"
#include "farm/system/FarmIrrigationSystem.h"

namespace farm {
// A successful ordinary edit starts one observation. Never attach receipts from a different layout.
class FarmIrrigationLesson final {
public:
    void Watch(const FarmGrid& grid,const FarmIrrigationSystem& water,int index) noexcept {
        Bind(grid);
        const auto* t=grid.GetTile(index);
        if (firstPlant_>=0 || learned_ || !t || (t->feature!=FarmTileFeature::Canal && t->state!=FarmTileState::Planted)) return;
        watched_=index; layout_=grid.GetIrrigationRevision(); step_=water.MeasurementRevision();
    }
    void WatchFirstPlant(const FarmGrid& grid,const FarmIrrigationSystem& water,int i) noexcept {
        Bind(grid);
        const auto* t=grid.GetTile(i);
        if (!t || t->state!=FarmTileState::Planted || !IsPlantableCrop(t->crop)) return;
        firstPlant_=watched_=i; crop_=t->crop; currentReceipt_=false;
        layout_=grid.GetIrrigationRevision(); step_=water.MeasurementRevision();
    }
    int FirstPlant(const FarmGrid& grid) const noexcept {
        const auto* t=generation_==grid.GetGeneration() ? grid.GetTile(firstPlant_) : nullptr;
        return t && t->state==FarmTileState::Planted && t->crop==crop_ ? firstPlant_ : -1;
    }
    bool NeedsFirstDelivery(const FarmGrid& grid) const noexcept { return FirstPlant(grid)>=0 && watched_==firstPlant_; }
    void ForgetPlant(int i) noexcept {
        if (i>=0 && firstPlant_==i) { firstPlant_=watched_=-1; currentReceipt_=false; }
    }
    void EndFirstDay() noexcept { ForgetPlant(firstPlant_); }
    bool Observe(const FarmGrid& grid,const FarmIrrigationSystem& water) noexcept {
        Bind(grid);
        if (firstPlant_>=0 && FirstPlant(grid)<0) {
            ForgetPlant(firstPlant_); return false;
        }
        if (watched_<0) return false;
        if (grid.GetIrrigationRevision()!=layout_) {
            if (firstPlant_<0) { watched_=-1; return false; }
            // Terrain edits may reroute the water, not the crop. GetLastTileFlows rejects stale revisions.
            layout_=grid.GetIrrigationRevision();
        }
        if (water.MeasurementRevision()==step_) return false;
        step_=water.MeasurementRevision();
        const auto flows=water.GetLastTileFlows(grid);
        const auto* t=grid.GetTile(watched_);
        if (!t || flows.empty() || grid.GetWidth()<=0) return false;
        const bool canal=t->feature==FarmTileFeature::Canal;
        const auto received=[&](int i) {
            const auto* bed=grid.GetTile(i);
            if (!bed || static_cast<std::size_t>(i)>=flows.size() || bed->state!=FarmTileState::Planted ||
                !bed->irrigationEnabled || flows[i].soilReceived<=0) return false;
            const int donor=flows[i].soilDonor;
            return water.IsSupplied(donor) && (!canal || donor==watched_);
        };
        const int w=grid.GetWidth(), i=watched_;
        const bool success=canal ? ((i%w>0 && received(i-1)) || (i%w+1<w && received(i+1)) ||
            received(i-w) || received(i+w)) : received(i);
        if (success) { learned_=currentReceipt_=true; watched_=-1; }
        return success;
    }
    bool Learned(const FarmGrid& grid) const noexcept { return generation_==grid.GetGeneration() && learned_; }
    bool HasCurrentReceipt(const FarmGrid& grid) const noexcept {
        return currentReceipt_ && Learned(grid) && grid.GetIrrigationRevision()==layout_ &&
            (firstPlant_<0 || FirstPlant(grid)>=0);
    }
private:
    void Bind(const FarmGrid& grid) noexcept {
        if (generation_!=grid.GetGeneration()) { *this={}; generation_=grid.GetGeneration(); }
    }
    std::uint64_t generation_=0, layout_=0, step_=0;
    int watched_=-1;
    int firstPlant_=-1;
    CropType crop_=CropType::None;
    bool currentReceipt_=false;
    bool learned_=false;
};
}
