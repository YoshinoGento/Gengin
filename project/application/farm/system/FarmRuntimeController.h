#pragma once
#include "farm/system/FarmHomeIntake.h"
#include "farm/system/FarmSowingLesson.h"
#include "farm/system/FarmIrrigationLesson.h"
#include "farm/system/FarmProgressLessons.h"
#include "farm/system/FarmDiseaseLessons.h"
#include "farm/system/FarmPondBank.h"
#include "farm/ui/FarmRuntimeUI.h"
#include "farm/system/FarmWaterDemo.h"
#include "farm/ui/FarmControlGuideView.h"
#include "farm/system/FarmGrowthComparisonSystem.h"
#include "farm/system/FarmPlayFlow.h"
#include "farm/system/views/FarmScreenPolicy.h"
#include "farm/system/FarmStartPresentationSystem.h"
#include "farm/system/FarmArrivalAudioSystem.h"
#include "farm/system/FarmSeedShopSystem.h"
#include "farm/system/FarmSaleReviewSystem.h"
#include "farm/system/FarmHarvestDisplaySystem.h"
#include "farm/system/FarmContestOutcomeSystem.h"
#include "farm/system/FarmContestAudioSystem.h"
#include "farm/system/FarmPestAudioSystem.h"
#include "farm/system/FarmExhibitionSystem.h"
#include "farm/system/FarmDevelopmentSystem.h"
#include "farm/system/FarmCanalLessonSystem.h"
#include "farm/system/FarmOverviewCamera.h"
#include "farm/system/FarmFieldInput.h"
#include "farm/system/FarmWalkSystem.h"
#include "farm/system/FarmFirstPerson.h"
#ifdef FARM_TERRACE_WORKSHOP
#include "farm/lab/FarmDesignPlot.h"
#endif
#include "farm/system/FarmTourSystem.h"
#include "farm/system/FarmTourFootfalls.h"
#include "farm/system/FarmTourTalk.h"
#include "farm/system/FarmTourVoice.h"
#include "farm/system/FarmCarrotPull.h"
#include "farm/ui/FarmFirstPersonHUD.h"
#include <optional>

struct FarmRuntimeContext;
struct FarmHUDViewData;
struct FarmWaterGuidance;
struct FarmInputResult;
namespace farmui { struct TerrainViewState; }
class Input;

// Routes Release controls to existing gameplay Systems; owns only menu/input state.
class FarmRuntimeController final {
public:
    bool Initialize(SpriteCommon* common) { InitializeEdition(); ready_ = InitializeTourGuide(common) && (!fpsEdition_ || fpsHUD_.Initialize(common,designEdition_)) && ui_.Initialize(common); return ready_; }
    InitializationTask InitializeIncrementally(SpriteCommon* common) {
        InitializeEdition();
        if (!InitializeTourGuide(common)) co_return false;
        if (fpsEdition_ && !fpsHUD_.Initialize(common,designEdition_)) co_return false;
        ready_ = co_await ui_.InitializeIncrementally(common);
        co_return ready_;
    }
    bool Update(const FarmRuntimeContext& context, const Input& input);
    void InitializePresentationAudio(Audio* audio) {
        menuAudio_.Initialize();
        (void)arrivalAudio_.Initialize(audio); (void)contestAudio_.Initialize(audio);
        (void)pestAudio_.Initialize(audio);
        roadVoice_.Initialize(audio);
    }
    void FinalizePresentationAudio() { roadVoice_.Finalize(); arrivalAudio_.Finalize(); contestAudio_.Finalize(); pestAudio_.Finalize(); }
    [[nodiscard]] int EnvironmentVolume() const noexcept { return menuAudio_.GetFrame().volume[0]; }
    [[nodiscard]] int WaterVolume() const noexcept { return menuAudio_.GetFrame().volume[1]; }
    [[nodiscard]] int EffectVolume() const noexcept { return menuAudio_.GetContestVolume(); }
    FarmStartPresentationSystem::Frame StartFrame() const noexcept {
        return flow_.GetPhase()==FarmPlayFlow::Phase::Starting ? startPresentation_.GetFrame() : FarmStartPresentationSystem::Frame{};
    }
    bool PlayerCameraActive() const noexcept { return fps_.active || tour_.active; }
    int MeadowTarget() const noexcept {return fps_.active && fpsFrame_.meadow ? fps_.target : -1;}
    const farm::tour::Visit& Tour() const noexcept { return tour_; }
    auto TourParticles() const noexcept { return tourFeet_.Read(); }
    auto TakeTourStep() noexcept { return tour_.TakeStep(); }
    farm::CarrotGrip CarrotGripPose() const noexcept { return fps_.active ? carrotPull_.Pose(fps_.yaw) : farm::CarrotGrip{}; }
    void UpdateTourSpeech(const Vector3& eye,const Matrix4x4& viewProjection,float dt,bool hasNativeRoad=true);
    void Draw() { if (tour_.active) { if(talkVisible_) talkSprite_.Draw(); if(tour_.help) tourGuide_.Draw(); } else if (fps_.active) fpsHUD_.Draw(fpsFrame_); else ui_.Draw(view_, pointer_); }
    void PauseForPestWarning() noexcept { paused_ = true; }
    farm::FarmDiseaseLessons& DiseaseLessons() noexcept { return diseaseLessons_; }
    void PauseForWeatherChange() noexcept { paused_ = true; }
    void PauseOnComparisonEnd(bool ended) noexcept { if (ended && observation_) paused_ = true; }
    bool BlocksTimeAdvance() const noexcept { return tour_.active || exhibition_.Active() || shop_.IsOpen() || HasBlockingContestNotice() || open_ || terrain_ || observation_ || (ready_ && flow_.BlocksSimulation()); }
    bool BlocksSimulation() const noexcept { return exhibition_.Active() || shop_.IsOpen() || HasBlockingContestNotice() || open_ || paused_ || terrain_ || frameCaptured_ || (ready_ && flow_.BlocksSimulation()); }
    bool ConsumesInput() const noexcept { return fieldInputConsumed_ || exhibition_.Active() || shop_.IsOpen() || HasBlockingContestNotice() || open_ || paused_ || terrain_ || observation_ || frameCaptured_ || (ready_ && flow_.BlocksSimulation()); }
    bool IsOpen() const noexcept { return open_; }
    bool DesignFlying() const noexcept {
#ifdef FARM_TERRACE_WORKSHOP
        return designEdition_ && fps_.active && plot_.flight.active;
#else
        return false;
#endif
    }
    const farm::FarmerPose* Farmer() const noexcept {
#ifdef FARM_TERRACE_WORKSHOP
        if(designEdition_ && fps_.active && plot_.third && !DesignFlying()) return &plot_.actor;
#endif
        return walk_.Active() ? &walk_.Pose() : nullptr;
    }
    bool TakeWalkHit() noexcept { const bool hit=walkHit_; walkHit_=false; return hit; }
    const Vector3* PondHoeTip() const noexcept { return pondStroke_.last>=0 ? &pondStroke_.tip : nullptr; }
    bool CapturesWheel() const noexcept { return wheelCaptured_; }
    const farm::FarmCanalLessonSystem* CanalLesson() const noexcept { return lesson_ ? &*lesson_ : nullptr; }
    bool RequestsTitle() const noexcept { return flow_.RequestsTitle(); }
    bool PresentsFarmResult() const noexcept { return ready_ &&
        (flow_.GetPhase() == FarmPlayFlow::Phase::Result || flow_.GetPhase() == FarmPlayFlow::Phase::Review); }
    bool HidesFarmHUD() const noexcept { return HasBlockingHomeHint() || exhibition_.Active() || shop_.IsOpen() || HasBlockingContestNotice() || open_ || observation_ || terrain_ || (ready_ && flow_.BlocksSimulation()); }
    bool PresentsIntroduction() const noexcept { return ready_ &&
        (flow_.GetPhase() == FarmPlayFlow::Phase::Briefing || flow_.GetPhase() == FarmPlayFlow::Phase::Starting); }
    bool ShowsSeedShop() const noexcept { return view_.seedShop; }
    bool ShowsSprayProtection(const farm::FarmGrid& grid) const noexcept {
        return fungicideTargetGeneration_!=0 && fungicideTargetGeneration_==grid.GetGeneration() &&
            view_.hotbarVisible && view_.fungicideSlot && !view_.modal && !HidesFarmHUD();
    }
    bool SimpleField() const noexcept { return view_.simpleField; }
    bool ShowsLiveGap() const noexcept { return entryGap_.value_or(-1)>=0 && view_.briefing && !open_; }
    bool ShowsIrrigationForecast() const noexcept { return view_.irrigationForecast; }
    int SeedShopSelection() const noexcept { return lesson_ && lesson_->PracticeShop().IsOpen() ? lesson_->PracticeShop().Selection() : shop_.Selection(); }
    bool ShowsHarvestDisplay() const noexcept { return view_.harvestDisplay; }
    int HarvestDisplaySelection() const noexcept { return view_.counterSelection; }
    bool ShowsContestDetail() const noexcept { return view_.contestDetail; }
    FarmContestPresentationSystem::Frame ContestFrame() const noexcept { return exhibition_.Active() ? exhibition_.ContestFrame() : contestPresentation_.GetFrame(); }
    [[nodiscard]] int ResolveHoveredTile(const FarmRuntimeContext& context) const;
    void UpdateFieldWheelHint(const FarmRuntimeContext& context, const Input& input, int hoveredTile);
    [[nodiscard]] bool AllowsFieldHover(const FarmRuntimeContext& context) const;
    void ObserveProgress(const FarmRuntimeContext& context);
    void ObserveFieldInput(const farm::FarmGrid&,const farm::FarmIrrigationSystem&,FarmTool,const FarmInputResult&);
    void ObserveSeedPurchase(const FarmPurchaseResult& purchase) { sowing_.Bought(purchase); }
    void Refresh(const FarmRuntimeContext& context);
    void RequestSeasonRetry(const FarmRuntimeContext& context) {
        if (!ready_) return;
        Execute(context, {farmui::Action::SeasonRetry}); Refresh(context);
    }
    void CommitScreenTransition(const FarmRuntimeContext& context);
    void OpenLayoutLibrary(const FarmRuntimeContext& context);
    void UpdateFollowCamera(const FarmRuntimeContext& context) { FrameFarm(context, true); }
private:
    [[nodiscard]] farm::FieldWheelRoute WheelRoute(const FarmRuntimeContext& context) const;
    [[nodiscard]] int CurrentWheelSlot(const FarmRuntimeContext& context, farm::FieldWheelRoute route) const;
    void InspectForecast(const FarmRuntimeContext& context, farmui::TerrainViewState& state);
    void AppendFocusBedMeter(const FarmRuntimeContext&,int pinnedBed=-1);
    bool BuildFirstWaterGoal(const FarmRuntimeContext&);
    void ObserveCropWork(const farm::FarmGrid&,const farm::FarmIrrigationSystem&,const FarmToolActionResult&);
    std::optional<farmui::Label> BuildBedWaterHints(const FarmRuntimeContext&, bool reviewWater);
    bool BuildSeedHeightHint(const FarmRuntimeContext&, farm::CropType crop);
    struct ForecastPick {
        std::uint64_t revision{};
        Vector3 origin{}, direction{};
        int index = -1;
        bool valid = false;
    } forecastPick_;
    farm::home::Hint homeHint_{};
    bool UsesWaterRouteHint() const noexcept {
        return farm::home::IsWaterStep(homeHint_.step) && lessonDevice_ != farmui::GuideDevice::Pad;
    }
    bool HasBlockingHomeHint() const noexcept { return homeHint_.tile >= 0 && !terrain_ && !UsesWaterRouteHint(); }
    bool terrainLesson_ = false, terrainLessonCommitted_ = false;
    float waterRouteHintSeconds_ = 0.f;
    farm::FieldWheelNotice::Clock::time_point waterReceiptEnd_{};
    std::uint64_t fungicideTargetGeneration_ = 0;
    bool UpdateFungicideTarget(const FarmRuntimeContext&, const Input&, farmui::Action hit, bool click, bool insideViewport);
    farm::FarmSowingLesson sowing_;
    farm::FarmIrrigationLesson canalLearning_;
    farm::FarmProgressLessons progressLessons_;
    farm::FarmDiseaseLessons diseaseLessons_;
    void RefreshHomeHint(const FarmRuntimeContext&);
    void GuideSeedForBed(const FarmRuntimeContext&,int tile,std::uint64_t generation);
    bool UpdateHomeHint(const FarmRuntimeContext&, const Input&, bool click);
    bool OffersCanalLesson(const FarmRuntimeContext& context) const;
    bool OffersFirstCrop(const FarmRuntimeContext& context) const;
    bool firstCropTrial_ = false;
    bool UpdateLiveGap(const FarmRuntimeContext&, const Input&, bool click);
    std::optional<int> entryGap_;
    bool gapMissed_ = false, fieldDetails_ = false;
    std::optional<farmui::GuideDevice> controlGuide_;
    std::optional<farm::WaterDemo> waterDemo_;
    bool guideFromMenu_ = false;
    bool UpdateControlGuide(const FarmRuntimeContext&, const Input&, bool insideViewport);
    farm::FieldWheelNotice::Clock::time_point gapNoticeEnd_{};
    void ObserveLessonDevice(const Input& input, bool insideViewport);
    bool UpdateCanalLesson(const FarmRuntimeContext& context, const Input& input, bool insideViewport,
        bool click, farmui::Action action, farm::FieldToolWheel previousWheel);
    std::optional<farm::FarmCanalLessonSystem> lesson_;
    farm::OverviewPose practiceReturnPose_{};
    bool practiceReturnFollow_=false;
    bool UpdateHoePractice(const FarmRuntimeContext& context,const Input& input,bool inside,bool click,farm::FieldToolWheel previous);
    int PointedPracticeBed(const FarmRuntimeContext& context) const;
    farmui::GuideDevice lessonDevice_{farmui::GuideDevice::Mouse};
    static constexpr int kExperiencePage = 19;
    bool HandleExperienceRequest(const FarmRuntimeContext& context, const farmui::Request& request);
    void BuildExperienceMenu();
    int experienceSelection_ = 0;
    bool experienceConfirm_ = false;
    static constexpr int kHarvestInventoryPage = 8;
    void BuildSaleOverview(const FarmRuntimeContext& context);
    bool HandleSaleRequest(const FarmRuntimeContext& context, const farmui::Request& request);
    bool UpdateExhibition(const FarmRuntimeContext& context, const Input& input);
    void BuildMenuOverview(const FarmRuntimeContext& context);
    bool UpdateMenuAudio(const FarmRuntimeContext& context, const Input& input);
    void ExecuteExhibition(const FarmRuntimeContext& context, const farmui::Request& request);
    void BuildView(const FarmRuntimeContext& context, farm::presentation::Screen screen,
                   FarmContestOutcomeSystem::Notice notice);
    void BuildGuideScreen();
    void BuildLessonScreen(const FarmRuntimeContext& s);
    void BuildContestScreen(const FarmRuntimeContext& s, FarmContestOutcomeSystem::Notice notice);
    void BuildProgressScreen(const FarmRuntimeContext& s);
    void BuildShopScreen(const FarmRuntimeContext& s);
    void BuildFieldScreen(const FarmRuntimeContext& s);
    void BuildTerrainScreen(const FarmRuntimeContext& s);
    void BuildFieldToolbar(const FarmRuntimeContext& s, const FarmHUDViewData& hud, std::size_t menuIndex);
    void AppendFieldGoal(const FarmRuntimeContext& s, const FarmHUDViewData& hud, const FarmWaterGuidance& water, std::size_t menuIndex);
    void BuildMenuScreen(const FarmRuntimeContext& s);
    void ReconcileMenuSelection(const FarmRuntimeContext& s);
    void BuildConfirmationScreen(const FarmRuntimeContext& s);
    void BuildCategoryPage(const FarmRuntimeContext& s);
    bool TryBuildSpecialPage(const FarmRuntimeContext& s);
    void BuildInventoryPage(const FarmRuntimeContext& s, int day);
    void BuildSoilPage(const FarmRuntimeContext& s, const FarmHUDViewData& hud);
    bool UpdateWalk(const FarmRuntimeContext&,const Input&,bool inside,bool click);
    bool UpdateFirstPerson(const FarmRuntimeContext&,const Input&);
#ifdef FARM_TERRACE_WORKSHOP
    void UpdateDesignFlight(const FarmRuntimeContext&,const Input&,const Vector3& groundedEye,bool armed,float dt);
#endif
    FarmToolActionResult CommitFieldTool(const FarmRuntimeContext&,FarmTool,farm::CropType);
    bool UpdateTour(const FarmRuntimeContext&);
    bool TourAvailable(const FarmRuntimeContext&) const;
    void EnterTour(const FarmRuntimeContext&);
    bool InitializeTourGuide(SpriteCommon* common) {
        if(!tourGuide_.Initialize(common,"Resources/farm/farmer/tour_controls.png")) return false;
        talkReady_=talkSprite_.Initialize(common,"Resources/farm/farmer/tour_talk.png");
        talkSprite_.SetAnchorPoint({.5f,1.f}); talkVisible_=false;
        tourGuide_.SetPosition({18,632}); tourGuide_.SetSize({780,70}); tourGuide_.Update(); return true;
    }
    farm::tour::Visit tour_;
    farm::tour::Footfalls tourFeet_;
    farm::tour::RoadTalk roadTalk_;
    Sprite talkSprite_;
    farm::tour::RoadVoice roadVoice_;
    bool talkReady_{},talkVisible_{};
    Sprite tourGuide_;
    farm::FirstPerson fps_;
    bool designEdition_{};
#ifdef FARM_TERRACE_WORKSHOP
    farm::design::PlotView plot_;
    std::optional<farm::OverviewPose> exhibitReturn_;
    float exhibitRestartSeconds_{};
    bool designStart_{};
#endif
    farm::FarmCarrotPull carrotPull_;
    farmui::FirstPersonHUD fpsHUD_;
    farmui::FirstPersonFrame fpsFrame_;
    bool fpsEdition_{},fpsAutoEnter_{},fpsWaitRelease_{};
    float fpsNoticeSeconds_{};
    int fpsNotice_{};
    farm::FarmWalkSystem walk_;
    Vector2 walkPointer_{};
    int walkDestination_=-1;
    bool walkHit_{},walkWaitRelease_{};
    void BuildObservationOverlay(farmui::View& view, const FarmRuntimeContext& context) const;
    [[nodiscard]] FarmContestOutcomeSystem::Notice CurrentContestNotice() const noexcept;
    [[nodiscard]] bool HasBlockingContestNotice() const noexcept;
    void UpdateContestScreen();
    void BeginContestAudio();
    void OpenContestDetail(const FarmRuntimeContext& context, int index, bool replay);
    void ApplyContestDetailRequest(const farmui::Request& request);
    bool UpdateContestDetailInput(const FarmRuntimeContext& context,const Input& input,bool click,const farmui::Request& hit);
    // Keep the clicked item's request independent of any view rebuilt by this action.
    void Execute(const FarmRuntimeContext& context, farmui::Request request, bool allowTransition = true);
    static constexpr int kSoilCarePage = 5;
    static constexpr int kQualityCurrentPage = 6;
    static constexpr int kQualityHarvestPage = 7;
    static constexpr int kContestPreviewPage = 9;
    static constexpr int kContestEntryPage = 10;
    static constexpr int kContestResultsPage = 11;
    static constexpr int kHarvestDisplayPage = 12;
    static constexpr int kStageGuidePage = 13;
    static constexpr int kContestOutcomePage = 14;
    static constexpr int kDevelopmentPage = 15;
    static constexpr int kCropBookPage = 16;
    static constexpr int kRepellentPage = 17;
    static constexpr int kRecoveryPage = 18;
    // Handlers return true when they own the request, even if its preconditions reject it.
    bool HandleShopRequest(const FarmRuntimeContext& s, const farmui::Request& request, bool allowTransition);
    bool HandleContestRequest(const FarmRuntimeContext& s, const farmui::Request& request, bool allowTransition);
    bool HandleFieldCareRequest(const FarmRuntimeContext& s, const farmui::Request& request);
    bool HandleLessonRequest(const FarmRuntimeContext& s, const farmui::Request& request);
    bool HandleNavigationRequest(const FarmRuntimeContext& s, const farmui::Request& request, bool allowTransition);
    bool HandleDocumentRequest(const FarmRuntimeContext& s, const farmui::Request& request);
    void AcceptPendingRequest(const FarmRuntimeContext& s);
    bool HandleSupportRequest(const FarmRuntimeContext& s, const farmui::Request& request);
    void ExecuteFieldCommand(const FarmRuntimeContext& s, const farmui::Request& request);
    bool DeferScreenTransition(const FarmRuntimeContext& context, const farmui::Request& request);
    void EnterObservation(const FarmRuntimeContext& context);
    void EnterTerrain(const FarmRuntimeContext& context);
    void LeaveTerrain(const FarmRuntimeContext& context);
    bool UpdateTerrain(const FarmRuntimeContext& context, const Input& input, bool click);
    bool UpdateFieldClick(const FarmRuntimeContext& context, const Input& input, farm::FieldClick press, bool click, const farmui::Request& candidate);
    bool UpdatePondHoe(const FarmRuntimeContext&,const Input&,farm::pond::Stroke,bool inside,bool click);
    bool UpdateHotbarFocus(const FarmRuntimeContext& context, const Input& input, farm::FieldToolWheel previousWheel, bool insideViewport);
    bool UpdateRightTap(const FarmRuntimeContext& context, const Input& input, farm::FieldRightTap gesture, bool insideViewport);
    void UpdateToolWheel(const FarmRuntimeContext& context, const Input& input, farm::FieldToolWheel previous, bool insideViewport);
    bool FrameFarm(const FarmRuntimeContext& context, bool followPlayer = false, bool briefing = false,const farm::FarmGrid* board=nullptr);
    void BeginFarmStart(const FarmRuntimeContext& context);
    void ApplyStartCamera(const FarmRuntimeContext& context);
    bool UpdateObservation(const FarmRuntimeContext& context, const Input& input, bool click);
    farmui::RuntimeUI ui_;
    FarmPlayFlow flow_;
    FarmStartPresentationSystem startPresentation_;
    FarmArrivalAudioSystem arrivalAudio_;
    FarmSeedShopSystem shop_;
    FarmSaleReviewSystem saleReview_;
    bool harvestDetails_ = false;
    FarmHarvestDisplaySystem harvestDisplay_;
    FarmContestPresentationSystem contestPresentation_;
    FarmContestAudioSystem contestAudio_;
    FarmPestAudioSystem pestAudio_;
    FarmContestOutcomeSystem contestOutcome_;
    int dueContestDay_ = 0; // Snapshot of the day system, refreshed on update and acknowledgement.
    FarmExhibitionSystem exhibition_;
    void InitializeEdition();
    bool mainGameOnly_ = false;
    title::TitleAudioSettingsSystem menuAudio_;
    bool menuDetails_ = false;
    bool seasonRetryFailed_ = false;
    farmui::View view_;
    Vector2 pointer_{-1, -1};
    farmui::Action pending_ = farmui::Action::None;
    farmui::Request pendingSubmission_{};
    FarmDevelopmentSystem::View pendingExpansion_{};
    farmui::Request pendingScreenTransition_{};
    bool pointerTriggered_ = false;
    int pendingContestDay_ = 0;
    int pendingPlayMode_ = 0;
    farmui::Label status_ = farmui::Label::Ready;
    std::string pendingDocumentId_;
    int page_ = 0;
    int documentIndex_ = 0;
    int harvestPage_ = 0;
    int brush_ = 0;
    int focusedItem_ = -1;
    int hotbarSlot_ = -1; // A candidate only; tool/crop selection changes on acceptance.
    bool shopKeyFocus_ = false;
    bool UpdateShopFocus(const FarmRuntimeContext& context,const Input& input);
    bool open_ = false;
    bool paused_ = false;
    bool ready_ = false;
    bool frameCaptured_ = false;
    bool fieldInputConsumed_ = false; // Field input is exclusive but does not pause the clock.
    farm::FieldClick fieldPress_;
    farm::pond::Stroke pondStroke_;
    farm::FieldWheelNotice wheelNotice_;
    farm::FieldRightTap rightTap_;
    farm::FieldToolWheel fieldWheel_;
    bool wheelCaptured_ = false;
    bool observation_ = false;
    bool terrain_ = false;
    bool pauseBeforeObservation_ = false;
    int pickingSlot_ = -1;
};
