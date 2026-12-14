#include "farm/system/FarmRuntimeController.h"
#include "farm/system/actions/FarmTileCommand.h"
#include "base/GameCanvas.h"
#include "farm/system/views/FarmViewQueries.h"
#include "farm/ui/FarmHotbarView.h"
#include "farm/ui/FarmMenuView.h"
#include "farm/system/FarmRuntimeContext.h"
#include "editor/GamePlayEditorBridge.h"
#include "farm/render/FarmArrivalRenderer.h"
#include "farm/render/FarmSeedShopRenderer.h"
#include "farm/system/FarmInputSystem.h"
#include "farm/system/FarmProgressionSystem.h"
#include "farm/system/FarmContestDaySystem.h"
#include "farm/system/FarmVisualSystem.h"
#include "level/LevelGameplaySystem.h"
#include "3d/Camera.h"
#include "scene/SceneManager.h"
#include "io/Input.h"
#include "farm/system/FarmLayoutSystem.h"
#include "farm/ui/FarmRecordDialog.h"
#include "farm/ui/FarmObservationView.h"
#include "farm/ui/FarmCanalLessonView.h"
#include "farm/ui/FarmNextGoalView.h"
#include "farm/system/FarmPestSystem.h"
#include "title/TitleAudioSettingsSystem.h"
#include "farm/system/FarmPestVisualSystem.h"
#include "farm/ui/FarmContestOutcomeView.h"
#include "farm/ui/FarmExhibitionView.h"
#include "farm/ui/FarmTerrainView.h"
#include "farm/ui/FarmSeedShopView.h"
#include "farm/system/FarmOverviewCamera.h"
#include "farm/system/FarmSoilSystem.h"
#include "base/Framework.h"
#include "base/FrameClock.h"
#include "base/WinApp.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <utility>
#include <Windows.h>

namespace {
using farmui::Action;
using farmui::Label;
using editor::GamePlayEditorCommandType;
using farm::presentation::OffersHeightPractice;
}

void FarmRuntimeController::InitializeEdition() {
    sowing_={};
    canalLearning_={};
    progressLessons_={};
    diseaseLessons_={};
    walk_={};
    tour_={};
    entryGap_.reset(); homeHint_={}; gapMissed_=false; fieldDetails_=false; gapNoticeEnd_={};
    terrainLesson_=terrainLessonCommitted_=false; waterRouteHintSeconds_=0.f; waterReceiptEnd_={}; fungicideTargetGeneration_=0;
    wheelNotice_.Clear();
    hotbarSlot_ = -1;
    rightTap_ = {};
    forecastPick_ = {};
    lesson_.reset();
    std::error_code error;
    firstCropTrial_=std::filesystem::is_regular_file("Settings/runtime/first_crop_trial.flag",error);
    fpsEdition_=std::filesystem::is_regular_file("Settings/runtime/first_person.flag",error);
    fpsAutoEnter_=fpsEdition_;
#ifdef FARM_TERRACE_WORKSHOP
    fpsAutoEnter_=false; // Open on the editable plot. F7 is a deliberate visit to the pier.
    designEdition_=fpsEdition_ && std::filesystem::is_regular_file("Settings/runtime/design_plot.flag",error);
    designStart_=designEdition_;
    exhibitReturn_.reset();
    exhibitRestartSeconds_=0.f;
    plot_={};
#endif
    if (fpsEdition_) flow_.Continue();
    mainGameOnly_ = std::filesystem::is_regular_file("Settings/runtime/main_game.flag", error);
    if (!mainGameOnly_ && std::filesystem::is_regular_file("Settings/runtime/system_experience.flag", error)) {
        open_ = true;
        page_ = kExperiencePage;
    }
    if (!mainGameOnly_) exhibition_.Initialize();
    else exhibition_.Close();
}

void FarmRuntimeController::OpenContestDetail(const FarmRuntimeContext& s, int index, bool replay) {
    if (lesson_ && index!=lesson_->FiledContestIndex()) return;
    const auto& results = (lesson_ ? lesson_->Economy() : s.farmEconomySystem).GetContestResults();
    if (index < 0 || index >= static_cast<int>(results.size())) return;
    const auto crop = results[index].harvest.quality.crop;
    // The practice demonstrates the staged contest; legacy campaign policy stays with its own farm.
    const auto comparison = FarmContestComparisonSystem::Build(index, lesson_ ? lesson_->PracticeDay() : s.farmDateSystem.GetDay(), results,
        lesson_ || s.farmProgressionSystem.StagePolicy().enabled, (lesson_ ? lesson_->Tools() : s.farmToolActionSystem).MaximumHarvestSize(crop));
    if (!comparison.valid) { if (!lesson_) status_ = Label::ContestInvalid; return; }
    contestPresentation_.Begin(comparison, replay, !lesson_ && !replay && flow_.GetPhase()==FarmPlayFlow::Phase::Playing);
    BeginContestAudio();
    if (!lesson_) { shop_.Close(); open_ = true; page_ = kContestResultsPage; }
    focusedItem_ = -1;
}

void FarmRuntimeController::BeginContestAudio() {
    title::TitleAudioSettingsSystem settings;
    settings.Initialize();
    contestAudio_.Begin(settings.GetContestVolume());
}

void FarmRuntimeController::ObserveProgress(const FarmRuntimeContext& s) {
    if (sowing_.Bind(s.farmGrid.GetGeneration())) {
        shopKeyFocus_=false;
        homeHint_={}; terrainLesson_=terrainLessonCommitted_=false; waterReceiptEnd_={}; fungicideTargetGeneration_=0;
    }
    diseaseLessons_.Bind(s.farmGrid);
    if (s.farmDateSystem.GetDay()!=1) canalLearning_.EndFirstDay();
    if (!s.host.IsTimelineScrubbing())
        progressLessons_.Observe(farm::FarmProgressLessons::Inspect(s.farmGrid,s.farmEconomySystem,s.farmDateSystem.GetDay()),sowing_);
    if (!s.host.IsTimelineScrubbing() && !s.farmIrrigationPreviewSystem.IsActive() && canalLearning_.Observe(s.farmGrid,s.farmIrrigationSystem)) {
        if (UsesWaterRouteHint()) homeHint_={};
        constexpr auto receiptTime=std::chrono::seconds{4};
        waterReceiptEnd_=farm::FieldWheelNotice::Clock::now()+receiptTime;
    }
    dueContestDay_ = s.farmProgressionSystem.IsCleared() ? 0 : s.farmContestDaySystem.PendingDay();
    if (!ready_ || lesson_ || controlGuide_ || menuAudio_.GetFrame().open || exhibition_.Active() || (open_ && page_ == kExperiencePage)) return;
    const bool season = s.farmProgressionSystem.IsContestSeason();
    contestOutcome_.Observe(s.farmDateSystem.GetDay(), s.farmEconomySystem.GetContestResults(),
        season, s.farmProgressionSystem.StagePolicy().enabled);
    const auto previous = flow_.GetPhase();
    flow_.Observe(s.farmProgressionSystem.IsCleared());
    if (season && previous != FarmPlayFlow::Phase::Result && flow_.GetPhase() == FarmPlayFlow::Phase::Result) {
        open_ = contestPresentation_.Active(); pending_ = Action::None; observation_ = false; terrain_ = false; pickingSlot_ = -1;
    }
}

FarmContestOutcomeSystem::Notice FarmRuntimeController::CurrentContestNotice() const noexcept {
    if (!ready_ || lesson_ || controlGuide_ || menuAudio_.GetFrame().open || exhibition_.Active() ||
        (open_ && page_ == kExperiencePage) || contestPresentation_.Active()) return FarmContestOutcomeSystem::Notice::None;
    const bool idle = pending_ == Action::None;
    const bool finalPage = open_ ? page_ == kContestOutcomePage : flow_.GetPhase() == FarmPlayFlow::Phase::Result;
    return contestOutcome_.SelectNotice({.seasonPage = idle && finalPage, .confirmingRetry = pending_ == Action::SeasonRetry,
        .missedPage = idle && !open_ && flow_.GetPhase() == FarmPlayFlow::Phase::Playing && !dueContestDay_,
        .dueToday = dueContestDay_ > 0 && idle && (open_ || !flow_.BlocksSimulation())});
}

bool FarmRuntimeController::HasBlockingContestNotice() const noexcept {
    const auto notice = CurrentContestNotice();
    return notice == FarmContestOutcomeSystem::Notice::Missed || notice == FarmContestOutcomeSystem::Notice::DueToday;
}

void FarmRuntimeController::UpdateContestScreen() {
    const auto notice = CurrentContestNotice();
    if (notice == FarmContestOutcomeSystem::Notice::None) return;
    shop_.Close();
    if (contestOutcome_.TryBeginCeremony(notice, contestPresentation_, [this] { BeginContestAudio(); })) {
        open_ = true;
        focusedItem_ = -1;
    }
}

void FarmRuntimeController::BuildObservationOverlay(farmui::View& view, const FarmRuntimeContext& s) const {
    const auto comparison = s.farmGrowthComparisonSystem.GetView(s.farmGrid);
    const bool valid = comparison.status != FarmComparisonStatus::Invalidated;
    const std::array<bool, 2> jumps = {valid && s.farmGrid.GetTile(comparison.rows[0].tileIndex),
        valid && s.farmGrid.GetTile(comparison.rows[1].tileIndex)};
    farmui::BuildObservationView(view, comparison, jumps, pickingSlot_, s.farmGrid.GetSelectedIndex(),
        paused_, s.farmDateSystem.GetTimeScale(), !s.farmProgressionSystem.IsCleared() && !s.farmIrrigationPreviewSystem.IsActive());
}

void FarmRuntimeController::Refresh(const FarmRuntimeContext& s) {
    using farm::presentation::Screen;
    const auto phase = flow_.GetPhase();
    const auto notice = CurrentContestNotice();
    const bool briefing = phase == FarmPlayFlow::Phase::Briefing;
    const auto plan = farm::presentation::ChooseScreen({
        .firstPerson = fps_.active,
        .guide = controlGuide_.has_value(),
        .lesson = lesson_.has_value(),
        .liveGap = !open_ && briefing && entryGap_.value_or(-1) >= 0,
        .audio = menuAudio_.GetFrame().open,
        .exhibition = exhibition_.Active(),
        .experience = open_ && page_ == kExperiencePage,
        .contest = contestPresentation_.Active() || notice != FarmContestOutcomeSystem::Notice::None,
        .blockingProgress = flow_.BlocksSimulation() && !open_ && pending_ == Action::None,
        .briefing = briefing,
        .shopOpen = shop_.IsOpen(),
        .shopAllowed = !s.farmProgressionSystem.IsCleared() && !s.farmIrrigationPreviewSystem.IsActive()
    });
    if (plan.closeShop) shop_.Close();
    if (plan.frameBriefing) FrameFarm(s, false, true);
    if (plan.screen == Screen::Base) {
        if (homeHint_.tile >= 0 && diseaseLessons_.Inspect(s.farmGrid).BlocksNews(s.farmProgressionSystem.PestsEnabled()))
            homeHint_ = {};
        if (open_ && pending_ == Action::None) ReconcileMenuSelection(s);
    }
    BuildView(s, plan.screen, notice);
}

void FarmRuntimeController::BuildView(const FarmRuntimeContext& s, farm::presentation::Screen screen,
                                      FarmContestOutcomeSystem::Notice notice) {
    view_ = {};
    using farm::presentation::Screen;
    switch (screen) {
    case Screen::FirstPerson: view_.simpleField = true; return;
    case Screen::Guide: BuildGuideScreen(); return;
    case Screen::Lesson: BuildLessonScreen(s); return;
    case Screen::Gap:
        farmui::BuildLiveGapView(view_, gapMissed_, lessonDevice_, s.farmProgressionSystem.StagePolicy().enabled);
        AppendFocusBedMeter(s);
        return;
    case Screen::Audio: farmui::BuildMenuAudioView(view_, menuAudio_.GetFrame()); return;
    case Screen::Exhibition:
        farmui::BuildExhibitionView(view_, exhibition_);
        view_.MarkFocused(focusedItem_);
        return;
    case Screen::Experience: BuildExperienceMenu(); return;
    case Screen::Contest: BuildContestScreen(s, notice); return;
    case Screen::Progress: BuildProgressScreen(s); return;
    case Screen::Shop: BuildShopScreen(s); return;
    case Screen::Base: break;
    }
    if (HasBlockingHomeHint() && !open_ && flow_.GetPhase() == FarmPlayFlow::Phase::Playing) {
        if (homeHint_.step != farm::home::Step::Sow)
            farmui::BuildFieldShopEntry(view_, s.farmSeedShopRenderer.IsReady() && !s.farmProgressionSystem.IsCleared(), shopKeyFocus_);
        farmui::BuildHomeHint(view_, homeHint_, lessonDevice_, sowing_.NeedsShopIntroduction());
        AppendFocusBedMeter(s);
        return;
    }
    view_.modal = open_;
    if (open_) BuildMenuScreen(s);
    else BuildFieldScreen(s);
}

bool FarmRuntimeController::DeferScreenTransition(const FarmRuntimeContext& s, const farmui::Request& request) {
    if (pendingScreenTransition_.action != Action::None) return true;
    scene::RipplePoint origin{};
    if (pointerTriggered_ && std::isfinite(pointer_.x) && std::isfinite(pointer_.y) &&
        pointer_.x >= 0 && pointer_.x <= graphics::canvas::width && pointer_.y >= 0 && pointer_.y <= graphics::canvas::height)
        origin = {pointer_.x / graphics::canvas::width, pointer_.y / graphics::canvas::height};
    auto sound = scene::TransitionSoundTheme::Ledger;
    auto style = scene::TransitionStyle::Ripple;
    switch (request.action) {
    case Action::OpenSeedShop:
        sound = scene::TransitionSoundTheme::SeedShop; style = scene::TransitionStyle::ShopEnter; break;
    case Action::HarvestDisplay: sound = scene::TransitionSoundTheme::HarvestDisplay; break;
    case Action::ShopClose:
        sound = scene::TransitionSoundTheme::ReturnToFarm; style = scene::TransitionStyle::ShopExit; break;
    case Action::Close: sound = scene::TransitionSoundTheme::ReturnToFarm; break;
    default: break;
    }
    const auto result = s.host.BeginScreenTransition(origin, sound, style);
    if (result == ScreenTransitionResult::Unavailable) return false;
    if (result == ScreenTransitionResult::Started) pendingScreenTransition_ = request;
    return true;
}

void FarmRuntimeController::CommitScreenTransition(const FarmRuntimeContext& s) {
    const auto request = pendingScreenTransition_;
    pendingScreenTransition_ = {};
    if (request.action == Action::None) return;
    Execute(s, request, false);
    Refresh(s);
}

void FarmRuntimeController::Execute(const FarmRuntimeContext& s, farmui::Request request, bool allowTransition) {
    if (request.action==Action::EnterTour) { EnterTour(s); return; }
    if (request.action==Action::DismissFarmNews) {
        if (open_ && !menuDetails_ && (page_==0 || page_==1) && pending_==Action::None &&
            request.farmGeneration==s.farmGrid.GetGeneration() && !HasBlockingContestNotice() &&
            !diseaseLessons_.Inspect(s.farmGrid).BlocksNews(s.farmProgressionSystem.PestsEnabled()))
            progressLessons_.Dismiss(static_cast<farm::FarmProgressLessons::Note>(request.argument),request.farmGeneration);
        return;
    }
    if (mainGameOnly_ && (request.action == Action::ChangePlayMode || request.action == Action::ExhibitionOpen)) return;
    if (open_ && page_ == kExperiencePage && HandleExperienceRequest(s, request)) return;
    if (request.action == Action::TimeAdvance || request.action == Action::TimeCancel || request.action == Action::TimeFocus) {
        editor::GamePlayEditorCommand command{};
        command.type = GamePlayEditorCommandType::ControlFarmTimeAdvance;
        command.farmGeneration = s.farmGrid.GetGeneration();
        using A = FarmTimeAdvanceControlSystem::Action;
        command.timeAdvanceAction = request.action == Action::TimeAdvance ? A::Start :
            request.action == Action::TimeCancel ? A::Cancel : A::Focus;
        (void)s.gamePlayEditorBridge.Execute(command);
        return;
    }
    s.farmTimeAdvance.Interrupt();
    if (HandleSaleRequest(s,request)) return;
    if (HandleSupportRequest(s, request) || HandleShopRequest(s, request, allowTransition) ||
        HandleContestRequest(s, request, allowTransition) || HandleFieldCareRequest(s, request) ||
        HandleLessonRequest(s, request) || HandleNavigationRequest(s, request, allowTransition) ||
        HandleDocumentRequest(s, request)) return;
    if (request.action == Action::Accept) { AcceptPendingRequest(s); return; }
    ExecuteFieldCommand(s, request);
}

void FarmRuntimeController::ExecuteFieldCommand(const FarmRuntimeContext& s, const farmui::Request& request) {
    using C = GamePlayEditorCommandType;
    bool success = false;
    if (request.action == Action::Cancel) {
        if (pending_ != Action::None) {
            pending_ = Action::None; pendingExpansion_ = {}; focusedItem_ = -1;
            if (page_ == kContestOutcomePage && flow_.GetPhase() == FarmPlayFlow::Phase::Result) open_ = false;
            return;
        }
        s.farmIrrigationPreviewSystem.Cancel(); brush_ = 0; success = true;
    }
    if (request.action == Action::Confirm) {
        const auto& preview=s.farmIrrigationPreviewSystem;
        const auto& changed=preview.GetChangedTileIndices();
        const int last=changed.empty() ? preview.GetTileIndex() : changed.back();
        using Op=farm::FarmIrrigationPreviewOperation;
        const bool build=preview.GetOperation()==Op::PlaceCanalPath || preview.GetOperation()==Op::ToggleCanal;
        const int bed=preview.Forecast().NewlyConnectedCrop(s.farmGrid);
        success=farm::runtime::DispatchTileCommand(s, C::ConfirmFarmIrrigationPreview);
        if (success) {
            brush_=0;
            const auto* t=s.farmGrid.GetTile(last);
            if (terrainLesson_ && (build || bed>=0)) {
                terrainLessonCommitted_=true;
                homeHint_={};
            }
            if (bed>=0) canalLearning_.Watch(s.farmGrid,s.farmIrrigationSystem,bed);
            else if (build && t && t->feature==farm::FarmTileFeature::Canal) canalLearning_.Watch(s.farmGrid,s.farmIrrigationSystem,last);
        }
    }
    else if (request.action == Action::Stop) {
        success = s.farmGrowthComparisonSystem.Stop();
        PauseOnComparisonEnd(success);
    }
    else if (request.action == Action::Clear) {
        PauseOnComparisonEnd(s.farmGrowthComparisonSystem.Reset());
        pickingSlot_ = -1; success = true;
    }
    else if (s.farmProgressionSystem.IsCleared() || s.farmIrrigationPreviewSystem.IsActive()) {
        if (request.action != Action::Cancel) { status_ = Label::Failure; return; }
    } else {
        switch (request.action) {
        case Action::SetIrrigation: {
            if (request.argument != 0 && request.argument != 1) break;
            editor::GamePlayEditorCommand command{};
            command.type = C::SetFarmIrrigation;
            command.farmGeneration = s.farmGrid.GetGeneration();
            command.farmTileIndex = s.farmGrid.GetSelectedIndex();
            command.irrigationEnabled = request.argument == 1;
            success = s.gamePlayEditorBridge.Execute(command);
            break;
        }
        case Action::Compost:
            success = farm::runtime::DispatchTileCommand(s, C::CompostFarmTile);
            status_ = success ? Label::SoilApplied : Label::Failure;
            return;
        case Action::Tool: {
            constexpr FarmTool tools[] = {FarmTool::Hoe, FarmTool::Water, FarmTool::Seed, FarmTool::Harvest};
            if (request.argument < 0 || request.argument >= 4) break;
            s.farmToolSystem.SetTool(tools[request.argument]); sowing_.ChooseTool(tools[request.argument]); open_ = false; success = true; break;
        }
        case Action::Crop: {
            if (request.argument < 0 || request.argument >= farm::kFarmCropTypeCount ||
                !farm::IsPlantableCrop(farm::CropTypeFromSlot(request.argument))) break;
            const auto previous = s.farmCropSelectionSystem.GetSelectedCrop();
            success = s.farmCropSelectionSystem.SetSelectedCrop(farm::CropTypeFromSlot(request.argument));
            if (success && previous != s.farmCropSelectionSystem.GetSelectedCrop()) s.farmDocumentSystem.MarkDirty();
            if (success && !open_) { s.farmToolSystem.SetTool(FarmTool::Seed); sowing_.ChooseTool(FarmTool::Seed); }
            s.farmFeedbackSystem.ShowCropSelected(s.farmCropSelectionSystem.GetSelectedCrop()); break;
        }
        case Action::Buy:
        case Action::BuyAndReturn: {
            const auto result = s.farmEconomySystem.BuySeed(s.farmCropSelectionSystem.GetSelectedCrop());
            success = result.Succeeded();
            sowing_.Bought(result);
            if (success) { s.farmDocumentSystem.MarkDirty(); s.farmFeedbackSystem.ShowSeedPurchased(result.crop, result.purchasedCount, result.spentMoney); }
            else s.farmFeedbackSystem.ShowInsufficientMoney();
            if (success && request.action == Action::BuyAndReturn) {
                sowing_.ForgetChoices();
                s.farmToolSystem.SetTool(FarmTool::Seed); open_ = false;
            }
            break;
        }
        case Action::Sell: case Action::SellAll:
            saleReview_.Reset();
            if (request.action==Action::Sell) (void)saleReview_.Select(s.farmCropSelectionSystem.GetSelectedCrop());
            harvestDetails_=false; open_=true; page_=kHarvestInventoryPage; focusedItem_=-1; status_=Label::Ready;
            return;
        case Action::Raise: success = farm::runtime::DispatchTileCommand(s, C::BeginFarmRaiseTerrainPreview); break;
        case Action::Lower: success = farm::runtime::DispatchTileCommand(s, C::BeginFarmLowerTerrainPreview); break;
        case Action::Canal: success = farm::runtime::DispatchTileCommand(s, C::BeginFarmCanalPreview); break;
        case Action::Source: success = farm::runtime::DispatchTileCommand(s, C::BeginFarmWaterSourcePreview); break;
        case Action::Path: success = farm::runtime::DispatchTileCommand(s, C::BeginFarmCanalPathPreview); if (success) brush_ = 1; break;
        case Action::RemovePath: success = farm::runtime::DispatchTileCommand(s, C::BeginFarmCanalRemovalPathPreview); if (success) brush_ = 2; break;
        case Action::Undo: success = farm::runtime::DispatchTileCommand(s, C::UndoFarmEdit); if (success) terrainLessonCommitted_=false; break;
        case Action::Redo: success = farm::runtime::DispatchTileCommand(s, C::RedoFarmEdit); break;
        case Action::PinA: case Action::PinB:
            success = s.farmGrowthComparisonSystem.Pin(s.farmGrid, request.action == Action::PinA ? 0 : 1, s.farmGrid.GetSelectedIndex());
            if (success) {
                EnterObservation(s);
                const int other = request.action == Action::PinA ? 1 : 0;
                const auto comparison = s.farmGrowthComparisonSystem.GetView(s.farmGrid);
                pickingSlot_ = comparison.rows[other].tileIndex < 0 ? other : -1;
                paused_ = true;
            }
            break;
        case Action::Start:
            success = s.farmGrowthComparisonSystem.Start(s.farmGrid);
            if (success) {
                EnterObservation(s); pickingSlot_ = -1; paused_ = false;
                s.farmTimeAdvance.Reset();
            }
            break;
        case Action::Speed:
            if (request.argument != 1 && request.argument != 2 && request.argument != 4) break;
            s.farmTimeAdvance.Reset();
            s.farmDateSystem.SetTimeScale(static_cast<float>(request.argument));
            s.farmDocumentSystem.MarkDirty();
            pickingSlot_ = -1; paused_ = false; success = true; break;
        default: break;
        }
        if (s.farmIrrigationPreviewSystem.IsActive()) EnterTerrain(s);
    }
    status_ = success ? Label::Success : Label::Failure;
}

void FarmRuntimeController::BeginFarmStart(const FarmRuntimeContext& s) {
    const auto initial = s.host.ReadCameraPose();
    if (!FrameFarm(s)) { flow_.Continue(); return; }
    const auto final = s.host.ReadCameraPose();
    const auto& grid = std::as_const(s.farmGrid);
    if (s.farmArrivalRenderer.IsReady() && FarmStartPresentationSystem::SupportsArrival(grid) &&
        startPresentation_.BeginArrival(final)) {
        flow_.BeginStart(); ApplyStartCamera(s); return;
    }
    s.farmIrrigationSystem.Rebuild(grid);
    std::array<FarmStartPresentationSystem::Cell, FarmStartPresentationSystem::kMaximumCells> cells{};
    const auto count = static_cast<std::size_t>(grid.GetTileCount());
    std::size_t validCount = 0;
    if (count <= cells.size()) {
        const auto& layout = s.farmVisualSystem.GetLayout();
        const auto& projection = s.host.ReadCamera()->GetProjectionMatrix();
        constexpr float kCropHeadroom = 1.5f;
        float ceiling = layout.center.y + kCropHeadroom;
        for (int i = 0; i < grid.GetTileCount(); ++i)
            ceiling = (std::max)(ceiling, s.farmVisualSystem.GetTileCenter(grid, i).y + kCropHeadroom);
        const float radius = (layout.tileSize + layout.tileGap) * 1.4f;
        constexpr farm::OverviewFrame kCinematicFrame{0.08f, 0.15f, 0.92f, 0.84f};
        for (int i = 0; i < grid.GetTileCount(); ++i) {
            const auto* tile = grid.GetTile(i);
            if (!tile) continue;
            auto& cell = cells[static_cast<std::size_t>(i)];
            const auto center = s.farmVisualSystem.GetTileCenter(grid, i);
            const Vector3 minimum{center.x-radius, center.y, center.z-radius};
            const Vector3 maximum{center.x+radius, ceiling, center.z+radius};
            if (!farm::FitOverviewCamera(minimum, maximum, projection.m[0][0], projection.m[1][1],
                s.host.ReadCamera()->GetNearClip(), s.host.ReadCamera()->GetFarClip(), kCinematicFrame, cell.pose, 0.86f)) continue;
            cell.source = tile->feature == farm::FarmTileFeature::WaterSource;
            cell.canal = tile->feature == farm::FarmTileFeature::Canal;
            cell.upstream = s.farmIrrigationSystem.GetUpstreamTileIndex(i);
        }
        validCount = count;
    }
    if (!startPresentation_.Begin(std::span(cells).first(validCount), grid.GetWidth(), initial, final)) {
        flow_.Continue(); return;
    }
    flow_.BeginStart();
    ApplyStartCamera(s);
}

void FarmRuntimeController::ApplyStartCamera(const FarmRuntimeContext& s) {
    const auto pose = startPresentation_.GetFrame().pose;
    s.host.SetUsePlayerCamera(false);
    s.host.ApplyCameraPose(pose, true);
}

bool FarmRuntimeController::FrameFarm(const FarmRuntimeContext& s, bool followPlayer, bool briefing,const farm::FarmGrid* board) {
    const auto& grid=board ? *board : s.farmGrid;
    if (!s.host.ReadCamera() || grid.GetWidth() <= 0 || grid.GetHeight() <= 0) return false;
    const auto& layout = s.farmVisualSystem.GetLayout();
    const float pitch = layout.tileSize + layout.tileGap;
    const float halfX = static_cast<float>(grid.GetWidth())*pitch*0.5f;
    const float halfZ = static_cast<float>(grid.GetHeight())*pitch*0.5f;
    // Include every editable height and modest crop headroom, not only the current two corner tiles.
    constexpr float cropHeadroom = 0.8f;
    const auto center=s.farmVisualSystem.BoardCenter(grid);
    const Vector3 minimum{center.x-halfX, center.y +
        FarmToolActionSystem::kMinimumHeightLevel*layout.heightStep, center.z-halfZ};
    const Vector3 maximum{center.x+halfX, center.y +
        FarmToolActionSystem::kMaximumHeightLevel*layout.heightStep+cropHeadroom, center.z+halfZ};
    const auto& projection = s.host.ReadCamera()->GetProjectionMatrix();
    farm::OverviewPose pose;
    constexpr farm::OverviewFrame kBriefingFrame{0.06f, 0.16f, 0.94f, 0.66f};
    const auto frame = briefing ? kBriefingFrame : terrain_ ? farm::kTerrainOverviewFrame :
        observation_ ? farm::kObservationOverviewFrame : farm::kFarmOverviewFrame;
    if (followPlayer) {
        if (!s.levelGameplay.HasPlayer() || !farm::FitFarmFollowCamera(minimum, maximum,
            s.levelGameplay.GetPlayerColliderCenter(), s.levelGameplay.GetPlayerColliderHalfExtents(),
            projection.m[0][0], projection.m[1][1], s.host.ReadCamera()->GetNearClip(), s.host.ReadCamera()->GetFarClip(), frame, pose)) return false;
    } else {
        if (!farm::FitOverviewCamera(minimum, maximum, projection.m[0][0], projection.m[1][1],
            s.host.ReadCamera()->GetNearClip(), s.host.ReadCamera()->GetFarClip(), frame, pose)) return false;
        s.host.SetUsePlayerCamera(false);
    }
    s.host.ApplyCameraPose(pose, !followPlayer);
    return true;
}

bool FarmRuntimeController::AllowsFieldHover(const FarmRuntimeContext& s) const {
    return !HasBlockingHomeHint() && !walk_.Active() && ready_ && s.host.IsViewportFocused() && s.host.IsViewportHovered() && !open_ && !observation_ &&
        !frameCaptured_ && !flow_.BlocksSimulation() && !s.farmProgressionSystem.IsCleared() &&
        !s.farmIrrigationPreviewSystem.IsActive() && !s.farmCropSelectionSystem.IsOpen() && !view_.Covers(pointer_);
}
int FarmRuntimeController::ResolveHoveredTile(const FarmRuntimeContext& s) const {
    if (fps_.active) return s.host.IsViewportFocused()?fps_.target:-1;
    if (ShowsIrrigationForecast() && forecastPick_.valid && s.host.IsViewportFocused() &&
        s.host.IsViewportHovered() && !view_.Covers(pointer_) &&
        forecastPick_.revision == s.farmIrrigationPreviewSystem.CandidateRevision())
        return forecastPick_.index;
    if (!AllowsFieldHover(s)) return -1;
    Vector3 origin{}, direction{};
    int index = -1;
    if (!s.host.TryBuildViewportRay(origin, direction) ||
        !s.farmVisualSystem.TryPickTile(s.farmGrid, origin, direction, index)) return -1;
    return index;
}

void FarmRuntimeController::EnterObservation(const FarmRuntimeContext& s) {
    if (terrain_) LeaveTerrain(s);
    const bool entering = !observation_;
    if (entering) { pauseBeforeObservation_ = paused_; paused_ = true; }
    observation_ = true; open_ = false; focusedItem_ = -1;
    if (entering) FrameFarm(s);
    s.farmCropSelectionSystem.Cancel();
}

void FarmRuntimeController::EnterTerrain(const FarmRuntimeContext& s) {
    const bool entering = !terrain_;
    if (entering && UsesWaterRouteHint()) terrainLesson_=true;
    if (observation_) {
        observation_ = false; pickingSlot_ = -1; paused_ = pauseBeforeObservation_;
    }
    terrain_ = true; open_ = false; focusedItem_ = -1;
    s.farmCropSelectionSystem.Cancel();
    if (entering) { status_ = Label::Terrain; FrameFarm(s); }
}

void FarmRuntimeController::LeaveTerrain(const FarmRuntimeContext& s) {
    // Uncommitted edits are discarded; the player's explicit pause setting is unchanged.
    s.farmIrrigationPreviewSystem.Cancel(); brush_ = 0;
    terrain_ = false;
    terrainLesson_ = terrainLessonCommitted_ = false;
    if (!s.host.IsFollowingPlayer()) FrameFarm(s);
}

bool FarmRuntimeController::UpdateTerrain(const FarmRuntimeContext& s, const Input& input, bool click) {
    const auto step = farm::ReadFieldStep(input);
    if (step.x || step.y) s.farmGrid.MoveSelection(step.x, step.y);
    if (click && !view_.Covers(pointer_)) {
        Vector3 origin{}, direction{}; int index = -1;
        if (s.host.TryBuildViewportRay(origin, direction) && s.farmVisualSystem.TryPickTile(s.farmGrid, origin, direction, index))
            s.farmGrid.SetSelectedIndex(index);
    }
    Action action = Action::None;
    if (input.TriggerKey(InputKey::N)) action = Action::Canal;
    if (input.TriggerKey(InputKey::M)) action = Action::Source;
    if (input.TriggerKey(InputKey::PageUp)) action = Action::Raise;
    if (input.TriggerKey(InputKey::PageDown)) action = Action::Lower;
    if (action != Action::None) Execute(s, {action});
    Refresh(s);
    return true;
}

bool FarmRuntimeController::UpdateObservation(const FarmRuntimeContext& s, const Input& input, bool click) {
    // Observation captures gameplay input, but only explicit pause blocks simulation.
    // Panel backgrounds and disabled buttons must not pick a tile behind the UI.
    if (input.TriggerMouseButton(InputMouseButton::Right)) { pickingSlot_ = -1; Refresh(s); return true; }
    const auto step = farm::ReadFieldStep(input);
    if (step.x || step.y) { s.farmGrid.MoveSelection(step.x, step.y); Refresh(s); }
    if (pickingSlot_ >= 0 && input.TriggerKey(InputKey::Enter)) {
        Execute(s, {pickingSlot_ == 0 ? Action::PinA : Action::PinB}); Refresh(s); frameCaptured_ = true; return true;
    }
    if (view_.Covers(pointer_)) return true;
    if (click) {
        Vector3 origin{}, direction{}; int index = -1;
        if (s.host.TryBuildViewportRay(origin, direction) && s.farmVisualSystem.TryPickTile(s.farmGrid, origin, direction, index)) {
            s.farmGrid.SetSelectedIndex(index);
            if (pickingSlot_ >= 0) Execute(s, {pickingSlot_ == 0 ? Action::PinA : Action::PinB});
            Refresh(s); frameCaptured_ = true;
        }
    }
    return true;
}

void FarmRuntimeController::OpenLayoutLibrary(const FarmRuntimeContext& s) {
    if (!s.window || s.farmIrrigationPreviewSystem.IsActive()) return;
    const HWND owner = s.window->GetHwnd();
    FarmLayoutSystem layouts;
    if (!layouts.Initialize("Settings/farm_layouts")) { farmui::RecordNotice(owner, layouts.Error()); return; }
    s.farmCropSelectionSystem.Cancel();
    std::string name;
    for (;;) {
        std::vector<std::string> names;
        for (const auto& entry : layouts.Entries()) names.push_back(entry.name);
        const auto result = farmui::ShowRecordDialog(owner, farmui::RecordDialogMode::LayoutLibrary, names, name);
        if (result.action == farmui::RecordDialogAction::Cancel) return;
        if (result.action == farmui::RecordDialogAction::SaveNew) {
            name = result.name;
            if (!layouts.SaveNew(name, s.farmGrid)) farmui::RecordNotice(owner, layouts.Error());
            else { farmui::RecordNotice(owner, "配置を保存しました。進行セーブは変更していません。"); name.clear(); }
            continue;
        }
        if (result.selected < 0 || result.selected >= static_cast<int>(layouts.Entries().size())) continue;
        if (!farmui::ConfirmLayoutReplacement(owner)) continue;
        if (!layouts.Load(layouts.Entries()[result.selected].id, s.farmGrid, s.farmToolActionSystem.MaximumAllowedHeight())) {
            farmui::RecordNotice(owner, layouts.Error()); continue;
        }
        s.farmToolActionSystem.ClearHistory();
        s.farmIrrigationPreviewSystem.Cancel();
        PauseOnComparisonEnd(s.farmGrowthComparisonSystem.Reset());
        s.farmFeedbackSystem.Clear();
        s.farmIrrigationSystem.Rebuild(s.farmGrid);
        s.farmDocumentSystem.MarkDirty();
        s.host.InitializeTimeline();
        brush_ = 0;
        status_ = Label::Loaded;
        farmui::RecordNotice(owner, "配置を再現しました。所持金・持ち物・日数はそのままです。");
        return;
    }
}

bool FarmRuntimeController::UpdateFieldClick(const FarmRuntimeContext& s, const Input& input, farm::FieldClick press, bool click, const farmui::Request& candidate) {
    if ((!click && !press.Active()) || s.host.IsTimelineScrubbing() ||
        input.PushMouseButton(InputMouseButton::Right) || input.TriggerMouseButton(InputMouseButton::Right) ||
        input.PushMouseButton(InputMouseButton::Middle) || input.TriggerMouseButton(InputMouseButton::Middle)) return false;
    const int hit = ResolveHoveredTile(s);
    if (!press.Active() && hit < 0) return false;
    if (s.farmProgressionSystem.IsCleared()) return false;
    // Equipment may change during a press; only a release on the original tile works the soil.
    const bool keySelected = FarmInputSystem::SelectToolFromKeys(input, {}, s.farmToolSystem);
    if (keySelected) sowing_.ChooseTool(s.farmToolSystem.GetCurrentTool());
    if (!keySelected && click && hit >= 0 && candidate.action != Action::None) Execute(s, candidate);
    const int commit = press.Sample(hit, s.farmGrid.GetGeneration(), click,
        input.PushMouseButton(InputMouseButton::Left), input.ReleaseMouseButton(InputMouseButton::Left));
    fieldPress_ = press;
    if (commit >= 0 && s.farmGrid.SetSelectedIndex(commit)) {
        sowing_.ChooseTile(commit);
        Execute(s, {Action::ApplyTool});
    }
    if (commit >= 0 || keySelected || candidate.action != Action::None)
        Refresh(s);
    fieldInputConsumed_ = true;
    return true;
}

void FarmRuntimeController::UpdateToolWheel(const FarmRuntimeContext& s, const Input& input, farm::FieldToolWheel previous, bool insideViewport) {
    const int delta = input.GetMouseWheelDelta();
    if (!delta && !previous.HasRemainder()) return;
    if (input.PushMouseButton(InputMouseButton::Right) || input.TriggerMouseButton(InputMouseButton::Right) ||
        input.ReleaseMouseButton(InputMouseButton::Right) || input.PushMouseButton(InputMouseButton::Middle)) return;
    // Capture just the wheel, so keyboard navigation still works in the same frame.
    wheelCaptured_ = delta != 0;
    if (!insideViewport || !s.host.IsViewportHovered() || s.host.IsTimelineScrubbing() ||
        s.farmProgressionSystem.IsCleared() || s.farmCropSelectionSystem.IsOpen() ||
        input.TriggerMouseButton(InputMouseButton::Left) || input.PushMouseButton(InputMouseButton::Left) ||
        input.ReleaseMouseButton(InputMouseButton::Left)) return;
    const bool onHotbar = view_.hotbarVisible && farmui::HUDLayout::ToolTray(view_.fungicideSlot).Contains(pointer_);
    if (!onHotbar && view_.Covers(pointer_)) return;
    fieldWheel_ = previous;
    const int steps = fieldWheel_.Sample(delta);
    if (!steps) return;
    const auto route = WheelRoute(s);
    const int beforeWheel = CurrentWheelSlot(s, route);
    if (route == farm::FieldWheelRoute::SeedKit) {
        const int current = farm::ToCropSlot(s.farmCropSelectionSystem.GetSelectedCrop());
        const int next = farmui::ScrollSeed(current, steps);
        if (next != current) Execute(s, {Action::Crop, next});
    } else { s.farmToolSystem.CycleTools(steps); sowing_.ChooseTool(s.farmToolSystem.GetCurrentTool()); }
    wheelNotice_.Record(route, beforeWheel, CurrentWheelSlot(s, route), farm::FieldWheelNotice::Clock::now());
}

void FarmRuntimeController::ApplyContestDetailRequest(const farmui::Request& request) {
    if (!contestPresentation_.Active()) return;
    switch (request.action) {
    case Action::LessonField:
        if (lesson_ && OffersHeightPractice(contestPresentation_.GetFrame()) && lesson_->BeginTomatoHeightPractice()) {
            contestPresentation_.Close(); focusedItem_=-1;
        }
        return;
    case Action::ContestReveal: contestPresentation_.Reveal(); focusedItem_ = -1; return;
    case Action::ContestTab:
    case Action::ContestSizeTarget:
        if (contestPresentation_.SelectPage(request.argument,request.action==Action::ContestSizeTarget)) focusedItem_ = -1;
        return;
    case Action::ContestExplanation: contestPresentation_.ToggleExplanation(); return;
    case Action::ContestDetailClose:
        if (!contestPresentation_.Complete()) return;
        if (lesson_) { contestPresentation_.Close(); focusedItem_=-1; return; }
        if (contestPresentation_.GetFrame().returnToFarm && !contestOutcome_.GetFrame().season.finalized) {
            contestPresentation_.Close(); open_=false; focusedItem_=-1; status_=Label::Ready; return;
        }
        if (contestPresentation_.GetFrame().unsubmitted && !contestOutcome_.GetFrame().season.finalized) {
            (void)contestOutcome_.AcknowledgeMissed(contestPresentation_.GetFrame().comparison.day);
            contestPresentation_.Close(); open_=false; focusedItem_=-1; return;
        }
        contestPresentation_.Close();
        page_ = contestOutcome_.GetFrame().season.finalized ? kContestOutcomePage : kContestResultsPage;
        open_ = page_ != kContestOutcomePage || flow_.GetPhase() != FarmPlayFlow::Phase::Result;
        focusedItem_ = -1; return;
    default: return;
    }
}

bool FarmRuntimeController::UpdateContestDetailInput(const FarmRuntimeContext& s,const Input& input,bool click,const farmui::Request& hit) {
    const auto dispatch=[&](const farmui::Request& request) {
        if (lesson_) ApplyContestDetailRequest(request);
        else Execute(s,request);
    };
    const auto* framework = Framework::GetInstance();
    const auto* clock = framework ? framework->GetFrameClock() : nullptr;
    contestPresentation_.Update(clock ? clock->GetRealDeltaSeconds() : 0);
    const bool accept = input.TriggerKey(InputKey::Enter) || input.TriggerKey(InputKey::Space) ||
        input.TriggerGamepadButton(InputGamepadButton::A);
    const bool back = input.TriggerKey(InputKey::Escape) || input.TriggerGamepadButton(InputGamepadButton::B);
    // Use the displayed snapshot so a skip never activates newly enabled navigation.
    if (click && hit.action != Action::None) { dispatch(hit); focusedItem_ = -1; }
    else if (!view_.contestFrame.complete) {
        if (accept || back) dispatch({Action::ContestReveal});
    } else if (back) {
        if (!contestPresentation_.Back()) dispatch({Action::ContestDetailClose});
        focusedItem_ = -1;
    } else {
        const int step = (input.TriggerKey(InputKey::ArrowDown) || input.TriggerKey(InputKey::ArrowRight) ||
            input.TriggerGamepadButton(InputGamepadButton::DPadDown) || input.TriggerGamepadButton(InputGamepadButton::DPadRight)) ? 1 :
            (input.TriggerKey(InputKey::ArrowUp) || input.TriggerKey(InputKey::ArrowLeft) ||
            input.TriggerGamepadButton(InputGamepadButton::DPadUp) || input.TriggerGamepadButton(InputGamepadButton::DPadLeft)) ? -1 : 0;
        if (step) focusedItem_ = view_.NextActionable(focusedItem_, step);
        if (accept) {
            if (focusedItem_ >= 0 && focusedItem_ < static_cast<int>(view_.count))
                dispatch(view_.items[focusedItem_].request);
            else if (!contestPresentation_.Back()) dispatch({Action::ContestDetailClose});
        }
    }
    contestAudio_.Update(contestPresentation_.ConsumeCue(),contestPresentation_.Active(),true,
        contestPresentation_.GetFrame().cheer);
    Refresh(s); frameCaptured_ = true; return true;
}

bool FarmRuntimeController::Update(const FarmRuntimeContext& s, const Input& input) {
    frameCaptured_ = false;
    fieldInputConsumed_ = false;
    wheelCaptured_ = false;
    // Only the field route can renew a press; a modal or focus change cancels it.
    const auto press = std::exchange(fieldPress_, farm::FieldClick{});
    const auto pondStroke = std::exchange(pondStroke_, farm::pond::Stroke{});
    const auto right = std::exchange(rightTap_, farm::FieldRightTap{});
    const auto previousWheel = std::exchange(fieldWheel_, farm::FieldToolWheel{});
    if (!s.host.IsViewportFocused() || s.host.IsTimelineScrubbing() || RequestsTitle() ||
        exhibition_.Active() || open_ || shop_.IsOpen() || flow_.BlocksSimulation()) pestAudio_.Stop();
    if (!ready_) return false;
    if (exhibition_.Active()) { hotbarSlot_ = -1; return UpdateExhibition(s, input); }
    if (!s.host.IsViewportFocused()) {
        if(tour_.active) Framework::GetInstance()->SetFieldMouseLook(false);
        shopKeyFocus_=false;
        fungicideTargetGeneration_=0;
        carrotPull_.Cancel();
        fpsFrame_.gripping=false;
        fpsWaitRelease_=true;
        walk_.Disarm(); walkDestination_=-1; walkWaitRelease_=true;
        hotbarSlot_ = -1;
        arrivalAudio_.Update(StartFrame(),flow_.GetPhase()==FarmPlayFlow::Phase::Starting,false);
        // A newly submitted celebration stays pending while its presentation clock is paused.
        contestAudio_.Update(FarmContestPresentationSystem::Cue::None,contestPresentation_.Active(),false);
        s.farmIrrigationPreviewSystem.EndTerrainStroke();
        frameCaptured_ = true; return true;
    }
    const auto previousPointer=pointer_;
    const bool insideViewport = s.host.IsViewportHovered() && s.host.ConvertMouseToVirtualScreen(input.GetMousePosition(), pointer_);
    if (!insideViewport) pointer_={-1.f,-1.f};
    if (previousPointer.x!=pointer_.x || previousPointer.y!=pointer_.y ||
        input.TriggerMouseButton(InputMouseButton::Left) || input.TriggerMouseButton(InputMouseButton::Right) ||
        input.TriggerMouseButton(InputMouseButton::Middle) || input.GetMouseWheelDelta()!=0) shopKeyFocus_=false;
    if (lesson_ || homeHint_.tile>=0 || flow_.GetPhase()==FarmPlayFlow::Phase::Briefing ||
        (!open_ && !shop_.IsOpen() && flow_.GetPhase()==FarmPlayFlow::Phase::Playing))
        ObserveLessonDevice(input,insideViewport);
    if (UpdateTour(s)) return true;
    if (fpsEdition_ && UpdateFirstPerson(s,input)) return true;
    if (UpdateMenuAudio(s, input)) { hotbarSlot_ = -1; return true; }
    UpdateContestScreen();
    Refresh(s);
    const bool click = insideViewport && input.TriggerMouseButton(InputMouseButton::Left);
    if (lesson_ && contestPresentation_.Active())
        return UpdateContestDetailInput(s,input,insideViewport && click,insideViewport ? view_.Hit(pointer_) : farmui::Request{});
    if (lesson_ && lesson_->HoePractice()!=farm::FarmCanalLessonSystem::HoeStep::Off)
        return UpdateHoePractice(s,input,insideViewport,click,previousWheel);
    if (UpdateShopFocus(s,input)) return true;
    if (HasBlockingHomeHint() && UpdateHomeHint(s,input,click && insideViewport)) return true;
    if (UpdateWalk(s,input,insideViewport,click)) { fungicideTargetGeneration_=0; return true; }
    if (UpdateControlGuide(s,input,insideViewport)) { fungicideTargetGeneration_=0; return true; }
    if (UpdateLiveGap(s,input,click)) return true;
    if (view_.hotbarVisible && input.TriggerKey(InputKey::Tab)) {
        fungicideTargetGeneration_=0;
        Execute(s,{Action::FieldDetails}); Refresh(s); frameCaptured_=true; return true;
    }
    pointerTriggered_ = click || input.TriggerMouseButton(InputMouseButton::Right);
    const auto hit = view_.Hit(pointer_);
    if ((UsesWaterRouteHint() || canalLearning_.NeedsFirstDelivery(s.farmGrid)) && view_.hotbarVisible && view_.ShowsWaterRouteHint()) {
        const auto* fw=Framework::GetInstance();
        const auto* clock=fw ? fw->GetFrameClock() : nullptr;
        if (clock) {
            const float dt=clock->GetRealDeltaSeconds();
            if (std::isfinite(dt) && dt>0.f)
                waterRouteHintSeconds_=(std::min)(farmui::kWaterOutlineAfter,waterRouteHintSeconds_+dt);
        }
    }
    if (UpdateFungicideTarget(s,input,hit.action,click,insideViewport)) return true;
    if (UpdateRightTap(s, input, right, insideViewport)) { fieldInputConsumed_ = true; return true; }
    const auto candidate = click && hotbarSlot_ >= 0 ? farmui::FocusedHotbarRequest(view_) : farmui::Request{};
    if (UpdateHotbarFocus(s, input, previousWheel, insideViewport)) { fieldInputConsumed_ = true; return true; }
    if (lesson_) return UpdateCanalLesson(s,input,insideViewport,click && insideViewport,hit.action,previousWheel);
    if (contestPresentation_.Active()) return UpdateContestDetailInput(s,input,click,hit);
    using Notice = FarmContestOutcomeSystem::Notice;
    const auto notice = CurrentContestNotice();
    const auto isOutcome = [](Notice n) { return n == Notice::Season || n == Notice::RetryConfirmation || n == Notice::Missed; };
    if (isOutcome(notice)) {
        const auto* framework = Framework::GetInstance();
        const auto* clock = framework ? framework->GetFrameClock() : nullptr;
        const bool opening = contestOutcome_.ConsumeOpening(notice);
        if (opening) BeginContestAudio();
        // Input uses the displayed snapshot: a skip cannot activate a newly revealed retry button.
        const bool revealing = notice == Notice::Season && contestOutcome_.GetFrame().controlsReveal < 1;
        contestOutcome_.Update(clock ? clock->GetRealDeltaSeconds() : 0);
        if (revealing && (input.TriggerKey(InputKey::Enter) || input.TriggerKey(InputKey::Space) ||
            input.TriggerKey(InputKey::Escape) || input.TriggerGamepadButton(InputGamepadButton::A) ||
            input.TriggerGamepadButton(InputGamepadButton::B))) Execute(s, {Action::ContestOutcomeReveal});
        else if (click && hit.action != Action::None) { Execute(s, hit); focusedItem_ = -1; }
        else if (input.TriggerKey(InputKey::Escape) || input.TriggerGamepadButton(InputGamepadButton::B)) {
            if (pending_ == Action::SeasonRetry) Execute(s, {Action::Cancel});
        } else {
            const int step = (input.TriggerKey(InputKey::ArrowDown) || input.TriggerKey(InputKey::ArrowRight) ||
                input.TriggerGamepadButton(InputGamepadButton::DPadDown) || input.TriggerGamepadButton(InputGamepadButton::DPadRight)) ? 1 :
                (input.TriggerKey(InputKey::ArrowUp) || input.TriggerKey(InputKey::ArrowLeft) ||
                input.TriggerGamepadButton(InputGamepadButton::DPadUp) || input.TriggerGamepadButton(InputGamepadButton::DPadLeft)) ? -1 : 0;
            if (step) focusedItem_ = view_.NextActionable(focusedItem_, step);
            if (focusedItem_ >= 0 && focusedItem_ < static_cast<int>(view_.count) &&
                (input.TriggerKey(InputKey::Enter) || input.TriggerGamepadButton(InputGamepadButton::A)))
                Execute(s, view_.items[focusedItem_].request);
        }
        Refresh(s);
        contestAudio_.Update(opening ? FarmContestPresentationSystem::Cue::Recorded : FarmContestPresentationSystem::Cue::None,
            isOutcome(CurrentContestNotice()), true);
        frameCaptured_ = true; return true;
    }
    contestAudio_.Update(contestPresentation_.ConsumeCue(),false,true);
    if (flow_.GetPhase() == FarmPlayFlow::Phase::Starting) {
        const bool held = input.PushKey(InputKey::Enter) || input.PushKey(InputKey::Space) ||
            input.PushKey(InputKey::Escape) || input.PushMouseButton(InputMouseButton::Left) ||
            input.PushMouseButton(InputMouseButton::Right) || input.PushGamepadButton(InputGamepadButton::A) ||
            input.PushGamepadButton(InputGamepadButton::B);
        const bool skip = input.TriggerKey(InputKey::Enter) || input.TriggerKey(InputKey::Space) ||
            input.TriggerKey(InputKey::Escape) || input.TriggerGamepadButton(InputGamepadButton::A) ||
            input.TriggerGamepadButton(InputGamepadButton::B) || (click && hit.action == Action::StartSkip);
        const auto* framework = Framework::GetInstance();
        const auto* clock = framework ? framework->GetFrameClock() : nullptr;
        startPresentation_.Update(clock ? clock->GetRealDeltaSeconds() : 0.0f, held, skip);
        ApplyStartCamera(s);
        if (startPresentation_.ConsumeCompleted()) flow_.FinishStart();
        arrivalAudio_.Update(StartFrame(),flow_.GetPhase()==FarmPlayFlow::Phase::Starting,true);
        Refresh(s); frameCaptured_ = true; return true;
    }
    arrivalAudio_.Update({},false,true);
    // Shop input never falls through to farm picking, quick purchases or player movement.
    if (view_.seedShop) {
        if (input.TriggerKey(InputKey::Escape) || input.TriggerMouseButton(InputMouseButton::Right) || input.TriggerGamepadButton(InputGamepadButton::B)) {
            if (shop_.GetPhase() == FarmSeedShopSystem::Phase::Confirming) shop_.CancelConfirmation();
            else Execute(s, {Action::ShopClose});
        } else if (click && hit.action != Action::None) Execute(s, hit);
        else {
            if (input.TriggerKey(InputKey::ArrowLeft) || input.TriggerGamepadButton(InputGamepadButton::DPadLeft)) shop_.Select((shop_.Selection() + FarmSeedShopSystem::kProductCount - 1) % FarmSeedShopSystem::kProductCount);
            else if (input.TriggerKey(InputKey::ArrowRight) || input.TriggerGamepadButton(InputGamepadButton::DPadRight)) shop_.Select((shop_.Selection() + 1) % FarmSeedShopSystem::kProductCount);
            if (input.TriggerKey(InputKey::ArrowUp) || input.TriggerGamepadButton(InputGamepadButton::DPadUp)) shop_.ChangeQuantity(1);
            else if (input.TriggerKey(InputKey::ArrowDown) || input.TriggerGamepadButton(InputGamepadButton::DPadDown)) shop_.ChangeQuantity(-1);
            if (input.TriggerKey(InputKey::Enter) || input.TriggerGamepadButton(InputGamepadButton::A)) {
                const bool paid=homeHint_.step==farm::home::Step::Sow && shop_.GetNotice()==FarmSeedShopSystem::Notice::Purchased;
                Execute(s,{shop_.GetPhase()==FarmSeedShopSystem::Phase::Confirming ? Action::ShopConfirm :
                    paid ? Action::ShopClose : Action::ShopReview});
            }
        }
        Refresh(s); frameCaptured_ = true; return true;
    }
    if (click && hit.action != Action::None) {
        s.farmIrrigationPreviewSystem.EndTerrainStroke();
        focusedItem_ = -1;
        Execute(s, hit); Refresh(s); frameCaptured_ = true; return true;
    }
    if (!HasBlockingContestNotice() && (input.TriggerKey(InputKey::Escape) || input.TriggerGamepadButton(InputGamepadButton::B))) {
        if (saleReview_.Confirming()) Execute(s,{Action::SaleCancel});
        else if (pending_ != Action::None) Execute(s, {Action::Cancel});
        else if (open_ && (menuDetails_ || (page_ >= farmui::kMenuPageCount && view_.menuShell))) Execute(s, {Action::MenuDetails});
        else if (open_) Execute(s, {Action::Close});
        else if (observation_ && pickingSlot_ >= 0) pickingSlot_ = -1;
        else if (s.farmIrrigationPreviewSystem.IsActive()) { s.farmIrrigationPreviewSystem.Cancel(); brush_ = 0; }
        else if (terrain_) LeaveTerrain(s);
        else if (s.farmCropSelectionSystem.IsOpen()) s.farmCropSelectionSystem.Cancel();
        else Execute(s, {Action::Menu});
        Refresh(s); frameCaptured_ = true; return true;
    }
    if (HasBlockingContestNotice() || open_ || flow_.BlocksSimulation()) {
        s.farmIrrigationPreviewSystem.EndTerrainStroke();
        if (!HasBlockingContestNotice() && open_ && input.TriggerKey(InputKey::Tab) && pending_ == Action::None) {
            Execute(s, {Action::Tab, (page_ + 1) % farmui::kMenuPageCount});
            Refresh(s); frameCaptured_ = true; return true;
        }
        const int step = (input.TriggerKey(InputKey::ArrowDown) || input.TriggerKey(InputKey::ArrowRight) ||
            input.TriggerGamepadButton(InputGamepadButton::DPadDown) || input.TriggerGamepadButton(InputGamepadButton::DPadRight)) ? 1
            : (input.TriggerKey(InputKey::ArrowUp) || input.TriggerKey(InputKey::ArrowLeft) ||
            input.TriggerGamepadButton(InputGamepadButton::DPadUp) || input.TriggerGamepadButton(InputGamepadButton::DPadLeft)) ? -1 : 0;
        if (step==0 && focusedItem_<0 && view_.briefing)
            focusedItem_=view_.NextActionable(-1,1);
        if (step != 0) {
            focusedItem_ = view_.NextActionable(focusedItem_, step);
        }
        if (focusedItem_ >= 0 && focusedItem_ < static_cast<int>(view_.count)) {
            const auto& item = view_.items[focusedItem_];
            if (step) pointer_ = {item.rect.x + item.rect.width * 0.5f, item.rect.y + item.rect.height * 0.5f};
            if ((input.TriggerKey(InputKey::Enter) || input.TriggerGamepadButton(InputGamepadButton::A)) && item.enabled) {
                Execute(s, item.request); focusedItem_ = -1;
            }
        }
        Refresh(s); frameCaptured_ = true; return true;
    }
    if (observation_) return UpdateObservation(s, input, click);
    if (click && view_.Covers(pointer_)) {
        s.farmIrrigationPreviewSystem.EndTerrainStroke();
        frameCaptured_ = true; return true;
    }
    if (s.farmIrrigationPreviewSystem.IsActive()) {
        auto& preview = s.farmIrrigationPreviewSystem;
        const auto operation = preview.GetOperation();
        const bool heightBrush = operation == farm::FarmIrrigationPreviewOperation::RaiseTerrain ||
            operation == farm::FarmIrrigationPreviewOperation::LowerTerrain;
        if (input.TriggerKey(InputKey::Enter)) Execute(s, {Action::Confirm});
        else if (input.TriggerMouseButton(InputMouseButton::Right)) Execute(s, {Action::Cancel});
        else if ((brush_ || heightBrush) && !view_.Covers(pointer_) && input.PushMouseButton(InputMouseButton::Left)) {
            Vector3 origin{}, direction{}; int index = -1;
            if (s.host.TryBuildViewportRay(origin, direction) && s.farmVisualSystem.TryPickTile(s.farmGrid, origin, direction, index)) {
                if (heightBrush) static_cast<void>(preview.VisitTerrainTile(s.farmGrid, index));
                else static_cast<void>(preview.VisitCanalPathTile(s.farmGrid, index));
            } else preview.EndTerrainStroke();
        } else preview.EndTerrainStroke();
        Refresh(s); frameCaptured_ = true; return true;
    }
    if (terrain_) return UpdateTerrain(s, input, click);
    if (!s.farmCropSelectionSystem.IsOpen()) {
        if (input.TriggerKey(InputKey::K)) {
            for (std::size_t i = 0; i < view_.count; ++i) {
                const auto request = view_.items[i].request;
                if (request.action != Action::PestFocus && request.action != Action::PestCure &&
                    request.action != Action::MoldFocus && request.action != Action::MoldStop) continue;
                Execute(s, request);
                Refresh(s);
                frameCaptured_ = true;
                return true;
            }
        }
        Action action = Action::None;
        if (input.TriggerKey(InputKey::N)) action = Action::Canal;
        if (input.TriggerKey(InputKey::M)) action = Action::Source;
        if (input.TriggerKey(InputKey::PageUp)) action = Action::Raise;
        if (input.TriggerKey(InputKey::PageDown)) action = Action::Lower;
        if (action != Action::None) { Execute(s, {action}); Refresh(s); frameCaptured_ = true; return true; }
    }
    if (s.farmTimeAdvance.Read().status.active) return true;
    const bool sellAll = input.TriggerKey(InputKey::F);
    if ((sellAll || input.TriggerKey(InputKey::V)) && !s.host.IsTimelineScrubbing() &&
        !s.farmProgressionSystem.IsCleared() && !s.farmCropSelectionSystem.IsOpen()) {
        Execute(s, {sellAll ? Action::SellAll : Action::Sell});
        Execute(s, {Action::SaleReview});
        Refresh(s);
        frameCaptured_ = true;
        return true;
    }
    if (UpdatePondHoe(s,input,pondStroke,insideViewport,click)) return true;
    if (UpdateFieldClick(s, input, press, click, candidate)) return true;
    UpdateToolWheel(s, input, previousWheel, insideViewport);
    if (paused_ || s.farmTimeAdvance.Read().held) {
        // Pause freezes simulation, not explicit farm edits. Consume this frame so
        // Scene cannot repeat the action or move the player after the edit.
        fieldInputConsumed_ = true;
        if (s.farmProgressionSystem.IsCleared() || s.farmCropSelectionSystem.IsOpen()) return true;
        FarmInputContext context{};
        context.currentDay = s.farmDateSystem.GetDay();
        const auto result = s.farmInputSystem.Update(input, context, s.farmGrid, s.farmToolSystem,
            s.farmCropSelectionSystem.GetSelectedCrop(), s.farmEconomySystem, s.farmToolActionSystem);
        if (result.contentChanged) s.farmDocumentSystem.MarkDirty();
        ObserveFieldInput(s.farmGrid,s.farmIrrigationSystem,s.farmToolSystem.GetCurrentTool(),result);
        s.host.RouteFarmToolFeedback(result.toolAction);
        if (result.buySeedRequested) Execute(s, {Action::Buy});
        Refresh(s);
        return true;
    }
    return false;
}
