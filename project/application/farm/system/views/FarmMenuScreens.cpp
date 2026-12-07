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
#include "farm/system/FarmDocumentSystem.h"
#include "farm/ui/FarmMenuView.h"
#include "farm/ui/FarmDevelopmentView.h"
#include "farm/ui/FarmRepellentView.h"
#include "farm/ui/FarmRecoveryView.h"
#include "farm/ui/FarmRecordBookView.h"
#include "farm/ui/FarmHarvestDisplayView.h"
#include "farm/ui/FarmContestOutcomeView.h"
#include "farm/ui/FarmObservationView.h"
#include "farm/ui/FarmQualityView.h"
#include "farm/ui/FarmCanalLessonView.h"
#include "farm/ui/FarmPlayFlowView.h"

namespace {
using farmui::Action;
using farmui::Label;
} // namespace
using farm::presentation::Numbers;

void FarmRuntimeController::ReconcileMenuSelection(const FarmRuntimeContext &s) {
    if (page_ == kHarvestDisplayPage) {
        harvestDisplay_.Sync(s.farmEconomySystem);
    } else if (page_ == kHarvestInventoryPage && harvestDetails_) {
        const int pages = farmui::HarvestInventoryViewState::PageCount(static_cast<int>(s.farmEconomySystem.GetHarvestRecordCount()));
        harvestPage_ = farm::presentation::ListIndex(harvestPage_, pages);
    } else if (page_ == 2) {
        documentIndex_ = farm::presentation::ListIndex(documentIndex_, s.farmDocumentSystem.GetDocuments().size());
    }
}

void FarmRuntimeController::BuildMenuScreen(const FarmRuntimeContext &s) {
    if (page_ == kHarvestDisplayPage && pending_ == Action::None) {
        farmui::BuildHarvestDisplayView(view_, harvestDisplay_.Read(s.farmEconomySystem, s.farmDateSystem.GetDay()),
                                        !s.farmProgressionSystem.IsCleared() &&
                                            !s.farmIrrigationPreviewSystem.IsActive() && !s.host.IsTimelineScrubbing());
        view_.MarkFocused(focusedItem_);
        return;
    }
    const bool showOutcomeLink = contestOutcome_.GetFrame().season.finalized &&
                                 s.farmProgressionSystem.IsContestSeason() && pending_ == Action::None;
    farmui::BuildMenuShell(view_, page_, menuDetails_, pending_ != Action::None || saleReview_.Confirming(),
                           showOutcomeLink, status_);
    if (page_ == kHarvestInventoryPage && pending_ == Action::None) {
        if (!harvestDetails_) {
            BuildSaleOverview(s);
            return;
        }
        for (std::size_t i = 0; i < view_.count; ++i)
            if (view_.items[i].request.action == Action::MenuDetails)
                view_.items[i].label = Label::TradeBack;
    }
    if (pending_ != Action::None) {
        BuildConfirmationScreen(s);
        return;
    }
    if (!menuDetails_ && page_ >= 0 && page_ < farmui::kMenuPageCount) {
        BuildMenuOverview(s);
        return;
    }
    if (page_ < farmui::kMenuPageCount || !TryBuildSpecialPage(s))
        BuildCategoryPage(s);
    ui_.PrepareNames(view_);
    view_.MarkFocused(focusedItem_);
}

void FarmRuntimeController::BuildConfirmationScreen(const FarmRuntimeContext &s) {
    if (pending_ == Action::ExpandFarm) {
        const auto current = FarmDevelopmentSystem::Inspect(s.farmGrid, s.farmEconomySystem,
                                                            s.farmProgressionSystem.IsCleared() ||
                                                                s.farmIrrigationPreviewSystem.IsActive() ||
                                                                s.host.IsTimelineScrubbing());
        farmui::BuildDevelopmentConfirmation(view_, pendingExpansion_,
                                             current.canExpand && current.quote == pendingExpansion_.quote);
        view_.MarkFocused(focusedItem_);
        return;
    }
    if (pending_ == Action::SubmitContest) {
        farmui::BuildContestSubmissionConfirm(
            view_, FarmContestSubmissionSystem::MatchReservation(s.farmEconomySystem, pendingSubmission_.argument,
                                                                 pendingSubmission_.inventoryGeneration));
    } else {
        view_.Add(pending_ == Action::ChangePlayMode ? Label::ModeConfirm
                  : pending_ == Action::ReturnTitle  ? Label::ReturnTitleConfirm
                                                     : Label::ConfirmDestructive,
                  {256, 250, 760, 54});
        view_.Add(pending_ == Action::ChangePlayMode ? Label::ModeAccept
                  : pending_ == Action::ReturnTitle  ? Label::ReturnTitle
                                                     : Label::Accept,
                  {256, 342, 360, 56}, {Action::Accept});
        view_.Add(Label::Cancel, {648, 342, 360, 56}, {Action::Cancel});
    }
    view_.MarkFocused(focusedItem_);
}

void FarmRuntimeController::BuildCategoryPage(const FarmRuntimeContext &s) {
    farmui::DetailMenuButtons button(view_);
    const auto hud = s.host.BuildFarmHUDViewData();
    const bool unlocked = !s.farmProgressionSystem.IsCleared() && !s.farmIrrigationPreviewSystem.IsActive();
    const auto *tile = s.farmGrid.GetSelectedTile();
    const auto crop = s.farmCropSelectionSystem.GetSelectedCrop();
    if (page_ == 0) {
        button(Label::Hoe, Action::Tool, 0, unlocked, hud.currentToolIndex == 0);
        button(Label::Water, Action::Tool, 1, unlocked, hud.currentToolIndex == 1);
        button(Label::Seed, Action::Tool, 2, unlocked, hud.currentToolIndex == 2);
        button(Label::Harvest, Action::Tool, 3, unlocked, hud.currentToolIndex == 3);
        button(Label::Tomato, Action::Crop, 2, unlocked, crop == farm::CropType::Tomato);
        button(Label::Carrot, Action::Crop, 1, unlocked, crop == farm::CropType::Carrot);
        button(Label::ShopTitle, Action::OpenSeedShop, 0, unlocked);
        button(Label::Sell, Action::Sell, 0, unlocked && s.farmEconomySystem.PreviewSale(crop).Succeeded());
        button(Label::SellAll, Action::SellAll, 0, unlocked && s.farmEconomySystem.PreviewSale().Succeeded());
        button(Label::Pumpkin, Action::Crop, 3, unlocked, crop == farm::CropType::Pumpkin);
        button(Label::SoilCare, Action::SoilCare);
        button(Label::QualityOpen, Action::Quality);
        view_.Value(Label::Money, 482, Numbers("%dG / %dG", hud.money, hud.seedPrice));
        view_.Value(Label::Inventory, 528,
                    Numbers("%d / %d / %dG", hud.seedCount, s.farmEconomySystem.GetCropCount(crop),
                            s.farmEconomySystem.PreviewSale(crop).earnedMoney));
        view_.Add(Label::HarvestDisplay, {176, 574, 450, 42}, {Action::HarvestDisplay});
        view_.Add(Label::StageGuide, {646, 574, 450, 42}, {Action::StageGuide});
    } else if (page_ == 1) {
        button(Label::Raise, Action::Raise, 0,
               unlocked && tile && tile->heightLevel < s.farmToolActionSystem.MaximumAllowedHeight());
        button(Label::Lower, Action::Lower, 0,
               unlocked && tile && tile->heightLevel > FarmToolActionSystem::kMinimumHeightLevel);
        button(Label::Canal, Action::Canal, 0,
               unlocked && s.farmToolActionSystem.CanToggleCanal(s.farmGrid, hud.selectedTileIndex));
        button(Label::Source, Action::Source, 0,
               unlocked && s.farmToolActionSystem.CanToggleWaterSource(s.farmGrid, hud.selectedTileIndex));
        button(Label::Path, Action::Path, 0, unlocked && tile);
        button(Label::RemovePath, Action::RemovePath, 0, unlocked && tile);
        button(Label::Undo, Action::Undo, 0, unlocked && s.farmToolActionSystem.GetHistory().CanUndo());
        button(Label::Redo, Action::Redo, 0, unlocked && s.farmToolActionSystem.GetHistory().CanRedo());
        button(Label::Confirm, Action::Confirm, 0, s.farmIrrigationPreviewSystem.CanConfirm(s.farmGrid));
        button(Label::Cancel, Action::Cancel, 0, s.farmIrrigationPreviewSystem.IsActive());
        button(Label::Overview, Action::TerrainField, 0, !s.farmProgressionSystem.IsCleared());
        button(Label::Development, Action::Development);
        view_.Value(Label::Tile, 478,
                    Numbers("%d / H%d / %d / %d", hud.selectedTileIndex, hud.selectedTileHeight,
                            hud.selectedTileMoisturePercent, hud.selectedTileGrowthPercent));
        view_.Value(Label::WaterStats, 524,
                    Numbers("%d / %d", s.farmIrrigationSystem.GetSuppliedCanalCount(),
                            s.farmIrrigationSystem.GetIrrigationRangeTileCount()));
        view_.Metric(Label::StageHeight, {176, 574, 450, 38}, 240,
                     "H" + std::to_string(s.farmToolActionSystem.MaximumAllowedHeight()));
        view_.Add(Label::StageGuide, {646, 574, 450, 38}, {Action::StageGuide});
    } else if (page_ == 2) {
        const auto &docs = s.farmDocumentSystem.GetDocuments();
        button(Label::Save, Action::Save, 0,
               !s.farmIrrigationPreviewSystem.IsActive() && s.farmDocumentSystem.FileExists());
        button(Label::SaveCopy, Action::SaveCopy, 0, !s.farmIrrigationPreviewSystem.IsActive());
        button(Label::Previous, Action::Previous, 0, documentIndex_ > 0);
        button(Label::Next, Action::Next, 0, documentIndex_ + 1 < static_cast<int>(docs.size()));
        button(Label::Load, Action::Load, 0, !docs.empty());
        button(Label::Restart, Action::Restart);
        button(Label::LayoutLibrary, Action::LayoutLibrary, 0, !s.farmIrrigationPreviewSystem.IsActive());
        view_.Value(Label::Record, 382, Numbers("%d / %zu", docs.empty() ? 0 : documentIndex_ + 1, docs.size()));
        view_.recordNames = {s.farmDocumentSystem.GetDisplayName(),
                             docs.empty() ? "記録なし" : docs[documentIndex_].displayName};
        view_.Add(docs.empty() ? Label::NoSaves : (s.farmDocumentSystem.IsDirty() ? Label::Dirty : Label::Clean),
                  {176, 554, 900, 40});
    } else if (page_ == 3) {
        const auto comparison = s.farmGrowthComparisonSystem.GetView(s.farmGrid);
        const bool running = comparison.status == FarmComparisonStatus::Running;
        button(Label::PinA, Action::PinA, 0, unlocked && tile && !running);
        button(Label::PinB, Action::PinB, 0, unlocked && tile && !running);
        button(Label::Start, Action::Start, 0,
               unlocked && !running && comparison.startIssue == FarmComparisonIssue::None);
        button(Label::Stop, Action::Stop, 0, comparison.status == FarmComparisonStatus::Running);
        button(Label::Clear, Action::Clear);
        button(Label::ObserveField, Action::ObserveField, 0, unlocked);
        view_.Value(Label::Compare, 330,
                    Numbers("%d / %d / %.1f", comparison.rows[0].tileIndex, comparison.rows[1].tileIndex,
                            comparison.elapsedSeconds));
        view_.Add(comparison.status == FarmComparisonStatus::Running ? Label::Running : Label::NotRunning,
                  {176, 374, 500, 38});
        const auto quality = tile && farm::IsPlantableCrop(tile->crop)
                                 ? std::optional{s.farmToolActionSystem.EvaluateHarvestQuality(*tile)}
                                 : std::nullopt;
        if (quality) {
            view_.Value(Label::Quality, 418,
                        Numbers("%.0f / %.0f / %.0f", quality->maturity * 100, quality->waterBalance * 100,
                                quality->terrainFit * 100));
            view_.Value(Label::Score, 462, Numbers("%d / %dG", quality->score, quality->salePrice));
        } else
            view_.Add(Label::NoCrop, {176, 418, 850, 38});
        view_.Value(Label::Status, 506,
                    Numbers("A %.0f/%.0f B %.0f/%.0f", comparison.rows[0].current.moisture * 100,
                            comparison.rows[0].current.growth * 100, comparison.rows[1].current.moisture * 100,
                            comparison.rows[1].current.growth * 100));
        if (comparison.startIssue != FarmComparisonIssue::None)
            view_.Add(farmui::ComparisonIssueLabel(comparison.startIssue), {176, 550, 910, 38});
        if (quality) {
            view_.Value(Label::NutrientQuality, 590, Numbers("%.0f / 100", quality->nutrientBalance * 100));
        }
    } else {
        button(paused_ ? Label::Play : Label::Pause, Action::Pause);
        button(Label::Speed1, Action::Speed, 1, unlocked, !paused_ && hud.timeScale == 1);
        button(Label::Speed2, Action::Speed, 2, unlocked, !paused_ && hud.timeScale == 2);
        button(Label::Speed4, Action::Speed, 4, unlocked, !paused_ && hud.timeScale == 4);
        button(Label::Follow, Action::Follow, 0, true, s.host.IsFollowingPlayer());
        button(Label::Overview, Action::Overview, 0, true, !s.host.IsFollowingPlayer());
        button(Label::Exit, Action::Exit);
        if (!mainGameOnly_) {
            button(Label::SeasonMode, Action::ChangePlayMode, 1, true, hud.contestSeason);
            button(Label::TrialMode, Action::ChangePlayMode, 0, true, !hud.contestSeason && !hud.freeFarming);
            button(Label::FreeMode, Action::ChangePlayMode, 2, true, hud.freeFarming);
        }
        view_.Value(Label::Day, 440, Numbers("%d / x%.0f", hud.day, hud.timeScale));
        view_.Add(Label::PauseCapture, {176, 492, 900, 40});
    }
}

bool FarmRuntimeController::TryBuildSpecialPage(const FarmRuntimeContext &s) {
    const bool unlocked = !s.farmProgressionSystem.IsCleared() && !s.farmIrrigationPreviewSystem.IsActive();
    const auto *tile = s.farmGrid.GetSelectedTile();
    if (page_ == kRecoveryPage) {
        farmui::BuildRecoveryView(view_, FarmRecoverySystem::Inspect(s.farmGrid, s.farmEconomySystem,
                                                                     s.farmDateSystem.GetDay(),
                                                                     s.farmProgressionSystem.IsCleared() ||
                                                                         s.farmIrrigationPreviewSystem.IsActive() ||
                                                                         s.host.IsTimelineScrubbing()));
    } else if (page_ == kRepellentPage) {
        farmui::BuildRepellentView(view_,
                                   FarmRepellentSystem::Inspect(s.farmGrid,
                                                                s.farmProgressionSystem.IsCleared() ||
                                                                    s.farmIrrigationPreviewSystem.IsActive() ||
                                                                    s.host.IsTimelineScrubbing(),
                                                                s.farmProgressionSystem.PestsEnabled()),
                                   progressLessons_.OfferRepellentHelp());
    } else if (page_ == kCropBookPage) {
        farmui::BuildRecordBookView(view_, FarmRecordBookSystem::Inspect(s.farmEconomySystem));
    } else if (page_ == kDevelopmentPage) {
        farmui::BuildDevelopmentView(view_,
                                     FarmDevelopmentSystem::Inspect(s.farmGrid, s.farmEconomySystem,
                                                                    s.farmProgressionSystem.IsCleared() ||
                                                                        s.farmIrrigationPreviewSystem.IsActive() ||
                                                                        s.host.IsTimelineScrubbing()));
    } else if (page_ == kStageGuidePage) {
        farmui::BuildStageGuideView(
            view_, s.farmStageAccessSystem.Get(),
            FarmContestSeasonSystem::Next(s.farmDateSystem.GetDay(), contestOutcome_.GetFrame().season));
    } else if (page_ == kContestPreviewPage) {
        farmui::BuildContestJudgeView(view_,
                                      FarmContestJudgeSystem::Evaluate(s.farmEconomySystem.GetContestReservation()));
    } else if (page_ == kContestEntryPage) {
        const auto desk = FarmContestSubmissionSystem::InspectDesk(s.farmEconomySystem, s.farmDateSystem.GetDay());
        farmui::BuildContestEntryView(
            view_, desk.entry,
            desk.entry.daysRemaining > 0
                ? FarmContestSubmissionStatus::NotContestDay
                : FarmContestSubmissionSystem::Evaluate(s.farmEconomySystem, s.farmDateSystem.GetDay()),
            {Action::SubmitContest, s.farmEconomySystem.GetContestReservationId(),
             s.farmEconomySystem.GetInventoryGeneration()},
            desk.stage,
            {unlocked && !s.host.IsTimelineScrubbing() ? Action::ReserveContestHarvest : Action::None, desk.recordId,
             s.farmEconomySystem.GetInventoryGeneration()});
    } else if (page_ == kContestResultsPage) {
        farmui::BuildContestResultsView(
            view_, s.farmEconomySystem.GetContestResults(),
            FarmContestSeasonSystem::Evaluate(s.farmDateSystem.GetDay(), s.farmEconomySystem.GetContestResults()),
            FarmContestGoalSystem::Evaluate(s.farmDateSystem.GetDay(), s.farmEconomySystem.GetContestResults(),
                                            s.farmProgressionSystem.StagePolicy().enabled));
    } else if (page_ == kHarvestInventoryPage) {
        BuildInventoryPage(s, s.farmDateSystem.GetDay());
    } else if (page_ == kQualityCurrentPage || page_ == kQualityHarvestPage) {
        const auto quality = page_ == kQualityHarvestPage ? s.farmEconomySystem.GetLastHarvestQuality()
                             : tile                       ? s.farmToolActionSystem.EvaluateHarvestQuality(*tile)
                                                          : FarmCropQualityResult{};
        farmui::BuildQualityView(view_, quality, FarmCropQualitySystem::Analyze(quality), s.farmGrid.GetSelectedIndex(),
                                 page_ == kQualityHarvestPage,
                                 page_ == kQualityHarvestPage ? farm::presentation::LatestWeight(s) : std::nullopt);
    } else if (page_ == kSoilCarePage) {
        BuildSoilPage(s, s.host.BuildFarmHUDViewData());
    } else
        return false;
    return true;
}

void FarmRuntimeController::BuildInventoryPage(const FarmRuntimeContext &s, int day) {
    const auto &economy = s.farmEconomySystem;
    farmui::HarvestInventoryViewState state;
    state.records = static_cast<int>(economy.GetHarvestRecordCount());
    state.capacity = static_cast<int>(FarmEconomySystem::kMaxHarvestRecords);
    state.unknownCount = economy.GetUnrecordedCropCount();
    state.protectedCount = economy.GetProtectedCropCount();
    state.inventoryGeneration = economy.GetInventoryGeneration();
    state.canChangeProtection = !s.farmIrrigationPreviewSystem.IsActive() && !s.host.IsTimelineScrubbing();
    state.contestReservationId = economy.GetContestReservationId();
    if (const auto *reserved = economy.GetContestReservation())
        state.reservedCrop = reserved->quality.crop;
    state.pages = state.PageCount(state.records);
    state.page = harvestPage_;
    for (int i = 0; i < state.kRows; ++i) {
        if (const auto *record = economy.GetHarvestRecord(state.page * state.kRows + i)) {
            const auto weight = FarmContestComparisonSystem::CompareHarvest(
                record, economy.GetContestResults(), s.farmProgressionSystem.StagePolicy().enabled,
                s.farmToolActionSystem.MaximumHarvestSize(record->quality.crop), day, record->afterSubmission);
            state.rows[state.rowCount++] = {
                record->quality,
                record->quantity,
                record->id,
                record->saleProtected,
                FarmContestEntrySystem::CanNominate(day, *record, s.farmEconomySystem.GetContestResults()),
                record->harvestedDay,
                weight && !weight->Remaining()};
        }
    }
    farmui::BuildHarvestInventoryView(view_, state);
}

void FarmRuntimeController::BuildSoilPage(const FarmRuntimeContext &s, const FarmHUDViewData &hud) {
    farmui::DetailMenuButtons button(view_);
    const bool unlocked = !s.farmProgressionSystem.IsCleared() && !s.farmIrrigationPreviewSystem.IsActive();
    const auto *tile = s.farmGrid.GetSelectedTile();
    const auto crop = s.farmCropSelectionSystem.GetSelectedCrop();
    button(Label::Compost, Action::Compost, 0, unlocked && tile && FarmSoilSystem::CanCompost(*tile));
    button(Label::QualityOpen, Action::Quality);
    const auto soilCrop = tile && farm::IsPlantableCrop(tile->crop) ? tile->crop : crop;
    const auto *profile = FarmSoilSystem::Profile(soilCrop);
    const bool soil = tile && tile->feature == farm::FarmTileFeature::None;
    view_.Add(Label::SoilSelectedCrop, {176, 198, 900, 38});
    view_.Add(farmui::CropLabel(soilCrop), {176, 238, 240, 38});
    view_.Metric(Label::Selected, {716, 238, 350, 38}, 120, Numbers("#%d", hud.selectedTileIndex));
    view_.Value(Label::SoilNutrients, 286, soil ? Numbers("%.0f / 100", tile->soilNutrients * 100) : "--");
    view_.Value(Label::NutrientTarget, 332, profile ? Numbers("%.0f / 100", profile->target * 100) : "--");
    view_.Value(Label::NutrientUse, 378, profile ? Numbers("%.0f", profile->consumptionPerGrowth * 100) : "--");
    const auto quality = tile ? s.farmToolActionSystem.EvaluateHarvestQuality(*tile) : FarmCropQualityResult{};
    view_.Value(Label::NutrientQuality, 424,
                quality.IsValid() ? Numbers("%.0f / 100", quality.nutrientBalance * 100) : "--");
    const Label advice = !soil || tile->state == farm::FarmTileState::Empty ? Label::SoilTill
                         : farm::IsPlantableCrop(tile->crop)                ? Label::SoilGrowing
                         : tile->soilNutrients >= 1.0f                      ? Label::SoilFull
                                                                            : Label::SoilReady;
    view_.Add(advice, {176, 484, 920, 38});
    view_.Add(Label::SoilHelp, {176, 534, 920, 38});
    farm::FarmTile preview;
    if (soil)
        preview = *tile;
    // Read-only species guidance is also available before preparing the soil.
    preview.state = farm::FarmTileState::Tilled;
    preview.feature = farm::FarmTileFeature::None;
    preview.crop = soilCrop;
    const auto water = s.farmGrowthSystem.Evaluate(preview, soilCrop);
    view_.Value(Label::OptimalWater, 580,
                Numbers("%.0f - %.0f %%", water.goodMoistureMinimum * 100, water.goodMoistureMaximum * 100));
}
