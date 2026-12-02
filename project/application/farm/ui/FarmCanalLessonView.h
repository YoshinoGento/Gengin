#pragma once
#include "farm/system/FarmHomeIntake.h"
#include "farm/system/FarmCanalLessonSystem.h"
#include "farm/ui/FarmRuntimeUI.h"
#include "farm/ui/FarmControlGuideView.h"

namespace farmui {
inline constexpr Label LessonBinding(GuideDevice device,Label mouse,Label keys,Label pad) noexcept {
    return device==GuideDevice::Pad ? pad : device==GuideDevice::Keys ? keys : mouse;
}
inline void BuildHomeHint(View& view, const farm::home::Hint& hint,GuideDevice device=GuideDevice::Mouse) {
    using S=farm::home::Step;
    const auto step=hint.step;
    view.simpleField=true;
    const auto sow=hint.crop==farm::CropType::Tomato ? Label::HomeSowTomato :
        hint.crop==farm::CropType::Pumpkin ? Label::HomeSowPumpkin : Label::HomeSowCarrot;
    const auto label=step==S::Source ? Label::HomeSource : step==S::Bank ? Label::HomeBank :
        step==S::Canal ? Label::HomeCanal : step==S::Till ? Label::HomeTill :
        step==S::BuySeed ? Label::HomeShop : step==S::Sow ? sow : Label::HomeReady;
    view.Add(step==S::BuySeed ? Label::GoalBuy : Label::HomeMark,{36,26,428,50});
    view.Add(label,{498,24,488,54},{Action::HomeApply},true,true);
    view.Add(LessonBinding(device,Label::HomeLeave,Label::HomeLeaveKeys,Label::HomeLeavePad),
        {1012,24,234,54},{Action::HomeLeave});
}
inline void BuildLiveGapView(View& view, bool missed,GuideDevice device=GuideDevice::Mouse,bool staged=false) {
    view.briefing = true;
    view.Add(Label::GapTitle,{40,25,512,48});
    if (staged) view.Add(Label::CampaignGoal,{572,25,668,48});
    view.Add(Label::GapSource,{40,516,1160,40});
    view.Add(missed ? Label::GapMiss : LessonBinding(device,Label::GapHint,Label::GapKeys,Label::GapPad),{40,563,1160,40});
    view.Add(Label::GapDig,{40,628,460,56},{Action::GapDig},true,true);
    view.Add(Label::GapSkip,{888,636,352,44},{Action::GapSkip});
}
inline void BuildCanalLessonView(View& view, const farm::FarmCanalLessonSystem::Frame& frame,GuideDevice device=GuideDevice::Mouse) {
    using P = farm::FarmCanalLessonSystem::Phase;
    using W = farm::FarmCanalLessonSystem::FieldStep;
    if (frame.work!=W::None) {
        view.briefing=true;
        const bool done=frame.work==W::Done;
        view.Add(frame.rejected && !done ? Label::PracticeMiss : Label::PracticeTitle,{36,30,432,50});
        const auto task=frame.work==W::Till ? Label::PracticeTill : frame.work==W::Sow ? Label::PracticeSow :
            frame.work==W::Water ? Label::PracticeWater : done ? Label::PracticeDone : Label::PracticePick;
        view.Add(task,{36,500,1192,42});
        if (done) view.Add(Label::MeterFull,{36,544,1192,42});
        if (!done) {
            view.Add(LessonBinding(device,Label::PracticeInputs,Label::PracticeKeys,Label::PracticePad),{36,544,1192,42});
            constexpr std::array names{Label::Hoe,Label::Water,Label::Seed,Label::Harvest};
            for (int i=0;i<static_cast<int>(names.size());++i)
                view.Add(names[i],{36.f+i*205,622,196,56},{Action::LessonEquip,i},true,static_cast<int>(frame.tool)==i);
        }
        view.Add(done ? LessonBinding(device,Label::LessonExit,Label::PracticeDoneKeys,Label::PracticeDonePad) :
            Label::LessonExit,{872,622,360,56},{Action::LessonExit});
        return;
    }
    const P p = frame.phase;
    view.briefing = true;
    view.Add(Label::LessonTitle,{36,38,582,52});
    const auto percent = [](float m){ return std::to_string(static_cast<int>(m*100.0f+0.5f)) + "%"; };
    std::string moisture = percent(frame.moisture);
    if (p == P::Flowing || p == P::Reached) moisture = percent(frame.before) + " > " + moisture;
    view.Metric(Label::LessonMoisture,{664,38,570,52},225,moisture);
    const Label hint = p == P::Reached ? (!frame.observingIntake ? Label::LessonReached : !frame.intakeOpen ?
        Label::CanalClosedSoil : frame.received>0 ? Label::CanalResumed : Label::CanalOpenWaiting) :
        p == P::Flowing ? (frame.received>0 ? Label::CanalReceiving : frame.moved ? Label::CanalMoving : Label::LessonFlow) :
        p == P::Preview ? (frame.reaches ? Label::LessonYes : frame.extension ? Label::CanalExtendHint : Label::LessonNo) :
        frame.rejected ? Label::LessonMiss : frame.first ? Label::LessonChoose : Label::LessonSecond;
    view.Add(hint,{36,538,1176,50});
    const Rect bindings{36,494,1176,42};
    if (p==P::Choose) view.Add(LessonBinding(device,Label::PracticeAim,Label::PracticeAimKeys,Label::PracticeAimPad),bindings);
    if (p==P::Preview) view.Add(LessonBinding(device,Label::PracticePreviewMouse,Label::PracticePreviewKeys,Label::PracticePreviewPad),bindings);
    constexpr Rect primary{36,622,352,56}, secondary{412,622,352,56}, leave{872,622,360,56};
    if (p == P::Choose) {
        view.Add(Label::LessonPreview,primary,{Action::LessonPreview});
        if (!frame.first && frame.canUndoExtension) view.Add(Label::Undo,secondary,{Action::LessonUndo});
    }
    if (p == P::Preview) {
        view.Add(Label::LessonConnect,primary,{Action::LessonConnect},frame.reaches || frame.extension);
        view.Add(Label::LessonUndo,secondary,{Action::LessonUndo});
    }
    if (p == P::Reached) {
        view.Add(LessonBinding(device,Label::CanalPracticeChoice,Label::CanalPracticeKeys,Label::CanalPracticePad),bindings);
        view.Add(LessonBinding(device,Label::PracticeField,Label::PracticeFieldKeys,Label::PracticeFieldPad),primary,{Action::LessonField});
        if (frame.first) view.Add(Label::LessonAgain,secondary,{Action::LessonAgain});
        else view.Add(frame.intakeOpen ? Label::CanalCloseBed : Label::CanalOpenBed,secondary,{Action::LessonIntake});
    }
    view.Add(Label::LessonExit,leave,{Action::LessonExit});
}
}
