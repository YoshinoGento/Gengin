#pragma once
#include "farm/rules/GardenRuleTypes.h"
#include "farm/system/FarmSceneryProjection.h"
#include "farm/system/FarmVisualSystem.h"
#include "farm/system/FarmDevelopmentSystem.h"

namespace farm::rules {
constexpr bool Mark([[maybe_unused]] const Tile& design,[[maybe_unused]] const Tile& game) {
#include "PlayerGardenRule.inl"
}
struct Sample {Tile design,game;};
inline Sample Inspect(land::Cell cell,int index) {
    constexpr FarmVisualLayout layout{};
    constexpr float half=(layout.tileSize+layout.tileGap)*.5f;
    constexpr land::FieldBounds field{layout.center.x,layout.center.z,
        half*FarmDevelopmentSystem::kWidth,half*FarmDevelopmentSystem::kInitialHeight};
    const auto after=land::ProjectCell(cell,index,field);
    return {{cell.height,cell.tree,cell.deck!=0},{after.height,after.tree,after.deck!=0}};
}
}
