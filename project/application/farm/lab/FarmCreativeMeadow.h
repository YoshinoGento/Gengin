#pragma once
#include "farm/lab/FarmWorkshopLand.h"
#include "farm/system/FarmTourSystem.h"
#include "farm/system/FarmVisualSystem.h"

namespace farm::meadow {
inline constexpr float travelMargin=12.f;
inline constexpr int spawnRow=workshop::start.height+1;
inline Vector3 Position(const FarmGrid& grid,const FarmVisualSystem& visual,Vector2 cell) noexcept {
    auto p=visual.GetTileCenter(grid,0);
    const auto& l=visual.GetLayout();
    p.x+=cell.x*(l.tileSize+l.tileGap); p.z+=cell.y*(l.tileSize+l.tileGap);
    p.y=tour::FootingHeight(p.x,p.z);
    float soil{};
    if(visual.TryGetSoilHeight(grid,p,soil)) p.y=soil;
    else {
        const int x=static_cast<int>(std::round(cell.x)),z=static_cast<int>(std::round(cell.y));
        if(x>=0 && x<grid.GetWidth() && z>=0 && z<grid.GetHeight())
            p.y=visual.GetTileCenter(grid,z*grid.GetWidth()+x).y;
    }
    return p;
}
inline bool CanStand(const FarmGrid& grid,const FarmVisualSystem& visual,Vector2 cell) noexcept {
    const auto first=visual.GetTileCenter(grid,0);
    const auto& l=visual.GetLayout(); const float pitch=l.tileSize+l.tileGap;
    return tour::Walkable(first.x+cell.x*pitch,first.z+cell.y*pitch);
}
}
