#pragma once
#include "farm/lab/FarmCreativeMeadow.h"
#include "farm/system/FarmFirstPerson.h"
#include "farm/system/FarmIrrigationSystem.h"

namespace farm::meadow::exhibit {
inline constexpr int channelX=3, outletRow=8, gapRow=10, sourceRow=12;
inline constexpr Vector2 entryCell{2.f,6.3f};
inline constexpr float lift=2.f, fineSpeed=.32f;
inline constexpr int At(int row) { return row*workshop::sizes.back().width+channelX; }

// Initial scene only. From here on the ordinary tools and irrigation system own these tiles.
inline bool Prepare(FarmGrid& grid) {
    if(grid.GetWidth()!=workshop::sizes.back().width || grid.GetHeight()!=workshop::sizes.back().height) return false;
    FarmGrid::Snapshot board;
    grid.CaptureSnapshot(board);
    for(int row=outletRow;row<=sourceRow;++row) {
        const int level=row-outletRow;
        auto& ditch=board.tiles[At(row)];
        ditch.heightLevel=level;
        if(row!=gapRow) ditch.feature=row==sourceRow?FarmTileFeature::WaterSource:FarmTileFeature::Canal;
        if(row==sourceRow) ditch.waterAmount=.64f;
        auto& bed=board.tiles[At(row)+1];
        bed.heightLevel=level; bed.state=FarmTileState::Tilled;
        if(row==sourceRow || row==outletRow) {
            bed.state=FarmTileState::Planted;
            bed.crop=row==sourceRow?CropType::Carrot:CropType::Pumpkin;
            bed.growth=.80f; bed.moisture=.48f;
        }
        auto& path=board.tiles[At(row)-1];
        path.heightLevel=level; path.footpath=true;
    }
    return grid.ReplaceSnapshot(board);
}

enum class Guide { Dig, FindGap, Flowing, Delivered, Free, Outside };
inline bool ConfirmRestart(float& remaining,bool pressed,float dt) noexcept {
    remaining=(std::max)(0.f,remaining-(std::max)(0.f,dt));
    if(!pressed) return false;
    if(remaining>0.f) {remaining=0.f;return true;}
    remaining=3.f;
    return false;
}
inline Guide Read(const FarmGrid& grid,const FarmIrrigationSystem& water,int target,bool canalBrush) noexcept {
    if(!grid.GetTile(target)) return Guide::Outside;
    const auto* gap=grid.GetTile(At(gapRow));
    const auto* source=grid.GetTile(At(sourceRow));
    const auto* outlet=grid.GetTile(At(outletRow));
    if(!gap || !source || !outlet || source->feature!=FarmTileFeature::WaterSource ||
       outlet->feature!=FarmTileFeature::Canal) return Guide::Free;
    if(gap->feature==FarmTileFeature::None && gap->state==FarmTileState::Empty && !gap->footpath)
        return target==At(gapRow) && canalBrush?Guide::Dig:Guide::FindGap;
    if(!water.IsSupplied(At(outletRow))) return Guide::Free;
    const auto flows=water.GetLastTileFlows(grid);
    return outlet->waterAmount>0.f || (flows.size()>At(outletRow) && flows[At(outletRow)].incoming>0.f)
        ?Guide::Delivered:Guide::Flowing;
}
inline OverviewPose EntryView(const FarmGrid& grid,const FarmVisualSystem& visual) noexcept {
    auto eye=Position(grid,visual,entryCell);
    eye.y+=FirstPerson::eyeHeight+lift;
    const auto delta=visual.GetTileCenter(grid,At(gapRow))-eye;
    return {eye,{std::atan2(-delta.y,std::hypot(delta.x,delta.z)),std::atan2(delta.x,delta.z),0.f}};
}
}
