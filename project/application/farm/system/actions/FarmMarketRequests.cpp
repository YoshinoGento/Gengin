#include "farm/system/FarmRuntimeController.h"
#include "farm/system/FarmRuntimeContext.h"
#include "editor/GamePlayEditorBridge.h"
#include "farm/system/FarmProgressionSystem.h"
#include "farm/system/FarmContestDaySystem.h"
#include "farm/render/FarmSeedShopRenderer.h"
#include "farm/ui/FarmQualityView.h"

namespace {
using editor::GamePlayEditorCommandType;
using farmui::Action;
using farmui::Label;
} // namespace

bool FarmRuntimeController::HandleShopRequest(const FarmRuntimeContext& s, const farmui::Request& request,
                                              bool allowTransition) {
    switch (request.action) {
    case Action::ShopSelect:
    case Action::ShopProduct:
        shop_.Select(request.argument);
        return true;
    case Action::ShopQuantity:
        shop_.ChangeQuantity(request.argument);
        return true;
    case Action::ShopReview:
        shop_.BeginConfirmation(s.farmEconomySystem);
        return true;
    case Action::ShopCancel:
        shop_.CancelConfirmation();
        return true;
    case Action::ShopClose:
        if (!shop_.IsOpen())
            return true;
        if (allowTransition && DeferScreenTransition(s, request))
            return true;
        shop_.Close();
        if (homeHint_.step == farm::home::Step::BuySeed || homeHint_.step == farm::home::Step::Sow)
            GuideSeedForBed(s, homeHint_.tile, homeHint_.generation);
        return true;
    case Action::ShopConfirm: {
        if (s.farmProgressionSystem.IsCleared() || s.farmIrrigationPreviewSystem.IsActive()) {
            shop_.Close();
            return true;
        }
        const auto result = shop_.Confirm(s.farmEconomySystem);
        if (result.Succeeded()) {
            if (shop_.Selection() != shop_.kFungicideProduct) {
                sowing_.Bought(result);
                s.farmCropSelectionSystem.SetSelectedCrop(result.crop);
                s.farmFeedbackSystem.ShowSeedPurchased(result.crop, result.purchasedCount, result.spentMoney);
                if (homeHint_.step == farm::home::Step::BuySeed || homeHint_.step == farm::home::Step::Sow)
                    GuideSeedForBed(s, homeHint_.tile, homeHint_.generation);
            }
            s.farmDocumentSystem.MarkDirty();
        }
        return true;
    }
    case Action::OpenSeedShop:
        if (shop_.IsOpen() || observation_ || terrain_ || pending_ != Action::None ||
            flow_.BlocksSimulation() || s.farmProgressionSystem.IsCleared() ||
            s.farmIrrigationPreviewSystem.IsActive() || s.farmCropSelectionSystem.IsOpen())
            return true;
        if (!s.farmSeedShopRenderer.IsReady()) {
            status_ = Label::Failure;
            return true;
        }
        if (allowTransition && DeferScreenTransition(s, request))
            return true;
        shop_.Open(homeHint_.step == farm::home::Step::BuySeed ? homeHint_.crop
                                                               : s.farmCropSelectionSystem.GetSelectedCrop());
        open_ = false;
        focusedItem_ = -1;
        return true;
    default:
        return false;
    }
}

bool FarmRuntimeController::HandleContestRequest(const FarmRuntimeContext& s, const farmui::Request& request,
                                                 bool allowTransition) {
    using C = editor::GamePlayEditorCommandType;
    switch (request.action) {
    case Action::ExhibitionOpen:
        exhibition_.Open();
        focusedItem_ = -1;
        return true;
    case Action::ContestReveal:
    case Action::ContestTab:
    case Action::ContestSizeTarget:
    case Action::ContestExplanation:
    case Action::ContestDetailClose:
        ApplyContestDetailRequest(request);
        return true;
    case Action::ContestOutcomeReveal:
        contestOutcome_.Reveal();
        focusedItem_ = -1;
        return true;
    case Action::ContestMissedContinue:
        if (contestOutcome_.AcknowledgeMissed(request.argument))
            focusedItem_ = -1;
        return true;
    case Action::ContestOutcome:
        if (contestOutcome_.GetFrame().season.finalized) {
            open_ = true;
            page_ = kContestOutcomePage;
            focusedItem_ = -1;
        }
        return true;
    case Action::SeasonRetry:
        if (!s.farmProgressionSystem.IsContestSeason() || !contestOutcome_.GetFrame().season.finalized)
            return true;
        pending_ = Action::SeasonRetry;
        page_ = kContestOutcomePage;
        open_ = true;
        seasonRetryFailed_ = false;
        focusedItem_ = -1;
        return true;
    case Action::ContestDetail:
        if (pending_ == Action::None &&
            ((open_ && (page_ == kContestResultsPage || page_ == kContestOutcomePage)) ||
             flow_.GetPhase() == FarmPlayFlow::Phase::Result))
            OpenContestDetail(s, request.argument, true);
        return true;
    case Action::ContestDayReview:
    case Action::ContestDayPrepare:
    case Action::ContestDayResume: {
        editor::GamePlayEditorCommand command{};
        command.type = C::AcknowledgeContestDay;
        command.farmGeneration = s.farmGrid.GetGeneration();
        command.contestDay = request.argument;
        if (!s.gamePlayEditorBridge.Execute(command))
            return true;
        dueContestDay_ = s.farmContestDaySystem.PendingDay();
        if (terrain_)
            LeaveTerrain(s);
        observation_ = false;
        pickingSlot_ = -1;
        s.farmCropSelectionSystem.Cancel();
        pending_ = Action::None;
        paused_ = request.action != Action::ContestDayResume;
        if (!paused_)
            s.farmTimeAdvance.Reset();
        open_ = request.action == Action::ContestDayReview;
        if (open_)
            page_ = kContestEntryPage;
        status_ = paused_ ? Label::Paused : Label::Ready;
        focusedItem_ = -1;
        return true;
    }
    case Action::HarvestDisplay:
        if (pending_ != Action::None || s.farmIrrigationPreviewSystem.IsActive() ||
            s.host.IsTimelineScrubbing() || !s.farmSeedShopRenderer.IsReady())
            return true;
        if (open_ && page_ == kHarvestDisplayPage)
            return true;
        if (allowTransition && DeferScreenTransition(s, request))
            return true;
        open_ = true;
        page_ = kHarvestDisplayPage;
        harvestDisplay_.Reset();
        focusedItem_ = -1;
        return true;
    case Action::HarvestDisplaySelect:
        if (open_ && page_ == kHarvestDisplayPage && pending_ == Action::None)
            static_cast<void>(
                harvestDisplay_.Select(s.farmEconomySystem, request.argument, request.inventoryGeneration));
        return true;
    case Action::HarvestDisplayPage:
        if (open_ && page_ == kHarvestDisplayPage && pending_ == Action::None) {
            harvestDisplay_.MovePage(s.farmEconomySystem, request.argument);
            focusedItem_ = -1;
        }
        return true;
    case Action::HarvestInventory:
        if (open_ && page_ == kHarvestDisplayPage && allowTransition && DeferScreenTransition(s, request))
            return true;
        saleReview_.Reset();
        harvestDetails_ = false;
        open_ = true;
        page_ = kHarvestInventoryPage;
        harvestPage_ = 0;
        focusedItem_ = -1;
        status_ = Label::Ready;
        return true;
    case Action::ContestPreview:
        if (!open_) {
            if (request.argument != 1 || !view_.shortGoal || flow_.BlocksSimulation() || terrain_ ||
                observation_ || pending_ != Action::None || HasBlockingContestNotice() ||
                !s.farmProgressionSystem.IsContestSeason())
                return true;
            open_ = true;
            page_ = kContestEntryPage;
            focusedItem_ = -1;
            status_ = Label::Ready;
            return true;
        }
        if (page_ == kStageGuidePage) {
            if (request.argument != 1 ||
                !FarmContestSeasonSystem::Next(s.farmDateSystem.GetDay(), contestOutcome_.GetFrame().season)
                     .day)
                return true;
        } else if (page_ != kHarvestDisplayPage && page_ != kHarvestInventoryPage &&
                   page_ != kContestPreviewPage && page_ != kContestEntryPage && page_ != kContestResultsPage)
            return true;
        if (request.argument != 0 && request.argument != 1)
            return true;
        if (page_ == kHarvestDisplayPage && allowTransition && DeferScreenTransition(s, request))
            return true;
        page_ = request.argument == 1 ? kContestEntryPage : kContestPreviewPage;
        focusedItem_ = -1;
        return true;
    case Action::ContestResults:
        if (!open_ || (page_ != kContestEntryPage &&
                       (page_ != kStageGuidePage || !s.farmProgressionSystem.IsContestSeason()) &&
                       (page_ != kHarvestInventoryPage || harvestDetails_)))
            return true;
        page_ = kContestResultsPage;
        focusedItem_ = -1;
        return true;
    case Action::SubmitContest:
        if (!open_ || page_ != kContestEntryPage || pending_ != Action::None ||
            FarmContestSubmissionSystem::Evaluate(s.farmEconomySystem, s.farmDateSystem.GetDay()) !=
                FarmContestSubmissionStatus::Ready)
            return true;
        pending_ = Action::SubmitContest;
        pendingSubmission_ = request;
        pendingContestDay_ = s.farmDateSystem.GetDay();
        focusedItem_ = -1;
        return true;
    case Action::HarvestPage:
        if (page_ == kHarvestInventoryPage && (request.argument == -1 || request.argument == 1)) {
            const int pages = farmui::HarvestInventoryViewState::PageCount(static_cast<int>(s.farmEconomySystem.GetHarvestRecordCount()));
            harvestPage_ = farm::presentation::ListIndex(harvestPage_, pages, request.argument);
        }
        return true;
    case Action::ProtectHarvest:
    case Action::UnprotectHarvest: {
        if (!open_ || (page_ != kHarvestInventoryPage && page_ != kHarvestDisplayPage))
            return true;
        editor::GamePlayEditorCommand command{};
        command.type = C::SetHarvestProtection;
        command.farmGeneration = s.farmGrid.GetGeneration();
        command.harvestRecordId = request.argument;
        command.inventoryGeneration = request.inventoryGeneration;
        command.harvestProtected = request.action == Action::ProtectHarvest;
        const bool ok = s.gamePlayEditorBridge.Execute(command);
        status_ = !ok                                                  ? Label::Failure
                  : page_ == kHarvestInventoryPage && !harvestDetails_ ? Label::Ready
                                                                       : Label::ProtectionCommitted;
        return true;
    }
    case Action::ReserveContestHarvest:
    case Action::CancelContestReservation: {
        if (!open_)
            return true;
        if (page_ == kContestEntryPage) {
            const auto desk =
                FarmContestSubmissionSystem::InspectDesk(s.farmEconomySystem, s.farmDateSystem.GetDay());
            if (request.action != Action::ReserveContestHarvest || pending_ != Action::None ||
                s.farmProgressionSystem.IsCleared() ||
                desk.stage != FarmContestSubmissionSystem::EntryStage::Held ||
                desk.recordId != request.argument)
                return true;
        } else if (page_ != kHarvestInventoryPage && page_ != kHarvestDisplayPage)
            return true;
        editor::GamePlayEditorCommand command{};
        command.type = request.action == Action::ReserveContestHarvest ? C::ReserveContestHarvest
                                                                       : C::CancelContestReservation;
        command.farmGeneration = s.farmGrid.GetGeneration();
        command.harvestRecordId = request.argument;
        command.inventoryGeneration = request.inventoryGeneration;
        status_ = s.gamePlayEditorBridge.Execute(command) ? Label::ContestChanged : Label::Failure;
        return true;
    }
    default:
        return false;
    }
}
