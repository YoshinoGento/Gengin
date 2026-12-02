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
        if (learned_ || !t || (t->feature!=FarmTileFeature::Canal && t->state!=FarmTileState::Planted)) return;
        watched_=index; layout_=grid.GetIrrigationRevision(); step_=water.MeasurementRevision();
    }
    bool Observe(const FarmGrid& grid,const FarmIrrigationSystem& water) noexcept {
        Bind(grid);
        if (watched_<0) return false;
        if (grid.GetIrrigationRevision()!=layout_) { watched_=-1; return false; }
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
        learned_=canal ? ((i%w>0 && received(i-1)) || (i%w+1<w && received(i+1)) ||
            received(i-w) || received(i+w)) : received(i);
        if (learned_) watched_=-1;
        return learned_;
    }
    bool Learned(const FarmGrid& grid) const noexcept { return generation_==grid.GetGeneration() && learned_; }
    bool HasCurrentReceipt(const FarmGrid& grid) const noexcept {
        return Learned(grid) && grid.GetIrrigationRevision()==layout_;
    }
private:
    void Bind(const FarmGrid& grid) noexcept {
        if (generation_!=grid.GetGeneration()) { *this={}; generation_=grid.GetGeneration(); }
    }
    std::uint64_t generation_=0, layout_=0, step_=0;
    int watched_=-1;
    bool learned_=false;
};
}
