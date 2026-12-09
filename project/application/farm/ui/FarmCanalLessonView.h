#pragma once
#include "farm/system/FarmHomeIntake.h"
#include "farm/system/FarmCanalLessonSystem.h"
#include "farm/ui/FarmRuntimeUI.h"
#include "farm/ui/FarmControlGuideView.h"
#include "farm/ui/FarmHotbarView.h"
#include "farm/ui/FarmSeedShopView.h"
#include "farm/ui/FarmHarvestDisplayView.h"
#include "farm/ui/FarmSpeedChoices.h"

namespace farmui {
inline void BuildTomatoBedReadout(View& view,const farm::FarmCanalLessonSystem& lesson,int index) {
    const auto* tile=lesson.Board().GetTile(index);
    if (!tile) return;
    using Bed=FarmToolActionSystem::SeedBed;
    const auto bed=lesson.Tools().InspectSeedBed(lesson.Board(),index,farm::CropType::Tomato,lesson.Economy());
    const bool tilled=tile->state==farm::FarmTileState::Tilled;
    const Label copy=bed==Bed::Ready ? Label::PracticeHeightFits : tilled && bed==Bed::OtherHeight ?
        Label::PracticeHeightMiss : Label::PracticeUseEmptyBed;
    view.shortGoalDetail=true;
    view.Metric(copy,HUDLayout::shortGoalDetail,243,"H"+std::to_string(tile->heightLevel));
}
inline void BuildHoePracticeView(View& view,const farm::FarmCanalLessonSystem& lesson,GuideDevice device,bool shopFocus=false) {
    using H=farm::FarmCanalLessonSystem::HoeStep;
    const auto step=lesson.HoePractice();
    const int carrots=lesson.Economy().GetSeedCount(farm::CropType::Carrot);
    const bool clock=lesson.ShowsPracticeSpeed();
    const bool tomato=step==H::EquipTomato || step==H::ChooseTomatoBed || clock;
    const bool bag=step==H::EquipBag || step==H::Sow || step==H::EquipTomato || step==H::ChooseTomatoBed;
    if (step==H::BuySeed) {
        BuildSeedShopView(view,lesson.PracticeShop(),lesson.Economy(),carrots>0 ? SeedShopVisit::ReturnToBed : SeedShopVisit::FirstSeed,false,true);
    } else if (step==H::Tips || step==H::SeedTips || step==H::WaterTips || step==H::HarvestTips) {
        struct Tip { FieldFilm film; Label title,copy,next; };
        Tip tip{FieldFilm::Hoe,Label::HoeTipTitle,Label::HoeTipCopy,Label::PracticeNextSeed};
        if (step==H::SeedTips) tip={FieldFilm::Seed,Label::SeedTipTitle,Label::SeedTipCopy,Label::PracticeNextWater};
        if (step==H::WaterTips) tip={FieldFilm::Water,Label::WaterTipTitle,Label::WaterTipCopy,Label::PracticeNextPick};
        if (step==H::HarvestTips) tip={FieldFilm::Harvest,Label::PickTipTitle,Label::PickTipCopy,Label::Resume};
        view.fieldFilm=tip.film;
        view.hoeTipFrame=lesson.FilmFrame();
        view.Add(tip.title,{374,94,532,48});
        view.Add(tip.copy,{374,474,548,54});
        view.Add(tip.next,{490,556,300,56},{Action::LessonAgain});
    } else {
        view.hoePracticeField=view.compactHUD=view.simpleField=view.shortGoal=true;
        FarmHUDViewData hud{};
        hud.currentToolIndex=static_cast<int>(lesson.HeldTool());
        constexpr auto carrot=farm::CropType::Carrot;
        hud.cropSeedCounts[farm::ToCropSlot(carrot)]=carrots;
        const auto crop=tomato ? farm::CropType::Tomato : carrot;
        hud.cropSeedCounts[farm::ToCropSlot(farm::CropType::Tomato)]=lesson.Economy().GetSeedCount(farm::CropType::Tomato);
        hud.selectedSeedCrop=step==H::Sow || step==H::ChooseTomatoBed || clock ? crop : farm::CropType::None;
        BuildHotbarView(view,hud,true);
        for (std::size_t i=0;i<view.count;++i) {
            auto& item=view.items[i];
            if (step==H::Reveal || step==H::SowReveal || step==H::FindShop || step==H::ReadWater || step==H::WaterEnough || step==H::Picked ||
                clock || (item.request.action==Action::Crop && (!bag || item.request.argument!=farm::ToCropSlot(crop)))) item.enabled=false;
        }
        if (step==H::FindShop) {
            BuildFieldShopEntry(view,true,shopFocus);
            view.Outline(Action::OpenSeedShop,HUDIcon::Shop);
        } else if (step==H::EquipBag) view.Outline(Action::Crop,HUDIcon::SeedCarrot);
        else if (step==H::EquipTomato) view.Outline(Action::Crop,HUDIcon::SeedTomato);
        else if (step==H::EquipCan) view.Outline(Action::Tool,HUDIcon::WateringCan);
        else if (step==H::EquipBasket) view.Outline(Action::Tool,HUDIcon::HarvestBasket);
        if (step==H::Picked) {
            BuildFieldStorageEntry(view,true);
            view.Outline(Action::HarvestDisplay,HUDIcon::Inventory);
            view.Add(Label::PracticePickTip,{40,26,268,50},{Action::LessonAgain});
        }
        if (step==H::WaterBed || step==H::WaterEnough)
            view.Add(Label::PracticeStopWater,{40,26,268,50},{Action::LessonAgain});
        if (step==H::Equip) {
            view.Outline(Action::Tool,HUDIcon::Hoe);
            view.equipHint=device==GuideDevice::Pad ? Label::HoeEquipPad :
                device==GuideDevice::Keys ? Label::GuideQE : Label::HoeEquipMouse;
        }
        const auto readBed=device==GuideDevice::Pad ? Label::ReadWaterPad : device==GuideDevice::Keys ? Label::ReadWaterKeys : Label::PracticeReadBed;
        if (step==H::EquipTomato) view.Add(Label::PracticeTomatoPacket,HUDLayout::shortGoal);
        else if (step==H::ChooseTomatoBed) {
            const auto ideal=lesson.Tools().IdealSeedHeight(crop);
            if (ideal) view.Metric(Label::PracticeTomatoHeight,HUDLayout::shortGoal,282,"H"+std::to_string(*ideal));
        } else if (clock) {
            BuildSpeedChoices(view,SpeedPlacement::RightRail,step!=H::SpeedDone,true,static_cast<float>(lesson.PracticeSpeed()));
            const auto caption=step==H::TomatoPlanted ? Label::PracticeSpeedStart : step==H::WatchTomato ?
                Label::PracticeSpeedWatch : step==H::RestoreSpeed ? Label::PracticeSpeedRestore : Label::PracticeSpeedDone;
            view.Add(caption,HUDLayout::shortGoal);
        }
        else if (step==H::EquipBasket) view.Add(Label::PracticeTakeBasket,HUDLayout::shortGoal);
        else if (step==H::PickRipe) view.Add(lesson.Rejected() ? Label::PracticeNotRipe : Label::PracticeFindRipe,HUDLayout::shortGoal);
        else if (step==H::Picked) view.Add(Label::PracticeFindStorage,HUDLayout::shortGoal);
        else view.Add(step==H::ReadWater ? readBed : step==H::EquipCan ? Label::PracticeTakeCan :
            step==H::WaterBed ? (lesson.NeedsMoreWaterHint() ? Label::PracticeStillDry : Label::PracticePour) :
            step==H::WaterEnough ? Label::PracticeStopHere : step==H::Equip ? Label::HoePracticeEquip : step==H::Till ? Label::HoePracticeTill :
            step==H::FindShop ? Label::FirstShopGoal : step==H::EquipBag ? Label::PracticeCarrotBag :
            step==H::Sow ? Label::PracticeSowBed : step==H::SowReveal ? Label::PracticeSown : Label::HoePracticeMade,HUDLayout::shortGoal);
    }
    view.Add(step==H::SpeedDone ? Label::PracticeShelfFinish : Label::StartSkip,{1052,24,202,50},{Action::LessonExit});
}
inline constexpr Label LessonBinding(GuideDevice device,Label mouse,Label keys,Label pad) noexcept {
    return device==GuideDevice::Pad ? pad : device==GuideDevice::Keys ? keys : mouse;
}
inline void BuildHomeHint(View& view, const farm::home::Hint& hint,GuideDevice device=GuideDevice::Mouse,bool firstShop=false) {
    using S=farm::home::Step;
    const auto step=hint.step;
    view.simpleField=true;
    const auto sow=hint.crop==farm::CropType::Tomato ? Label::HomeSowTomato :
        hint.crop==farm::CropType::Pumpkin ? Label::HomeSowPumpkin : Label::HomeSowCarrot;
    const auto label=step==S::Source ? Label::HomeSource : step==S::Bank ? Label::HomeBank :
        step==S::Canal ? Label::HomeCanal : step==S::Till ? Label::HomeTill :
        step==S::BuySeed ? Label::HomeShop : step==S::Sow ? sow : Label::HomeReady;
    const bool pointToShop=step==S::BuySeed && firstShop && view.Outline(Action::OpenSeedShop,HUDIcon::Shop);
    view.Add(pointToShop ? Label::FirstShopGoal : step==S::BuySeed ? Label::GoalBuy : Label::HomeMark,{36,26,428,50});
    view.Add(label,{498,24,488,54},{Action::HomeApply},true,true);
    view.Add(LessonBinding(device,Label::HomeLeave,Label::HomeLeaveKeys,Label::HomeLeavePad),
        {1012,24,234,54},{Action::HomeLeave});
}
inline void BuildLiveGapView(View& view, bool missed,GuideDevice device=GuideDevice::Mouse,bool staged=false) {
    view.briefing = true;
    view.Heading(Label::GapTitle,{40,25,512,48});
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
    view.Heading(Label::LessonTitle,{36,38,582,52});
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
