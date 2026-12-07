#include "farm/system/FarmRuntimeController.h"
#include "farm/ui/FarmWeatherView.h"
#include "farm/ui/FarmHotbarView.h"
#include "farm/ui/FarmTimeAdvanceView.h"
#include "farm/ui/FarmMenuView.h"
#include "farm/ui/FarmDevelopmentView.h"
#include "farm/ui/FarmRepellentView.h"
#include "farm/ui/FarmRecoveryView.h"
#include "farm/ui/FarmRecordBookView.h"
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
#include "farm/ui/FarmPlayFlowView.h"
#include "farm/ui/FarmCanalLessonView.h"
#include "farm/ui/FarmFieldActionView.h"
#include "farm/ui/FarmPestView.h"
#include "farm/ui/FarmNextGoalView.h"
#include "farm/system/FarmPestSystem.h"
#include "farm/ui/FarmCameraView.h"
#include "farm/ui/FarmQualityView.h"
#include "farm/ui/FarmContestDetailView.h"
#include "title/TitleAudioSettingsSystem.h"
#include "farm/system/FarmPestVisualSystem.h"
#include "farm/ui/FarmContestOutcomeView.h"
#include "farm/ui/FarmExhibitionView.h"
#include "farm/ui/FarmTerrainView.h"
#include "farm/ui/FarmSeedShopView.h"
#include "farm/ui/FarmHarvestDisplayView.h"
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
constexpr int kSoilCarePage = 5;
constexpr int kQualityCurrentPage = 6;
constexpr int kQualityHarvestPage = 7;
constexpr int kContestPreviewPage = 9;
constexpr int kContestEntryPage = 10;
constexpr int kContestResultsPage = 11;
constexpr int kHarvestDisplayPage = 12;
constexpr int kStageGuidePage = 13;
constexpr int kContestOutcomePage = 14;
constexpr int kDevelopmentPage = 15;
constexpr int kCropBookPage = 16;
constexpr int kRepellentPage = 17;
constexpr int kRecoveryPage = 18;
bool OffersHeightPractice(const FarmContestPresentationSystem::Frame& frame) noexcept {
    const auto& data=frame.comparison;
    return frame.complete && frame.page==FarmContestPresentationSystem::Page::Quality && data.valid &&
        data.quality.crop==farm::CropType::Tomato && data.qualityAdvice.focus==FarmQualityFocus::Terrain;
}
template<class... Args> std::string Numbers(const char* format, Args... args) {
    char buffer[96]{};
    std::snprintf(buffer, sizeof(buffer), format, args...);
    return buffer;
}
std::optional<FarmHarvestWeightReview> LatestWeight(const FarmRuntimeContext& s) {
    const auto& economy=s.farmEconomySystem;
    const auto* last=economy.GetLastStoredHarvest();
    if (!last || !s.farmProgressionSystem.IsContestSeason()) return {};
    return FarmContestComparisonSystem::CompareHarvest(last,economy.GetContestResults(),
        s.farmProgressionSystem.StagePolicy().enabled,s.farmToolActionSystem.MaximumHarvestSize(last->quality.crop),
        s.farmDateSystem.GetDay(),economy.LastHarvestFollowedSameDayContest());
}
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

void FarmRuntimeController::BuildView(const FarmRuntimeContext& s) {
    view_ = {};
    if (fps_.active) { view_.simpleField=true; return; }
    if (controlGuide_) {
        if(waterDemo_) farmui::BuildWaterDemo(view_,waterDemo_->frame);
        else {
            farmui::BuildControlGuide(view_,*controlGuide_);
            if(ui_.HasWaterDemo()){
                view_.demoAvailable=true;
                view_.Add(farmui::Label::Ready,farmui::GuideLayout::demoEntry,{farmui::Action::WaterDemoOpen});
            }
        }
        return;
    }
    if (lesson_) {
        if (lesson_->HoePractice()!=farm::FarmCanalLessonSystem::HoeStep::Off) {
            using H=farm::FarmCanalLessonSystem::HoeStep;
            const auto step=lesson_->HoePractice();
            if (contestPresentation_.Active()) {
                const auto frame=contestPresentation_.GetFrame();
                farmui::BuildContestDetailView(view_,frame,Label::DisplayReview);
                if (OffersHeightPractice(frame))
                    view_.Add(Label::PracticeTryHeight,{574,100,376,48},{Action::LessonField});
            } else if (step==H::ConfirmSubmission) {
                view_.modal=true;
                farmui::BuildContestSubmissionConfirm(view_,lesson_->PendingTomato());
                view_.Add(Label::StartSkip,{1052,24,202,50},{Action::LessonExit});
            } else if (step==H::ContestDesk) {
                const auto desk=lesson_->ReadPracticeDesk();
                farmui::BuildContestEntryView(view_,desk.entry,
                    FarmContestSubmissionSystem::Evaluate(lesson_->Economy(),lesson_->PracticeDay()),
                    {Action::SubmitContest,desk.recordId,lesson_->Economy().GetInventoryGeneration()},desk.stage,
                    {Action::ReserveContestHarvest,desk.recordId,lesson_->Economy().GetInventoryGeneration()},true);
            } else if (step==H::Shelf || step==H::ShelfChecked)
                farmui::BuildHarvestDisplayView(view_,lesson_->ReadPracticeShelf(),step==H::ShelfChecked,
                    step==H::Shelf ? farmui::ShelfVisit::FindHarvest : lesson_->PracticeHarvestHeld() ?
                    farmui::ShelfVisit::Held : farmui::ShelfVisit::Checked);
            else farmui::BuildHoePracticeView(view_,*lesson_,lessonDevice_,shopKeyFocus_);
            if ((step==H::Picked || step==H::Shelf || step==H::ShelfChecked || step==H::ContestDesk || step==H::ConfirmSubmission) &&
                focusedItem_>=0 && focusedItem_<static_cast<int>(view_.count)) view_.items[focusedItem_].focused=true;
            if (step==H::EquipBasket || step==H::PickRipe || step==H::Picked) {
                AppendFocusBedMeter(s,lesson_->Target());
                AppendFocusBedMeter(s,farm::FarmCanalLessonSystem::kHarvestExample);
            } else if (step==H::ChooseTomatoBed) {
                const int index=lesson_->Target();
                farmui::BuildTomatoBedReadout(view_,*lesson_,index);
                if (index>=0) AppendFocusBedMeter(s,index);
            } else if (step==H::TomatoPlanted || lesson_->PinsWaterMeter()) AppendFocusBedMeter(s,lesson_->Target());
            else if (lesson_->HoePractice()==farm::FarmCanalLessonSystem::HoeStep::ReadWater) AppendFocusBedMeter(s);
            return;
        }
        farmui::BuildCanalLessonView(view_,lesson_->Read(),lessonDevice_);
        AppendFocusBedMeter(s);
        return;
    }
    if (!open_ && flow_.GetPhase()==FarmPlayFlow::Phase::Briefing && entryGap_.value_or(-1)>=0) {
        farmui::BuildLiveGapView(view_,gapMissed_,lessonDevice_,s.farmProgressionSystem.StagePolicy().enabled);
        AppendFocusBedMeter(s);
        return;
    }
    if (menuAudio_.GetFrame().open) {
        farmui::BuildMenuAudioView(view_, menuAudio_.GetFrame());
        return;
    }
    if (exhibition_.Active()) {
        farmui::BuildExhibitionView(view_, exhibition_);
        if (focusedItem_ >= 0 && focusedItem_ < static_cast<int>(view_.count)) view_.items[focusedItem_].focused = true;
        return;
    }
    if (open_ && page_ == kExperiencePage) { BuildExperienceMenu(); return; }
    const auto& outcome = contestOutcome_.GetFrame();
    const auto notice=CurrentContestNotice();
    Label fieldCondition=Label::Ready;
    if (notice==FarmContestOutcomeSystem::Notice::DueToday && !contestPresentation_.Active()) {
        const auto issues=diseaseLessons_.Inspect(s.farmGrid);
        const bool pests=s.farmProgressionSystem.PestsEnabled() && issues.pests>0;
        fieldCondition=pests && issues.urgent>=0 ? Label::FairBoth : pests ? Label::FairPests :
            issues.urgent>=0 ? Label::FairMold : issues.waiting>=0 ? Label::FairRecovering : Label::Ready;
    }
    if (farmui::BuildContestScreenView(view_, notice, contestOutcome_, contestPresentation_,
        s.farmEconomySystem.GetContestResults(), dueContestDay_, seasonRetryFailed_,fieldCondition)) {
        if (focusedItem_ >= 0 && focusedItem_ < static_cast<int>(view_.count)) view_.items[focusedItem_].focused = true;
        return;
    }
    if (flow_.BlocksSimulation() && !open_ && pending_ == Action::None) {
        shop_.Close();
        if (flow_.GetPhase() == FarmPlayFlow::Phase::Starting) {
            farmui::BuildFarmStartView(view_, startPresentation_.GetFrame(), s.host.BuildFarmHUDViewData());
            return;
        }
        if (flow_.GetPhase() == FarmPlayFlow::Phase::Briefing) FrameFarm(s, false, true);
        if (s.farmProgressionSystem.IsContestSeason() && flow_.GetPhase()==FarmPlayFlow::Phase::Result)
            farmui::BuildSeasonEndView(view_, s.farmEconomySystem.GetContestResults(),
                FarmContestSeasonSystem::Evaluate(s.farmDateSystem.GetDay(),s.farmEconomySystem.GetContestResults()),
                FarmContestGoalSystem::Evaluate(s.farmDateSystem.GetDay(), s.farmEconomySystem.GetContestResults(),
                    s.farmProgressionSystem.StagePolicy().enabled));
        else farmui::BuildPlayFlowView(view_, flow_.GetPhase(), s.host.BuildFarmHUDViewData(), s.farmProgressionSystem.StagePolicy().enabled, mainGameOnly_, OffersCanalLesson(s),OffersFirstCrop(s));
        if (focusedItem_ >= 0 && focusedItem_ < static_cast<int>(view_.count)) view_.items[focusedItem_].focused = true;
        return;
    }
    if (shop_.IsOpen()) {
        if (s.farmProgressionSystem.IsCleared() || s.farmIrrigationPreviewSystem.IsActive()) shop_.Close();
        else {
            using V=farmui::SeedShopVisit;
            V visit=homeHint_.step==farm::home::Step::BuySeed ? V::FirstSeed :
                homeHint_.step==farm::home::Step::Sow ? V::ReturnToBed : V::Normal;
            if (s.farmDateSystem.GetDay()==1 && sowing_.FirstBed(s.farmGrid)>=0)
                visit=s.farmEconomySystem.GetSeedCount(farm::CropType::Carrot)>0 ? V::ReturnToBed : V::FirstSeed;
            farmui::BuildSeedShopView(view_, shop_, s.farmEconomySystem,visit,
                progressLessons_.CropHint(FarmSeedShopSystem::Product(shop_.Selection()),sowing_)); return;
        }
    }
    if (homeHint_.tile>=0 && diseaseLessons_.Inspect(s.farmGrid).BlocksNews(s.farmProgressionSystem.PestsEnabled()))
        homeHint_={};
    if (HasBlockingHomeHint() && !open_ && flow_.GetPhase()==FarmPlayFlow::Phase::Playing) {
        if (homeHint_.step!=farm::home::Step::Sow)
            farmui::BuildFieldShopEntry(view_,s.farmSeedShopRenderer.IsReady() && !s.farmProgressionSystem.IsCleared(),shopKeyFocus_);
        farmui::BuildHomeHint(view_,homeHint_,lessonDevice_,sowing_.NeedsShopIntroduction());
        AppendFocusBedMeter(s);
        return;
    }
    view_.modal = open_;
    if (!open_) {
        if (terrain_) {
            const auto& preview = s.farmIrrigationPreviewSystem;
            const int index = s.farmGrid.GetSelectedIndex();
            const auto* tile = s.farmGrid.GetTile(index);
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
            state.status = state.preview ? (brush_ == 1 ? Label::PathActive : brush_ == 2 ? Label::RemoveActive : Label::Preview)
                : (status_ == Label::Failure ? status_ : Label::PauseCapture);
            if (!state.preview && status_!=Label::Failure && terrainLesson_)
                state.status=terrainLessonCommitted_ ? Label::PracticalWaterReturn : Label::PracticalWaterEdit;
            state.pathIssue = preview.GetPathIssue();
            if (state.preview && preview.GetOperation() == farm::FarmIrrigationPreviewOperation::RaiseTerrain)
                state.status = Label::RaiseBrush;
            if (state.preview && preview.GetOperation() == farm::FarmIrrigationPreviewOperation::LowerTerrain)
                state.status = Label::LowerBrush;
            state.blockedTileIndex = preview.GetBlockedTileIndex();
            state.changeCount = preview.GetChangeCount();
            if (!state.preview && tile) {
                if (tile->feature==farm::FarmTileFeature::Canal || tile->feature==farm::FarmTileFeature::WaterSource)
                    state.canalPercent=static_cast<int>(tile->waterAmount*100.f+.5f);
                else if (state.canSetIrrigation) {
                    const auto flows=s.farmIrrigationSystem.GetLastTileFlows(s.farmGrid);
                    state.bedIntake=!tile->irrigationEnabled ? Label::IntakeClosedShort :
                        static_cast<std::size_t>(index)<flows.size() && flows[index].soilReceived>0 ?
                        Label::CanalBedReceived : Label::CanalBedNoReceipt;
                }
            }
            // Read candidate values without publishing them to the authoritative grid.
            int displayedIndex = index;
            if (const auto* candidate = preview.GetPreviewGrid()) {
                displayedIndex = candidate->GetSelectedIndex();
                tile = candidate->GetTile(displayedIndex);
                if (state.canConfirm) InspectForecast(s,state);
            }
            const int firstPlant=canalLearning_.FirstPlant(s.farmGrid);
            const auto* firstTile=s.farmGrid.GetTile(firstPlant);
            if (firstTile && canalLearning_.NeedsFirstDelivery(s.farmGrid) && s.farmDateSystem.GetDay()==1 &&
                firstTile->irrigationEnabled && !farm::IsHarvestReady(*firstTile) &&
                s.farmGrowthSystem.Evaluate(*firstTile).moistureStatus!=FarmMoistureStatus::Excess) {
                if (state.preview && state.canConfirm && (preview.GetOperation()==farm::FarmIrrigationPreviewOperation::ToggleCanal ||
                    preview.GetOperation()==farm::FarmIrrigationPreviewOperation::ToggleWaterSource ||
                    preview.GetOperation()==farm::FarmIrrigationPreviewOperation::PlaceCanalPath)) {
                    if (const auto* predicted=preview.Forecast().Inspect(firstPlant); predicted && predicted->Valid())
                        state.status=predicted->after>0 ? Label::FirstWaterPreview : Label::FirstWaterIncomplete;
                } else if (!state.preview && status_!=Label::Failure) {
                    state.status=s.farmIrrigationSystem.GetSupplyingCanalIndex(firstPlant)>=0 ? Label::FirstWaterJoined :
                        s.farmIrrigationSystem.GetWaterSourceCount()>0 ? Label::PracticalWaterEdit : Label::FirstWaterSource;
                }
            }
            state.tileValues = tile ? Numbers("%d / H%d / %.0f / %.0f", displayedIndex, tile->heightLevel,
                tile->moisture * 100, tile->growth * 100) : "--";
            farmui::BuildTerrainView(view_, state);
            return;
        }
        if (observation_) {
            BuildObservationOverlay(view_, s);
            return;
        }
        const auto hud = s.host.BuildFarmHUDViewData();
        view_.compactHUD = true;
        if (walk_.Active() && !s.farmProgressionSystem.IsCleared() && !paused_) {
            view_.simpleField=true;
            view_.Add(Label::WalkLeave,{24,24,190,44},{Action::WalkToggle});
            view_.Add(Label::WalkKeys,{24,618,412,38});
            view_.Add(Label::WalkMouse,{24,660,412,38});
            return;
        }
        view_.simpleField = !fieldDetails_;
        view_.selectedTile = fieldDetails_ && hud.selectedTileValid;
        view_.goalVisible = fieldDetails_ && !hud.freeFarming;
        view_.feedback = hud.feedback != FarmHUDFeedback::None;
        const auto menuIndex=view_.count;
        view_.IconButton(Label::Menu, farmui::HUDIcon::Menu, farmui::HUDLayout::UtilitySlot(5), {Action::Menu});
        if (s.farmIrrigationPreviewSystem.IsActive()) {
            view_.Add(Label::Confirm, {1040, 544, 216, 44}, {Action::Confirm}, s.farmIrrigationPreviewSystem.CanConfirm(s.farmGrid));
            view_.Add(Label::Cancel, {1040, 596, 216, 44}, {Action::Cancel});
        } else if (!s.farmCropSelectionSystem.IsOpen()) {
            farmui::BuildFieldGuideEntry(view_,fieldDetails_,TourAvailable(s));
            if (!paused_ && !s.host.IsFollowingPlayer() && !s.farmProgressionSystem.IsCleared() &&
                !s.farmTimeAdvance.Read().status.active)
                view_.Add(Label::WalkEnter,{24,358,188,44},{Action::WalkToggle});
            int barFocus = hotbarSlot_;
            if (barFocus < 0 && s.farmToolSystem.WheelSelectsSeeds())
                barFocus = farmui::HotbarSlot({Action::Crop, farm::ToCropSlot(hud.selectedSeedCrop)});
            farmui::BuildHotbarView(view_, hud, !s.farmProgressionSystem.IsCleared(), barFocus);
            view_.hotbarAtFieldEdge = !s.farmProgressionSystem.IsCleared() && !s.farmTimeAdvance.Read().status.active &&
                hud.selectedTileIndex >= 0 && hud.selectedTileIndex < s.farmGrid.GetWidth();
            const auto timeAdvance = s.farmTimeAdvance.Read();
            const bool held = paused_ || timeAdvance.held;
            if (fieldDetails_ || timeAdvance.status.active)
                farmui::BuildTimeAdvanceControl(view_, timeAdvance, !s.farmProgressionSystem.IsCleared() && !s.farmProgressionSystem.IsFreeFarming());
            if (!fieldDetails_) {
                view_.IconButton(Label::Terrain, farmui::HUDIcon::Terrain, {260,24,52,52}, {Action::TerrainField}, !s.farmProgressionSystem.IsCleared());
                if (held) view_.IconButton(Label::Play,farmui::HUDIcon::Play,{328,24,52,52},{Action::Pause});
            } else farmui::BuildPlayQuickView(view_, held, !s.farmProgressionSystem.IsCleared(),
                !s.farmProgressionSystem.IsCleared(), s.farmDateSystem.GetTimeScale());
            const auto* reserved = s.farmEconomySystem.GetContestReservation();
            const auto weather = FarmWeatherSystem::Inspect(s.farmDateSystem.GetDay(), s.farmProgressionSystem.WeatherVersion());
            const auto* tile = s.farmGrid.GetSelectedTile();
            const int index = s.farmGrid.GetSelectedIndex();
            if (!timeAdvance.status.active) {
                const int stock=s.farmEconomySystem.GetFungicideCount();
                const bool armed=stock>0 && fungicideTargetGeneration_!=0 &&
                    fungicideTargetGeneration_==s.farmGrid.GetGeneration();
                const auto* target=lessonDevice_==farmui::GuideDevice::Mouse ?
                    s.farmGrid.GetTile(ResolveHoveredTile(s)) : tile;
                const auto state=FarmFungicideSystem::Inspect(target,s.farmEconomySystem);
                const bool enabled=!s.farmProgressionSystem.IsCleared() && !s.host.IsTimelineScrubbing();
                farmui::BuildFungicideTargetView(view_,state,stock,armed,enabled,FarmFungicideSystem::ProtectionRemaining(target));
                if (!armed && fieldDetails_ && state!=FarmFungicideSystem::Status::Protected &&
                    FarmFungicideSystem::ProtectionRemaining(tile)<=0.f) {
                    farmui::BuildFungicideView(view_,FarmFungicideSystem::Inspect(tile,s.farmEconomySystem),stock,0.f,index,enabled,
                        !diseaseLessons_.Learned().preventionApplied,s.farmGrid.GetGeneration(),s.farmGrid.GetHealthRevision());
                }
            }
            const auto forecast = tile ? s.farmGrowthSystem.Evaluate(*tile,
                s.farmCropSelectionSystem.GetSelectedCrop(), s.farmDateSystem.GetTimeScale(),
                s.farmIrrigationSystem.GetAvailableIrrigationStrength(s.farmGrid, index), weather.soilRainPerSecond) : FarmGrowthForecast{};
            const auto water = FarmGrowthSystem::AnalyzeWater(tile, forecast,
                s.farmIrrigationSystem.GetWaterStatus(s.farmGrid, index));
            if (fieldDetails_) farmui::BuildWeatherView(view_, weather, forecast.rainAdvice);
            auto seedStatus = FarmToolActionStatus::None;
            if (fieldDetails_ && water.advice == FarmWaterAdvice::Plant) {
                const auto choice = hotbarSlot_ >= farmui::kFirstSeedSlot ? farmui::FocusedHotbarRequest(view_) : farmui::Request{};
                const auto crop = choice.action == Action::Crop ? farm::CropTypeFromSlot(choice.argument) : hud.selectedSeedCrop;
                seedStatus = s.farmToolActionSystem.EvaluateTool(s.farmGrid, index, FarmTool::Seed, crop, &s.farmEconomySystem).status;
            }
            if (fieldDetails_) {
            farmui::BuildWaterGuidanceView(view_, water, !s.farmProgressionSystem.IsCleared(),
                s.farmToolActionSystem.CanSetIrrigation(s.farmGrid, index), seedStatus);
            farmui::BuildPlayCropStatusView(view_, hud.feedback != FarmHUDFeedback::None,
                s.farmEconomySystem.GetProtectedCropCount(),
                reserved ? reserved->quality.crop : farm::CropType::None, nullptr);
            farmui::BuildCameraView(view_, s.host.IsFollowingPlayer(), s.levelGameplay.HasPlayer());
            farmui::BuildFieldStorageEntry(view_,!s.farmProgressionSystem.IsCleared());
            // The field button acts on the equipped tool, not the candidate shown in the picker.
            if (hotbarSlot_ < 0) {
                const auto evaluation = s.farmToolActionSystem.EvaluateTool(s.farmGrid,
                    s.farmToolSystem.GetCurrentTool(), s.farmCropSelectionSystem.GetSelectedCrop(), &s.farmEconomySystem);
                farmui::BuildFieldActionView(view_, evaluation, held, s.farmProgressionSystem.IsCleared(),
                    hud.nextAction, hud.contestSeason);
            }
            }
            if (fieldDetails_ || (!s.host.IsFollowingPlayer() && !timeAdvance.status.active && !s.farmProgressionSystem.IsCleared()))
                farmui::BuildFieldShopEntry(view_,s.farmSeedShopRenderer.IsReady() && !s.farmProgressionSystem.IsCleared(),shopKeyFocus_);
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
            const auto goal = FarmNextGoalSystem::Evaluate(
                FarmNextGoalSystem::Inspect(s.farmGrid, s.farmEconomySystem, goalContext));
            // News borrows the menu badge, never the crop-care or deadline prompt.
            const auto issues=diseaseLessons_.Inspect(s.farmGrid);
            const bool quiet=!goalContext.blocked && !timeAdvance.status.active && !held &&
                (goal.kind==FarmNextGoalKind::SelectSoil || goal.kind==FarmNextGoalKind::Grow) &&
                goal.contestDay==0 && hud.feedback==FarmHUDFeedback::None && (!tile || tile->mold.Phase()==farm::MoldPhase::Healthy);
            if (menuIndex<view_.count && progressLessons_.Next(!quiet || issues.BlocksNews(goalContext.pestsEnabled))!=farm::FarmProgressLessons::Note::None)
                view_.items[menuIndex].value="+";
            const auto recovery = FarmRecoverySystem::Inspect(s.farmGrid, s.farmEconomySystem,
                s.farmDateSystem.GetDay(), goalContext.blocked);
            const auto* last=s.farmEconomySystem.GetLastStoredHarvest();
            const bool readingHarvest=goalContext.justHarvested || (tile && tile->state==farm::FarmTileState::Tilled &&
                s.farmToolSystem.GetCurrentTool()==FarmTool::Harvest && last && last->harvestedDay==hud.day &&
                !timeAdvance.status.active && goal.contestDay==0 && goal.pestTile<0);
            const auto weight=readingHarvest && !goalContext.blocked ? LatestWeight(s) : std::nullopt;
            if (!goalContext.blocked && goal.pestTile>=0) {
                farmui::BuildPestView(view_,goal.pestTile,index==goal.pestTile,goal.kind==FarmNextGoalKind::PestWarning,
                    issues.pests,s.farmProgressionSystem.PestSpread().version!=0,
                    !diseaseLessons_.Learned().pestInspected && !diseaseLessons_.Learned().pestCured,
                    s.farmGrid.GetGeneration(),s.farmGrid.GetHealthRevision());
            } else if (!goalContext.blocked && goal.kind!=FarmNextGoalKind::Submit && issues.urgent>=0) {
                const bool selected=issues.urgent==index;
                const bool stop=selected && water.advice==FarmWaterAdvice::CloseIntake;
                const Action action=!selected ? Action::MoldFocus : stop ? Action::MoldStop : Action::None;
                const bool sick=selected && water.mold==farm::MoldPhase::Sick;
                view_.shortGoal=action==Action::None;
                view_.Add(!selected ? Label::MoldFind : stop ? (sick ? Label::MoldSick : Label::MoldWarning) :
                    (sick ? Label::MoldSickClosed : Label::MoldWait),farmui::HUDLayout::shortGoal,
                    {action,issues.urgent,0,s.farmGrid.GetGeneration(),s.farmGrid.GetHealthRevision()},action!=Action::None);
                if (stop && !diseaseLessons_.Learned().intakeClosed) {
                    view_.shortGoalDetail=true; view_.Add(Label::MoldCause,farmui::HUDLayout::shortGoalDetail);
                }
            } else if (weight) {
                farmui::BuildHarvestWeightNotice(view_,*weight);
            } else if (recovery.CanClaim() || recovery.status == FarmRecoverySystem::Status::ClaimedToday) {
                farmui::BuildRecoveryPrompt(view_, recovery.status);
            } else if (timeAdvance.held) {
                farmui::BuildTimeAdvanceStatus(view_, timeAdvance);
            } else if (!goalContext.blocked && goal.contestDay==0 && !timeAdvance.status.active &&
                       issues.waiting==index && index>=0) {
                view_.shortGoal=true;
                view_.Add(water.HasExcessMoisture() ? Label::MoldStillWet : Label::MoldDraining,farmui::HUDLayout::shortGoal);
            } else if (!goalContext.blocked && goal.contestDay==0 && !timeAdvance.status.active &&
                       diseaseLessons_.ShowRecovery(s.farmGrid,index)) {
                view_.shortGoal=true;
                view_.Add(Label::MoldRecoveredBed,farmui::HUDLayout::shortGoal);
            } else if (farm::FieldWheelNotice::Clock::now()<gapNoticeEnd_) {
                view_.Add(Label::GapDone,{382,24,820,48});
            } else if (sowing_.GrowingFirstCrop(s.farmGrid) && hud.day==1 && !goalContext.blocked &&
                       !s.host.IsFollowingPlayer() && !timeAdvance.status.active && goal.contestDay==0 &&
                       (goal.kind==FarmNextGoalKind::Till || goal.kind==FarmNextGoalKind::SelectSoil ||
                        goal.kind==FarmNextGoalKind::BuySeed || goal.kind==FarmNextGoalKind::Plant)) {
                const int bed=sowing_.FirstBed(s.farmGrid);
                const auto hint=farm::home::SeedForBed(s.farmGrid,bed,s.farmGrid.GetGeneration(),
                    s.farmToolActionSystem,s.farmEconomySystem,farm::CropType::Carrot);
                if (bed<0 && goal.kind!=FarmNextGoalKind::Plant && goal.kind!=FarmNextGoalKind::BuySeed) {
                    view_.shortGoal=true;
                    view_.Add(Label::FirstCropTill,farmui::HUDLayout::shortGoal);
                } else {
                    const auto next=hint.step==farm::home::Step::Sow ? FarmNextGoalKind::Plant :
                        hint.step==farm::home::Step::BuySeed ? FarmNextGoalKind::BuySeed : goal.kind;
                    farmui::BuildFarmNextGoalView(view_,{next},farmui::HUDLayout::shortGoal.Contains(pointer_),
                        false,{},true,goalContext.canOpenStore,sowing_.NeedsShopIntroduction());
                }
            } else if (hud.day==1 && goal.contestDay==0 && !goalContext.blocked && !held &&
                       !timeAdvance.status.active && !s.host.IsFollowingPlayer() && BuildFirstWaterGoal(s)) {
                // The tracked bed already has its meter; ordinary hover is still available on other tiles.
            } else if (goal.contestDay==0 && !goalContext.blocked && canalLearning_.FirstPlant(s.farmGrid)<0 &&
                       canalLearning_.HasCurrentReceipt(s.farmGrid) &&
                       farm::FieldWheelNotice::Clock::now()<waterReceiptEnd_) {
                view_.shortGoal=true;
                view_.Add(Label::PracticalWaterReceived,farmui::HUDLayout::shortGoal);
            } else if (UsesWaterRouteHint() && !goalContext.blocked && !held && !timeAdvance.status.active &&
                       goal.contestDay==0 && hud.feedback==FarmHUDFeedback::None && !s.host.IsFollowingPlayer() &&
                       (quiet || goal.kind==FarmNextGoalKind::Till)) {
                view_.shortGoal=true;
                view_.Add(farmui::WaterRoutePrompt(waterRouteHintSeconds_),farmui::HUDLayout::shortGoal);
                if (farmui::WaterRouteNeedsOutline(waterRouteHintSeconds_))
                    view_.Outline(Action::TerrainField);
            } else if (s.farmGrid.HasPondBank() && hud.day==1 && s.farmIrrigationSystem.GetSuppliedCanalCount()==0) {
                view_.Add(Label::PondCut,farmui::HUDLayout::shortGoal);
            } else {
                const auto review = hud.contestSeason && goal.contestDay==0 && goal.kind!=FarmNextGoalKind::StoredHarvest ?
                    FarmContestComparisonSystem::ReviewOnField(hud.day,s.farmToolSystem.GetCurrentTool(),
                        hud.selectedSeedCrop,s.farmEconomySystem.GetContestResults()) : FarmContestComparisonSystem::FieldReview{};
                if (review.focus==FarmQualityFocus::Terrain && !goalContext.blocked && !s.host.IsFollowingPlayer() &&
                    !timeAdvance.status.active && BuildSeedHeightHint(s,review.crop)) {
                    AppendFocusBedMeter(s);
                    return;
                }
                const bool reviewWater=review.focus==FarmQualityFocus::Water;
                const auto bed = (!held || reviewWater) && !goalContext.blocked && !s.host.IsFollowingPlayer() &&
                    !timeAdvance.status.active ? BuildBedWaterHints(s,reviewWater) : std::nullopt;
                if (bed==Label::FieldReviewWater || bed==Label::FieldReviewWait) {
                    view_.shortGoal=true;
                    view_.Add(*bed,farmui::HUDLayout::shortGoal);
                } else farmui::BuildFarmNextGoalView(view_, goal, farmui::HUDLayout::shortGoal.Contains(pointer_),
                    mainGameOnly_ && hud.day == 1 && s.farmEconomySystem.GetLifetimeSales() == 0, bed,
                    sowing_.NeedsBagHint(hud.selectedSeedCrop),goalContext.canOpenStore && !goalContext.blocked,sowing_.NeedsShopIntroduction());
            }
            if (!goalContext.blocked && !s.host.IsFollowingPlayer() && !timeAdvance.status.active)
                AppendFocusBedMeter(s);
        }
        return;
    }
    if (page_ == kHarvestDisplayPage && pending_ == Action::None) {
        farmui::BuildHarvestDisplayView(view_, harvestDisplay_.Observe(s.farmEconomySystem, s.farmDateSystem.GetDay()),
            !s.farmProgressionSystem.IsCleared() && !s.farmIrrigationPreviewSystem.IsActive() && !s.host.IsTimelineScrubbing());
        if (focusedItem_ >= 0 && focusedItem_ < static_cast<int>(view_.count)) view_.items[focusedItem_].focused = true;
        return;
    }
    const bool showOutcomeLink = outcome.season.finalized && s.farmProgressionSystem.IsContestSeason() && pending_ == Action::None;
    farmui::BuildMenuShell(view_, page_, menuDetails_, pending_ != Action::None || saleReview_.Confirming(), showOutcomeLink, status_);
    if (page_ == kHarvestInventoryPage && pending_ == Action::None) {
        if (!harvestDetails_) { BuildSaleOverview(s); return; }
        for (std::size_t i=0;i<view_.count;++i)
            if (view_.items[i].request.action==Action::MenuDetails) view_.items[i].label=Label::TradeBack;
    }
    if (pending_ != Action::None) {
        if (pending_ == Action::ExpandFarm) {
            const auto current = FarmDevelopmentSystem::Inspect(s.farmGrid, s.farmEconomySystem,
                s.farmProgressionSystem.IsCleared() || s.farmIrrigationPreviewSystem.IsActive() || s.host.IsTimelineScrubbing());
            farmui::BuildDevelopmentConfirmation(view_, pendingExpansion_,
                current.canExpand && current.quote == pendingExpansion_.quote);
            if (focusedItem_ >= 0 && focusedItem_ < static_cast<int>(view_.count)) view_.items[focusedItem_].focused = true;
            return;
        }
        if (pending_==Action::SubmitContest) {
            farmui::BuildContestSubmissionConfirm(view_,FarmContestSubmissionSystem::MatchReservation(
                s.farmEconomySystem,pendingSubmission_.argument,pendingSubmission_.inventoryGeneration));
        } else {
            view_.Add(pending_ == Action::ChangePlayMode ? Label::ModeConfirm :
                pending_ == Action::ReturnTitle ? Label::ReturnTitleConfirm : Label::ConfirmDestructive, {256, 250, 760, 54});
            view_.Add(pending_ == Action::ChangePlayMode ? Label::ModeAccept :
                pending_ == Action::ReturnTitle ? Label::ReturnTitle : Label::Accept, {256, 342, 360, 56}, {Action::Accept});
            view_.Add(Label::Cancel, {648, 342, 360, 56}, {Action::Cancel});
        }
        if (focusedItem_ >= 0 && focusedItem_ < static_cast<int>(view_.count)) view_.items[focusedItem_].focused = true;
        return;
    }
    if (!menuDetails_ && page_ >= 0 && page_ < farmui::kMenuPageCount) {
        BuildMenuOverview(s);
        return;
    }
    int row = 0;
    const auto button = [&](Label label, Action action, int argument = 0, bool enabled = true, bool selected = false) {
        const int i = row++;
        view_.Add(label, {170.0f + (i % 2) * 476, 130.0f + (i / 2) * 57, 450, 48}, {action, argument}, enabled, selected);
    };
    const auto hud = s.host.BuildFarmHUDViewData();
    const bool unlocked = !s.farmProgressionSystem.IsCleared() && !s.farmIrrigationPreviewSystem.IsActive();
    const auto* tile = s.farmGrid.GetSelectedTile();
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
        view_.Value(Label::Inventory, 528, Numbers("%d / %d / %dG", hud.seedCount, s.farmEconomySystem.GetCropCount(crop), s.farmEconomySystem.PreviewSale(crop).earnedMoney));
        view_.Add(Label::HarvestDisplay, {176,574,450,42}, {Action::HarvestDisplay});
        view_.Add(Label::StageGuide, {646,574,450,42}, {Action::StageGuide});
    } else if (page_ == 1) {
        button(Label::Raise, Action::Raise, 0, unlocked && tile && tile->heightLevel < s.farmToolActionSystem.MaximumAllowedHeight());
        button(Label::Lower, Action::Lower, 0, unlocked && tile && tile->heightLevel > FarmToolActionSystem::kMinimumHeightLevel);
        button(Label::Canal, Action::Canal, 0, unlocked && s.farmToolActionSystem.CanToggleCanal(s.farmGrid, hud.selectedTileIndex));
        button(Label::Source, Action::Source, 0, unlocked && s.farmToolActionSystem.CanToggleWaterSource(s.farmGrid, hud.selectedTileIndex));
        button(Label::Path, Action::Path, 0, unlocked && tile);
        button(Label::RemovePath, Action::RemovePath, 0, unlocked && tile);
        button(Label::Undo, Action::Undo, 0, unlocked && s.farmToolActionSystem.GetHistory().CanUndo());
        button(Label::Redo, Action::Redo, 0, unlocked && s.farmToolActionSystem.GetHistory().CanRedo());
        button(Label::Confirm, Action::Confirm, 0, s.farmIrrigationPreviewSystem.CanConfirm(s.farmGrid));
        button(Label::Cancel, Action::Cancel, 0, s.farmIrrigationPreviewSystem.IsActive());
        button(Label::Overview, Action::TerrainField, 0, !s.farmProgressionSystem.IsCleared());
        button(Label::Development, Action::Development);
        view_.Value(Label::Tile, 478, Numbers("%d / H%d / %d / %d", hud.selectedTileIndex, hud.selectedTileHeight, hud.selectedTileMoisturePercent, hud.selectedTileGrowthPercent));
        view_.Value(Label::WaterStats, 524, Numbers("%d / %d", s.farmIrrigationSystem.GetSuppliedCanalCount(), s.farmIrrigationSystem.GetIrrigationRangeTileCount()));
        view_.Metric(Label::StageHeight, {176,574,450,38}, 240, "H" + std::to_string(s.farmToolActionSystem.MaximumAllowedHeight()));
        view_.Add(Label::StageGuide, {646,574,450,38}, {Action::StageGuide});
    } else if (page_ == 2) {
        const auto& docs = s.farmDocumentSystem.GetDocuments();
        documentIndex_ = std::clamp(documentIndex_, 0, (std::max)(0, static_cast<int>(docs.size()) - 1));
        button(Label::Save, Action::Save, 0, !s.farmIrrigationPreviewSystem.IsActive() && s.farmDocumentSystem.FileExists());
        button(Label::SaveCopy, Action::SaveCopy, 0, !s.farmIrrigationPreviewSystem.IsActive());
        button(Label::Previous, Action::Previous, 0, documentIndex_ > 0);
        button(Label::Next, Action::Next, 0, documentIndex_ + 1 < static_cast<int>(docs.size()));
        button(Label::Load, Action::Load, 0, !docs.empty());
        button(Label::Restart, Action::Restart);
        button(Label::LayoutLibrary, Action::LayoutLibrary, 0, !s.farmIrrigationPreviewSystem.IsActive());
        view_.Value(Label::Record, 382, Numbers("%d / %zu", docs.empty() ? 0 : documentIndex_ + 1, docs.size()));
        view_.recordNames = {s.farmDocumentSystem.GetDisplayName(), docs.empty() ? "記録なし" : docs[documentIndex_].displayName};
        view_.Add(docs.empty() ? Label::NoSaves : (s.farmDocumentSystem.IsDirty() ? Label::Dirty : Label::Clean), {176, 554, 900, 40});
    } else if (page_ == 3) {
        const auto comparison = s.farmGrowthComparisonSystem.GetView(s.farmGrid);
        const bool running = comparison.status == FarmComparisonStatus::Running;
        button(Label::PinA, Action::PinA, 0, unlocked && tile && !running);
        button(Label::PinB, Action::PinB, 0, unlocked && tile && !running);
        button(Label::Start, Action::Start, 0, unlocked && !running && comparison.startIssue == FarmComparisonIssue::None);
        button(Label::Stop, Action::Stop, 0, comparison.status == FarmComparisonStatus::Running);
        button(Label::Clear, Action::Clear);
        button(Label::ObserveField, Action::ObserveField, 0, unlocked);
        view_.Value(Label::Compare, 330, Numbers("%d / %d / %.1f", comparison.rows[0].tileIndex, comparison.rows[1].tileIndex, comparison.elapsedSeconds));
        view_.Add(comparison.status == FarmComparisonStatus::Running ? Label::Running : Label::NotRunning, {176, 374, 500, 38});
        if (tile && farm::IsPlantableCrop(tile->crop)) {
            const auto quality = s.farmToolActionSystem.EvaluateHarvestQuality(*tile);
            view_.Value(Label::Quality, 418, Numbers("%.0f / %.0f / %.0f", quality.maturity * 100, quality.waterBalance * 100, quality.terrainFit * 100));
            view_.Value(Label::Score, 462, Numbers("%d / %dG", quality.score, quality.salePrice));
        } else view_.Add(Label::NoCrop, {176, 418, 850, 38});
        view_.Value(Label::Status, 506, Numbers("A %.0f/%.0f B %.0f/%.0f", comparison.rows[0].current.moisture * 100, comparison.rows[0].current.growth * 100, comparison.rows[1].current.moisture * 100, comparison.rows[1].current.growth * 100));
        if (comparison.startIssue != FarmComparisonIssue::None) view_.Add(farmui::ComparisonIssueLabel(comparison.startIssue), {176, 550, 910, 38});
        if (tile && farm::IsPlantableCrop(tile->crop)) {
            const auto quality = s.farmToolActionSystem.EvaluateHarvestQuality(*tile);
            view_.Value(Label::NutrientQuality, 590, Numbers("%.0f / 100", quality.nutrientBalance * 100));
        }
    } else if (page_ == kRecoveryPage) {
        farmui::BuildRecoveryView(view_, FarmRecoverySystem::Inspect(s.farmGrid, s.farmEconomySystem,
            s.farmDateSystem.GetDay(), s.farmProgressionSystem.IsCleared() ||
            s.farmIrrigationPreviewSystem.IsActive() || s.host.IsTimelineScrubbing()));
    } else if (page_ == kRepellentPage) {
        farmui::BuildRepellentView(view_, FarmRepellentSystem::Inspect(s.farmGrid,
            s.farmProgressionSystem.IsCleared() || s.farmIrrigationPreviewSystem.IsActive() || s.host.IsTimelineScrubbing(),
            s.farmProgressionSystem.PestsEnabled()),progressLessons_.OfferRepellentHelp());
    } else if (page_ == kCropBookPage) {
        farmui::BuildRecordBookView(view_, FarmRecordBookSystem::Inspect(s.farmEconomySystem));
    } else if (page_ == kDevelopmentPage) {
        farmui::BuildDevelopmentView(view_, FarmDevelopmentSystem::Inspect(s.farmGrid, s.farmEconomySystem,
            s.farmProgressionSystem.IsCleared() || s.farmIrrigationPreviewSystem.IsActive() || s.host.IsTimelineScrubbing()));
    } else if (page_ == kStageGuidePage) {
        farmui::BuildStageGuideView(view_, s.farmStageAccessSystem.Get(),
            FarmContestSeasonSystem::Next(hud.day,outcome.season));
    } else if (page_ == kContestPreviewPage) {
        farmui::BuildContestJudgeView(view_, FarmContestJudgeSystem::Evaluate(s.farmEconomySystem.GetContestReservation()));
    } else if (page_ == kContestEntryPage) {
        const auto desk=FarmContestSubmissionSystem::InspectDesk(s.farmEconomySystem,s.farmDateSystem.GetDay());
        farmui::BuildContestEntryView(view_, desk.entry,
            desk.entry.daysRemaining>0 ? FarmContestSubmissionStatus::NotContestDay :
                FarmContestSubmissionSystem::Evaluate(s.farmEconomySystem,s.farmDateSystem.GetDay()),
            {Action::SubmitContest,s.farmEconomySystem.GetContestReservationId(),s.farmEconomySystem.GetInventoryGeneration()},
            desk.stage,{unlocked && !s.host.IsTimelineScrubbing() ? Action::ReserveContestHarvest : Action::None,
                desk.recordId,s.farmEconomySystem.GetInventoryGeneration()});
    } else if (page_ == kContestResultsPage) {
        farmui::BuildContestResultsView(view_,s.farmEconomySystem.GetContestResults(),
            FarmContestSeasonSystem::Evaluate(s.farmDateSystem.GetDay(),s.farmEconomySystem.GetContestResults()),
            FarmContestGoalSystem::Evaluate(s.farmDateSystem.GetDay(), s.farmEconomySystem.GetContestResults(),
                s.farmProgressionSystem.StagePolicy().enabled));
    } else if (page_ == kHarvestInventoryPage) {
        const auto& economy = s.farmEconomySystem;
        farmui::HarvestInventoryViewState state;
        state.records = static_cast<int>(economy.GetHarvestRecordCount());
        state.capacity = static_cast<int>(FarmEconomySystem::kMaxHarvestRecords);
        state.unknownCount = economy.GetUnrecordedCropCount();
        state.protectedCount = economy.GetProtectedCropCount();
        state.inventoryGeneration = economy.GetInventoryGeneration();
        state.canChangeProtection = !s.farmIrrigationPreviewSystem.IsActive() && !s.host.IsTimelineScrubbing();
        state.contestReservationId = economy.GetContestReservationId();
        if (const auto* reserved = economy.GetContestReservation()) state.reservedCrop = reserved->quality.crop;
        state.pages = (std::max)(1, (state.records + state.kRows - 1) / state.kRows);
        state.page = harvestPage_ = std::clamp(harvestPage_, 0, state.pages - 1);
        for (int i = 0; i < state.kRows; ++i) {
            if (const auto* record = economy.GetHarvestRecord(state.page * state.kRows + i)) {
                const auto weight=FarmContestComparisonSystem::CompareHarvest(record,economy.GetContestResults(),
                    s.farmProgressionSystem.StagePolicy().enabled,s.farmToolActionSystem.MaximumHarvestSize(record->quality.crop),
                    hud.day,record->afterSubmission);
                state.rows[state.rowCount++] = {record->quality, record->quantity, record->id, record->saleProtected,
                    FarmContestEntrySystem::CanNominate(hud.day,*record,s.farmEconomySystem.GetContestResults()),
                    record->harvestedDay,weight && !weight->Remaining()};
            }
        }
        farmui::BuildHarvestInventoryView(view_, state);
    } else if (page_ == kQualityCurrentPage || page_ == kQualityHarvestPage) {
        const auto quality = page_ == kQualityHarvestPage ? s.farmEconomySystem.GetLastHarvestQuality()
            : tile ? s.farmToolActionSystem.EvaluateHarvestQuality(*tile) : FarmCropQualityResult{};
        farmui::BuildQualityView(view_, quality, FarmCropQualitySystem::Analyze(quality),
            hud.selectedTileIndex, page_ == kQualityHarvestPage,
            page_ == kQualityHarvestPage ? LatestWeight(s) : std::nullopt);
    } else if (page_ == kSoilCarePage) {
        button(Label::Compost, Action::Compost, 0, unlocked && tile && FarmSoilSystem::CanCompost(*tile));
        button(Label::QualityOpen, Action::Quality);
        const auto soilCrop = tile && farm::IsPlantableCrop(tile->crop) ? tile->crop : crop;
        const auto* profile = FarmSoilSystem::Profile(soilCrop);
        const bool soil = tile && tile->feature == farm::FarmTileFeature::None;
        view_.Add(Label::SoilSelectedCrop, {176, 198, 900, 38});
        view_.Add(farmui::CropLabel(soilCrop), {176, 238, 240, 38});
        view_.Metric(Label::Selected, {716, 238, 350, 38}, 120, Numbers("#%d", hud.selectedTileIndex));
        view_.Value(Label::SoilNutrients, 286, soil ? Numbers("%.0f / 100", tile->soilNutrients * 100) : "--");
        view_.Value(Label::NutrientTarget, 332, profile ? Numbers("%.0f / 100", profile->target * 100) : "--");
        view_.Value(Label::NutrientUse, 378, profile ? Numbers("%.0f", profile->consumptionPerGrowth * 100) : "--");
        const auto quality = tile ? s.farmToolActionSystem.EvaluateHarvestQuality(*tile) : FarmCropQualityResult{};
        view_.Value(Label::NutrientQuality, 424, quality.IsValid() ? Numbers("%.0f / 100", quality.nutrientBalance * 100) : "--");
        const Label advice = !soil || tile->state == farm::FarmTileState::Empty ? Label::SoilTill
            : farm::IsPlantableCrop(tile->crop) ? Label::SoilGrowing
            : tile->soilNutrients >= 1.0f ? Label::SoilFull : Label::SoilReady;
        view_.Add(advice, {176, 484, 920, 38});
        view_.Add(Label::SoilHelp, {176, 534, 920, 38});
        farm::FarmTile preview;
        if (soil) preview = *tile;
        // Read-only species guidance is also available before preparing the soil.
        preview.state = farm::FarmTileState::Tilled;
        preview.feature = farm::FarmTileFeature::None;
        preview.crop = soilCrop;
        const auto water = s.farmGrowthSystem.Evaluate(preview, soilCrop);
        view_.Value(Label::OptimalWater, 580, Numbers("%.0f - %.0f %%",
            water.goodMoistureMinimum * 100, water.goodMoistureMaximum * 100));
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
    ui_.PrepareNames(view_);
    if (focusedItem_ >= 0 && focusedItem_ < static_cast<int>(view_.count)) view_.items[focusedItem_].focused = true;
}

bool FarmRuntimeController::DeferScreenTransition(const FarmRuntimeContext& s, const farmui::Request& request) {
    if (pendingScreenTransition_.action != Action::None) return true;
    scene::RipplePoint origin{};
    if (pointerTriggered_ && std::isfinite(pointer_.x) && std::isfinite(pointer_.y) &&
        pointer_.x >= 0 && pointer_.x <= WinApp::kClientWidth && pointer_.y >= 0 && pointer_.y <= WinApp::kClientHeight)
        origin = {pointer_.x / static_cast<float>(WinApp::kClientWidth), pointer_.y / static_cast<float>(WinApp::kClientHeight)};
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
    BuildView(s);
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
    if (request.action == Action::Recovery) {
        if (pending_ != Action::None || flow_.BlocksSimulation() || shop_.IsOpen()) return;
        open_ = true; page_ = kRecoveryPage; status_ = Label::Ready; focusedItem_ = -1; return;
    }
    if (request.action == Action::RecoveryClaim) {
        if (!open_ || page_ != kRecoveryPage || pending_ != Action::None ||
            flow_.BlocksSimulation() || shop_.IsOpen()) return;
        editor::GamePlayEditorCommand command{};
        command.type = GamePlayEditorCommandType::ClaimFarmRecovery;
        command.expectedRecoveryDay = request.argument;
        command.inventoryGeneration = request.inventoryGeneration;
        command.farmGeneration = request.farmGeneration;
        status_ = s.gamePlayEditorBridge.Execute(command) ? Label::RecoveryDone : Label::Failure;
        focusedItem_ = -1;
        return;
    }
    if (request.action == Action::Repellent) {
        if (pending_ != Action::None || flow_.BlocksSimulation() || shop_.IsOpen()) return;
        open_ = true; page_ = kRepellentPage; status_ = Label::Ready; focusedItem_ = -1; return;
    }
    if (request.action == Action::RepellentSelect || request.action == Action::RepellentPlace ||
        request.action == Action::RepellentRemove) {
        if (!open_ || page_ != kRepellentPage || pending_ != Action::None ||
            flow_.BlocksSimulation() || shop_.IsOpen()) return;
        editor::GamePlayEditorCommand command{};
        command.type = request.action == Action::RepellentSelect ? GamePlayEditorCommandType::SelectFarmTile :
            request.action == Action::RepellentPlace ? GamePlayEditorCommandType::PlaceFarmRepellent :
            GamePlayEditorCommandType::RemoveFarmRepellent;
        command.farmGeneration = request.farmGeneration;
        command.farmTileIndex = request.argument;
        const bool changed = s.gamePlayEditorBridge.Execute(command);
        if (changed && request.action==Action::RepellentPlace) progressLessons_.PlacedRepellent();
        status_ = changed ? Label::Success : Label::Failure;
        return;
    }
    if (request.action == Action::Development || request.action == Action::CropBook) {
        if (pending_ != Action::None || flow_.BlocksSimulation() || shop_.IsOpen()) return;
        open_ = true; page_ = request.action == Action::CropBook ? kCropBookPage : kDevelopmentPage;
        if (request.action==Action::Development) progressLessons_.ReadDevelopment();
        status_ = Label::Ready; focusedItem_ = -1; return;
    }
    if (request.action == Action::ExpandFarm) {
        if (!open_ || page_ != kDevelopmentPage || pending_ != Action::None) return;
        const auto offer = FarmDevelopmentSystem::Inspect(s.farmGrid, s.farmEconomySystem,
            s.farmProgressionSystem.IsCleared() || s.farmIrrigationPreviewSystem.IsActive() || s.host.IsTimelineScrubbing());
        if (!offer.canExpand || request.farmGeneration != offer.quote.farmGeneration ||
            request.inventoryGeneration != offer.quote.inventoryGeneration || request.argument != offer.height) {
            status_ = Label::DevelopmentChanged; return;
        }
        pendingExpansion_ = offer;
        pending_ = Action::ExpandFarm; focusedItem_ = -1;
        return;
    }
    using C = GamePlayEditorCommandType;
    const auto dispatch = [&](C type) {
        editor::GamePlayEditorCommand command{};
        command.type = type;
        command.farmGeneration = s.farmGrid.GetGeneration();
        command.farmTileIndex = type == C::ConfirmFarmIrrigationPreview ? s.farmIrrigationPreviewSystem.GetTileIndex() : s.farmGrid.GetSelectedIndex();
        return s.gamePlayEditorBridge.Execute(command);
    };
    bool success = false;
    switch (request.action) {
    case Action::FieldDetails: fieldDetails_=!fieldDetails_; return;
    case Action::GapSkip:
    case Action::GapDig:
        if (!ShowsLiveGap() || flow_.GetPhase()!=FarmPlayFlow::Phase::Briefing) return;
        if (request.action==Action::GapDig) {
            if (farm::FarmCanalLessonSystem::FindLiveGap(s.farmGrid)!=*entryGap_ ||
                !s.farmGrid.SetSelectedIndex(*entryGap_) || !dispatch(C::BeginFarmCanalPreview)) {
                entryGap_.reset(); return;
            }
            if (!dispatch(C::ConfirmFarmIrrigationPreview)) {
                s.farmIrrigationPreviewSystem.Cancel(); gapMissed_=true; return;
            }
            gapNoticeEnd_=farm::FieldWheelNotice::Clock::now()+std::chrono::seconds(5);
        }
        entryGap_.reset(); flow_.Continue(); FrameFarm(s); focusedItem_=-1; return;
    case Action::ExhibitionOpen:
        exhibition_.Open(); focusedItem_ = -1; return;
    case Action::ContestReveal: case Action::ContestTab: case Action::ContestSizeTarget:
    case Action::ContestExplanation: case Action::ContestDetailClose:
        ApplyContestDetailRequest(request); return;
    case Action::ContestOutcomeReveal: contestOutcome_.Reveal(); focusedItem_ = -1; return;
    case Action::ContestMissedContinue:
        if (contestOutcome_.AcknowledgeMissed(request.argument)) focusedItem_ = -1;
        return;
    case Action::ContestOutcome:
        if (contestOutcome_.GetFrame().season.finalized) { open_ = true; page_ = kContestOutcomePage; focusedItem_ = -1; }
        return;
    case Action::SeasonRetry:
        if (!s.farmProgressionSystem.IsContestSeason() || !contestOutcome_.GetFrame().season.finalized) return;
        pending_ = Action::SeasonRetry; page_ = kContestOutcomePage; open_ = true;
        seasonRetryFailed_ = false; focusedItem_ = -1; return;
    case Action::ContestDetail:
        if (pending_ == Action::None && ((open_ && (page_ == kContestResultsPage || page_ == kContestOutcomePage)) || flow_.GetPhase() == FarmPlayFlow::Phase::Result))
            OpenContestDetail(s, request.argument, true);
        return;
    case Action::ShopSelect:
    case Action::ShopProduct:
        shop_.Select(request.argument); return;
    case Action::ShopQuantity:
        shop_.ChangeQuantity(request.argument); return;
    case Action::ShopReview:
        shop_.BeginConfirmation(s.farmEconomySystem); return;
    case Action::ShopCancel:
        shop_.CancelConfirmation(); return;
    case Action::ShopClose:
        if (!shop_.IsOpen()) return;
        if (allowTransition && DeferScreenTransition(s, request)) return;
        shop_.Close();
        if (homeHint_.step==farm::home::Step::BuySeed || homeHint_.step==farm::home::Step::Sow)
            GuideSeedForBed(s,homeHint_.tile,homeHint_.generation);
        return;
    case Action::ShopConfirm: {
        if (s.farmProgressionSystem.IsCleared() || s.farmIrrigationPreviewSystem.IsActive()) { shop_.Close(); return; }
        const auto result = shop_.Confirm(s.farmEconomySystem);
        if (result.Succeeded()) {
            if (shop_.Selection() != shop_.kFungicideProduct) {
                sowing_.Bought(result);
                s.farmCropSelectionSystem.SetSelectedCrop(result.crop);
                s.farmFeedbackSystem.ShowSeedPurchased(result.crop, result.purchasedCount, result.spentMoney);
                if (homeHint_.step==farm::home::Step::BuySeed || homeHint_.step==farm::home::Step::Sow)
                    GuideSeedForBed(s,homeHint_.tile,homeHint_.generation);
            }
            s.farmDocumentSystem.MarkDirty();
        }
        return;
    }
    case Action::ApplyFungicide:
        if (open_ || shop_.IsOpen() || terrain_ || observation_ || pending_ != Action::None ||
            s.farmProgressionSystem.IsCleared() || s.host.IsTimelineScrubbing() || flow_.BlocksSimulation() ||
            s.farmIrrigationPreviewSystem.IsActive() || s.farmCropSelectionSystem.IsOpen() ||
            s.farmGrid.GetSelectedIndex() != request.argument ||
            !diseaseLessons_.Current(s.farmGrid,request.farmGeneration,request.healthRevision)) return;
        if (FarmFungicideSystem::Apply(s.farmGrid,request.argument,s.farmEconomySystem)) {
            diseaseLessons_.AppliedPrevention(s.farmGrid);
            s.farmToolActionSystem.ClearHistory();
            s.farmDocumentSystem.MarkDirty();
            if (s.farmEconomySystem.GetFungicideCount()==0) fungicideTargetGeneration_=0;
        }
        return;
    case Action::OpenSeedShop:
        if (shop_.IsOpen() || observation_ || terrain_ || pending_ != Action::None || flow_.BlocksSimulation() ||
            s.farmProgressionSystem.IsCleared() || s.farmIrrigationPreviewSystem.IsActive() ||
            s.farmCropSelectionSystem.IsOpen()) return;
        if (!s.farmSeedShopRenderer.IsReady()) { status_ = Label::Failure; return; }
        if (allowTransition && DeferScreenTransition(s, request)) return;
        shop_.Open(homeHint_.step==farm::home::Step::BuySeed ? homeHint_.crop : s.farmCropSelectionSystem.GetSelectedCrop());
        open_ = false; focusedItem_ = -1;
        return;
    case Action::ContestDayReview:
    case Action::ContestDayPrepare:
    case Action::ContestDayResume: {
        editor::GamePlayEditorCommand command{};
        command.type = C::AcknowledgeContestDay;
        command.farmGeneration = s.farmGrid.GetGeneration();
        command.contestDay = request.argument;
        if (!s.gamePlayEditorBridge.Execute(command)) return;
        dueContestDay_ = s.farmContestDaySystem.PendingDay();
        if (terrain_) LeaveTerrain(s);
        observation_ = false; pickingSlot_ = -1;
        s.farmCropSelectionSystem.Cancel();
        pending_ = Action::None;
        paused_ = request.action != Action::ContestDayResume;
        if (!paused_) s.farmTimeAdvance.Reset();
        open_ = request.action == Action::ContestDayReview;
        if (open_) page_ = kContestEntryPage;
        status_ = paused_ ? Label::Paused : Label::Ready;
        focusedItem_ = -1;
        return;
    }
    case Action::TerrainField:
        if (!flow_.BlocksSimulation() && !s.farmProgressionSystem.IsCleared()) EnterTerrain(s);
        return;
    case Action::TerrainExit: LeaveTerrain(s); return;
    case Action::MoldFocus:
    case Action::MoldStop: {
        if (open_ || shop_.IsOpen() || observation_ || terrain_ || pending_!=Action::None ||
            flow_.BlocksSimulation() || HasBlockingContestNotice() || s.farmProgressionSystem.IsCleared() ||
            s.host.IsTimelineScrubbing() || s.farmIrrigationPreviewSystem.IsActive() || s.farmCropSelectionSystem.IsOpen() ||
            !diseaseLessons_.Current(s.farmGrid,request.farmGeneration,request.healthRevision) ||
            diseaseLessons_.Inspect(s.farmGrid).urgent!=request.argument || request.argument<0) return;
        if (request.action==Action::MoldFocus) {
            if (s.farmGrid.SetSelectedIndex(request.argument)) FrameFarm(s);
        } else if (s.farmGrid.GetSelectedIndex()==request.argument) {
            const auto* t=s.farmGrid.GetTile(request.argument);
            if (!t || FarmGrowthSystem::AnalyzeWater(t,s.farmGrowthSystem.Evaluate(*t),
                s.farmIrrigationSystem.GetWaterStatus(s.farmGrid,request.argument)).advice!=FarmWaterAdvice::CloseIntake) return;
            editor::GamePlayEditorCommand command{};
            command.type=editor::GamePlayEditorCommandType::SetFarmIrrigation;
            command.farmGeneration=request.farmGeneration; command.farmTileIndex=request.argument; command.irrigationEnabled=false;
            (void)s.gamePlayEditorBridge.Execute(command);
        }
        return;
    }
    case Action::PestFocus:
    case Action::PestCure: {
        if (open_ || observation_ || terrain_ || flow_.BlocksSimulation() || HasBlockingContestNotice() ||
            !s.farmProgressionSystem.PestsEnabled() || s.farmProgressionSystem.IsCleared() ||
            s.host.IsTimelineScrubbing() || s.farmIrrigationPreviewSystem.IsActive() ||
            s.farmCropSelectionSystem.IsOpen()) return;
        const auto* tile = s.farmGrid.GetTile(request.argument);
        if (!tile || !tile->pests.warningDay || !diseaseLessons_.Current(s.farmGrid,request.farmGeneration,request.healthRevision)) return;
        if (request.action == Action::PestFocus) {
            if (s.farmGrid.SetSelectedIndex(request.argument)) { diseaseLessons_.InspectedPest(s.farmGrid); FrameFarm(s); }
        } else if (request.argument == s.farmGrid.GetSelectedIndex() &&
            FarmPestSystem::Cure(s.farmGrid, request.argument, tile->pests.warningDay)) {
            diseaseLessons_.Cured(s.farmGrid);
            s.farmToolActionSystem.ClearHistory();
            s.farmDocumentSystem.MarkDirty();
            if (s.pestVisual) (void)s.pestVisual->OnCured(s.farmGrid,request.argument,s.farmVisualSystem);
            title::TitleAudioSettingsSystem settings;
            settings.Initialize();
            pestAudio_.PlayCured(settings.GetContestVolume());
        }
        return;
    }
    case Action::ApplyTool: {
        if (open_ || observation_ || terrain_ || flow_.BlocksSimulation() ||
            s.farmProgressionSystem.IsCleared() || s.farmIrrigationPreviewSystem.IsActive() ||
            s.farmCropSelectionSystem.IsOpen()) return;
        // Revalidate on execution; the displayed evaluation is not mutation authority.
        const auto result = s.farmToolActionSystem.ApplyToolDetailed(s.farmGrid,
            s.farmToolSystem.GetCurrentTool(), s.farmCropSelectionSystem.GetSelectedCrop(), s.farmEconomySystem, s.farmDateSystem.GetDay());
        ObserveCropWork(s.farmGrid,s.farmIrrigationSystem,result);
        if (result.Succeeded()) s.farmDocumentSystem.MarkDirty();
        s.host.RouteFarmToolFeedback(result);
        status_ = result.Succeeded() ? Label::Success : Label::Failure;
        return;
    }
    case Action::HoePracticeStart:
        if (lesson_ || s.host.IsTimelineScrubbing() ||
            !(OffersCanalLesson(s) || (open_ && flow_.GetPhase()==FarmPlayFlow::Phase::Playing))) return;
        practiceReturnPose_=s.host.ReadCameraPose(); practiceReturnFollow_=s.host.IsFollowingPlayer();
        if (!lesson_.emplace().Begin(true) || !FrameFarm(s,false,false,&lesson_->Board())) { lesson_.reset(); return; }
        ui_.PreparePracticeFilm();
        focusedItem_=-1; hotbarSlot_=-1; shopKeyFocus_=false;
        return;
    case Action::LessonStart:
        if (!OffersCanalLesson(s) || !FrameFarm(s,false,true)) return;
        if (!lesson_.emplace().Begin()) { lesson_.reset(); return; }
        entryGap_.reset(); focusedItem_=-1;
        return;
    case Action::FlowContinue:
        if (flow_.GetPhase() == FarmPlayFlow::Phase::Briefing) {
            if (OffersFirstCrop(s)) sowing_.BeginFirstCrop(s.farmGrid);
            if (s.farmProgressionSystem.IsFreeFarming() && s.farmDateSystem.GetDay()==1 &&
                !s.farmDocumentSystem.HasError() && !s.farmIrrigationPreviewSystem.IsActive()) {
                const int gap=farm::FarmCanalLessonSystem::FindLiveGap(s.farmGrid);
                if (gap>=0 && FrameFarm(s,false,true) && s.farmGrid.SetSelectedIndex(gap)) {
                    entryGap_=gap; gapMissed_=false; focusedItem_=-1; return;
                }
            }
            BeginFarmStart(s);
        }
        else flow_.Continue();
        open_ = false; observation_ = false; pickingSlot_ = -1; focusedItem_ = -1;
        return;
    case Action::FlowRecords: open_ = true; page_ = 2; menuDetails_ = false; focusedItem_ = -1; return;
    case Action::SoilCare: open_ = true; page_ = kSoilCarePage; focusedItem_ = -1; status_ = Label::SoilCare; return;
    case Action::Quality:
        if (request.argument < 0 || request.argument > 1) return;
        open_ = true; page_ = request.argument == 1 ? kQualityHarvestPage : kQualityCurrentPage;
        focusedItem_ = -1; status_ = Label::Paused; return;
    case Action::Menu:
        open_ = true; menuDetails_ = false;
        if (observation_) page_ = 3; else if (terrain_) page_ = 1;
        else if (page_ >= farmui::kMenuPageCount) page_ = 0;
        focusedItem_ = -1; s.farmCropSelectionSystem.Cancel(); return;
    case Action::MenuDetails:
        if (!open_ || pending_ != Action::None) return;
        if (page_ == kHarvestInventoryPage && harvestDetails_) {
            harvestDetails_=false; focusedItem_=-1; status_=Label::Ready; return;
        }
        if (page_ >= farmui::kMenuPageCount) { page_ = 0; menuDetails_ = false; }
        else menuDetails_ = !menuDetails_;
        focusedItem_ = -1; status_ = Label::Ready; return;
    case Action::AudioSettings:
        if (!open_ || pending_ != Action::None || page_ != farmui::kMenuSettingsPage) return;
        if (!menuAudio_.GetFrame().saveFailed) menuAudio_.Initialize();
        { title::AudioSettingsInput toggle; toggle.toggle = true; (void)menuAudio_.Update(toggle); }
        focusedItem_ = -1; return;
    case Action::ObserveField: EnterObservation(s); return;
    case Action::ObserveExit:
        observation_ = false; pickingSlot_ = -1; paused_ = pauseBeforeObservation_;
        if (!s.host.IsFollowingPlayer()) FrameFarm(s);
        return;
    case Action::PickSlot:
        if (request.argument == -1) { pickingSlot_ = -1; return; }
        if (request.argument < 0 || request.argument > 1 || s.farmGrowthComparisonSystem.GetView(s.farmGrid).status == FarmComparisonStatus::Running) return;
        EnterObservation(s); pickingSlot_ = request.argument; paused_ = true; return;
    case Action::JumpSlot: {
        if (request.argument < 0 || request.argument > 1) return;
        const auto comparison = s.farmGrowthComparisonSystem.GetView(s.farmGrid);
        const int index = comparison.rows[request.argument].tileIndex;
        if (comparison.status != FarmComparisonStatus::Invalidated && s.farmGrid.GetTile(index)) {
            s.farmGrid.SetSelectedIndex(index); pickingSlot_ = -1;
        }
        return;
    }
    case Action::Close:
        if (open_ && page_ == kHarvestDisplayPage && pending_ == Action::None &&
            allowTransition && DeferScreenTransition(s, request)) return;
        saleReview_.Cancel(); open_ = false; pending_ = Action::None; pendingExpansion_ = {}; return;
    case Action::StageGuide:
        if (pending_ != Action::None) return;
        open_ = true; page_ = kStageGuidePage; focusedItem_ = -1; return;
    case Action::Tab:
        if (open_ && page_ == kHarvestDisplayPage && allowTransition && DeferScreenTransition(s, request)) return;
        saleReview_.Cancel();
        page_ = std::clamp(request.argument, 0, farmui::kMenuPageCount - 1);
        menuDetails_ = false; focusedItem_ = -1; status_ = Label::Ready;
        if (terrain_ && page_ != 1) LeaveTerrain(s);
        if (page_ < 3 && observation_) {
            observation_ = false; pickingSlot_ = -1; paused_ = pauseBeforeObservation_;
            if (!s.host.IsFollowingPlayer()) FrameFarm(s);
        }
        return;
    case Action::Cancel:
        if (pending_ != Action::None) {
            pending_ = Action::None; pendingExpansion_ = {}; focusedItem_ = -1;
            if (page_ == kContestOutcomePage && flow_.GetPhase() == FarmPlayFlow::Phase::Result) open_ = false;
            return;
        }
        s.farmIrrigationPreviewSystem.Cancel(); brush_ = 0; success = true; break;
    case Action::Load:
    {
        const auto& docs = s.farmDocumentSystem.GetDocuments();
        std::vector<std::string> names;
        for (const auto& doc : docs) names.push_back(doc.displayName + "  /  " + doc.savedAt);
        const auto result = farmui::ShowRecordDialog(s.window->GetHwnd(),
            farmui::RecordDialogMode::ProgressPicker, names);
        if (result.action != farmui::RecordDialogAction::Load || result.selected < 0 || result.selected >= static_cast<int>(docs.size())) return;
        documentIndex_ = result.selected;
        pendingDocumentId_ = docs[documentIndex_].id;
        pending_ = Action::Load; return;
    }
    case Action::Restart:
        if (s.farmProgressionSystem.IsContestSeason() && contestOutcome_.GetFrame().season.finalized) {
            Execute(s, {Action::SeasonRetry}); return;
        }
        pending_ = request.action; open_ = true; return;
    case Action::ReturnTitle:
    case Action::Exit:
        pending_ = request.action; open_ = true; return;
    case Action::ChangePlayMode:
        if (!FarmProgressionSystem::ValidMode(static_cast<FarmProgressionMode>(request.argument))) return;
        pendingPlayMode_=request.argument; pending_=request.action; open_=true; return;
    case Action::LayoutLibrary: s.host.RequestFarmLayoutLibrary(); return;
    case Action::Accept: {
        const Action action = pending_; pending_ = Action::None;
        if (action == Action::None) return;
        if (action == Action::ExpandFarm) {
            editor::GamePlayEditorCommand command{};
            command.type = GamePlayEditorCommandType::ExpandFarm;
            const auto& quote = pendingExpansion_.quote;
            command.farmGeneration = quote.farmGeneration;
            command.inventoryGeneration = quote.inventoryGeneration;
            command.expectedFarmHeight = quote.height;
            command.expectedDevelopmentMoney = quote.money;
            command.expectedDevelopmentCost = quote.cost;
            const bool expanded = s.gamePlayEditorBridge.Execute(command);
            pendingExpansion_ = {}; focusedItem_ = -1;
            status_ = expanded ? Label::DevelopmentDone : Label::DevelopmentChanged;
            if (expanded) {
                sowing_.AfterExpansion(s.farmGrid.GetGeneration());
                diseaseLessons_.Expanded(s.farmGrid);
                progressLessons_.Expanded(farm::FarmProgressLessons::Inspect(s.farmGrid,s.farmEconomySystem,s.farmDateSystem.GetDay()));
                FrameFarm(s);
            }
            return;
        }
        if (action == Action::SeasonRetry) {
            if (!s.host.RetryCompletedSeason()) {
                seasonRetryFailed_ = true; pending_ = Action::SeasonRetry; focusedItem_ = -1; return;
            }
            contestPresentation_.Close(); contestOutcome_.Reset(); shop_.Close();
            s.farmGrowthComparisonSystem.Reset(); s.host.InitializeTimeline();
            flow_.Reset(); open_ = false; paused_ = false; observation_ = false; terrain_ = false;
            pickingSlot_ = -1; brush_ = 0; page_ = 0; focusedItem_ = -1;
            seasonRetryFailed_ = false; status_ = Label::Success;
            return;
        }
        if (action == Action::ReturnTitle) {
            flow_.RequestTitle();
            arrivalAudio_.Update({},false,true);
            return;
        }
        if (action == Action::ChangePlayMode) {
            editor::GamePlayEditorCommand command{};
            command.type=C::SetFarmProgressionMode; command.farmGeneration=s.farmGrid.GetGeneration();
            command.progressionMode=static_cast<FarmProgressionMode>(pendingPlayMode_);
            success=s.gamePlayEditorBridge.Execute(command);
            if (success) {
                flow_.Reset(); contestOutcome_.Reset(); open_=false; observation_=false; terrain_=false; pickingSlot_=-1; paused_=false;
                focusedItem_=-1; s.farmCropSelectionSystem.Cancel();
            }
            status_=success ? Label::Success : Label::Failure;
            return;
        }
        if (action == Action::SubmitContest) {
            editor::GamePlayEditorCommand command{};
            command.type=C::SubmitContestHarvest; command.farmGeneration=s.farmGrid.GetGeneration();
            command.harvestRecordId=pendingSubmission_.argument; command.inventoryGeneration=pendingSubmission_.inventoryGeneration;
            command.contestDay=pendingContestDay_;
            success=s.gamePlayEditorBridge.Execute(command);
            status_=success ? Label::ContestSubmitted : Label::Failure;
            if(success) {
                page_=kContestResultsPage;
                for (int i=0; i<static_cast<int>(FarmContestEntrySystem::kContestDays.size()); ++i)
                    if (FarmContestEntrySystem::kContestDays[i] == pendingContestDay_) OpenContestDetail(s,i,false);
            }
            pendingSubmission_={}; pendingContestDay_=0; focusedItem_=-1;
            return;
        }
        if (action == Action::Exit) { PostQuitMessage(0); return; }
        s.farmIrrigationPreviewSystem.Cancel(); s.farmCropSelectionSystem.Cancel(); brush_ = 0;
        if (action == Action::Restart) success = s.host.ResetFarmSession();
        else {
            editor::FarmDocumentCommand command{};
            command.type = editor::FarmDocumentCommandType::Load;
            command.documentId = pendingDocumentId_;
            success = s.gamePlayEditorBridge.Execute(command);
        }
        if (success) {
            contestOutcome_.Reset(); contestPresentation_.Close();
            s.farmGrowthComparisonSystem.Reset(); s.host.InitializeTimeline();
            flow_.Reset(); open_ = false; observation_ = false; terrain_ = false; pickingSlot_ = -1; paused_ = false;
            status_ = action == Action::Restart ? Label::Success : Label::Loaded;
        }
        else status_ = Label::Failure;
        return;
    }
    case Action::HarvestDisplay:
        if (pending_ != Action::None || s.farmIrrigationPreviewSystem.IsActive() || s.host.IsTimelineScrubbing() || !s.farmSeedShopRenderer.IsReady()) return;
        if (open_ && page_ == kHarvestDisplayPage) return;
        if (allowTransition && DeferScreenTransition(s, request)) return;
        open_ = true; page_ = kHarvestDisplayPage; harvestDisplay_.Reset(); focusedItem_ = -1; return;
    case Action::HarvestDisplaySelect:
        if (open_ && page_ == kHarvestDisplayPage && pending_ == Action::None)
            static_cast<void>(harvestDisplay_.Select(s.farmEconomySystem, request.argument, request.inventoryGeneration));
        return;
    case Action::HarvestDisplayPage:
        if (open_ && page_ == kHarvestDisplayPage && pending_ == Action::None) {
            harvestDisplay_.MovePage(s.farmEconomySystem, request.argument); focusedItem_ = -1;
        }
        return;
    case Action::HarvestInventory:
        if (open_ && page_ == kHarvestDisplayPage && allowTransition && DeferScreenTransition(s, request)) return;
        saleReview_.Reset(); harvestDetails_=false;
        open_ = true; page_ = kHarvestInventoryPage; harvestPage_ = 0; focusedItem_ = -1; status_=Label::Ready; return;
    case Action::ContestPreview:
        if (!open_) {
            if (request.argument!=1 || !view_.shortGoal || flow_.BlocksSimulation() || terrain_ || observation_ ||
                pending_!=Action::None || HasBlockingContestNotice() || !s.farmProgressionSystem.IsContestSeason()) return;
            open_=true; page_=kContestEntryPage; focusedItem_=-1; status_=Label::Ready; return;
        }
        if (page_ == kStageGuidePage) {
            if (request.argument!=1 || !FarmContestSeasonSystem::Next(s.farmDateSystem.GetDay(),contestOutcome_.GetFrame().season).day) return;
        } else if (page_ != kHarvestDisplayPage && page_ != kHarvestInventoryPage && page_ != kContestPreviewPage && page_ != kContestEntryPage && page_ != kContestResultsPage) return;
        if (request.argument != 0 && request.argument != 1) return;
        if (page_ == kHarvestDisplayPage && allowTransition && DeferScreenTransition(s, request)) return;
        page_ = request.argument == 1 ? kContestEntryPage : kContestPreviewPage; focusedItem_ = -1; return;
    case Action::ContestResults:
        if(!open_ || (page_!=kContestEntryPage && (page_!=kStageGuidePage || !s.farmProgressionSystem.IsContestSeason()) && (page_!=kHarvestInventoryPage || harvestDetails_))) return;
        page_=kContestResultsPage; focusedItem_=-1; return;
    case Action::SubmitContest:
        if(!open_ || page_!=kContestEntryPage || pending_!=Action::None ||
            FarmContestSubmissionSystem::Evaluate(s.farmEconomySystem,s.farmDateSystem.GetDay())!=FarmContestSubmissionStatus::Ready) return;
        pending_=Action::SubmitContest; pendingSubmission_=request; pendingContestDay_=s.farmDateSystem.GetDay(); focusedItem_=-1; return;
    case Action::HarvestPage:
        if (page_ == kHarvestInventoryPage && (request.argument == -1 || request.argument == 1))
            harvestPage_ = std::clamp(harvestPage_ + request.argument, 0, static_cast<int>(FarmEconomySystem::kMaxHarvestRecords));
        return;
    case Action::ProtectHarvest:
    case Action::UnprotectHarvest: {
        if (!open_ || (page_ != kHarvestInventoryPage && page_ != kHarvestDisplayPage)) return;
        editor::GamePlayEditorCommand command{};
        command.type = C::SetHarvestProtection; command.farmGeneration = s.farmGrid.GetGeneration();
        command.harvestRecordId = request.argument; command.inventoryGeneration = request.inventoryGeneration;
        command.harvestProtected = request.action == Action::ProtectHarvest;
        const bool ok=s.gamePlayEditorBridge.Execute(command);
        status_ = !ok ? Label::Failure : page_==kHarvestInventoryPage && !harvestDetails_ ?
            Label::Ready : Label::ProtectionCommitted;
        return;
    }
    case Action::ReserveContestHarvest:
    case Action::CancelContestReservation: {
        if (!open_) return;
        if (page_ == kContestEntryPage) {
            const auto desk=FarmContestSubmissionSystem::InspectDesk(s.farmEconomySystem,s.farmDateSystem.GetDay());
            if (request.action!=Action::ReserveContestHarvest || pending_!=Action::None ||
                s.farmProgressionSystem.IsCleared() || desk.stage!=FarmContestSubmissionSystem::EntryStage::Held ||
                desk.recordId!=request.argument) return;
        } else if (page_ != kHarvestInventoryPage && page_ != kHarvestDisplayPage) return;
        editor::GamePlayEditorCommand command{};
        command.type = request.action == Action::ReserveContestHarvest ? C::ReserveContestHarvest : C::CancelContestReservation;
        command.farmGeneration = s.farmGrid.GetGeneration();
        command.harvestRecordId = request.argument; command.inventoryGeneration = request.inventoryGeneration;
        status_ = s.gamePlayEditorBridge.Execute(command) ? Label::ContestChanged : Label::Failure;
        return;
    }
    case Action::Previous: --documentIndex_; return;
    case Action::Next: ++documentIndex_; return;
    case Action::Save:
    case Action::SaveCopy: {
        if (s.farmIrrigationPreviewSystem.IsActive()) break;
        editor::FarmDocumentCommand command{};
        command.type = request.action == Action::Save ? editor::FarmDocumentCommandType::Save : editor::FarmDocumentCommandType::SaveAs;
        if (request.action == Action::SaveCopy) {
            const auto result = farmui::ShowRecordDialog(s.window->GetHwnd(),
                farmui::RecordDialogMode::Name, {}, s.farmDocumentSystem.GetDisplayName());
            if (result.action != farmui::RecordDialogAction::SaveNew) return;
            command.displayName = result.name;
        }
        success = s.gamePlayEditorBridge.Execute(command);
        if (!success) farmui::RecordNotice(s.window->GetHwnd(), s.farmDocumentSystem.GetStatusMessage());
        status_ = success ? Label::Saved : Label::Failure; return;
    }
    case Action::Pause:
        paused_ = s.farmTimeAdvance.Read().held ? false : !paused_;
        s.farmTimeAdvance.Reset();
        if (!paused_) pickingSlot_ = -1;
        return;
    case Action::Follow: s.host.SetUsePlayerCamera(true); open_ = false; return;
    case Action::Overview: {
        if (FrameFarm(s)) open_ = false;
        else status_ = Label::Failure;
        return;
    }
    default: break;
    }
    if (request.action == Action::Confirm) {
        const auto& preview=s.farmIrrigationPreviewSystem;
        const auto& changed=preview.GetChangedTileIndices();
        const int last=changed.empty() ? preview.GetTileIndex() : changed.back();
        using Op=farm::FarmIrrigationPreviewOperation;
        const bool build=preview.GetOperation()==Op::PlaceCanalPath || preview.GetOperation()==Op::ToggleCanal;
        const int bed=preview.Forecast().NewlyConnectedCrop(s.farmGrid);
        success=dispatch(C::ConfirmFarmIrrigationPreview);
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
            success = dispatch(C::CompostFarmTile);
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
        case Action::Raise: success = dispatch(C::BeginFarmRaiseTerrainPreview); break;
        case Action::Lower: success = dispatch(C::BeginFarmLowerTerrainPreview); break;
        case Action::Canal: success = dispatch(C::BeginFarmCanalPreview); break;
        case Action::Source: success = dispatch(C::BeginFarmWaterSourcePreview); break;
        case Action::Path: success = dispatch(C::BeginFarmCanalPathPreview); if (success) brush_ = 1; break;
        case Action::RemovePath: success = dispatch(C::BeginFarmCanalRemovalPathPreview); if (success) brush_ = 2; break;
        case Action::Undo: success = dispatch(C::UndoFarmEdit); if (success) terrainLessonCommitted_=false; break;
        case Action::Redo: success = dispatch(C::RedoFarmEdit); break;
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
    const Vector3 minimum{layout.center.x-halfX, layout.center.y +
        FarmToolActionSystem::kMinimumHeightLevel*layout.heightStep, layout.center.z-halfZ};
    const Vector3 maximum{layout.center.x+halfX, layout.center.y +
        FarmToolActionSystem::kMaximumHeightLevel*layout.heightStep+cropHeadroom, layout.center.z+halfZ};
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
    BuildView(s);
    return true;
}

bool FarmRuntimeController::UpdateObservation(const FarmRuntimeContext& s, const Input& input, bool click) {
    // Observation captures gameplay input, but only explicit pause blocks simulation.
    // Panel backgrounds and disabled buttons must not pick a tile behind the UI.
    if (input.TriggerMouseButton(InputMouseButton::Right)) { pickingSlot_ = -1; BuildView(s); return true; }
    const auto step = farm::ReadFieldStep(input);
    if (step.x || step.y) { s.farmGrid.MoveSelection(step.x, step.y); BuildView(s); }
    if (pickingSlot_ >= 0 && input.TriggerKey(InputKey::Enter)) {
        Execute(s, {pickingSlot_ == 0 ? Action::PinA : Action::PinB}); BuildView(s); frameCaptured_ = true; return true;
    }
    if (view_.Covers(pointer_)) return true;
    if (click) {
        Vector3 origin{}, direction{}; int index = -1;
        if (s.host.TryBuildViewportRay(origin, direction) && s.farmVisualSystem.TryPickTile(s.farmGrid, origin, direction, index)) {
            s.farmGrid.SetSelectedIndex(index);
            if (pickingSlot_ >= 0) Execute(s, {pickingSlot_ == 0 ? Action::PinA : Action::PinB});
            BuildView(s); frameCaptured_ = true;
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
        BuildView(s);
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
    BuildView(s); frameCaptured_ = true; return true;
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
    const bool insideViewport = s.host.ConvertMouseToVirtualScreen(input.GetMousePosition(), pointer_);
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
    BuildView(s);
    const bool click = input.TriggerMouseButton(InputMouseButton::Left);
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
        Execute(s,{Action::FieldDetails}); BuildView(s); frameCaptured_=true; return true;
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
        BuildView(s);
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
        BuildView(s); frameCaptured_ = true; return true;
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
        BuildView(s); frameCaptured_ = true; return true;
    }
    if (click && hit.action != Action::None) {
        s.farmIrrigationPreviewSystem.EndTerrainStroke();
        focusedItem_ = -1;
        Execute(s, hit); BuildView(s); frameCaptured_ = true; return true;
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
        BuildView(s); frameCaptured_ = true; return true;
    }
    if (HasBlockingContestNotice() || open_ || flow_.BlocksSimulation()) {
        s.farmIrrigationPreviewSystem.EndTerrainStroke();
        if (!HasBlockingContestNotice() && open_ && input.TriggerKey(InputKey::Tab) && pending_ == Action::None) {
            Execute(s, {Action::Tab, (page_ + 1) % farmui::kMenuPageCount});
            BuildView(s); frameCaptured_ = true; return true;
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
        BuildView(s); frameCaptured_ = true; return true;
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
        BuildView(s); frameCaptured_ = true; return true;
    }
    if (terrain_) return UpdateTerrain(s, input, click);
    if (!s.farmCropSelectionSystem.IsOpen()) {
        if (input.TriggerKey(InputKey::K)) {
            for (std::size_t i = 0; i < view_.count; ++i) {
                const auto request = view_.items[i].request;
                if (request.action != Action::PestFocus && request.action != Action::PestCure &&
                    request.action != Action::MoldFocus && request.action != Action::MoldStop) continue;
                Execute(s, request);
                BuildView(s);
                frameCaptured_ = true;
                return true;
            }
        }
        Action action = Action::None;
        if (input.TriggerKey(InputKey::N)) action = Action::Canal;
        if (input.TriggerKey(InputKey::M)) action = Action::Source;
        if (input.TriggerKey(InputKey::PageUp)) action = Action::Raise;
        if (input.TriggerKey(InputKey::PageDown)) action = Action::Lower;
        if (action != Action::None) { Execute(s, {action}); BuildView(s); frameCaptured_ = true; return true; }
    }
    if (s.farmTimeAdvance.Read().status.active) return true;
    const bool sellAll = input.TriggerKey(InputKey::F);
    if ((sellAll || input.TriggerKey(InputKey::V)) && !s.host.IsTimelineScrubbing() &&
        !s.farmProgressionSystem.IsCleared() && !s.farmCropSelectionSystem.IsOpen()) {
        Execute(s, {sellAll ? Action::SellAll : Action::Sell});
        Execute(s, {Action::SaleReview});
        BuildView(s);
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
        BuildView(s);
        return true;
    }
    return false;
}
