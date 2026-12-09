#include "farm/system/FarmRuntimeController.h"
#include "farm/system/FarmRuntimeContext.h"
#include "farm/system/FarmProgressionSystem.h"
#include "farm/system/FarmIrrigationPreviewSystem.h"
#include "farm/system/views/FarmViewQueries.h"
#include "farm/system/FarmSoilSystem.h"
#include "farm/system/FarmToolActionSystem.h"
#include "farm/system/FarmTimeAdvanceControlSystem.h"
#include "farm/system/FarmFeedbackSystem.h"
#include "farm/system/FarmCropSelectionSystem.h"
#include "farm/system/FarmContestDaySystem.h"
#include "farm/system/FarmInputSystem.h"
#include "farm/render/FarmSeedShopRenderer.h"
#include "level/LevelGameplaySystem.h"
#include "farm/ui/FarmHotbarView.h"
#include "farm/ui/FarmMenuView.h"
#include "farm/ui/FarmFieldActionView.h"
#include "farm/ui/FarmPestView.h"
#include "farm/ui/FarmWeatherView.h"
#include "farm/ui/FarmTimeAdvanceView.h"
#include "farm/ui/FarmCameraView.h"
#include "farm/ui/FarmTerrainView.h"
#include "farm/ui/FarmNextGoalView.h"
#include "farm/ui/FarmRecoveryView.h"
#include "farm/ui/FarmQualityView.h"
#include "farm/ui/FarmHarvestDisplayView.h"
#include "farm/ui/FarmPlayFlowView.h"
#include "farm/ui/FarmCanalLessonView.h"
#include "farm/ui/FarmObservationView.h"

namespace {
using farmui::Action;
using farmui::Label;
} // namespace

void FarmRuntimeController::BuildTerrainScreen(const FarmRuntimeContext &s) {
    const auto &preview = s.farmIrrigationPreviewSystem;
    const int index = s.farmGrid.GetSelectedIndex();
    const auto *tile = s.farmGrid.GetTile(index);
    const bool unlocked = !s.farmProgressionSystem.IsCleared();
    farmui::TerrainViewState state;
    state.preview = preview.IsActive();
    state.canConfirm = preview.CanConfirm(s.farmGrid);
    state.canRaise = unlocked && tile && tile->heightLevel < s.farmToolActionSystem.MaximumAllowedHeight();
    state.canLower = unlocked && tile && tile->heightLevel > FarmToolActionSystem::kMinimumHeightLevel;
    state.canCanal = unlocked && s.farmToolActionSystem.CanToggleCanal(s.farmGrid, index);
    state.canSource = unlocked && s.farmToolActionSystem.CanToggleWaterSource(s.farmGrid, index);
    state.canPath = unlocked && tile;
    state.canUndo = unlocked && s.farmToolActionSystem.GetHistory().CanUndo();
    state.canRedo = unlocked && s.farmToolActionSystem.GetHistory().CanRedo();
    state.canCompost = unlocked && tile && FarmSoilSystem::CanCompost(*tile);
    state.canSetIrrigation = unlocked && s.farmToolActionSystem.CanSetIrrigation(s.farmGrid, index);
    state.irrigationEnabled = tile && tile->irrigationEnabled;
    state.status = state.preview ? (brush_ == 1   ? Label::PathActive
                                    : brush_ == 2 ? Label::RemoveActive
                                                  : Label::Preview)
                                 : (status_ == Label::Failure ? status_ : Label::PauseCapture);
    if (!state.preview && status_ != Label::Failure && terrainLesson_)
        state.status = terrainLessonCommitted_ ? Label::PracticalWaterReturn : Label::PracticalWaterEdit;
    state.pathIssue = preview.GetPathIssue();
    if (state.preview && preview.GetOperation() == farm::FarmIrrigationPreviewOperation::RaiseTerrain)
        state.status = Label::RaiseBrush;
    if (state.preview && preview.GetOperation() == farm::FarmIrrigationPreviewOperation::LowerTerrain)
        state.status = Label::LowerBrush;
    state.blockedTileIndex = preview.GetBlockedTileIndex();
    state.changeCount = preview.GetChangeCount();
    if (!state.preview && tile) {
        if (tile->feature == farm::FarmTileFeature::Canal || tile->feature == farm::FarmTileFeature::WaterSource)
            state.canalPercent = static_cast<int>(tile->waterAmount * 100.f + .5f);
        else if (state.canSetIrrigation) {
            const auto flows = s.farmIrrigationSystem.GetLastTileFlows(s.farmGrid);
            state.bedIntake = !tile->irrigationEnabled ? Label::IntakeClosedShort
                              : static_cast<std::size_t>(index) < flows.size() && flows[index].soilReceived > 0
                                  ? Label::CanalBedReceived
                                  : Label::CanalBedNoReceipt;
        }
    }
    // Read candidate values without publishing them to the authoritative grid.
    int displayedIndex = index;
    if (const auto *candidate = preview.GetPreviewGrid()) {
        displayedIndex = candidate->GetSelectedIndex();
        tile = candidate->GetTile(displayedIndex);
        if (state.canConfirm)
            InspectForecast(s, state);
    }
    const int firstPlant = canalLearning_.FirstPlant(s.farmGrid);
    const auto *firstTile = s.farmGrid.GetTile(firstPlant);
    if (firstTile && canalLearning_.NeedsFirstDelivery(s.farmGrid) && s.farmDateSystem.GetDay() == 1 &&
        firstTile->irrigationEnabled && !farm::IsHarvestReady(*firstTile) &&
        s.farmGrowthSystem.Evaluate(*firstTile).moistureStatus != FarmMoistureStatus::Excess) {
        if (state.preview && state.canConfirm &&
            (preview.GetOperation() == farm::FarmIrrigationPreviewOperation::ToggleCanal ||
             preview.GetOperation() == farm::FarmIrrigationPreviewOperation::ToggleWaterSource ||
             preview.GetOperation() == farm::FarmIrrigationPreviewOperation::PlaceCanalPath)) {
            if (const auto *predicted = preview.Forecast().Inspect(firstPlant); predicted && predicted->Valid())
                state.status = predicted->after > 0 ? Label::FirstWaterPreview : Label::FirstWaterIncomplete;
        } else if (!state.preview && status_ != Label::Failure) {
            state.status = s.farmIrrigationSystem.GetSupplyingCanalIndex(firstPlant) >= 0 ? Label::FirstWaterJoined
                           : s.farmIrrigationSystem.GetWaterSourceCount() > 0             ? Label::PracticalWaterEdit
                                                                                          : Label::FirstWaterSource;
        }
    }
    state.tileValues = tile ? farm::presentation::Numbers("%d / H%d / %.0f / %.0f", displayedIndex, tile->heightLevel,
                                                          tile->moisture * 100, tile->growth * 100)
                            : "--";
    farmui::BuildTerrainView(view_, state);
}

void FarmRuntimeController::BuildFieldScreen(const FarmRuntimeContext &s) {
    if (terrain_) {
        BuildTerrainScreen(s);
        return;
    }
    if (observation_) {
        BuildObservationOverlay(view_, s);
        return;
    }
    if (walk_.Active() && !s.farmProgressionSystem.IsCleared() && !paused_) {
        view_.compactHUD = true;
        view_.simpleField = true;
        view_.Add(Label::WalkLeave, {24, 24, 190, 44}, {Action::WalkToggle});
        view_.Heading(Label::WalkKeys, {24, 618, 412, 38});
        view_.Heading(Label::WalkMouse, {24, 660, 412, 38});
        return;
    }
    const auto hud = s.host.BuildFarmHUDViewData();
    const auto menuIndex = view_.count;
    const auto &preview = s.farmIrrigationPreviewSystem;
    const auto canConfirm = preview.IsActive() ? std::optional{preview.CanConfirm(s.farmGrid)} : std::nullopt;
    if (farmui::BuildFieldHeader(view_, hud, fieldDetails_, canConfirm, s.farmCropSelectionSystem.IsOpen())) {
        BuildFieldToolbar(s, hud, menuIndex);
    }
}

void FarmRuntimeController::BuildFieldToolbar(const FarmRuntimeContext &s, const FarmHUDViewData &hud,
                                              std::size_t menuIndex) {
    farmui::BuildFieldGuideEntry(view_, fieldDetails_, TourAvailable(s));
    if (!paused_ && !s.host.IsFollowingPlayer() && !s.farmProgressionSystem.IsCleared() &&
        !s.farmTimeAdvance.Read().status.active)
        view_.Add(Label::WalkEnter, {24, 358, 188, 44}, {Action::WalkToggle});
    int barFocus = hotbarSlot_;
    if (barFocus < 0 && s.farmToolSystem.WheelSelectsSeeds())
        barFocus = farmui::HotbarSlot({Action::Crop, farm::ToCropSlot(hud.selectedSeedCrop)});
    farmui::BuildHotbarView(view_, hud, !s.farmProgressionSystem.IsCleared(), barFocus);
    view_.hotbarAtFieldEdge = !s.farmProgressionSystem.IsCleared() && !s.farmTimeAdvance.Read().status.active &&
                              hud.selectedTileIndex >= 0 && hud.selectedTileIndex < s.farmGrid.GetWidth();
    const auto timeAdvance = s.farmTimeAdvance.Read();
    const bool held = paused_ || timeAdvance.held;
    if (fieldDetails_ || timeAdvance.status.active)
        farmui::BuildTimeAdvanceControl(
            view_, timeAdvance, !s.farmProgressionSystem.IsCleared() && !s.farmProgressionSystem.IsFreeFarming());
    if (!fieldDetails_) {
        if (!s.host.IsFollowingPlayer() && !timeAdvance.status.active && !s.farmProgressionSystem.IsCleared()) {
            farmui::BuildFieldStorageEntry(view_,true);
            farmui::BuildSpeedChoices(view_,farmui::SpeedPlacement::RightRail,true,!held,s.farmDateSystem.GetTimeScale());
        }
        view_.IconButton(Label::Terrain, farmui::HUDIcon::Terrain, {260, 24, 52, 52}, {Action::TerrainField},
                         !s.farmProgressionSystem.IsCleared());
        if (held)
            view_.IconButton(Label::Play, farmui::HUDIcon::Play, {328, 24, 52, 52}, {Action::Pause});
    } else
        farmui::BuildPlayQuickView(view_, held, !s.farmProgressionSystem.IsCleared(),
                                   !s.farmProgressionSystem.IsCleared(), s.farmDateSystem.GetTimeScale());

    const auto *reserved = s.farmEconomySystem.GetContestReservation();
    const auto weather =
        FarmWeatherSystem::Inspect(s.farmDateSystem.GetDay(), s.farmProgressionSystem.WeatherVersion());
    const auto *tile = s.farmGrid.GetSelectedTile();
    const int index = s.farmGrid.GetSelectedIndex();
    if (!timeAdvance.status.active) {
        const int stock = s.farmEconomySystem.GetFungicideCount();
        const bool armed =
            stock > 0 && fungicideTargetGeneration_ != 0 && fungicideTargetGeneration_ == s.farmGrid.GetGeneration();
        const auto *target =
            lessonDevice_ == farmui::GuideDevice::Mouse ? s.farmGrid.GetTile(ResolveHoveredTile(s)) : tile;
        const auto state = FarmFungicideSystem::Inspect(target, s.farmEconomySystem);
        const bool enabled = !s.farmProgressionSystem.IsCleared() && !s.host.IsTimelineScrubbing();
        farmui::BuildFungicideTargetView(view_, state, stock, armed, enabled,
                                         FarmFungicideSystem::ProtectionRemaining(target));
        if (!armed && fieldDetails_ && state != FarmFungicideSystem::Status::Protected &&
            FarmFungicideSystem::ProtectionRemaining(tile) <= 0.f) {
            farmui::BuildFungicideView(view_, FarmFungicideSystem::Inspect(tile, s.farmEconomySystem), stock, 0.f,
                                       index, enabled, !diseaseLessons_.Learned().preventionApplied,
                                       s.farmGrid.GetGeneration(), s.farmGrid.GetHealthRevision());
        }
    }
    const auto forecast =
        tile ? s.farmGrowthSystem.Evaluate(
                   *tile, s.farmCropSelectionSystem.GetSelectedCrop(), s.farmDateSystem.GetTimeScale(),
                   s.farmIrrigationSystem.GetAvailableIrrigationStrength(s.farmGrid, index), weather.soilRainPerSecond)
             : FarmGrowthForecast{};
    const auto water =
        FarmGrowthSystem::AnalyzeWater(tile, forecast, s.farmIrrigationSystem.GetWaterStatus(s.farmGrid, index));
    if (fieldDetails_)
        farmui::BuildWeatherView(view_, weather, forecast.rainAdvice);
    auto seedStatus = FarmToolActionStatus::None;
    if (fieldDetails_ && water.advice == FarmWaterAdvice::Plant) {
        const auto choice =
            hotbarSlot_ >= farmui::kFirstSeedSlot ? farmui::FocusedHotbarRequest(view_) : farmui::Request{};
        const auto crop =
            choice.action == Action::Crop ? farm::CropTypeFromSlot(choice.argument) : hud.selectedSeedCrop;
        seedStatus =
            s.farmToolActionSystem.EvaluateTool(s.farmGrid, index, FarmTool::Seed, crop, &s.farmEconomySystem).status;
    }
    if (fieldDetails_) {
        farmui::BuildWaterGuidanceView(view_, water, !s.farmProgressionSystem.IsCleared(),
                                       s.farmToolActionSystem.CanSetIrrigation(s.farmGrid, index), seedStatus);
        farmui::BuildPlayCropStatusView(view_, hud.feedback != FarmHUDFeedback::None,
                                        s.farmEconomySystem.GetProtectedCropCount(),
                                        reserved ? reserved->quality.crop : farm::CropType::None, nullptr);
        farmui::BuildCameraView(view_, s.host.IsFollowingPlayer(), s.levelGameplay.HasPlayer());
        farmui::BuildFieldStorageEntry(view_, !s.farmProgressionSystem.IsCleared());
        // The field button acts on the equipped tool, not the candidate shown in the picker.
        if (hotbarSlot_ < 0) {
            const auto evaluation =
                s.farmToolActionSystem.EvaluateTool(s.farmGrid, s.farmToolSystem.GetCurrentTool(),
                                                    s.farmCropSelectionSystem.GetSelectedCrop(), &s.farmEconomySystem);
            farmui::BuildFieldActionView(view_, evaluation, held, s.farmProgressionSystem.IsCleared(), hud.nextAction,
                                         hud.contestSeason);
        }
    }
    if (fieldDetails_ ||
        (!s.host.IsFollowingPlayer() && !timeAdvance.status.active && !s.farmProgressionSystem.IsCleared()))
        farmui::BuildFieldShopEntry(view_, s.farmSeedShopRenderer.IsReady() && !s.farmProgressionSystem.IsCleared(),
                                    shopKeyFocus_);
    AppendFieldGoal(s, hud, water, menuIndex);
}

void FarmRuntimeController::AppendFieldGoal(const FarmRuntimeContext &s, const FarmHUDViewData &hud,
                                            const FarmWaterGuidance &water, std::size_t menuIndex) {
    const auto timeAdvance = s.farmTimeAdvance.Read();
    const bool held = paused_ || timeAdvance.held;
    const auto *tile = s.farmGrid.GetSelectedTile();
    const int index = s.farmGrid.GetSelectedIndex();
    FarmNextGoalContext goalContext;
    goalContext.canOpenStore = s.farmSeedShopRenderer.IsReady();
    goalContext.justHarvested = hud.feedback == FarmHUDFeedback::Harvest;
    goalContext.waterAdvice = water.advice;
    goalContext.selectedCrop = hud.selectedSeedCrop;
    goalContext.day = hud.day;
    goalContext.blocked = s.farmProgressionSystem.IsCleared() || s.host.IsTimelineScrubbing();
    goalContext.pestsEnabled = s.farmProgressionSystem.PestsEnabled();
    goalContext.contestSeason = hud.contestSeason;
    goalContext.paused = held;
    const auto goal =
        FarmNextGoalSystem::Evaluate(FarmNextGoalSystem::Inspect(s.farmGrid, s.farmEconomySystem, goalContext));
    // News borrows the menu badge, never the crop-care or deadline prompt.
    const auto issues = diseaseLessons_.Inspect(s.farmGrid);
    const bool quiet = !goalContext.blocked && !timeAdvance.status.active && !held &&
                       (goal.kind == FarmNextGoalKind::SelectSoil || goal.kind == FarmNextGoalKind::Grow) &&
                       goal.contestDay == 0 && hud.feedback == FarmHUDFeedback::None &&
                       (!tile || tile->mold.Phase() == farm::MoldPhase::Healthy);
    if (menuIndex < view_.count && progressLessons_.Next(!quiet || issues.BlocksNews(goalContext.pestsEnabled)) !=
                                       farm::FarmProgressLessons::Note::None)
        view_.items[menuIndex].value = "+";
    const auto recovery =
        FarmRecoverySystem::Inspect(s.farmGrid, s.farmEconomySystem, s.farmDateSystem.GetDay(), goalContext.blocked);
    const auto *last = s.farmEconomySystem.GetLastStoredHarvest();
    const bool readingHarvest =
        goalContext.justHarvested ||
        (tile && tile->state == farm::FarmTileState::Tilled && s.farmToolSystem.GetCurrentTool() == FarmTool::Harvest &&
         last && last->harvestedDay == hud.day && !timeAdvance.status.active && goal.contestDay == 0 &&
         goal.pestTile < 0);
    const auto weight = readingHarvest && !goalContext.blocked ? farm::presentation::LatestWeight(s) : std::nullopt;
    if (!goalContext.blocked && goal.pestTile >= 0) {
        farmui::BuildPestView(view_, goal.pestTile, index == goal.pestTile, goal.kind == FarmNextGoalKind::PestWarning,
                              issues.pests, s.farmProgressionSystem.PestSpread().version != 0,
                              !diseaseLessons_.Learned().pestInspected && !diseaseLessons_.Learned().pestCured,
                              s.farmGrid.GetGeneration(), s.farmGrid.GetHealthRevision());
    } else if (!goalContext.blocked && goal.kind != FarmNextGoalKind::Submit && issues.urgent >= 0) {
        const bool selected = issues.urgent == index;
        const bool stop = selected && water.advice == FarmWaterAdvice::CloseIntake;
        const Action action = !selected ? Action::MoldFocus : stop ? Action::MoldStop : Action::None;
        const bool sick = selected && water.mold == farm::MoldPhase::Sick;
        view_.shortGoal = action == Action::None;
        view_.Add(!selected ? Label::MoldFind
                  : stop    ? (sick ? Label::MoldSick : Label::MoldWarning)
                            : (sick ? Label::MoldSickClosed : Label::MoldWait),
                  farmui::HUDLayout::shortGoal,
                  {action, issues.urgent, 0, s.farmGrid.GetGeneration(), s.farmGrid.GetHealthRevision()},
                  action != Action::None);
        if (stop && !diseaseLessons_.Learned().intakeClosed) {
            view_.shortGoalDetail = true;
            view_.Add(Label::MoldCause, farmui::HUDLayout::shortGoalDetail);
        }
    } else if (weight) {
        farmui::BuildHarvestWeightNotice(view_, *weight);
    } else if (recovery.CanClaim() || recovery.status == FarmRecoverySystem::Status::ClaimedToday) {
        farmui::BuildRecoveryPrompt(view_, recovery.status);
    } else if (timeAdvance.held) {
        farmui::BuildTimeAdvanceStatus(view_, timeAdvance);
    } else if (!goalContext.blocked && goal.contestDay == 0 && !timeAdvance.status.active && issues.waiting == index &&
               index >= 0) {
        view_.shortGoal = true;
        view_.Add(water.HasExcessMoisture() ? Label::MoldStillWet : Label::MoldDraining, farmui::HUDLayout::shortGoal);
    } else if (!goalContext.blocked && goal.contestDay == 0 && !timeAdvance.status.active &&
               diseaseLessons_.ShowRecovery(s.farmGrid, index)) {
        view_.shortGoal = true;
        view_.Add(Label::MoldRecoveredBed, farmui::HUDLayout::shortGoal);
    } else if (farm::FieldWheelNotice::Clock::now() < gapNoticeEnd_) {
        view_.Add(Label::GapDone, {382, 24, 820, 48});
    } else if (sowing_.GrowingFirstCrop(s.farmGrid) && hud.day == 1 && !goalContext.blocked &&
               !s.host.IsFollowingPlayer() && !timeAdvance.status.active && goal.contestDay == 0 &&
               (goal.kind == FarmNextGoalKind::Till || goal.kind == FarmNextGoalKind::SelectSoil ||
                goal.kind == FarmNextGoalKind::BuySeed || goal.kind == FarmNextGoalKind::Plant)) {
        const int bed = sowing_.FirstBed(s.farmGrid);
        const auto hint = farm::home::SeedForBed(s.farmGrid, bed, s.farmGrid.GetGeneration(), s.farmToolActionSystem,
                                                 s.farmEconomySystem, farm::CropType::Carrot);
        if (bed < 0 && goal.kind != FarmNextGoalKind::Plant && goal.kind != FarmNextGoalKind::BuySeed) {
            view_.shortGoal = true;
            view_.Add(Label::FirstCropTill, farmui::HUDLayout::shortGoal);
        } else {
            const auto next = hint.step == farm::home::Step::Sow       ? FarmNextGoalKind::Plant
                              : hint.step == farm::home::Step::BuySeed ? FarmNextGoalKind::BuySeed
                                                                       : goal.kind;
            farmui::BuildFarmNextGoalView(view_, {next}, farmui::HUDLayout::shortGoal.Contains(pointer_), false, {},
                                          true, goalContext.canOpenStore, sowing_.NeedsShopIntroduction());
        }
    } else if (hud.day == 1 && goal.contestDay == 0 && !goalContext.blocked && !held && !timeAdvance.status.active &&
               !s.host.IsFollowingPlayer() && BuildFirstWaterGoal(s)) {
        // The tracked bed already has its meter; ordinary hover is still available on other tiles.
    } else if (goal.contestDay == 0 && !goalContext.blocked && canalLearning_.FirstPlant(s.farmGrid) < 0 &&
               canalLearning_.HasCurrentReceipt(s.farmGrid) &&
               farm::FieldWheelNotice::Clock::now() < waterReceiptEnd_) {
        view_.shortGoal = true;
        view_.Add(Label::PracticalWaterReceived, farmui::HUDLayout::shortGoal);
    } else if (UsesWaterRouteHint() && !goalContext.blocked && !held && !timeAdvance.status.active &&
               goal.contestDay == 0 && hud.feedback == FarmHUDFeedback::None && !s.host.IsFollowingPlayer() &&
               (quiet || goal.kind == FarmNextGoalKind::Till)) {
        view_.shortGoal = true;
        view_.Add(farmui::WaterRoutePrompt(waterRouteHintSeconds_), farmui::HUDLayout::shortGoal);
        if (farmui::WaterRouteNeedsOutline(waterRouteHintSeconds_))
            view_.Outline(Action::TerrainField);
    } else if (s.farmGrid.HasPondBank() && hud.day == 1 && s.farmIrrigationSystem.GetSuppliedCanalCount() == 0) {
        view_.Add(Label::PondCut, farmui::HUDLayout::shortGoal);
    } else {
        const auto review = hud.contestSeason && goal.contestDay == 0 && goal.kind != FarmNextGoalKind::StoredHarvest
                                ? FarmContestComparisonSystem::ReviewOnField(hud.day, s.farmToolSystem.GetCurrentTool(),
                                                                             hud.selectedSeedCrop,
                                                                             s.farmEconomySystem.GetContestResults())
                                : FarmContestComparisonSystem::FieldReview{};
        if (review.focus == FarmQualityFocus::Terrain && !goalContext.blocked && !s.host.IsFollowingPlayer() &&
            !timeAdvance.status.active && BuildSeedHeightHint(s, review.crop)) {
            AppendFocusBedMeter(s);
            return;
        }
        const bool reviewWater = review.focus == FarmQualityFocus::Water;
        const auto bed =
            (!held || reviewWater) && !goalContext.blocked && !s.host.IsFollowingPlayer() && !timeAdvance.status.active
                ? BuildBedWaterHints(s, reviewWater)
                : std::nullopt;
        if (bed == Label::FieldReviewWater || bed == Label::FieldReviewWait) {
            view_.shortGoal = true;
            view_.Add(*bed, farmui::HUDLayout::shortGoal);
        } else
            farmui::BuildFarmNextGoalView(view_, goal, farmui::HUDLayout::shortGoal.Contains(pointer_),
                                          mainGameOnly_ && hud.day == 1 && s.farmEconomySystem.GetLifetimeSales() == 0,
                                          bed, sowing_.NeedsBagHint(hud.selectedSeedCrop),
                                          goalContext.canOpenStore && !goalContext.blocked,
                                          sowing_.NeedsShopIntroduction());
    }
    if (!goalContext.blocked && !s.host.IsFollowingPlayer() && !timeAdvance.status.active)
        AppendFocusBedMeter(s);
}
