#pragma once
#include "farm/ui/FarmRuntimeUI.h"
#include "farm/ui/FarmHUD.h"
#include "farm/system/FarmPlayFlow.h"
#include "farm/system/FarmStartPresentationSystem.h"
#include <cstdio>

namespace farmui {
inline void BuildFarmStartView(View& view, const FarmStartPresentationSystem::Frame& frame, const FarmHUDViewData& data) {
    view.modal = view.starting = true;
    view.cinematicBars = frame.bars;
    view.cinematicCover = frame.cover;
    using Subject = FarmStartPresentationSystem::Subject;
    if (!frame.arrival) view.Add(frame.subject == Subject::Source ? Label::StartSource :
        frame.subject == Subject::Canal ? Label::StartCanal : Label::StartFarm, {40, 22, 760, 42});
    if (!frame.arrival || frame.showGoal) view.Metric(Label::TrialDay,
        frame.arrival ? Rect{490, 130, 332, 42} : Rect{900, 22, 332, 42}, 170, std::to_string(data.day));
    if (frame.showGoal) {
        if (data.freeFarming || data.contestSeason)
            view.Add(data.freeFarming ? Label::FreeGoal : Label::SeasonGoal, {40, 658, 960, 42});
        else view.Metric(Label::TrialGoal, {40, 658, 960, 42}, 650, std::to_string(data.goalMoney) + "G");
    }
    view.Add(Label::StartSkip, {1024, 652, 216, 48}, {Action::StartSkip}, frame.canSkip);
}
inline void BuildPlayFlowView(View& view, FarmPlayFlow::Phase phase, const FarmHUDViewData& data, bool staged = false, bool mainGameOnly = false, bool canalLesson = false, bool firstCrop = false) {
    view.modal = true;
    const bool result = phase == FarmPlayFlow::Phase::Result;
    if (phase == FarmPlayFlow::Phase::Briefing) {
        view.briefing = true;
        view.Heading(data.freeFarming ? Label::FreeMode : data.contestSeason ? Label::SeasonMode : Label::TrialStart,
            {40, 28, 810, 44});
        view.Ledger(Label::TrialDay, {900, 28, 332, 44}, 170, std::to_string(data.day));
        view.Add(firstCrop ? Label::FirstCropIntro : Label::LessonIntro,{40,493,1184,42});
        if (data.freeFarming || data.contestSeason)
            view.Add(data.freeFarming ? Label::FreeGoal : staged ? Label::CampaignGoal : Label::SeasonGoal, {40,544,1184,42});
        else view.Metric(Label::TrialGoal, {40, 544, 1184, 42}, 650, std::to_string(data.goalMoney) + "G");
        const bool practiceFirst = canalLesson && data.day==1 && !firstCrop;
        if (canalLesson) view.Add(Label::PracticeDeviceScope,{40,587,1184,32});
        constexpr float edge=40.f, gap=24.f, cell=(1280.f-2*edge-2*gap)/3;
        view.Add(practiceFirst ? Label::LessonBegin : firstCrop ? Label::FirstCropEnter : Label::TrialBegin, {edge,628,canalLesson ? cell : 560.f,56},
            {practiceFirst ? Action::LessonStart : Action::FlowContinue},true,true);
        if (canalLesson) view.Add(Label::HoePracticeEntry,{edge+cell+gap,628,cell,56},{Action::HoePracticeStart});
        if (canalLesson) view.Add(practiceFirst ? Label::TrialBegin : Label::PracticeStart,{edge+2*(cell+gap),628,cell,56},
            {practiceFirst ? Action::FlowContinue : Action::LessonStart});
        return;
    }
    view.Heading(data.freeFarming ? Label::FreeMode : data.contestSeason ? Label::SeasonMode : result ? Label::TrialComplete : Label::TrialStart, {166, 66, 940, 52});
    view.Add(data.freeFarming ? Label::FreeGoal : data.contestSeason ? Label::SeasonGoal : Label::TrialGoal, {166, 130, 940, 42});
    char text[64]{};
    if (data.contestSeason || data.freeFarming) std::snprintf(text, sizeof(text), "%d", data.day);
    else std::snprintf(text, sizeof(text), "%dG / %dG", data.money, data.goalMoney);
    view.Value(data.contestSeason || data.freeFarming ? Label::TrialDay : Label::TrialMoney, 188, text);
    std::snprintf(text, sizeof(text), "%d", data.day);
    if (!data.contestSeason && !data.freeFarming) view.Value(Label::TrialDay, 234, text);
    if (result) {
        view.Add(Label::TrialResultNote, {166, 302, 940, 42});
        std::snprintf(text, sizeof(text), "%d / %dG", data.cropCount, data.saleValue);
        view.Value(Label::TrialRemaining, 354, text);
    } else {
        view.Add(Label::TrialGrow, {166, 302, 940, 42});
        view.Add(Label::TrialWater, {166, 354, 940, 42});
        view.Add(data.freeFarming ? Label::FreePrepare : data.contestSeason ? Label::SeasonPrepare : Label::TrialSell, {166, 406, 940, 42});
    }
    view.Add(result ? Label::TrialReview : Label::TrialBegin, {166, 492, 452, 48}, {Action::FlowContinue});
    view.Add(Label::Restart, {638, 492, 452, 48}, {Action::Restart});
    view.Add(Label::Records, {166, 552, 452, 48}, {Action::FlowRecords});
    if (!mainGameOnly) view.Add(data.freeFarming ? Label::SeasonMode : Label::FreeMode, {638,552,452,48},
        {Action::ChangePlayMode,data.freeFarming ? 1 : 2});
    view.Add(data.freeFarming ? Label::FreeEndRule : data.contestSeason ? Label::SeasonEndRule : Label::TrialGoalOnly, {166, 616, 940, 38});
}
}
