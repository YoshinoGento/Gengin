#pragma once
#include "farm/ui/FarmQualityView.h"
#include "farm/ui/FarmContestCheerView.h"
#include "farm/render/FarmContestStageLayout.h"

namespace farmui {
namespace contestdetail {
using Page = FarmContestPresentationSystem::Page;
inline constexpr std::array<Rect,3> kTabs{{{48,100,160,48},{220,100,160,48},{392,100,160,48}}};
inline constexpr Rect kExplanation{988,100,244,48}, kBack{888,654,344,46};

inline Label Hint(FarmQualityFocus focus) noexcept {
    switch (focus) {
    case FarmQualityFocus::Maturity: return Label::ContestHintMaturity;
    case FarmQualityFocus::Water: return Label::ContestHintWater;
    case FarmQualityFocus::Terrain: return Label::ContestHintTerrain;
    case FarmQualityFocus::Nutrients: return Label::ContestHintNutrients;
    case FarmQualityFocus::Balanced: return Label::ContestHintBalanced;
    default: return Label::ContestHintUnknown;
    }
}
inline Label ReviewAxis(FarmQualityFocus focus) noexcept {
    switch (focus) {
    case FarmQualityFocus::Maturity: return Label::ContestReviewMaturity;
    case FarmQualityFocus::Water: return Label::ContestReviewWater;
    case FarmQualityFocus::Terrain: return Label::ContestReviewTerrain;
    case FarmQualityFocus::Nutrients: return Label::ContestReviewNutrients;
    default: return Label::ContestHintTitle;
    }
}
inline void Advice(View& view, const FarmQualityAdvice& advice, float y) {
    const Label label=ReviewAxis(advice.focus);
    if (label != Label::ContestHintTitle && advice.lowestPercent >= 0)
        view.Metric(label, {680,y,552,38}, 350, std::to_string(advice.lowestPercent)+"%");
    else view.Heading(Label::ContestHintTitle, {680,y,552,38});
    view.Add(Hint(advice.focus), {680,y+48,552,38});
}
inline void ReviewHistoryRow(View& view, const FarmContestReviewComparison& comparison) {
    const int change=comparison.Change();
    const bool height=comparison.focus==FarmQualityFocus::Terrain;
    const bool day10=comparison.previousDay==FarmContestEntrySystem::kContestDays[0];
    view.Metric(height ? (day10 ? Label::HeightReviewDay10 : Label::HeightReviewDay20) :
        (day10 ? Label::WaterReviewDay10 : Label::WaterReviewDay20),
        {42,650,368,32},239,std::to_string(comparison.previousPercent)+"%");
    view.Metric(height ? Label::HeightReviewCurrent : Label::WaterReviewCurrent,{419,650,445,32},194,
        std::to_string(comparison.currentPercent)+"% ("+(change>0 ? "+" : "")+std::to_string(change)+"pt)");
}
inline Label NextCrop(const FarmContestComparison& data) noexcept {
    if (data.quality.pestPenalty>0) return Label::ResultNextPest;
    switch (data.qualityAdvice.focus) {
    case FarmQualityFocus::Maturity: return Label::ResultNextRipe;
    case FarmQualityFocus::Water: return Label::ResultNextWater;
    case FarmQualityFocus::Terrain: return Label::ResultNextHeight;
    case FarmQualityFocus::Nutrients: return Label::ResultNextSoil;
    case FarmQualityFocus::Balanced: return Label::ResultNextKeep;
    default: return Label::ResultNextUnknown;
    }
}
inline void Summary(View& view, const FarmContestPresentationSystem::Frame& frame) {
    const auto& data = frame.comparison;
    view.Ledger(Label::ContestTargetShort, {944,346,288,42}, 166, data.staged ? std::to_string(data.target)+" pt" : "--");
    if (!frame.complete) return;
    const auto& advice=data.qualityAdvice;
    Label best=Label::ResultStrengthUnknown;
    switch (advice.strongest) {
    case FarmQualityFocus::Maturity: best=Label::ResultStrengthMaturity; break;
    case FarmQualityFocus::Water: best=Label::ResultStrengthWater; break;
    case FarmQualityFocus::Terrain: best=Label::ResultStrengthTerrain; break;
    case FarmQualityFocus::Nutrients: best=Label::ResultStrengthSoil; break;
    default: break;
    }
    constexpr Rect evidence{42,650,384,32}, review{444,650,414,32}, next{42,683,814,32};
    if (data.previousReview) ReviewHistoryRow(view,*data.previousReview);
    else {
        if (advice.highestPercent>=0) view.Metric(best,evidence,292,std::to_string(advice.highestPercent)+"%");
        else view.Add(best,evidence);
        if (data.quality.pestPenalty>0)
            view.Metric(Label::PestPenalty,review,268,"-"+std::to_string(data.quality.pestPenalty)+" pt");
        else if (advice.lowestPercent>=0 && advice.lowestPercent!=advice.highestPercent)
            view.Metric(ReviewAxis(advice.focus),review,268,std::to_string(advice.lowestPercent)+"%");
    }
    if (data.previousSize)
        view.Add(Label::CompareEntrySize,next,{Action::ContestTab,static_cast<int>(Page::Size)});
    else view.Add(NextCrop(data),next);
    if (data.valid && data.staged && !data.passed)
        view.Add(Label::ReadContestPaper,FarmContestStageLayout::PaperBounds(frame),
            {Action::ContestTab,static_cast<int>(Page::Quality)});
    else if (data.valid && data.staged && data.passed)
        view.Add(Label::ExperienceResults,FarmContestStageLayout::kResultReviewButton,{Action::ContestTab,static_cast<int>(Page::Quality)});
}
inline void FailedReview(View& view, const FarmContestComparison& data) {
    view.Metric(Label::PaperShortfall,{680,249,552,40},250,std::to_string(data.shortfall)+" pt");
    view.Metric(Label::ContestTabQuality,{680,304,258,40},106,std::to_string(data.qualityPoints)+" / 60");
    view.Metric(Label::ContestTabSize,{949,304,283,40},117,std::to_string(data.sizePoints)+" / 40");
    const auto& advice=data.qualityAdvice;
    const bool weightGoal=data.sizeAdvice==FarmContestSizeAdvice::MoreSize;
    if (data.metWeightGoal) {
        const auto& goal=*data.metWeightGoal;
        view.Metric(Label::PaperPriorGoalMet,{680,352,552,38},340,std::to_string(goal.grams)+" g");
        view.Metric(Label::PaperLines,{680,395,552,38},338,
            std::to_string(goal.previousLine)+" / "+std::to_string(data.target)+" pt");
        view.Add(weightGoal && data.qualityGoal ? Label::PaperRetryChoice :
            weightGoal || data.qualityGoal ? Label::PaperRetryOne : Label::PaperBothNeeded,{680,438,552,38});
        if (weightGoal) view.Metric(Label::PaperWeightRoute,{680,483,552,40},292,
            std::to_string(data.referenceGrams)+" g (+"+std::to_string(data.additionalGrams)+" g)",
            {Action::ContestSizeTarget,static_cast<int>(Page::Size)});
        if (data.qualityGoal) view.Metric(Label::PaperQualityRoute,{680,weightGoal ? 528.f : 483.f,552,40},308,
            std::to_string(*data.qualityGoal)+" / 100 (+"+std::to_string(*data.qualityGoal-data.quality.score)+")");
        view.Add(advice.partial ? Label::ContestPartialShort : NextCrop(data),{680,572,552,32});
        return;
    }
    if (data.quality.pestPenalty>0)
        view.Metric(Label::PestPenalty,{680,375,552,38},320,"-"+std::to_string(data.quality.pestPenalty)+" pt");
    else if (advice.lowestPercent>=0)
        view.Metric(ReviewAxis(advice.focus),{680,375,552,38},350,std::to_string(advice.lowestPercent)+"%");
    view.Add(NextCrop(data),{680,421,552,42});
    if (weightGoal) {
        view.Metric(Label::SizeActualGrams,{680,478,256,38},143,std::to_string(data.grams)+" g");
        view.Metric(Label::SizeTargetGrams,{948,478,284,38},176,std::to_string(data.referenceGrams)+" g");
        view.Metric(Label::SizeCompareGoal,{680,525,552,42},330,"+"+std::to_string(data.additionalGrams)+" g",
            {data.previousSize ? Action::ContestSizeTarget : Action::ContestTab,static_cast<int>(Page::Size)});
    } else if (data.sizeAdvice==FarmContestSizeAdvice::ImproveQuality)
        view.Add(Label::ContestQualityNeeded,{680,490,552,38});
    if (advice.partial) view.Add(Label::ContestPartialShort,{680,weightGoal ? 571.f : 542.f,552,32});
    if (data.previousReview && data.previousReview->focus==FarmQualityFocus::Terrain &&
        data.previousReview->currentPercent==100 && data.previousReview->Change()>0)
        view.Add(Label::PaperKeepHeight,{42,683,814,32});
}
inline void Quality(View& view, const FarmContestComparison& data) {
    const auto& q = data.quality;
    if (data.previousReview) ReviewHistoryRow(view,*data.previousReview);
    view.radar.visible = true; view.radar.numberedAxes = false;
    view.radar.offset = {-46,68}; view.radar.scale = 1.1f;
    const std::array<float,4> values{{q.maturity,q.waterBalance,q.terrainFit,q.nutrientBalance}};
    constexpr std::array<Label,4> names{{Label::ContestAxisMaturity,Label::ContestAxisWater,
        Label::ContestAxisTerrain,Label::ContestAxisNutrients}};
    constexpr std::array<Rect,4> axes{{{232,232,200,38},{446,362,200,38},{232,496,200,38},{24,362,188,38}}};
    for (std::size_t i=0; i<values.size(); ++i) {
        const bool known = std::isfinite(values[i]) && (i!=3 || q.nutrientKnown);
        view.radar.known[i] = known;
        view.radar.values[i] = known ? std::clamp(values[i],0.f,1.f) : 0;
        view.Metric(names[i], axes[i], 86, known ?
            std::to_string(static_cast<int>(std::lround(view.radar.values[i]*100)))+"%" : "--");
    }
    view.Add(Label::ContestRadarScaleShort, {220,548,240,32});
    if (data.valid && data.staged && !data.passed) {
        FailedReview(view,data);
        return;
    }
    view.Metric(Label::ContestQualityScoreShort, {680,260,552,42}, 300, std::to_string(data.qualityPoints)+" / 60");
    Advice(view,data.qualityAdvice,332);
    if (q.pestPenalty > 0) {
        view.Metric(Label::PestPenalty, {680,440,552,38}, 390,
            "-" + std::to_string(q.pestPenalty) + " pt");
        view.Add(Label::PestAdvice, {680,488,552,38});
    } else view.Add(Label::ContestAxesShort, {680,440,552,38});
    if (data.qualityAdvice.partial) view.Add(Label::ContestPartialShort, {680,q.pestPenalty > 0 ? 540.f : 496.f,552,38});
}
inline void Size(View& view, const FarmContestPresentationSystem::Frame& frame) {
    const auto& data=frame.comparison;
    view.Add(Label::ContestActual, {80,248,500,38});
    view.Add(CropLabel(data.quality.crop), {80,292,500,38});
    if (frame.ShowsPreviousSize()) {
        const auto& previous=*data.previousSize;
        view.Add(Label::PreviousWeight,{720,248,512,38});
        view.Add(CropLabel(data.quality.crop),{720,292,512,38});
        view.Metric(Label::ContestWeightShort,{80,500,500,38},220,std::to_string(data.grams)+" g");
        view.Metric(Label::ContestWeightShort,{720,500,512,38},220,std::to_string(previous.grams)+" g");
        view.Metric(Label::ContestSizeScoreShort,{80,550,500,38},260,std::to_string(data.sizePoints)+" / 40");
        view.Metric(Label::ContestSizeScoreShort,{720,550,512,38},260,std::to_string(previous.points)+" / 40");
        const int change=data.sizePoints-previous.points;
        view.Metric(Label::SizePointChange,{42,650,816,38},350,(change>0 ? "+" : "")+std::to_string(change)+" pt");
        return;
    }
    const bool weightGoal=data.sizeAdvice==FarmContestSizeAdvice::MoreSize;
    view.Add(weightGoal ? Label::SizeTargetGrams : data.referenceAvailable ? Label::ContestExampleShort : Label::ContestNoReference, {720,248,512,38});
    if (data.referenceAvailable) view.Add(weightGoal ? Label::SizeSameContest : Label::ContestExampleCondition, {720,292,512,38});
    view.Metric(Label::ContestWeightShort, {80,500,500,38}, 220, std::to_string(data.grams)+" g");
    view.Metric(Label::ContestWeightShort, {720,500,512,38}, 220,
        data.referenceAvailable ? std::to_string(data.referenceGrams)+" g" : "--");
    if (weightGoal) {
        view.Metric(Label::ContestMoreShort, {48,550,720,38}, 400, "+"+std::to_string(data.additionalGrams)+" g");
        view.Add(data.sizeCare==FarmQualityFocus::Water ? Label::SizeWaterCare :
            data.sizeCare==FarmQualityFocus::Nutrients ? Label::SizeSoilCare : Label::SizeGeneralCare,
            {42,655,818,45});
    } else view.Add(data.sizeAdvice == FarmContestSizeAdvice::ImproveQuality ? Label::ContestQualityNeeded :
        data.staged ? Label::ContestPassedShort : Label::ContestLegacyShort, {48,550,720,38});
    view.Metric(Label::ContestSizeScoreShort, {800,550,432,38}, 240, std::to_string(data.sizePoints)+" / 40");
}
}

inline void BuildContestDetailView(View& view, const FarmContestPresentationSystem::Frame& frame,
    Label returnLabel=Label::ContestDetailBack) {
    using namespace contestdetail;
    const auto& data = frame.comparison;
    const bool complete = frame.complete;
    view.modal = true; view.contestDetail = true; view.contestFrame = frame;
    if (frame.finalClear) {
        const float width=kLabels[static_cast<std::size_t>(Label::FinalClearTitle)].width+20;
        const float smallWidth=(width-20)*.44f+20;
        const float startX=(1280-width)*.5f, settle=frame.clearReveal;
        view.Add(Label::FinalClearTitle, {startX+(48-startX)*settle,64-50*settle,
            width+(smallWidth-width)*settle,96-46*settle});
        view.items[view.count-1].opacity=frame.verdictReveal;
    } else view.Add(frame.page==Page::Quality && data.valid && data.staged && !data.passed ?
        Label::ExperienceResults : Label::ContestDetailTitle, {48,20,500,42});
    view.Metric(Label::ContestEventDay, {680,20,220,42}, 128, std::to_string(data.day));
    if (frame.unsubmitted) {
        view.Add(frame.verdictVisible ? Label::ContestMissed : Label::ContestJudging, {680,174,552,52});
        view.Add(Label::OutcomeNoScore, {680,280,552,46});
        view.Add(Label::OutcomeReservation, {680,366,552,40});
        view.Add(Label::OutcomeSubmitHint, {680,422,552,40});
        for (std::size_t i=3;i<view.count;++i) view.items[i].opacity=frame.adviceReveal;
        view.Add(complete ? Label::ContestDetailBack : Label::ContestReveal,kBack,
            {complete ? Action::ContestDetailClose : Action::ContestReveal});
        return;
    }
    const bool summary=frame.page==Page::Result;
    if (!summary) view.Metric(Label::ContestTargetShort, {944,20,288,42}, 166, data.staged ? std::to_string(data.target)+" pt" : "--");
    constexpr std::array<Label,3> tabs{{Label::ContestTabResult,Label::ContestTabQuality,Label::ContestTabSize}};
    const auto firstNavigation=view.count;
    for (std::size_t i=0; i<tabs.size(); ++i)
        view.Add(tabs[i], kTabs[i], {Action::ContestTab,static_cast<int>(i)}, complete, static_cast<int>(frame.page)==static_cast<int>(i));
    if (!summary) view.Add(Label::ContestExplanation, kExplanation, {Action::ContestExplanation}, complete, frame.explanation);
    if (!complete) for (std::size_t i=firstNavigation;i<view.count;++i) view.items[i].opacity=0;
    const auto verdict = !frame.verdictVisible ? Label::ContestJudging : !data.staged ? Label::ContestEntered :
        data.passed ? Label::StagePassed : Label::StageFailed;
    view.Add(verdict, {summary ? 944.f : 48.f,174,summary ? 288.f : 540.f,46});
    view.Ledger(Label::ContestScoreShort, {summary ? 944.f : 680.f,summary ? 250.f : 174.f,summary ? 288.f : 552.f,46}, summary ? 110.f : 210.f,
        frame.totalReveal > 0 ? std::to_string(frame.displayedTotal)+" / 100" : "--");
    switch (frame.page) {
    case Page::Result: Summary(view,frame); break;
    case Page::Quality: Quality(view,data); break;
    case Page::Size: Size(view,frame); break;
    }
    if (frame.explanation && !summary) {
        view.Add(Label::ContestRuleShort, {48,606,600,32});
        view.Add(Label::ContestWeightRuleShort, {680,606,552,32});
    }
    if(frame.finalClear) for(std::size_t i=1;i<view.count;++i) view.items[i].opacity*=frame.resultReveal;
    if(summary) contestcheer::Build(view,frame.cheer,!frame.finalClear);
    view.Add(!complete ? (frame.finalClear ? Label::FinalClearSkip : Label::ContestReveal) : frame.page==Page::Result ?
        (frame.finalClear ? Label::FinalClearContinue : frame.returnToFarm ? Label::Resume : returnLabel) : Label::ContestSummaryBack,
        kBack, {!complete ? Action::ContestReveal : frame.page==Page::Result ? Action::ContestDetailClose : Action::ContestTab,0});
}
}
