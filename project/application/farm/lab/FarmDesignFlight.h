#pragma once
#include "farm/system/FarmToolActionSystem.h"
#include <cmath>

namespace farm::design {
enum class Brush { Height, Canal, Intake, Bed, Path };
inline constexpr bool IsCover(Brush b) noexcept {return b==Brush::Bed || b==Brush::Path;}
inline constexpr FarmToolActionSystem::GroundCover Cover(Brush b,bool remove) noexcept {
    using C=FarmToolActionSystem::GroundCover;
    return remove?C::Grass:b==Brush::Bed?C::Bed:C::Path;
}

struct Flight {
    bool active{};
    Brush brush{Brush::Height};
    float altitude{};
    int lastCanal{-1};

    void MoveVertical(float groundedEye,float base,int axis,float dt) noexcept {
        constexpr float speed=4.f, ceiling=16.f;
        altitude=std::clamp(altitude+axis*speed*dt, groundedEye,(std::max)(groundedEye,base+ceiling));
    }
    bool CanEdit(const FarmGrid& grid,const FarmToolActionSystem& tools,int index,bool remove) const noexcept {
        const auto* tile=grid.GetTile(index);
        if(!tile) return false;
        if(IsCover(brush)) return (!remove || (brush==Brush::Path?tile->footpath:tile->state==FarmTileState::Tilled)) &&
            tools.CanPaintCover(*tile,Cover(brush,remove));
        if(brush==Brush::Height)
            return remove ? tile->heightLevel>tools.kMinimumHeightLevel : tile->heightLevel<tools.MaximumAllowedHeight();
        const bool canal=brush==Brush::Canal;
        const auto feature=canal?FarmTileFeature::Canal:FarmTileFeature::WaterSource;
        return tile->feature==(remove?feature:FarmTileFeature::None) && (remove || tile->crop==CropType::None) &&
            (canal?tools.CanToggleCanal(grid,index):tools.CanToggleWaterSource(grid,index));
    }
    bool Connected(int index,int width) const noexcept {
        return lastCanal>=0 && index>=0 && width>0 &&
            std::abs(index%width-lastCanal%width)+std::abs(index/width-lastCanal/width)==1;
    }
};
}
