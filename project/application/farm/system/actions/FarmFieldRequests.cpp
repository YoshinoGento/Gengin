#include "farm/system/FarmRuntimeController.h"
#include "farm/system/actions/FarmTileCommand.h"
#include "farm/system/FarmRuntimeContext.h"
#include "editor/GamePlayEditorBridge.h"
#include "farm/system/FarmPestSystem.h"
#include "farm/system/FarmPestVisualSystem.h"
#include "farm/system/FarmProgressionSystem.h"
#include "farm/ui/FarmMenuView.h"
#include "title/TitleAudioSettingsSystem.h"

namespace {
using editor::GamePlayEditorCommandType;
using farmui::Action;
using farmui::Label;
} // namespace

FarmToolActionResult FarmRuntimeController::CommitFieldTool(const FarmRuntimeContext& s,FarmTool tool,farm::CropType crop) {
    const auto result=s.farmToolActionSystem.ApplyToolDetailed(s.farmGrid,tool,crop,s.farmEconomySystem,s.farmDateSystem.GetDay());
    ObserveCropWork(s.farmGrid,s.farmIrrigationSystem,result);
    if(result.Succeeded()) s.farmDocumentSystem.MarkDirty();
    s.host.RouteFarmToolFeedback(result);
    status_=result.Succeeded()?Label::Success:Label::Failure;
    return result;
}

bool FarmRuntimeController::HandleFieldCareRequest(const FarmRuntimeContext& s,
                                                   const farmui::Request& request) {
    switch (request.action) {
    case Action::FieldDetails:
        fieldDetails_ = !fieldDetails_;
        return true;
    case Action::ApplyFungicide:
        if (open_ || shop_.IsOpen() || terrain_ || observation_ || pending_ != Action::None ||
            s.farmProgressionSystem.IsCleared() || s.host.IsTimelineScrubbing() || flow_.BlocksSimulation() ||
            s.farmIrrigationPreviewSystem.IsActive() || s.farmCropSelectionSystem.IsOpen() ||
            s.farmGrid.GetSelectedIndex() != request.argument ||
            !diseaseLessons_.Current(s.farmGrid, request.farmGeneration, request.healthRevision))
            return true;
        if (FarmFungicideSystem::Apply(s.farmGrid, request.argument, s.farmEconomySystem)) {
            diseaseLessons_.AppliedPrevention(s.farmGrid);
            s.farmToolActionSystem.ClearHistory();
            s.farmDocumentSystem.MarkDirty();
            if (s.farmEconomySystem.GetFungicideCount() == 0)
                fungicideTargetGeneration_ = 0;
        }
        return true;
    case Action::TerrainField:
        if (!flow_.BlocksSimulation() && !s.farmProgressionSystem.IsCleared())
            EnterTerrain(s);
        return true;
    case Action::TerrainExit:
        LeaveTerrain(s);
        return true;
    case Action::MoldFocus:
    case Action::MoldStop: {
        if (open_ || shop_.IsOpen() || observation_ || terrain_ || pending_ != Action::None ||
            flow_.BlocksSimulation() || HasBlockingContestNotice() || s.farmProgressionSystem.IsCleared() ||
            s.host.IsTimelineScrubbing() || s.farmIrrigationPreviewSystem.IsActive() ||
            s.farmCropSelectionSystem.IsOpen() ||
            !diseaseLessons_.Current(s.farmGrid, request.farmGeneration, request.healthRevision) ||
            diseaseLessons_.Inspect(s.farmGrid).urgent != request.argument || request.argument < 0)
            return true;
        if (request.action == Action::MoldFocus) {
            if (s.farmGrid.SetSelectedIndex(request.argument))
                FrameFarm(s);
        } else if (s.farmGrid.GetSelectedIndex() == request.argument) {
            const auto* t = s.farmGrid.GetTile(request.argument);
            if (!t || FarmGrowthSystem::AnalyzeWater(
                          t, s.farmGrowthSystem.Evaluate(*t),
                          s.farmIrrigationSystem.GetWaterStatus(s.farmGrid, request.argument))
                              .advice != FarmWaterAdvice::CloseIntake)
                return true;
            editor::GamePlayEditorCommand command{};
            command.type = editor::GamePlayEditorCommandType::SetFarmIrrigation;
            command.farmGeneration = request.farmGeneration;
            command.farmTileIndex = request.argument;
            command.irrigationEnabled = false;
            (void)s.gamePlayEditorBridge.Execute(command);
        }
        return true;
    }
    case Action::PestFocus:
    case Action::PestCure: {
        if (open_ || observation_ || terrain_ || flow_.BlocksSimulation() || HasBlockingContestNotice() ||
            !s.farmProgressionSystem.PestsEnabled() || s.farmProgressionSystem.IsCleared() ||
            s.host.IsTimelineScrubbing() || s.farmIrrigationPreviewSystem.IsActive() ||
            s.farmCropSelectionSystem.IsOpen())
            return true;
        const auto* tile = s.farmGrid.GetTile(request.argument);
        if (!tile || !tile->pests.warningDay ||
            !diseaseLessons_.Current(s.farmGrid, request.farmGeneration, request.healthRevision))
            return true;
        if (request.action == Action::PestFocus) {
            if (s.farmGrid.SetSelectedIndex(request.argument)) {
                diseaseLessons_.InspectedPest(s.farmGrid);
                FrameFarm(s);
            }
        } else if (request.argument == s.farmGrid.GetSelectedIndex() &&
                   FarmPestSystem::Cure(s.farmGrid, request.argument, tile->pests.warningDay)) {
            diseaseLessons_.Cured(s.farmGrid);
            s.farmToolActionSystem.ClearHistory();
            s.farmDocumentSystem.MarkDirty();
            if (s.pestVisual)
                (void)s.pestVisual->OnCured(s.farmGrid, request.argument, s.farmVisualSystem);
            title::TitleAudioSettingsSystem settings;
            settings.Initialize();
            pestAudio_.PlayCured(settings.GetContestVolume());
        }
        return true;
    }
    case Action::ApplyTool: {
        if (open_ || observation_ || terrain_ || flow_.BlocksSimulation() ||
            s.farmProgressionSystem.IsCleared() || s.farmIrrigationPreviewSystem.IsActive() ||
            s.farmCropSelectionSystem.IsOpen())
            return true;
        // Revalidate on execution; the displayed evaluation is not mutation authority.
        CommitFieldTool(s,s.farmToolSystem.GetCurrentTool(),s.farmCropSelectionSystem.GetSelectedCrop());
        return true;
    }
    default:
        return false;
    }
}

bool FarmRuntimeController::HandleLessonRequest(const FarmRuntimeContext& s, const farmui::Request& request) {
    using C = GamePlayEditorCommandType;
    switch (request.action) {
    case Action::GapSkip:
    case Action::GapDig:
        if (!ShowsLiveGap() || flow_.GetPhase() != FarmPlayFlow::Phase::Briefing)
            return true;
        if (request.action == Action::GapDig) {
            if (farm::FarmCanalLessonSystem::FindLiveGap(s.farmGrid) != *entryGap_ ||
                !s.farmGrid.SetSelectedIndex(*entryGap_) || !farm::runtime::DispatchTileCommand(s, C::BeginFarmCanalPreview)) {
                entryGap_.reset();
                return true;
            }
            if (!farm::runtime::DispatchTileCommand(s, C::ConfirmFarmIrrigationPreview)) {
                s.farmIrrigationPreviewSystem.Cancel();
                gapMissed_ = true;
                return true;
            }
            gapNoticeEnd_ = farm::FieldWheelNotice::Clock::now() + std::chrono::seconds(5);
        }
        entryGap_.reset();
        flow_.Continue();
        FrameFarm(s);
        focusedItem_ = -1;
        return true;
    case Action::HoePracticeStart:
        if (lesson_ || s.host.IsTimelineScrubbing() ||
            !(OffersCanalLesson(s) || (open_ && flow_.GetPhase() == FarmPlayFlow::Phase::Playing)))
            return true;
        practiceReturnPose_ = s.host.ReadCameraPose();
        practiceReturnFollow_ = s.host.IsFollowingPlayer();
        if (!lesson_.emplace().Begin(true) || !FrameFarm(s, false, false, &lesson_->Board())) {
            lesson_.reset();
            return true;
        }
        ui_.PreparePracticeFilm();
        focusedItem_ = -1;
        hotbarSlot_ = -1;
        shopKeyFocus_ = false;
        return true;
    case Action::LessonStart:
        if (!OffersCanalLesson(s) || !FrameFarm(s, false, true))
            return true;
        if (!lesson_.emplace().Begin()) {
            lesson_.reset();
            return true;
        }
        entryGap_.reset();
        focusedItem_ = -1;
        return true;
    case Action::FlowContinue:
        if (flow_.GetPhase() == FarmPlayFlow::Phase::Briefing) {
            if (OffersFirstCrop(s))
                sowing_.BeginFirstCrop(s.farmGrid);
            if (s.farmProgressionSystem.IsFreeFarming() && s.farmDateSystem.GetDay() == 1 &&
                !s.farmDocumentSystem.HasError() && !s.farmIrrigationPreviewSystem.IsActive()) {
                const int gap = farm::FarmCanalLessonSystem::FindLiveGap(s.farmGrid);
                if (gap >= 0 && FrameFarm(s, false, true) && s.farmGrid.SetSelectedIndex(gap)) {
                    entryGap_ = gap;
                    gapMissed_ = false;
                    focusedItem_ = -1;
                    return true;
                }
            }
            BeginFarmStart(s);
        } else
            flow_.Continue();
        open_ = false;
        observation_ = false;
        pickingSlot_ = -1;
        focusedItem_ = -1;
        return true;
    case Action::FlowRecords:
        open_ = true;
        page_ = 2;
        menuDetails_ = false;
        focusedItem_ = -1;
        return true;
    default:
        return false;
    }
}

bool FarmRuntimeController::HandleSupportRequest(const FarmRuntimeContext& s,
                                                 const farmui::Request& request) {
    if (request.action == Action::Recovery) {
        if (pending_ != Action::None || flow_.BlocksSimulation() || shop_.IsOpen())
            return true;
        open_ = true;
        page_ = kRecoveryPage;
        status_ = Label::Ready;
        focusedItem_ = -1;
        return true;
    }
    if (request.action == Action::RecoveryClaim) {
        if (!open_ || page_ != kRecoveryPage || pending_ != Action::None || flow_.BlocksSimulation() ||
            shop_.IsOpen())
            return true;
        editor::GamePlayEditorCommand command{};
        command.type = GamePlayEditorCommandType::ClaimFarmRecovery;
        command.expectedRecoveryDay = request.argument;
        command.inventoryGeneration = request.inventoryGeneration;
        command.farmGeneration = request.farmGeneration;
        status_ = s.gamePlayEditorBridge.Execute(command) ? Label::RecoveryDone : Label::Failure;
        focusedItem_ = -1;
        return true;
    }
    if (request.action == Action::Repellent) {
        if (pending_ != Action::None || flow_.BlocksSimulation() || shop_.IsOpen())
            return true;
        open_ = true;
        page_ = kRepellentPage;
        status_ = Label::Ready;
        focusedItem_ = -1;
        return true;
    }
    if (request.action == Action::RepellentSelect || request.action == Action::RepellentPlace ||
        request.action == Action::RepellentRemove) {
        if (!open_ || page_ != kRepellentPage || pending_ != Action::None || flow_.BlocksSimulation() ||
            shop_.IsOpen())
            return true;
        editor::GamePlayEditorCommand command{};
        command.type = request.action == Action::RepellentSelect ? GamePlayEditorCommandType::SelectFarmTile
                       : request.action == Action::RepellentPlace
                           ? GamePlayEditorCommandType::PlaceFarmRepellent
                           : GamePlayEditorCommandType::RemoveFarmRepellent;
        command.farmGeneration = request.farmGeneration;
        command.farmTileIndex = request.argument;
        const bool changed = s.gamePlayEditorBridge.Execute(command);
        if (changed && request.action == Action::RepellentPlace)
            progressLessons_.PlacedRepellent();
        status_ = changed ? Label::Success : Label::Failure;
        return true;
    }
    if (request.action == Action::Development || request.action == Action::CropBook) {
        if (pending_ != Action::None || flow_.BlocksSimulation() || shop_.IsOpen())
            return true;
        open_ = true;
        page_ = request.action == Action::CropBook ? kCropBookPage : kDevelopmentPage;
        if (request.action == Action::Development)
            progressLessons_.ReadDevelopment();
        status_ = Label::Ready;
        focusedItem_ = -1;
        return true;
    }
    if (request.action == Action::ExpandFarm) {
        if (!open_ || page_ != kDevelopmentPage || pending_ != Action::None)
            return true;
        const auto offer = FarmDevelopmentSystem::Inspect(s.farmGrid, s.farmEconomySystem,
                                                          s.farmProgressionSystem.IsCleared() ||
                                                              s.farmIrrigationPreviewSystem.IsActive() ||
                                                              s.host.IsTimelineScrubbing());
        if (!offer.canExpand || request.farmGeneration != offer.quote.farmGeneration ||
            request.inventoryGeneration != offer.quote.inventoryGeneration ||
            request.argument != offer.height) {
            status_ = Label::DevelopmentChanged;
            return true;
        }
        pendingExpansion_ = offer;
        pending_ = Action::ExpandFarm;
        focusedItem_ = -1;
        return true;
    }
    return false;
}
