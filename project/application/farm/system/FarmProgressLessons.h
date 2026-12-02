#pragma once
#include "farm/system/FarmDevelopmentSystem.h"
#include "farm/system/FarmSowingLesson.h"

namespace farm {
// Session evidence only. Loading an established farm is neither an unlock event nor proof of mastery.
class FarmProgressLessons final {
public:
    enum class Note { None, Tomato, Pumpkin, BothCrops, Rank, Expansion };
    struct Facts {
        std::uint64_t generation{};
        int day{}, rank{}, height{};
        bool staged{}, tomato{}, pumpkin{}, expand{}, standard{}, full{};
    };
    static Facts Inspect(const FarmGrid& grid,const FarmEconomySystem& economy,int day) noexcept {
        const auto access=economy.GetStageAccess();
        const auto d=FarmDevelopmentSystem::Inspect(grid,economy);
        return {grid.GetGeneration(),day,d.rank,d.height,access.restricted,
            access.Allows(CropType::Tomato),access.Allows(CropType::Pumpkin),d.canExpand,d.standardFarm,d.maximumArea};
    }
    void Observe(Facts f,const FarmSowingLesson& use) noexcept {
        if (!bound_ || f.generation!=last_.generation || f.staged!=last_.staged || f.day<last_.day) {
            *this={}; bound_=true; last_=f; return;
        }
        if (f.staged) {
            pendingTomato_=(pendingTomato_ || !last_.tomato) && f.tomato && !use.Used(CropType::Tomato);
            pendingPumpkin_=(pendingPumpkin_ || !last_.pumpkin) && f.pumpkin && !use.Used(CropType::Pumpkin);
        }
        if (f.rank>last_.rank) pendingRank_=true;
        if (f.rank<last_.rank || !f.standard || f.full) pendingRank_=false;
        pendingExpand_=f.expand && f.height!=readExpansionHeight_ && (pendingExpand_ || !last_.expand);
        last_=f;
    }
    Note Next(bool defer=false) const noexcept {
        if (defer) return Note::None;
        if (pendingPumpkin_ && pendingTomato_) return Note::BothCrops;
        if (pendingPumpkin_) return Note::Pumpkin;
        if (pendingTomato_) return Note::Tomato;
        if (pendingExpand_) return Note::Expansion;
        return pendingRank_ ? Note::Rank : Note::None;
    }
    void Dismiss(Note n,std::uint64_t generation) noexcept {
        if (!bound_ || generation!=last_.generation || n==Note::None || n!=Next()) return;
        if (n==Note::BothCrops) pendingTomato_=pendingPumpkin_=false;
        else if (n==Note::Tomato) pendingTomato_=false;
        else if (n==Note::Pumpkin) pendingPumpkin_=false;
        else if (n==Note::Expansion) ReadDevelopment();
        else pendingRank_=false;
    }
    void ReadDevelopment() noexcept {
        pendingRank_=false; pendingExpand_=false;
        if (last_.expand) readExpansionHeight_=last_.height;
    }
    // Expansion replaces the grid just like loading; only this confirmed command carries experience forward.
    void Expanded(Facts after) noexcept {
        ReadDevelopment();
        // The next row is a different offer even when both quotes are affordable.
        pendingExpand_=after.expand && after.height!=readExpansionHeight_;
        last_=after;
        bound_=true;
    }
    bool CropHint(CropType crop,const FarmSowingLesson& use) const noexcept {
        return bound_ && last_.staged && !use.Used(crop) &&
            ((crop==CropType::Tomato && last_.tomato) || (crop==CropType::Pumpkin && last_.pumpkin));
    }
    void PlacedRepellent() noexcept { placed_=true; }
    bool OfferRepellentHelp() const noexcept { return !placed_; }
private:
    Facts last_{};
    int readExpansionHeight_=-1;
    bool bound_=false,placed_=false,pendingTomato_=false,pendingPumpkin_=false,pendingRank_=false,pendingExpand_=false;
};
}
