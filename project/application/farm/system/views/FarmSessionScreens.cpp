#include "farm/system/FarmRuntimeController.h"
#include "farm/system/FarmRuntimeContext.h"
#include "farm/system/FarmProgressionSystem.h"
#include "farm/system/FarmIrrigationPreviewSystem.h"
#include "farm/system/views/FarmViewQueries.h"
#include "farm/render/FarmSeedShopRenderer.h"
#include "farm/system/FarmContestDaySystem.h"
#include "farm/ui/FarmPlayFlowView.h"
#include "farm/ui/FarmCanalLessonView.h"
#include "farm/ui/FarmContestDetailView.h"
#include "farm/ui/FarmContestOutcomeView.h"
#include "farm/ui/FarmSeedShopView.h"
#include "farm/ui/FarmHarvestDisplayView.h"

namespace {
using farmui::Action;
using farmui::Label;
} // namespace

void FarmRuntimeController::BuildGuideScreen() {
    if (waterDemo_)
        farmui::BuildWaterDemo(view_, waterDemo_->frame);
    else {
        farmui::BuildControlGuide(view_, *controlGuide_);
        if (ui_.HasWaterDemo()) {
            view_.demoAvailable = true;
            view_.Add(farmui::Label::Ready, farmui::GuideLayout::demoEntry, {farmui::Action::WaterDemoOpen});
        }
    }
}

void FarmRuntimeController::BuildLessonScreen(const FarmRuntimeContext &s) {
    if (lesson_->HoePractice() != farm::FarmCanalLessonSystem::HoeStep::Off) {
        using H = farm::FarmCanalLessonSystem::HoeStep;
        const auto step = lesson_->HoePractice();
        if (contestPresentation_.Active()) {
            const auto frame = contestPresentation_.GetFrame();
            farmui::BuildContestDetailView(view_, frame, Label::DisplayReview);
            if (farm::presentation::OffersHeightPractice(frame))
                view_.Add(Label::PracticeTryHeight, {574, 100, 376, 48}, {Action::LessonField});
        } else if (step == H::ConfirmSubmission) {
            view_.modal = true;
            farmui::BuildContestSubmissionConfirm(view_, lesson_->PendingTomato());
            view_.Add(Label::StartSkip, {1052, 24, 202, 50}, {Action::LessonExit});
        } else if (step == H::ContestDesk) {
            const auto desk = lesson_->ReadPracticeDesk();
            farmui::BuildContestEntryView(
                view_, desk.entry, FarmContestSubmissionSystem::Evaluate(lesson_->Economy(), lesson_->PracticeDay()),
                {Action::SubmitContest, desk.recordId, lesson_->Economy().GetInventoryGeneration()}, desk.stage,
                {Action::ReserveContestHarvest, desk.recordId, lesson_->Economy().GetInventoryGeneration()}, true);
        } else if (step == H::Shelf || step == H::ShelfChecked)
            farmui::BuildHarvestDisplayView(view_, lesson_->ReadPracticeShelf(), step == H::ShelfChecked,
                                            step == H::Shelf                 ? farmui::ShelfVisit::FindHarvest
                                            : lesson_->PracticeHarvestHeld() ? farmui::ShelfVisit::Held
                                                                             : farmui::ShelfVisit::Checked);
        else
            farmui::BuildHoePracticeView(view_, *lesson_, lessonDevice_, shopKeyFocus_);
        if ((step == H::Picked || step == H::Shelf || step == H::ShelfChecked || step == H::ContestDesk ||
             step == H::ConfirmSubmission || lesson_->ShowsPracticeSpeed()))
            view_.MarkFocused(focusedItem_);
        if (step == H::EquipBasket || step == H::PickRipe || step == H::Picked) {
            AppendFocusBedMeter(s, lesson_->Target());
            AppendFocusBedMeter(s, farm::FarmCanalLessonSystem::kHarvestExample);
        } else if (step == H::ChooseTomatoBed) {
            const int index = lesson_->Target();
            farmui::BuildTomatoBedReadout(view_, *lesson_, index);
            if (index >= 0)
                AppendFocusBedMeter(s, index);
        } else if (lesson_->ShowsPracticeSpeed() || lesson_->PinsWaterMeter())
            AppendFocusBedMeter(s, lesson_->Target());
        else if (lesson_->HoePractice() == farm::FarmCanalLessonSystem::HoeStep::ReadWater)
            AppendFocusBedMeter(s);
        return;
    }
    farmui::BuildCanalLessonView(view_, lesson_->Read(), lessonDevice_);
    AppendFocusBedMeter(s);
}

void FarmRuntimeController::BuildContestScreen(const FarmRuntimeContext &s, FarmContestOutcomeSystem::Notice notice) {
    Label fieldCondition = Label::Ready;
    if (notice == FarmContestOutcomeSystem::Notice::DueToday && !contestPresentation_.Active()) {
        const auto issues = diseaseLessons_.Inspect(s.farmGrid);
        const bool pests = s.farmProgressionSystem.PestsEnabled() && issues.pests > 0;
        fieldCondition = pests && issues.urgent >= 0 ? Label::FairBoth
                         : pests                     ? Label::FairPests
                         : issues.urgent >= 0        ? Label::FairMold
                         : issues.waiting >= 0       ? Label::FairRecovering
                                                     : Label::Ready;
    }
    if (farmui::BuildContestScreenView(view_, notice, contestOutcome_, contestPresentation_,
                                       s.farmEconomySystem.GetContestResults(), dueContestDay_, seasonRetryFailed_,
                                       fieldCondition)) {
        view_.MarkFocused(focusedItem_);
    }
}

void FarmRuntimeController::BuildProgressScreen(const FarmRuntimeContext &s) {
    if (flow_.GetPhase() == FarmPlayFlow::Phase::Starting) {
        farmui::BuildFarmStartView(view_, startPresentation_.GetFrame(), s.host.BuildFarmHUDViewData());
        return;
    }
    if (s.farmProgressionSystem.IsContestSeason() && flow_.GetPhase() == FarmPlayFlow::Phase::Result)
        farmui::BuildSeasonEndView(
            view_, s.farmEconomySystem.GetContestResults(),
            FarmContestSeasonSystem::Evaluate(s.farmDateSystem.GetDay(), s.farmEconomySystem.GetContestResults()),
            FarmContestGoalSystem::Evaluate(s.farmDateSystem.GetDay(), s.farmEconomySystem.GetContestResults(),
                                            s.farmProgressionSystem.StagePolicy().enabled));
    else
        farmui::BuildPlayFlowView(view_, flow_.GetPhase(), s.host.BuildFarmHUDViewData(),
                                  s.farmProgressionSystem.StagePolicy().enabled, mainGameOnly_, OffersCanalLesson(s),
                                  OffersFirstCrop(s));
    view_.MarkFocused(focusedItem_);
}

void FarmRuntimeController::BuildShopScreen(const FarmRuntimeContext &s) {
    using V = farmui::SeedShopVisit;
    V visit = homeHint_.step == farm::home::Step::BuySeed ? V::FirstSeed
              : homeHint_.step == farm::home::Step::Sow   ? V::ReturnToBed
                                                          : V::Normal;
    if (s.farmDateSystem.GetDay() == 1 && sowing_.FirstBed(s.farmGrid) >= 0)
        visit = s.farmEconomySystem.GetSeedCount(farm::CropType::Carrot) > 0 ? V::ReturnToBed : V::FirstSeed;
    farmui::BuildSeedShopView(view_, shop_, s.farmEconomySystem, visit,
                              progressLessons_.CropHint(FarmSeedShopSystem::Product(shop_.Selection()), sowing_));
}
