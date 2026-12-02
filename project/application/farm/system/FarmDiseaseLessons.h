#pragma once
#include "farm/core/FarmGrid.h"
#include "farm/system/FarmGrowthSystem.h"
#include <chrono>

namespace farm {
// Experience belongs to the current farm session. Active warnings belong to the tiles,
// never to the lesson history. Receipts are issued only by committed actions or growth.
class FarmDiseaseLessons final {
public:
    struct Experience {
        bool pestInspected{}, pestCured{}, intakeClosed{}, easingObserved{}, recoveryObserved{}, preventionApplied{};
    };
    struct Issues {
        int pests{}, urgent{-1}, waiting{-1};
        bool BlocksNews(bool pestsEnabled) const noexcept { return (pestsEnabled && pests>0) || urgent>=0; }
    };
    using Clock=std::chrono::steady_clock;
    void Bind(const FarmGrid& grid) noexcept {
        if (!bound_ || generation_!=grid.GetGeneration()) {
            *this={}; generation_=grid.GetGeneration(); bound_=true;
        }
    }
    void Expanded(const FarmGrid& grid) noexcept {
        const auto retained=experience_; *this={}; Bind(grid); experience_=retained;
    }
    Issues Inspect(const FarmGrid& grid) noexcept {
        Bind(grid);
        if (!cached_ || revision_!=grid.GetHealthRevision()) {
            issues_={};
            for (int i=0;i<grid.GetTileCount();++i) {
                const auto* t=grid.GetTile(i);
                if (!t) continue;
                if (t->pests.warningDay>0) ++issues_.pests;
                if (t->mold.Phase()==MoldPhase::Healthy || IsHarvestReady(*t)) continue;
                int& pick=t->mold.Phase()==MoldPhase::Recovering ? issues_.waiting : issues_.urgent;
                if (pick<0) pick=i;
            }
            cached_=true; revision_=grid.GetHealthRevision();
        }
        auto result=issues_;
        if (const auto* t=grid.GetSelectedTile(); t && !IsHarvestReady(*t)) {
            if (t->mold.Phase()==MoldPhase::Recovering) result.waiting=grid.GetSelectedIndex();
            else if (t->mold.Phase()!=MoldPhase::Healthy) result.urgent=grid.GetSelectedIndex();
        }
        return result;
    }
    bool Current(const FarmGrid& grid, uint64_t gen,uint64_t revision) const noexcept {
        return grid.GetGeneration()==gen && grid.GetHealthRevision()==revision;
    }
    const Experience& Learned() const noexcept { return experience_; }
    void InspectedPest(const FarmGrid& g) noexcept { Bind(g); experience_.pestInspected=true; }
    void Cured(const FarmGrid& g) noexcept { Bind(g); experience_.pestCured=true; }
    void Closed(const FarmGrid& g,int i) noexcept {
        Bind(g); const auto* t=g.GetTile(i);
        if (t && !t->irrigationEnabled && t->mold.Phase()!=MoldPhase::Healthy && !IsHarvestReady(*t))
            experience_.intakeClosed=true;
    }
    void AppliedPrevention(const FarmGrid& g) noexcept { Bind(g); experience_.preventionApplied=true; }
    void AfterGrowth(const FarmGrid& g,FarmMoldTransitions result) noexcept {
        Bind(g); experience_.easingObserved |= result.easing;
        if (result.recovered<0 || !g.GetTile(result.recovered)) return;
        if (!experience_.recoveryObserved) {
            recovered_=result.recovered; recoveryRevision_=g.GetHealthRevision();
            until_=Clock::now()+std::chrono::seconds(4);
        }
        experience_.recoveryObserved=true;
    }
    bool ShowRecovery(const FarmGrid& g,int selection) const noexcept {
        return selection>=0 && selection==recovered_ && Current(g,generation_,recoveryRevision_) && Clock::now()<until_;
    }
private:
    uint64_t generation_{},revision_{},recoveryRevision_{};
    bool bound_{},cached_{};
    Experience experience_{};
    Issues issues_{};
    int recovered_{-1};
    Clock::time_point until_{};
};
}
