#include "farm/system/FarmRuntimeController.h"
#include "farm/system/FarmRuntimeContext.h"
#include "farm/system/FarmVisualSystem.h"
#include "farm/ui/FarmTerrainView.h"
#include "farm/ui/FarmHotbarView.h"
#include "farm/ui/FarmNextGoalView.h"
#include "farm/core/FarmGrid.h"
#include "farm/system/FarmIrrigationSystem.h"
#include "farm/system/FarmGrowthSystem.h"
#include "farm/system/FarmBedMeter.h"
#include "farm/system/FarmDateSystem.h"
#include "farm/system/FarmToolActionSystem.h"
#include "3d/Camera.h"
#include <algorithm>

namespace {
struct BedCopy { std::optional<farmui::Label> label; farmui::HUDIcon icon; };
BedCopy Describe(FarmBedWater water) noexcept {
    using I = farmui::HUDIcon;
    using L = farmui::Label;
    switch (water) {
    case FarmBedWater::Canal: return {L::BedCanal,I::WaterDrop};
    case FarmBedWater::Retained: return {L::BedRetained,I::WaterDrop};
    case FarmBedWater::HandWater: return {L::BedHand,I::WateringCan};
    case FarmBedWater::Supplement: return {L::BedWeak,I::WateringCan};
    case FarmBedWater::Waiting: return {L::BedWaiting,I::Canal};
    case FarmBedWater::Moist: return {L::BedMoist,I::Check};
    case FarmBedWater::Rain: return {L::BedRain,I::Check};
    case FarmBedWater::Excess: return {{},I::WaterDrop}; // Preserve the existing intake/stop instruction.
    default: return {{},I::None};
    }
}

std::optional<farmui::Rect> BedCorner(const Camera& camera, Vector3 center, float pitch,
    bool opposite=false) noexcept {
    center.x += (opposite ? .28f : -.28f) * pitch;
    center.z += .24f * pitch;
    const auto& m = camera.GetViewProjectionMatrix().m;
    const auto clip = [&](int col) {return center.x*m[0][col]+center.y*m[1][col]+center.z*m[2][col]+m[3][col];};
    const float w = clip(3), z = clip(2);
    if (!(w > 0 && z >= 0 && z <= w)) return {};
    constexpr float size = 25.f, halfWidth = 640.f, halfHeight = 360.f;
    const float x = (1+clip(0)/w)*halfWidth, y = (1-clip(1)/w)*halfHeight;
    if (!(x >= size/2 && x <= 2*halfWidth-size/2 && y >= size/2 && y <= 2*halfHeight-size/2)) return {};
    return farmui::Rect{x-size/2,y-size/2,size,size};
}
}

void FarmRuntimeController::AppendFocusBedMeter(const FarmRuntimeContext& s,int pinnedBed) {
    static_assert(farm::FarmBedMeter::kFullStep==farmui::kGrowthSteps);
    const auto* camera=s.host.ReadCamera();
    if (!camera || !s.host.IsViewportFocused()) return;
    const auto& grid=lesson_ ? lesson_->Board() : s.farmGrid;
    int index=pinnedBed>=0 ? pinnedBed : grid.GetSelectedIndex();
    if (pinnedBed<0 && lessonDevice_==farmui::GuideDevice::Mouse) {
        Vector3 origin{}, direction{};
        if (!s.host.IsViewportHovered() || view_.Covers(pointer_) || !s.host.TryBuildViewportRay(origin,direction) ||
            !s.farmVisualSystem.TryPickTile(grid,origin,direction,index)) return;
    }
    const auto meter=farm::ReadBedMeter(grid,index,s.farmGrowthSystem,
        lesson_ ? lesson_->Tools() : s.farmToolActionSystem,lesson_ ? lesson_->Economy() : s.farmEconomySystem,
        lesson_ ? farm::FarmCanalLessonSystem::kPracticeDay : s.farmDateSystem.GetDay());
    if (!meter) return;
    const auto center=s.farmVisualSystem.GetTileCenter(grid,index);
    const auto pitch=s.farmVisualSystem.GetLayout().tileSize;
    auto& marks=view_.bedMarks;
    const auto count=(std::min)(view_.bedMarkCount,marks.size());
    std::size_t slot=0;
    while (slot<count && marks[slot].tileIndex!=index) ++slot;
    // Reuse an existing action mark on the same bed; otherwise reserve the last comparison slot.
    const bool matched=slot<count;
    if (slot==marks.size()) --slot;
    for (bool opposite : {false,true}) {
        const auto r=BedCorner(*camera,center,pitch,opposite);
        if (!r) continue;
        constexpr float margin=farmui::View::BedMark::kMaxPadding;
        const auto overlaps=[&](const farmui::Rect& b) {
            return r->x-margin<b.x+b.width && r->x+r->width+margin>b.x &&
                r->y-margin<b.y+b.height && r->y+r->height+margin>b.y;
        };
        if (r->x<margin || r->y<margin || r->x+r->width+margin>1280.f || r->y+r->height+margin>720.f ||
            view_.AnyHUDRegion(overlaps)) continue;
        bool crowded=false;
        for (std::size_t j=0;j<count;++j) if (j!=slot && overlaps(marks[j].rect)) crowded=true;
        if (crowded) continue;
        const bool seedHint=matched && marks[slot].seedHeight;
        using I=farmui::HUDIcon;
        const auto icon=seedHint ? marks[slot].icon : meter->harvestable ? I::HarvestBasket :
            meter->storageBlocked ? I::Inventory : matched ? marks[slot].icon :
            meter->growthStep>=0 && !meter->lowMoisture ? I::Check : I::WaterDrop;
        marks[slot]={*r,icon,meter->moisture,meter->excess,seedHint,index,true,meter->growthStep,meter->harvestable};
        if (slot==count) ++view_.bedMarkCount;
        if (lesson_ && lesson_->FieldWork()!=farm::FarmCanalLessonSystem::FieldStep::None) {
            using L=farmui::Label;
            const auto reading=meter->storageBlocked ? L::MeterFull : meter->harvestable ? L::MeterRipe :
                meter->excess ? L::MeterWet : meter->growthStep<0 ? L::MeterSoil :
                meter->growthStep==0 ? L::MeterNew : L::MeterGrowing;
            view_.Add(reading,{486,30,744,50});
        }
        return;
    }
}

bool FarmRuntimeController::BuildFirstWaterGoal(const FarmRuntimeContext& s) {
    const auto& grid=s.farmGrid;
    const int target=canalLearning_.FirstPlant(grid);
    const auto* t=grid.GetTile(target);
    if (!t || farm::IsHarvestReady(*t)) return false;
    const auto* selected=grid.GetSelectedTile();
    if (grid.GetSelectedIndex()!=target && selected && selected->feature==farm::FarmTileFeature::None) return false;
    const bool receipt=canalLearning_.HasCurrentReceipt(grid) && farm::FieldWheelNotice::Clock::now()<waterReceiptEnd_;
    if (!receipt && (!canalLearning_.NeedsFirstDelivery(grid) || !t->irrigationEnabled ||
        s.farmGrowthSystem.Evaluate(*t).moistureStatus==FarmMoistureStatus::Excess ||
        s.farmIrrigationSystem.GetSupplyingCanalIndex(target)>=0)) return false;
    using L=farmui::Label;
    using A=farmui::Action;
    view_.shortGoal=true;
    view_.firstWaterReceipt=receipt;
    const bool carrot=t->crop==farm::CropType::Carrot;
    if (receipt) view_.Add(carrot ? L::FirstWaterReceived : L::PracticalWaterReceived,farmui::HUDLayout::shortGoal);
    else {
        const bool showEntry=waterRouteHintSeconds_>=farmui::kWaterEntryAfter;
        const auto goal=carrot ? L::FirstWaterGoal : L::PracticalWaterGoal;
        view_.Add(showEntry ? L::PracticalWaterEntry : goal,farmui::HUDLayout::shortGoal,{A::TerrainField});
        if (farmui::WaterRouteNeedsOutline(waterRouteHintSeconds_)) view_.Outline(A::TerrainField);
    }
    (void)BuildBedWaterHints(s,false);
    AppendFocusBedMeter(s,target);
    return true;
}

bool FarmRuntimeController::BuildSeedHeightHint(const FarmRuntimeContext& s,farm::CropType crop) {
    using Bed=FarmToolActionSystem::SeedBed;
    const auto& tools=s.farmToolActionSystem;
    const auto ideal=tools.IdealSeedHeight(crop);
    const auto* camera=s.host.ReadCamera();
    if (!ideal || !camera) return false;
    const auto& grid=s.farmGrid;
    const int hover=ResolveHoveredTile(s), selected=grid.GetSelectedIndex();
    const auto* target=grid.GetTile(hover>=0 ? hover : selected);
    if (target && target->state==farm::FarmTileState::Planted && s.farmToolSystem.GetCurrentTool()==FarmTool::Seed) return false;
    const int seedIndex=farm::ToCropSlot(crop)-1;
    const auto icon=seedIndex>=0 && static_cast<std::size_t>(seedIndex)<farmui::kCropIcons.size()
        ? farmui::kCropIcons[seedIndex] : farmui::HUDIcon::SeedBag;
    Bed best=Bed::Unavailable;
    const auto inspect=[&](int i) {
        const auto bed=tools.InspectSeedBed(grid,i,crop,s.farmEconomySystem);
        if (bed==Bed::Unavailable) return;
        if (bed==Bed::OtherHeight) { if (best==Bed::Unavailable) best=bed; return; }
        const bool till=bed==Bed::TillFirst;
        if (till && (best==Bed::Ready || best==Bed::NeedSeed)) return;
        const auto rect=BedCorner(*camera,s.farmVisualSystem.GetTileCenter(grid,i),s.farmVisualSystem.GetLayout().tileSize);
        if (!rect) return;
        // Prefer a prepared bed over telling the player to hoe another one.
        if (!till && best==Bed::TillFirst) view_.bedMarkCount=0;
        best=bed;
        if (view_.bedMarkCount<view_.bedMarks.size())
            view_.bedMarks[view_.bedMarkCount++]={*rect,till ? farmui::HUDIcon::Hoe : icon,0.f,false,true,i};
    };
    if (hover>=0) inspect(hover);
    if (selected>=0 && selected!=hover) inspect(selected);
    for (int i=0;i<grid.GetTileCount();++i) {
        if (view_.bedMarkCount==view_.bedMarks.size() && best!=Bed::TillFirst) break;
        if (i!=selected && i!=hover) inspect(i);
    }
    if (best==Bed::Unavailable || (best==Bed::OtherHeight && *ideal>tools.MaximumAllowedHeight())) return false;
    using L=farmui::Label;
    const auto label=best==Bed::TillFirst ? L::FieldHeightHoe : best==Bed::NeedSeed ? L::FieldHeightBuy :
        best==Bed::OtherHeight ? L::FieldHeightShape : L::FieldHeightSeed;
    view_.shortGoal=true;
    const auto before=view_.count;
    view_.Metric(label,farmui::HUDLayout::shortGoal,308,"H"+std::to_string(*ideal));
    if (best==Bed::NeedSeed && view_.count>before) view_.items[before].request={farmui::Action::OpenSeedShop};
    return true;
}

std::optional<farmui::Label> FarmRuntimeController::BuildBedWaterHints(const FarmRuntimeContext& s, bool reviewWater) {
    const auto& grid = s.farmGrid;
    const auto* camera = s.host.ReadCamera();
    if (!camera) return {};
    const int selected = grid.GetSelectedIndex();
    const auto& irrigation = s.farmIrrigationSystem;
    const auto flows = irrigation.GetLastTileFlows(grid);
    const double seconds = flows.empty() ? 0 : irrigation.GetLastStep(grid).simulatedSeconds;
    const auto waterAt = [&](int i, const farm::FarmTile& tile) {
        const auto* flow = static_cast<std::size_t>(i)<flows.size() ? &flows[i] : nullptr;
        return FarmGrowthSystem::ReadBedWater(s.farmGrowthSystem.Evaluate(tile),irrigation.GetWaterStatus(grid,i),
            flow ? flow->soilReceived : 0.f, flow ? flow->rainReceived : 0.f, seconds);
    };
    if (reviewWater) {
        using Icon=farmui::HUDIcon;
        struct Candidate { int tile=-1; farmui::View::BedMark mark{}; };
        Candidate chosen, thirsty, wet, leave;
        std::array<Candidate,farmui::View::kMaxBedMarks> first{};
        std::size_t count=0;
        for (int i=0;i<grid.GetTileCount();++i) {
            const auto* tile=grid.GetTile(i);
            if (!tile || tile->state!=farm::FarmTileState::Planted || farm::IsHarvestReady(*tile)) continue;
            const auto water=waterAt(i,*tile);
            if (water==FarmBedWater::None) continue;
            const auto rect=BedCorner(*camera,s.farmVisualSystem.GetTileCenter(grid,i),s.farmVisualSystem.GetLayout().tileSize);
            if (!rect) continue;
            const bool hand=water==FarmBedWater::HandWater || water==FarmBedWater::Supplement;
            const bool excess=water==FarmBedWater::Excess;
            const Candidate c{i,{*rect,hand ? Icon::WateringCan : Icon::Check,tile->moisture,excess,false,i}};
            if (i==selected) chosen=c;
            if (count<first.size()) first[count++]=c;
            if (hand && (thirsty.tile<0 || c.mark.moisture<thirsty.mark.moisture)) thirsty=c;
            if (excess && wet.tile<0) wet=c;
            if (!hand && !excess && leave.tile<0) leave=c;
        }
        if (count) {
            // Keep the selected bed and a contrast visible within the existing three-marker budget.
            std::array<int,farmui::View::kMaxBedMarks> shown{};
            const auto add=[&](const Candidate& c) {
                auto& n=view_.bedMarkCount;
                if (c.tile<0 || n>=shown.size()) return;
                for (std::size_t i=0;i<n;++i) if (shown[i]==c.tile) return;
                shown[n]=c.tile; view_.bedMarks[n++]=c.mark;
            };
            add(thirsty); add(chosen); add(wet); add(leave);
            for (std::size_t i=0;i<count;++i) add(first[i]);
            return thirsty.tile>=0 ? farmui::Label::FieldReviewWater : farmui::Label::FieldReviewWait;
        }
    }
    std::optional<farmui::Label> title;
    const auto inspect = [&](int i) {
        const auto* tile = grid.GetTile(i);
        if (!tile || tile->state != farm::FarmTileState::Planted) return;
        BedCopy copy{{},farmui::HUDIcon::None};
        bool excess=false;
        if (farm::IsHarvestReady(*tile)) {
            const auto result=s.farmToolActionSystem.EvaluateTool(grid,i,FarmTool::Harvest,tile->crop,&s.farmEconomySystem);
            if (result.status==FarmToolActionStatus::Harvested) copy={farmui::Label::BedRipe,farmui::HUDIcon::HarvestBasket};
        } else {
            const auto water=waterAt(i,*tile);
            excess=water==FarmBedWater::Excess;
            copy=Describe(water);
        }
        if (i == selected) title = copy.label;
        if (copy.icon == farmui::HUDIcon::None || (copy.icon == farmui::HUDIcon::Check && i != selected)) return;
        for (std::size_t k = 0; copy.icon!=farmui::HUDIcon::HarvestBasket && k < view_.bedMarkCount; ++k)
            if (view_.bedMarks[k].icon == copy.icon && view_.bedMarks[k].excess == excess) return;
        const auto rect = BedCorner(*camera,s.farmVisualSystem.GetTileCenter(grid,i),s.farmVisualSystem.GetLayout().tileSize);
        if (rect && view_.bedMarkCount < view_.bedMarks.size())
            view_.bedMarks[view_.bedMarkCount++] = {*rect, copy.icon, tile->moisture, excess,false,i};
    };
    inspect(selected);
    // A ready bed should be visible even when the selected plant needs attention.
    for (int i=0; i<grid.GetTileCount(); ++i) {
        if (view_.bedMarkCount == view_.bedMarks.size()) break;
        const auto* tile=grid.GetTile(i);
        if (i!=selected && tile && farm::IsHarvestReady(*tile)) inspect(i);
    }
    for (int i=0; i<grid.GetTileCount() && view_.bedMarkCount<view_.bedMarks.size(); ++i)
        if (const auto* tile=grid.GetTile(i); i!=selected && tile && !farm::IsHarvestReady(*tile)) inspect(i);
    return title;
}

void FarmRuntimeController::InspectForecast(const FarmRuntimeContext& s, farmui::TerrainViewState& state) {
    const auto& preview = s.farmIrrigationPreviewSystem;
    const auto* grid = preview.GetPreviewGrid();
    if (!grid) return;
    const auto& forecast = preview.Forecast();
    state.forecastAvailable = true;
    state.forecastCounts = forecast.Summary();
    Vector3 origin{}, direction{};
    if (!state.forecastCounts.fields || !s.host.IsViewportFocused() || !s.host.IsViewportHovered() ||
        farmui::View::kTerrainTop.Contains(pointer_) || farmui::View::kTerrainBottom.Contains(pointer_) ||
        !s.host.TryBuildViewportRay(origin,direction)) {
        forecastPick_.valid = false;
        return;
    }
    const auto same = [](const Vector3& a, const Vector3& b) { return a.x == b.x && a.y == b.y && a.z == b.z; };
    if (!forecastPick_.valid || forecastPick_.revision != preview.CandidateRevision() ||
        !same(origin,forecastPick_.origin) || !same(direction,forecastPick_.direction)) {
        int hit = -1;
        if (!s.farmVisualSystem.TryPickTile(*grid,origin,direction,hit) || !forecast.Inspect(hit)) hit = -1;
        forecastPick_ = {preview.CandidateRevision(),origin,direction,hit,true};
    }
    if (const auto* field = forecast.Inspect(forecastPick_.index)) {
        state.inspected = *field;
        const auto* tile = grid->GetTile(forecastPick_.index);
        state.inspectedClosed = tile && !tile->irrigationEnabled;
    }
}
