#pragma once
#include "farm/ui/FarmRuntimeUI.h"
#include "farm/system/FarmProgressLessons.h"

namespace farmui {
inline constexpr int kMenuPageCount = 5;
inline constexpr int kMenuSettingsPage = 4;
struct MenuOverviewState {
    int page = 0;
    bool unlocked = false, canSave = false, canSaveCopy = false, dirty = false;
    int documentIndex = 0, documents = 0;
    std::array<std::string, 2> recordNames{};
    int money = 0, seeds = 0, maximumHeight = 0, suppliedCanals = 0, suppliedTiles = 0;
    bool comparing = false, canCompare = false, following = false;
    int compareA = -1, compareB = -1;
    Label compareIssue = Label::Ready;
    bool contestSeason = false, freeFarming = false;
    int nextEvent = 0;
    bool mainGameOnly = false;
    farm::FarmProgressLessons::Note news = farm::FarmProgressLessons::Note::None;
    std::uint64_t generation = 0;
};
namespace MenuLayout {
inline constexpr Rect board{128,24,1024,662};
inline constexpr float edge=32, gap=16, left=board.x+edge, width=board.width-2*edge;
inline constexpr Rect headerRule{left,112,width,2}, footerRule{left,612,width,2};
[[nodiscard]] constexpr Rect Footer(int i) noexcept {
    constexpr float cell=(width-3*gap)/4;
    return {left+i*(cell+gap),618,cell,38};
}
inline constexpr Rect details=Footer(0), guide=Footer(1), returnTitle=Footer(2), resume=Footer(3);
inline constexpr Rect status{left,660,width,38};
[[nodiscard]] constexpr Rect Board(bool notice) noexcept {
    return {board.x,board.y,board.width,notice ? status.y+status.height+16-board.y : board.height};
}
[[nodiscard]] constexpr Rect Tab(int i) noexcept {
    constexpr float tabGap=10, cell=(width-4*tabGap)/5;
    return {left+i*(cell+tabGap),48,cell,48};
}
[[nodiscard]] constexpr Rect Cell(int column, float y) noexcept {
    constexpr float cell=(width-gap)/2;
    return {left+column*(cell+gap),y,cell,48};
}
}
class DetailMenuButtons {
public:
    explicit DetailMenuButtons(View& view) : view_(view) {}
    void operator()(Label label, Action action, int argument = 0, bool enabled = true, bool selected = false) {
        const int i = next_++;
        view_.Add(label, MenuLayout::Cell(i%2,130.f+(i/2)*57),
                  {action, argument}, enabled, selected);
    }
private:
    View& view_;
    int next_ = 0;
};
inline void BuildMenuShell(View& view, int page, bool detailed, bool pending, bool outcome, Label status) {
    view.modal = view.menuShell = true;
    view.menuNotice = status != Label::Ready;
    constexpr std::array tabs{Label::MenuFarm,Label::MenuTerrain,Label::MenuRecords,Label::MenuObserve,Label::MenuSettings};
    const int category = page >= 0 && page < kMenuPageCount ? page : 0;
    for (int i=0; i<kMenuPageCount; ++i)
        view.Add(tabs[i], MenuLayout::Tab(i), {Action::Tab,i}, !pending, category==i);
    view.Add(detailed || page >= kMenuPageCount ? Label::MenuSummary : Label::MenuDetails,
        MenuLayout::details, {Action::MenuDetails}, !pending);
    view.Add(outcome ? Label::OutcomeBack : Label::ReturnTitle, MenuLayout::returnTitle,
        {outcome ? Action::ContestOutcome : Action::ReturnTitle}, !pending);
    view.Add(Label::Resume, MenuLayout::resume, {Action::Close}, !pending);
    if (status != Label::Ready) view.Add(status, MenuLayout::status);
}
inline void BuildMenuOverview(View& view, const MenuOverviewState& s) {
    const auto button = [&](Label label, Action action, int column, float y, bool enabled=true, int argument=0, bool selected=false) {
        view.Add(label,MenuLayout::Cell(column,y),{action,argument},enabled,selected);
    };
    if (s.page==0 || s.page==1) {
        using N=farm::FarmProgressLessons::Note;
        if (s.news==N::None) view.Heading(s.page==0 ? Label::MenuWork : Label::MenuTerrainWork,{176,130,920,38});
        else {
            const auto label=s.news==N::Tomato ? Label::NewsTomato : s.news==N::Pumpkin ? Label::NewsPumpkin :
                s.news==N::BothCrops ? Label::NewsCrops : s.news==N::Expansion ? Label::NewsExpand : Label::NewsRank;
            view.Add(label,{176,130,752,38});
            view.Add(Label::NewsDismiss,{940,130,156,38},{Action::DismissFarmNews,static_cast<int>(s.news),0,s.generation});
        }
    }
    if (s.page == 0) {
        button(Label::ShopTitle,Action::OpenSeedShop,0,188,s.unlocked);
        button(Label::HarvestDisplay,Action::HarvestDisplay,1,188);
        button(Label::SoilCare,Action::SoilCare,0,258);
        button(Label::QualityOpen,Action::Quality,1,258);
        button(Label::TradeOpen,Action::HarvestInventory,0,328);
        if (s.contestSeason && s.nextEvent>0)
            view.Metric(Label::FairGuideNext,MenuLayout::Cell(1,328),305,"D"+std::to_string(s.nextEvent),{Action::StageGuide});
        else button(Label::StageGuide,Action::StageGuide,1,328);
        view.Ledger(Label::ShopMoney,MenuLayout::Cell(0,400),220,std::to_string(s.money)+"G");
        view.Ledger(Label::MenuSeedCount,MenuLayout::Cell(1,400),260,std::to_string(s.seeds));
        button(Label::Development,Action::Development,0,472);
        button(Label::CropBook,Action::CropBook,1,472);
        button(Label::Recovery,Action::Recovery,0,544);
        button(Label::HoePracticeEntry,Action::HoePracticeStart,1,544);
        view.Add(Label::GuideOpen,MenuLayout::guide,{Action::OpenControlGuide});
    } else if (s.page == 1) {
        button(Label::Overview,Action::TerrainField,0,188,s.unlocked);
        button(Label::StageGuide,Action::StageGuide,1,188);
        view.Metric(Label::StageHeight,{176,298,920,38},540,"H"+std::to_string(s.maximumHeight));
        view.Metric(Label::WaterStats,{176,358,920,38},540,
            std::to_string(s.suppliedCanals)+" / "+std::to_string(s.suppliedTiles));
        button(Label::Development,Action::Development,0,438);
        button(Label::Repellent,Action::Repellent,1,438);
        button(Label::FarmScenery,Action::FarmScenery,0,518,s.unlocked);
    } else if (s.page == 2) {
        view.Heading(Label::MenuSaveHeading,{176,130,920,38});
        button(Label::Save,Action::Save,0,180,s.canSave);
        button(Label::SaveCopy,Action::SaveCopy,1,180,s.canSaveCopy);
        view.Heading(Label::MenuLoadHeading,{176,256,920,38});
        view.Add(Label::Previous,{176,308,212,48},{Action::Previous},s.documentIndex>0);
        view.Add(Label::Next,{408,308,218,48},{Action::Next},s.documentIndex+1<s.documents);
        button(Label::Load,Action::Load,1,308,s.documents>0);
        view.Metric(Label::Record,{176,374,920,38},540,
            std::to_string(s.documents ? s.documentIndex+1 : 0)+" / "+std::to_string(s.documents));
        view.recordNames = s.recordNames;
        view.Add(s.documents==0 ? Label::NoSaves : s.dirty ? Label::Dirty : Label::Clean,{176,554,920,38});
    } else if (s.page == 3) {
        view.Heading(Label::MenuCompareHeading,{176,130,920,38});
        button(Label::ObserveField,Action::ObserveField,0,188,s.unlocked);
        button(s.comparing ? Label::Stop : Label::Start,s.comparing ? Action::Stop : Action::Start,
            1,188,s.comparing || s.canCompare);
        view.Metric(Label::MenuCompareA,{176,298,450,38},300,s.compareA>=0 ? std::to_string(s.compareA) : "--");
        view.Metric(Label::MenuCompareB,{646,298,450,38},300,s.compareB>=0 ? std::to_string(s.compareB) : "--");
        view.Add(s.comparing ? Label::Running : Label::NotRunning,{176,378,920,38});
        if (s.compareIssue != Label::Ready) view.Add(s.compareIssue,{176,450,920,38});
    } else if (s.page == kMenuSettingsPage) {
        view.Heading(Label::MenuSoundHeading,{176,130,920,38});
        view.Add(Label::MenuAudioOpen,{176,176,920,48},{Action::AudioSettings});
        view.Heading(Label::MenuCameraHeading,{176,274,920,38});
        button(Label::Follow,Action::Follow,0,320,true,0,s.following);
        button(Label::Overview,Action::Overview,1,320,true,0,!s.following);
        if (s.mainGameOnly) return;
        view.Heading(Label::MenuModeHeading,{176,418,920,38});
        constexpr std::array labels{Label::MenuModeSeason,Label::MenuModeTrial,Label::MenuModeFree};
        constexpr std::array arguments{1,0,2};
        const std::array selected{s.contestSeason,!s.contestSeason&&!s.freeFarming,s.freeFarming};
        for (int i=0;i<3;++i)
            view.Add(labels[i],{176.0f+i*314,464,292,48},{Action::ChangePlayMode,arguments[i]},true,selected[i]);
    }
}
inline void BuildMenuAudioView(View& view, const title::AudioSettingsFrame& frame) {
    view.modal = view.audioSettings = true;
    view.audioFrame = frame;
    view.Heading(Label::MenuAudioTitle,{356,230,568,40});
    constexpr std::array labels{Label::MenuEnvironment,Label::MenuWaterAudio,Label::MenuContestAudio};
    for (std::size_t i=0;i<labels.size();++i)
        view.Add(labels[i],{356,title::kAudioSliderY[i]-20,176,40});
    const auto& reset=title::kAudioSettingsReset;
    const auto& back=title::kAudioSettingsBack;
    view.Add(Label::MenuAudioReset,{reset.position.x,reset.position.y,reset.size.x,reset.size.y});
    view.Add(Label::MenuAudioBack,{back.position.x,back.position.y,back.size.x,back.size.y});
    if (frame.saveFailed) view.Add(Label::MenuAudioFailed,{356,656,568,38});
}
}
