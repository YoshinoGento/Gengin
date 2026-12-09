#pragma once
#include "farm/ui/FarmRuntimeUI.h"
#include "farm/system/FarmCropQualitySystem.h"
#include "farm/system/FarmContestJudgeSystem.h"
#include "farm/system/FarmContestEntrySystem.h"
#include "farm/system/FarmContestSubmissionSystem.h"
#include "farm/system/FarmContestSeasonSystem.h"
#include "farm/system/FarmContestGoalSystem.h"
#include "farm/system/FarmContestPresentationSystem.h"
#include <cstdio>

namespace farmui {
struct CropLabels { Label name; Label reservation; };
inline CropLabels LabelsForCrop(farm::CropType crop) noexcept {
    static constexpr std::array rows{
        CropLabels{Label::Turnip, Label::ContestTurnip},
        CropLabels{Label::Carrot, Label::ContestCarrot},
        CropLabels{Label::Tomato, Label::ContestTomato},
        CropLabels{Label::Pumpkin, Label::ContestPumpkin},
    };
    static_assert(rows.size() == farm::kFarmCropTypeCount);
    const int slot = farm::ToCropSlot(crop);
    return slot < 0 ? CropLabels{Label::NoCrop, Label::ContestNone} : rows[slot];
}
inline Label CropLabel(farm::CropType crop) noexcept {
    return LabelsForCrop(crop).name;
}
inline std::string CropSizeText(const FarmCropSizeResult& size) {
    if (!size.known || !size.IsConsistent()) return "--";
    char buffer[16]{};
    std::snprintf(buffer, sizeof(buffer), "%.2fx", static_cast<double>(size.multiplier));
    return buffer;
}
struct HarvestInventoryViewState {
    static constexpr int kRows = 2;
    static constexpr int PageCount(int records) noexcept { return records > 0 ? 1 + (records - 1) / kRows : 1; }
    struct Row { FarmCropQualityResult quality{}; int quantity = 0; int id = 0; bool saleProtected = false; bool canReserve = false; int harvestedDay = 0; bool metGoal=false; };
    std::array<Row, kRows> rows{};
    int rowCount = 0;
    int page = 0, pages = 1, records = 0, capacity = 0, unknownCount = 0;
    int protectedCount = 0;
    std::uint64_t inventoryGeneration = 0;
    bool canChangeProtection = false;
    int contestReservationId = 0;
    farm::CropType reservedCrop = farm::CropType::None;
};

inline Label ContestReservationLabel(farm::CropType crop) noexcept {
    return LabelsForCrop(crop).reservation;
}

// The HUD toast owns this area until it expires; status is rebuilt from current values.
inline void BuildPlayCropStatusView(View& view, bool feedbackVisible, int protectedCount,
    farm::CropType reservedCrop, const FarmCropSizeResult* size) {
    view.feedback = feedbackVisible;
    if (feedbackVisible) return;
    if (size) view.Metric(Label::SizeForecast, {350,82,508,38}, 340, CropSizeText(*size));
    if (protectedCount > 0)
        view.Metric(Label::ProtectedCropCount, {350,126,508,38}, 340, std::to_string(protectedCount));
    if (farm::IsPlantableCrop(reservedCrop))
        view.Add(ContestReservationLabel(reservedCrop), {350,170,508,38});
}

inline void BuildHarvestInventoryView(View& view, const HarvestInventoryViewState& state) {
    char value[96]{};
    view.Add(Label::HarvestInventory, {176,130,480,42});
    view.Add(ContestReservationLabel(state.reservedCrop), {670,130,426,42});
    std::snprintf(value, sizeof(value), "%d / %d", state.records, state.capacity);
    view.Metric(Label::HarvestCount, {176,174,920,38}, 480, value);
    view.Add(Label::HarvestColumns, {296,216,800,32});
    for (int i = 0; i < std::clamp(state.rowCount, 0, HarvestInventoryViewState::kRows); ++i) {
        const auto& row = state.rows[i];
        const auto grams=FarmContestComparisonSystem::ToGrams(row.quality.crop,row.quality.harvestSize.multiplier);
        const auto mass=row.quality.harvestSize.known && grams>0 ? std::to_string(grams)+"g" : "--";
        std::snprintf(value, sizeof(value), "%s / %d / %d / %dG",mass.c_str(),row.quantity,row.quality.score,row.quality.salePrice);
        view.Metric(CropLabel(row.quality.crop),
            {176,248.0f+i*88,920,38}, 120, value);
        const bool reserved = row.id > 0 && row.id == state.contestReservationId;
        view.Add(row.saleProtected ? Label::HarvestProtected : row.metGoal ? Label::HoldGoalWeight : Label::HarvestProtect,
            {176,286.0f+i*88,200,38},
            {row.saleProtected ? Action::UnprotectHarvest : Action::ProtectHarvest, row.id, state.inventoryGeneration},
            state.canChangeProtection && row.id > 0 && !reserved, row.saleProtected);
        view.Add(reserved ? Label::ContestCancel : row.canReserve ? Label::ContestReserve : Label::ContestEligibility,
            {396,286.0f+i*88,340,38},
            {reserved ? Action::CancelContestReservation : Action::ReserveContestHarvest, row.id, state.inventoryGeneration},
            state.canChangeProtection && row.id > 0 && (reserved || row.canReserve), reserved);
        if (row.harvestedDay > 0)
            view.Metric(Label::HarvestDay, {756,286.0f+i*88,340,38}, 96, std::to_string(row.harvestedDay));
        else view.Add(Label::HarvestDayUnknown, {756,286.0f+i*88,340,38});
    }
    if (state.rowCount == 0) view.Add(Label::HarvestEmpty, {176,276,920,38});
    view.Add(Label::HarvestPrevious, {176,438,300,44}, {Action::HarvestPage,-1}, state.page > 0);
    view.Add(Label::HarvestNext, {796,438,300,44}, {Action::HarvestPage,1}, state.page + 1 < state.pages);
    std::snprintf(value, sizeof(value), "%d / %d", state.page + 1, state.pages);
    view.Metric(Label::HarvestPageNumber, {496,438,280,44}, 140, value);
    view.Metric(Label::HarvestUnknown, {176,490,460,38}, 260, std::to_string(state.unknownCount));
    view.Metric(Label::ProtectedCropCount, {676,490,420,38}, 250, std::to_string(state.protectedCount));
    view.Add(Label::ContestPreview, {176,534,920,38}, {Action::ContestPreview});
    view.Add(state.records >= state.capacity ? Label::HarvestFull :
        state.unknownCount > 0 ? Label::HarvestLegacyNotice : Label::ContestNotice, {176,578,920,38});
}

inline void BuildContestJudgeView(View& view, const FarmContestJudgeResult& result) {
    view.Heading(Label::ContestPreviewTitle, {176,130,550,42});
    view.Add(Label::ContestPeriod, {766,130,330,42}, {Action::ContestPreview,1});
    view.Add(ContestReservationLabel(result.crop), {176,184,550,38});
    view.Add(Label::HarvestInventory, {766,184,330,38}, {Action::HarvestInventory});
    if (!result.IsValid()) {
        view.Add(result.issue == FarmContestJudgeIssue::NoReservation ? Label::ContestNotReserved : Label::ContestInvalid,
            {176,270,920,42});
    } else {
        char value[96]{};
        std::snprintf(value, sizeof(value), "%d / 100", result.recordedQuality);
        view.Metric(Label::ContestRecordedQuality, {176,238,920,38}, 540, value);
        std::snprintf(value, sizeof(value), "%d / %d", result.qualityPoints, result.rules.qualityPoints);
        view.Metric(Label::ContestQualityPoints, {176,282,920,38}, 540, value);
        std::snprintf(value, sizeof(value), "%.2fx", static_cast<double>(result.recordedSize));
        view.Metric(Label::SizeRecorded, {176,326,920,38}, 540, value);
        std::snprintf(value, sizeof(value), "%d / %d", result.sizePoints, result.rules.sizePoints);
        view.Metric(Label::ContestSizePoints, {176,370,920,38}, 540, value);
        std::snprintf(value, sizeof(value), "%d / 100", result.totalPoints);
        view.Metric(Label::ContestTotal, {176,414,920,42}, 540, value);
        std::snprintf(value, sizeof(value), "%.2fx - %.2fx", static_cast<double>(result.rules.sizeMinimum),
            static_cast<double>(result.rules.sizeMaximum));
        view.Metric(Label::ContestSizeRange, {176,466,920,38}, 540, value);
        view.Add(result.partialQuality ? Label::HintPartialRecord : Label::ContestRounding, {176,510,920,38});
    }
    view.Add(Label::ContestPreviewNotice, {176,568,920,38});
}

inline Label ContestEntryLabel(FarmContestEntryIssue issue) noexcept {
    switch (issue) {
    case FarmContestEntryIssue::Eligible: return Label::EntryEligible;
    case FarmContestEntryIssue::InvalidDay: return Label::EntryInvalidDay;
    case FarmContestEntryIssue::SeasonEnded: return Label::EntrySeasonEnded;
    case FarmContestEntryIssue::NoReservation: return Label::ContestNotReserved;
    case FarmContestEntryIssue::InvalidRecord: return Label::ContestInvalid;
    case FarmContestEntryIssue::UnknownHarvestDay: return Label::EntryUnknownDay;
    case FarmContestEntryIssue::FutureHarvestDay: return Label::EntryFutureDay;
    case FarmContestEntryIssue::OutsidePeriod: return Label::EntryOutsidePeriod;
    default: return Label::ContestInvalid;
    }
}

inline void BuildContestDayNoticeView(View& view, int day,Label fieldCondition=Label::Ready) {
    view.modal = true;
    view.Heading(Label::ContestDayTitle, {176,150,920,48});
    view.Metric(Label::EntryContestDay, {176,216,920,42}, 540, std::to_string(day));
    view.Add(Label::ContestDayStopped, {176,278,920,42});
    view.Add(Label::ContestDayDeadline, {176,338,920,42});
    view.Add(Label::ContestDayReview, {176,422,450,48}, {Action::ContestDayReview,day});
    view.Add(Label::ContestDayPrepare, {646,422,450,48}, {Action::ContestDayPrepare,day});
    view.Add(Label::ContestDayResume, {176,496,920,48}, {Action::ContestDayResume,day});
    if (fieldCondition!=Label::Ready) view.Add(fieldCondition,{176,562,920,38});
}

inline Label ContestSubmissionLabel(FarmContestSubmissionStatus status) noexcept {
    switch (status) {
    case FarmContestSubmissionStatus::Ready: return Label::SubmitContest;
    case FarmContestSubmissionStatus::AlreadySubmitted: return Label::ContestSubmitted;
    case FarmContestSubmissionStatus::NotContestDay: return Label::ContestDayOnly;
    default: return Label::ContestCannotSubmit;
    }
}

inline void BuildContestSubmissionConfirm(View& view,const FarmEconomySystem::HarvestRecord* reserved) {
    view.Add(Label::ContestSubmitConfirm,{256,250,760,54});
    if (reserved) view.Metric(Label::ContestSubmitAccept,{256,342,360,56},215,
        std::to_string(FarmContestComparisonSystem::ToGrams(reserved->quality.crop,reserved->quality.harvestSize.multiplier))+" g",{Action::Accept});
    else view.Add(Label::ContestInvalid,{256,342,360,56},{Action::Accept},false);
    view.Add(Label::Cancel,{648,342,360,56},{Action::Cancel});
}

inline void BuildContestEntryView(View& view, const FarmContestEntryResult& result,
    FarmContestSubmissionStatus submission = FarmContestSubmissionStatus::NotContestDay, const Request& submitRequest = {},
    FarmContestSubmissionSystem::EntryStage stage=FarmContestSubmissionSystem::EntryStage::None, const Request& nominate={}, bool practice=false) {
    using Stage=FarmContestSubmissionSystem::EntryStage;
    view.Heading(Label::DeskTitle, {176,130,550,42});
    if (practice) view.modal=true;
    else view.Add(Label::EntryBackToScore, {766,130,330,42}, {Action::ContestPreview,0});
    view.Metric(Label::TrialDay, {176,184,920,38}, 540,
        result.currentDay > 0 ? std::to_string(result.currentDay) : "--");
    view.Metric(Label::EntryContestDay, {176,228,920,38}, 540,
        result.HasContest() ? std::to_string(result.contestDay) : "--");
    if (result.carried) view.Add(Label::CarryEntry,{176,272,920,38});
    else view.Metric(Label::EntryPeriodRange, {176,272,920,38}, 540,
        result.HasContest() ? std::to_string(result.firstHarvestDay)+" - "+std::to_string(result.contestDay) : "--");
    view.Metric(Label::EntryDaysRemaining, {176,316,920,38}, 540,
        result.HasContest() ? std::to_string(result.daysRemaining) : "--");
    if (result.size.known) view.Metric(CropLabel(result.crop),{176,360,550,38},224,
        std::to_string(FarmContestComparisonSystem::ToGrams(result.crop,result.size.multiplier))+" g");
    else view.Add(stage!=Stage::None ? CropLabel(result.crop) : ContestReservationLabel(result.crop), {176,360,550,38});
    if (practice) {
        if (stage!=Stage::Submitted) view.Add(Label::HarvestDisplay,{766,360,330,38},{Action::HarvestDisplay});
    }
    else view.Add(Label::HarvestInventory, {766,360,330,38}, {Action::HarvestInventory});
    view.Metric(Label::HarvestDay, {176,404,920,38}, 540,
        result.harvestedDay > 0 ? std::to_string(result.harvestedDay) : "--");
    view.Add(submission == FarmContestSubmissionStatus::AlreadySubmitted ? Label::ContestSubmitted :
        stage==Stage::Held ? Label::DeskHeldStatus :
        stage==Stage::Nominated ? Label::DeskChosenStatus :
        ContestEntryLabel(result.issue), {176,456,920,42});
    if (stage==Stage::Held)
        view.Add(Label::DeskChoose,{176,512,450,42},nominate,nominate.action!=Action::None);
    else if (!practice || stage!=Stage::Submitted)
        view.Add(ContestSubmissionLabel(submission), {176,512,450,42}, submitRequest,
            submission==FarmContestSubmissionStatus::Ready && submitRequest.action==Action::SubmitContest);
    if (!practice || stage==Stage::Submitted) view.Add(Label::ContestResults, {646,512,450,42}, {Action::ContestResults});
    view.Add(stage==Stage::Submitted ? (practice ? Label::PracticeFiled : Label::DeskReceipt) :
        stage==Stage::Nominated && result.daysRemaining>0 ? Label::DeskReturn :
        practice && submission==FarmContestSubmissionStatus::Ready ? Label::PracticeTodayDesk :
        stage==Stage::Held ? Label::DeskChooseNote : Label::ContestSubmissionNotice, {176,568,920,38});
    if (practice) {
        if (stage==Stage::Nominated && result.daysRemaining>0)
            view.Add(Label::PracticeToContestDay,{766,622,330,44},{Action::LessonAgain});
        if (stage==Stage::Submitted) view.Add(Label::PracticeShelfFinish,{766,622,330,44},{Action::LessonExit});
        view.Add(Label::StartSkip,{1052,24,202,50},{Action::LessonExit});
    }
}

inline Label ContestEventLabel(FarmContestEventStatus status) noexcept {
    switch (status) {
    case FarmContestEventStatus::Upcoming: return Label::ContestUpcoming;
    case FarmContestEventStatus::Open: return Label::ContestOpen;
    case FarmContestEventStatus::Submitted: return Label::ContestEntered;
    case FarmContestEventStatus::Missed: return Label::ContestMissed;
    default: return Label::ContestUnknown;
    }
}

inline void BuildContestResultsView(View& view, const FarmEconomySystem::ContestResults& results,
    const FarmContestSeasonSummary& summary, const FarmContestGoals& goals = {}) {
    view.Add(summary.finalized ? Label::ContestSeasonFinal : Label::ContestResults, {176,130,550,42});
    view.Add(Label::ContestPeriod, {766,130,330,42}, {Action::ContestPreview,1});
    view.Add(Label::ContestResultColumns, {176,184,920,38});
    for (std::size_t i=0; i<results.size(); ++i) {
        const auto& result=results[i];
        const float y=238+static_cast<float>(i)*90;
        char value[80]{};
        if (!summary.valid || summary.events[i] != FarmContestEventStatus::Submitted) {
            std::snprintf(value,sizeof(value),"%d / -- / -- / --",FarmContestEntrySystem::kContestDays[i]);
            view.Metric(ContestEventLabel(summary.events[i]),{176,y,920,38},220,value);
        } else {
            std::snprintf(value,sizeof(value),"%d / %d / %d / %d",result.contestDay,
                result.qualityPoints,result.sizePoints,result.qualityPoints+result.sizePoints);
            view.Metric(CropLabel(result.harvest.quality.crop),
                {176,y,700,38},220,value);
            view.Add(Label::ContestDetails,{896,y,200,38},{Action::ContestDetail,static_cast<int>(i)});
            std::snprintf(value,sizeof(value),"%d / %.2fx",result.harvest.harvestedDay,
                static_cast<double>(result.harvest.quality.harvestSize.multiplier));
            if (goals[i].status == FarmContestGoalStatus::Unknown) {
                view.Add(Label::ContestEntered,{176,y+40,190,32});
                view.Metric(Label::ContestResultHarvest,{376,y+40,720,32},340,value);
            }
        }
        if (goals[i].status != FarmContestGoalStatus::Unknown) {
            const bool passed = goals[i].status == FarmContestGoalStatus::Passed;
            const bool failed = goals[i].status == FarmContestGoalStatus::Failed;
            view.Metric(passed ? Label::StagePassed : failed ? Label::StageFailed : Label::StageThreshold,
                {176,y+40,450,32}, 240, std::to_string(goals[i].target) + " pt");
            if (failed) view.Metric(Label::StageShortfall, {646,y+40,450,32}, 250,
                std::to_string(goals[i].shortfall) + " pt");
        }
    }
    char aggregate[64]{};
    if (summary.valid) std::snprintf(aggregate,sizeof(aggregate),"%d / %d / %d",summary.submitted,summary.missed,summary.totalPoints);
    else std::snprintf(aggregate,sizeof(aggregate),"-- / -- / --");
    view.Metric(Label::ContestAggregate,{176,500,920,38},540,aggregate);
    if (summary.valid && summary.finalized) {
        view.Metric(summary.submitted==0 ? Label::SeasonUnrated : Label::SeasonRating,
            {176,542,420,36},300,FarmContestRatingText(summary.rating));
        char next[32]{};
        if (summary.nextRating != FarmContestRating::Unrated)
            std::snprintf(next,sizeof(next),"%s / %d pt",FarmContestRatingText(summary.nextRating),summary.pointsToNextRating);
        else std::snprintf(next,sizeof(next),"--");
        view.Metric(Label::SeasonNextRating,{616,542,480,36},240,next);
        char thresholds[64]{};
        std::snprintf(thresholds,sizeof(thresholds),"S%d A%d B%d C%d",
            kFarmContestRatingV1[0].points,kFarmContestRatingV1[1].points,
            kFarmContestRatingV1[2].points,kFarmContestRatingV1[3].points);
        view.Metric(Label::SeasonRatingRules,{176,582,920,30},380,thresholds);
    } else view.Add(Label::ContestResultNotice,{176,568,920,38});
}

inline void BuildSeasonEndView(View& view, const FarmEconomySystem::ContestResults& results,
    const FarmContestSeasonSummary& summary, const FarmContestGoals& goals = {}) {
    view.modal = true;
    BuildContestResultsView(view, results, summary, goals);
    view.items[1].label = Label::Records;
    view.items[1].request = {Action::FlowRecords};
    view.Add(Label::SeasonReview,{176,620,450,42},{Action::FlowContinue});
    view.Add(Label::Restart,{646,620,450,42},{Action::Restart});
}

inline void BuildStageGuideView(View& view, const FarmStageAccess& access, FarmContestCalendarHint next={}) {
    view.Add(Label::StageGuide, {176,130,920,42});
    if (!access.restricted && !next.season) {
        view.Add(Label::StageLegacy, {176,220,920,42});
        return;
    }
    if (next.day) {
        view.Metric(Label::EntryContestDay,{176,181,450,38},290,"D"+std::to_string(next.day));
        view.Metric(Label::EntryDaysRemaining,{646,181,450,38},290,std::to_string(next.remaining));
    } else view.Add(next.season ? Label::ContestSeasonFinal : Label::StageCurrent,{176,181,920,38});
    if (access.restricted) view.Add(Label::StageGuideColumns, {376,226,720,30});
    else view.Add(Label::StageLegacy,{176,226,920,30});
    for (std::size_t i = 0; access.restricted && i < kFarmStageRulesV1.size(); ++i) {
        const auto& rule = kFarmStageRulesV1[i];
        char value[64]{};
        std::snprintf(value, sizeof(value), "%d / %d / %d pt / H%d", rule.firstDay, rule.contestDay, rule.passingPoints, rule.maximumHeight);
        view.Metric(CropLabel(rule.unlockedCrop), {176,260+static_cast<float>(i)*36,920,32}, 240, value);
    }
    if (access.restricted) view.Add(Label::StageCropChoice,{176,372,920,34});
    view.Metric(Label::FairScoreBasis,{176,412,920,34},660,
        std::to_string(kFarmContestSubmissionRulesV1.qualityPoints)+" / "+std::to_string(kFarmContestSubmissionRulesV1.sizePoints));
    if (next.day) view.Add(next.remaining==0 ? Label::FairFileToday : Label::FairPrepare,{176,452,920,34});
    if (access.restricted && next.day) {
        view.Add(Label::StageDateUnlock,{176,492,920,34});
        view.Add(Label::CampaignGoal,{176,532,920,34});
    }
    view.Add(Label::DeskTitle,{176,576,450,38},{Action::ContestPreview,1},next.day>0);
    view.Add(Label::ContestResults,{646,576,450,38},{Action::ContestResults},next.season);
}

inline Label QualityHintLabel(FarmQualityFocus focus, bool harvested) noexcept {
    switch (focus) {
    case FarmQualityFocus::Maturity: return harvested ? Label::HintMaturityNext : Label::HintMaturity;
    case FarmQualityFocus::Water: return Label::HintWater;
    case FarmQualityFocus::Terrain: return Label::HintTerrain;
    case FarmQualityFocus::Nutrients: return Label::HintNutrients;
    case FarmQualityFocus::Balanced: return Label::HintBalanced;
    default: return Label::HintUnknown;
    }
}
// Read-only presentation: scores and prices always come from the gameplay System.
inline std::string HarvestChangeText(int delta) {
    return (delta>0 ? "+" : "")+std::to_string(delta)+"g";
}
inline void BuildHarvestWeightNotice(View& view,const FarmHarvestWeightReview& weight) {
    const Request open{Action::Quality,1};
    const auto r=HUDLayout::shortGoal;
    constexpr float row=38;
    const float top=r.y+r.height-2*row+4;
    view.Metric(Label::HarvestWeightChange,{r.x,top,r.width,row},166,
        std::to_string(weight.current)+"g ("+HarvestChangeText(weight.Change())+")",open);
    view.Metric(Label::HarvestGoal,{r.x,top+row,208,row},96,std::to_string(weight.target)+"g",open);
    if (weight.Remaining())
        view.Metric(Label::HarvestGramsLeft,{r.x+208,top+row,r.width-208,row},64,std::to_string(weight.Remaining())+"g",open);
    else view.Add(Label::HarvestGoalMet,{r.x+208,top+row,r.width-208,row},open);
}
inline void BuildQualityView(View& view, const FarmCropQualityResult& quality, const FarmQualityAdvice& advice,
    int tileIndex, bool harvested, const std::optional<FarmHarvestWeightReview>& weight={}) {
    view.Add(Label::QualityCurrent, {170,130,450,48}, {Action::Quality,0}, true, !harvested);
    view.Add(Label::QualityHarvest, {646,130,450,48}, {Action::Quality,1}, true, harvested);
    if (!quality.IsValid()) {
        view.Add(harvested ? Label::QualityNoHarvest : Label::NoCrop, {176,254,920,44});
        return;
    }
    view.Add(CropLabel(quality.crop), {176,192,150,38});
    if (weight && harvested) {
        view.Metric(Label::PreviousWeight,{462,192,300,38},148,std::to_string(weight->previous)+" g");
        view.Metric(Label::SizeActualGrams,{772,192,324,38},160,std::to_string(weight->current)+" g");
    }
    if (!harvested) view.Metric(Label::Selected, {646,192,450,38}, 160, tileIndex >= 0 ? "#" + std::to_string(tileIndex) : "--");
    view.radar.visible = true;
    const std::array<float,4> values{{quality.maturity, quality.waterBalance, quality.terrainFit, quality.nutrientBalance}};
    constexpr std::array<Label,4> labels{{Label::QualityMaturity, Label::QualityWater, Label::QualityTerrain, Label::QualityNutrient}};
    for (std::size_t i=0; i<values.size(); ++i) {
        const bool known = std::isfinite(values[i]) && (i != 3 || quality.nutrientKnown);
        view.radar.known[i] = known;
        view.radar.values[i] = known ? std::clamp(values[i], 0.0f, 1.0f) : 0.0f;
        view.Metric(labels[i], {600,242 + static_cast<float>(i)*54,496,42}, 280,
            known ? std::to_string(static_cast<int>(std::lround(view.radar.values[i]*100))) + " / 100" : "--");
    }
    if (weight && harvested) {
        view.Metric(Label::HarvestDelta,{176,450,264,38},144,HarvestChangeText(weight->Change()));
        view.Metric(Label::HarvestGoal,{450,450,300,38},140,std::to_string(weight->target)+" g");
        if (weight->Remaining()) view.Metric(Label::HarvestGramsLeft,{762,450,334,38},104,std::to_string(weight->Remaining())+" g");
        else view.Add(Label::HarvestGoalMet,{762,450,334,38});
    } else {
        view.Add(Label::QualityScale, {600,448,496,38});
        view.Metric(harvested ? Label::SizeRecorded : Label::SizeForecast,
            {176,450,400,38}, 270, CropSizeText(quality.harvestSize));
    }
    const Label context = advice.partial ? (harvested ? Label::HintPartialRecord : Label::HintPartialEstimate)
        : (harvested ? Label::QualityRecorded : Label::QualityEstimate);
    if (quality.pestPenalty > 0)
        view.Metric(Label::PestPenalty, {176,536,920,38}, 600,
            "-" + std::to_string(quality.pestPenalty) + " pt");
    else view.Add(context, {176,536,920,38});
    view.Metric(harvested ? Label::QualityFinalPrice : Label::Score, {176,492,920,38}, 600,
        std::to_string(quality.score) + " / " + std::to_string(quality.salePrice) + "G");
    view.Add(QualityHintLabel(advice.focus, harvested), {176,578,920,38});
}
}
