#include "farm/system/FarmRuntimeController.h"
#include "farm/system/FarmRuntimeContext.h"
#include "editor/GamePlayEditorBridge.h"
#include "farm/system/FarmProgressionSystem.h"
#include "farm/ui/FarmMenuView.h"
#include "farm/ui/FarmRecordDialog.h"
#include "base/WinApp.h"

namespace {
using editor::GamePlayEditorCommandType;
using farmui::Action;
using farmui::Label;
} // namespace

bool FarmRuntimeController::HandleNavigationRequest(const FarmRuntimeContext& s,
                                                    const farmui::Request& request, bool allowTransition) {
    switch (request.action) {
    case Action::SoilCare:
        open_ = true;
        page_ = kSoilCarePage;
        focusedItem_ = -1;
        status_ = Label::SoilCare;
        return true;
    case Action::Quality:
        if (request.argument < 0 || request.argument > 1)
            return true;
        open_ = true;
        page_ = request.argument == 1 ? kQualityHarvestPage : kQualityCurrentPage;
        focusedItem_ = -1;
        status_ = Label::Paused;
        return true;
    case Action::Menu:
        open_ = true;
        menuDetails_ = false;
        if (observation_)
            page_ = 3;
        else if (terrain_)
            page_ = 1;
        else if (page_ >= farmui::kMenuPageCount)
            page_ = 0;
        focusedItem_ = -1;
        s.farmCropSelectionSystem.Cancel();
        return true;
    case Action::MenuDetails:
        if (!open_ || pending_ != Action::None)
            return true;
        if (page_ == kHarvestInventoryPage && harvestDetails_) {
            harvestDetails_ = false;
            focusedItem_ = -1;
            status_ = Label::Ready;
            return true;
        }
        if (page_ >= farmui::kMenuPageCount) {
            page_ = 0;
            menuDetails_ = false;
        } else
            menuDetails_ = !menuDetails_;
        focusedItem_ = -1;
        status_ = Label::Ready;
        return true;
    case Action::AudioSettings:
        if (!open_ || pending_ != Action::None || page_ != farmui::kMenuSettingsPage)
            return true;
        if (!menuAudio_.GetFrame().saveFailed)
            menuAudio_.Initialize();
        {
            title::AudioSettingsInput toggle;
            toggle.toggle = true;
            (void)menuAudio_.Update(toggle);
        }
        focusedItem_ = -1;
        return true;
    case Action::ObserveField:
        EnterObservation(s);
        return true;
    case Action::ObserveExit:
        observation_ = false;
        pickingSlot_ = -1;
        paused_ = pauseBeforeObservation_;
        if (!s.host.IsFollowingPlayer())
            FrameFarm(s);
        return true;
    case Action::PickSlot:
        if (request.argument == -1) {
            pickingSlot_ = -1;
            return true;
        }
        if (request.argument < 0 || request.argument > 1 ||
            s.farmGrowthComparisonSystem.GetView(s.farmGrid).status == FarmComparisonStatus::Running)
            return true;
        EnterObservation(s);
        pickingSlot_ = request.argument;
        paused_ = true;
        return true;
    case Action::JumpSlot: {
        if (request.argument < 0 || request.argument > 1)
            return true;
        const auto comparison = s.farmGrowthComparisonSystem.GetView(s.farmGrid);
        const int index = comparison.rows[request.argument].tileIndex;
        if (comparison.status != FarmComparisonStatus::Invalidated && s.farmGrid.GetTile(index)) {
            s.farmGrid.SetSelectedIndex(index);
            pickingSlot_ = -1;
        }
        return true;
    }
    case Action::Close:
        if (open_ && page_ == kHarvestDisplayPage && pending_ == Action::None && allowTransition &&
            DeferScreenTransition(s, request))
            return true;
        saleReview_.Cancel();
        open_ = false;
        pending_ = Action::None;
        pendingExpansion_ = {};
        return true;
    case Action::StageGuide:
        if (pending_ != Action::None)
            return true;
        open_ = true;
        page_ = kStageGuidePage;
        focusedItem_ = -1;
        return true;
    case Action::Tab:
        if (open_ && page_ == kHarvestDisplayPage && allowTransition && DeferScreenTransition(s, request))
            return true;
        saleReview_.Cancel();
        page_ = std::clamp(request.argument, 0, farmui::kMenuPageCount - 1);
        menuDetails_ = false;
        focusedItem_ = -1;
        status_ = Label::Ready;
        if (terrain_ && page_ != 1)
            LeaveTerrain(s);
        if (page_ < 3 && observation_) {
            observation_ = false;
            pickingSlot_ = -1;
            paused_ = pauseBeforeObservation_;
            if (!s.host.IsFollowingPlayer())
                FrameFarm(s);
        }
        return true;
    case Action::Pause:
        paused_ = s.farmTimeAdvance.Read().held ? false : !paused_;
        s.farmTimeAdvance.Reset();
        if (!paused_)
            pickingSlot_ = -1;
        return true;
    case Action::Follow:
        s.host.SetUsePlayerCamera(true);
        open_ = false;
        return true;
    case Action::Overview: {
        if (FrameFarm(s))
            open_ = false;
        else
            status_ = Label::Failure;
        return true;
    }
    default:
        return false;
    }
}

bool FarmRuntimeController::HandleDocumentRequest(const FarmRuntimeContext& s,
                                                  const farmui::Request& request) {
    switch (request.action) {
    case Action::Load: {
        const auto& docs = s.farmDocumentSystem.GetDocuments();
        std::vector<std::string> names;
        for (const auto& doc : docs)
            names.push_back(doc.displayName + "  /  " + doc.savedAt);
        const auto result =
            farmui::ShowRecordDialog(s.window->GetHwnd(), farmui::RecordDialogMode::ProgressPicker, names);
        if (result.action != farmui::RecordDialogAction::Load || result.selected < 0 ||
            result.selected >= static_cast<int>(docs.size()))
            return true;
        documentIndex_ = result.selected;
        pendingDocumentId_ = docs[documentIndex_].id;
        pending_ = Action::Load;
        return true;
    }
    case Action::Restart:
        if (s.farmProgressionSystem.IsContestSeason() && contestOutcome_.GetFrame().season.finalized) {
            Execute(s, {Action::SeasonRetry});
            return true;
        }
        pending_ = request.action;
        open_ = true;
        return true;
    case Action::ReturnTitle:
    case Action::Exit:
        pending_ = request.action;
        open_ = true;
        return true;
    case Action::ChangePlayMode:
        if (!FarmProgressionSystem::ValidMode(static_cast<FarmProgressionMode>(request.argument)))
            return true;
        pendingPlayMode_ = request.argument;
        pending_ = request.action;
        open_ = true;
        return true;
    case Action::LayoutLibrary:
        s.host.RequestFarmLayoutLibrary();
        return true;
    case Action::FarmScenery:
        s.host.ChooseFarmScenery();
        return true;
    case Action::Previous:
    case Action::Next:
        documentIndex_ = farm::presentation::ListIndex(documentIndex_, s.farmDocumentSystem.GetDocuments().size(),
                                                        request.action == Action::Next ? 1 : -1);
        return true;
    case Action::Save:
    case Action::SaveCopy: {
        if (s.farmIrrigationPreviewSystem.IsActive()) {
            status_ = Label::Failure;
            return true;
        }
        editor::FarmDocumentCommand command{};
        command.type = request.action == Action::Save ? editor::FarmDocumentCommandType::Save
                                                      : editor::FarmDocumentCommandType::SaveAs;
        if (request.action == Action::SaveCopy) {
            const auto result = farmui::ShowRecordDialog(s.window->GetHwnd(), farmui::RecordDialogMode::Name,
                                                         {}, s.farmDocumentSystem.GetDisplayName());
            if (result.action != farmui::RecordDialogAction::SaveNew)
                return true;
            command.displayName = result.name;
        }
        const bool success = s.gamePlayEditorBridge.Execute(command);
        if (!success)
            farmui::RecordNotice(s.window->GetHwnd(), s.farmDocumentSystem.GetStatusMessage());
        status_ = success ? Label::Saved : Label::Failure;
        return true;
    }
    default:
        return false;
    }
}

void FarmRuntimeController::AcceptPendingRequest(const FarmRuntimeContext& s) {
    using C = editor::GamePlayEditorCommandType;
    bool success = false;
    const Action action = pending_;
    pending_ = Action::None;
    if (action == Action::None)
        return;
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
        pendingExpansion_ = {};
        focusedItem_ = -1;
#ifdef FARM_TERRACE_WORKSHOP
        status_ = expanded ? Label::Success : Label::DevelopmentChanged;
#else
        status_ = expanded ? Label::DevelopmentDone : Label::DevelopmentChanged;
#endif
        if (expanded) {
            sowing_.AfterExpansion(s.farmGrid.GetGeneration());
            diseaseLessons_.Expanded(s.farmGrid);
            progressLessons_.Expanded(farm::FarmProgressLessons::Inspect(s.farmGrid, s.farmEconomySystem,
                                                                         s.farmDateSystem.GetDay()));
            FrameFarm(s);
        }
        return;
    }
    if (action == Action::SeasonRetry) {
        if (!s.host.RetryCompletedSeason()) {
            seasonRetryFailed_ = true;
            pending_ = Action::SeasonRetry;
            focusedItem_ = -1;
            return;
        }
        contestPresentation_.Close();
        contestOutcome_.Reset();
        shop_.Close();
        s.farmGrowthComparisonSystem.Reset();
        s.host.InitializeTimeline();
        flow_.Reset();
        open_ = false;
        paused_ = false;
        observation_ = false;
        terrain_ = false;
        pickingSlot_ = -1;
        brush_ = 0;
        page_ = 0;
        focusedItem_ = -1;
        seasonRetryFailed_ = false;
        status_ = Label::Success;
        return;
    }
    if (action == Action::ReturnTitle) {
        flow_.RequestTitle();
        arrivalAudio_.Update({}, false, true);
        return;
    }
    if (action == Action::ChangePlayMode) {
        editor::GamePlayEditorCommand command{};
        command.type = C::SetFarmProgressionMode;
        command.farmGeneration = s.farmGrid.GetGeneration();
        command.progressionMode = static_cast<FarmProgressionMode>(pendingPlayMode_);
        success = s.gamePlayEditorBridge.Execute(command);
        if (success) {
            flow_.Reset();
            contestOutcome_.Reset();
            open_ = false;
            observation_ = false;
            terrain_ = false;
            pickingSlot_ = -1;
            paused_ = false;
            focusedItem_ = -1;
            s.farmCropSelectionSystem.Cancel();
        }
        status_ = success ? Label::Success : Label::Failure;
        return;
    }
    if (action == Action::SubmitContest) {
        editor::GamePlayEditorCommand command{};
        command.type = C::SubmitContestHarvest;
        command.farmGeneration = s.farmGrid.GetGeneration();
        command.harvestRecordId = pendingSubmission_.argument;
        command.inventoryGeneration = pendingSubmission_.inventoryGeneration;
        command.contestDay = pendingContestDay_;
        success = s.gamePlayEditorBridge.Execute(command);
        status_ = success ? Label::ContestSubmitted : Label::Failure;
        if (success) {
            page_ = kContestResultsPage;
            for (int i = 0; i < static_cast<int>(FarmContestEntrySystem::kContestDays.size()); ++i)
                if (FarmContestEntrySystem::kContestDays[i] == pendingContestDay_)
                    OpenContestDetail(s, i, false);
        }
        pendingSubmission_ = {};
        pendingContestDay_ = 0;
        focusedItem_ = -1;
        return;
    }
    if (action == Action::Exit) {
        PostQuitMessage(0);
        return;
    }
    s.farmIrrigationPreviewSystem.Cancel();
    s.farmCropSelectionSystem.Cancel();
    brush_ = 0;
    if (action == Action::Restart)
        success = s.host.ResetFarmSession();
    else {
        editor::FarmDocumentCommand command{};
        command.type = editor::FarmDocumentCommandType::Load;
        command.documentId = pendingDocumentId_;
        success = s.gamePlayEditorBridge.Execute(command);
    }
    if (success) {
        contestOutcome_.Reset();
        contestPresentation_.Close();
        s.farmGrowthComparisonSystem.Reset();
        s.host.InitializeTimeline();
        flow_.Reset();
        open_ = false;
        observation_ = false;
        terrain_ = false;
        pickingSlot_ = -1;
        paused_ = false;
        status_ = action == Action::Restart ? Label::Success : Label::Loaded;
    } else
        status_ = Label::Failure;
    return;
}
