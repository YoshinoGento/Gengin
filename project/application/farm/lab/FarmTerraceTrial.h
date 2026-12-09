#pragma once

#include "farm/core/FarmGrid.h"
#include "farm/system/FarmIrrigationSystem.h"
#include <algorithm>
#include <cmath>

namespace farm::terrace {
inline constexpr int width=5, rowsPerBed=2, height=3*rowsPerBed;
inline constexpr int walkingColumn=0, channelColumn=1;
inline constexpr int source=(height-1)*width+channelColumn, outlet=channelColumn;
inline constexpr float drainPerSecond=.18f;

inline bool Start(FarmGrid& grid) {
    FarmGrid::Snapshot board;
    board.width=width; board.height=height; board.tiles.resize(width*height);
    constexpr CropType crops[]{CropType::Carrot,CropType::Pumpkin,CropType::Tomato};
    for(int row=0; row<height; ++row) for(int col=0; col<width; ++col) {
        auto& tile=board.tiles[row*width+col];
        const int bed=row/rowsPerBed;
        tile.heightLevel=2*bed;
        if(col==channelColumn) {
            tile.feature=row==height-1 ? FarmTileFeature::WaterSource : FarmTileFeature::Canal;
            tile.waterAmount=.64f;
        } else if(col!=walkingColumn) {
            tile.crop=crops[bed]; tile.state=FarmTileState::Planted;
            tile.growth=.78f; tile.moisture=.42f;
        }
    }
    return grid.ReplaceSnapshot(board);
}

// Only the outlet discharges off the board. All internal transfers belong to the irrigation system.
inline void StepWater(FarmGrid& grid,FarmIrrigationSystem& irrigation,float dt) {
#ifdef FARM_TERRACE_WORKSHOP
    if(!std::isfinite(dt) || dt<=0.f) return;
    irrigation.UpdateWater(grid,dt,1.f);
    const float drain=drainPerSecond*(std::min)(dt,irrigation.GetMaxUpdateDeltaTime());
    // A connected terminal ditch seeps into the ground; disconnected ditches are not water sources.
    for(int i:irrigation.GetSupplyOrder()) {
        const auto* end=grid.GetTile(i);
        if(!end || end->feature!=FarmTileFeature::Canal || irrigation.GetDownstreamCanalCount(i)!=0) continue;
        auto tile=*end; tile.waterAmount=(std::max)(0.f,tile.waterAmount-drain); grid.SetTile(i,tile);
    }
#else
    if(!std::isfinite(dt) || dt<=0.f || grid.GetWidth()!=width || grid.GetHeight()!=height) return;
    const auto* end=grid.GetTile(outlet);
    if(end && end->feature==FarmTileFeature::Canal) {
        auto tile=*end;
        tile.waterAmount=(std::max)(0.f,tile.waterAmount-drainPerSecond*(std::min)(dt,irrigation.GetMaxUpdateDeltaTime()));
        grid.SetTile(outlet,tile);
    }
    irrigation.UpdateWater(grid,dt,1.f);
#endif
}
}
