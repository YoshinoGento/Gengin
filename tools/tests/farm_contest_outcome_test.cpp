#include "farm/system/FarmDocumentSystem.h"
#include "farm/system/FarmContestDaySystem.h"
#include "farm/ui/FarmContestOutcomeView.h"
#include "farm/core/FarmGrid.h"
#include "farm/system/FarmDiseaseLessons.h"
#include "io/JsonFile.h"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
void Check(bool ok, const char* message) { if (!ok) throw std::runtime_error(message); }
void CheckView(const farmui::View& view) {
    Check(view.modal && view.contestOutcome && view.count < view.items.size(), "modal/capacity");
    for (std::size_t i=0; i<view.count; ++i) {
        const auto& item=view.items[i]; const auto& r=item.rect;
        Check(r.x>=0 && r.y>=0 && r.width>0 && r.height>0 && r.x+r.width<=1280 && r.y+r.height<=720, "bounds");
        const auto index=static_cast<std::size_t>(item.label);
        Check(index<farmui::kLabels.size(), "label index");
        const float space=item.value.empty() ? r.width-20 : item.valueOffset-30;
        if ((std::min)(1.0f,space/farmui::kLabels[index].width)<20.0f/26.0f) {
            std::cerr << "small label " << index << " space " << space << '\n'; Check(false,"readability");
        }
        Check(item.value.empty() || item.valueOffset+14*(item.value.size()-1)+24<=r.width, "value width");
        Check(std::isfinite(item.opacity) && item.opacity>=0 && item.opacity<=1, "item opacity");
        for (std::size_t j=0; j<i; ++j) {
            const auto& other=view.items[j].rect;
            Check(r.x>=other.x+other.width || other.x>=r.x+r.width || r.y>=other.y+other.height || other.y>=r.y+r.height,
                "overlapping view items");
        }
    }
}
FarmEconomySystem::HarvestRecord Record(int i) {
    FarmEconomySystem::HarvestRecord r{};
    r.id=i+1; r.quantity=1; r.saleProtected=true; r.harvestedDay=(i+1)*10-2;
    r.quality.crop=kFarmStageRulesV1[static_cast<std::size_t>(i)].unlockedCrop;
    r.quality.score=90; r.quality.basePrice=100; r.quality.salePrice=100;
    r.quality.maturity=1; r.quality.waterBalance=.8f; r.quality.terrainFit=.9f;
    r.quality.nutrientBalance=.9f; r.quality.nutrientKnown=true; r.quality.harvestSize={1.6f,true};
    return r;
}
using Notice = FarmContestOutcomeSystem::Notice;

void CheckCeremonyLifecycle() {
    FarmContestOutcomeSystem outcome;
    FarmContestPresentationSystem presentation;
    FarmEconomySystem::ContestResults results{};
    int starts = 0, audioStarts = 0;
    auto update = [&](Notice notice) {
        if (outcome.TryBeginCeremony(notice, presentation, [&] { ++audioStarts; })) ++starts;
    };
    auto rebuild = [&](Notice notice) {
        farmui::View view{};
        const bool built = farmui::BuildContestScreenView(view, notice, outcome, presentation, results, 10, false);
        for (std::size_t i=0;i<view.count;++i)
            Check(view.items[i].label!=farmui::Label::Experience, "showcase entry leaked into contest results");
        Check(built == (presentation.Active() || notice != Notice::None), "wrong contest screen");
        return view;
    };
    const auto due = outcome.SelectNotice({.dueToday = true});
    update(due);
    farm::FarmGrid affected;
    Check(affected.Initialize(1,1),"deadline farm");
    farm::FarmTile tile{}; tile.state=farm::FarmTileState::Planted; tile.crop=farm::CropType::Carrot;
    tile.pests.warningDay=6; tile.mold={farm::FarmMoldState::kOnsetSeconds,.95f,true,false};
    Check(affected.SetTile(0,tile),"active diseases on deadline");
    farm::FarmDiseaseLessons lessons;
    Check(lessons.Inspect(affected).BlocksNews(true) && rebuild(due).modal &&
        lessons.Inspect(affected).pests==1 && lessons.Inspect(affected).urgent==0 &&
        !lessons.Learned().pestCured && !lessons.Learned().recoveryObserved,
        "deadline owns modal without acknowledging either disease");
    Check(due == Notice::DueToday && rebuild(due).Hit({720,520}).action == farmui::Action::ContestDayResume &&
        !presentation.Active() && audioStarts == 0, "due date should only display a notice");
    for (int deadline : FarmContestEntrySystem::kContestDays) {
        const bool final = deadline == FarmContestEntrySystem::kContestDays.back();
        const int before = starts;
        const FarmContestOutcomeSystem::NoticeAccess visible{final, false, !final};
        outcome.Observe(deadline + 1, results, true, true);
        const auto notice = outcome.SelectNotice(visible);
        Check(notice == (final ? Notice::Season : Notice::Missed), "wrong deadline selected");
        for (int i = 0; i < 100; ++i) {
            const auto hidden = outcome.SelectNotice({false, false, false});
            Check(hidden == Notice::None, "hidden notice selected");
            update(hidden);
            const auto view = rebuild(notice);
            Check(!presentation.Active() && view.contestOutcome && !view.contestDetail &&
                view.outcomeReveal == 0 && starts == before && audioStarts == before, "refresh started presentation");
        }
        if (final) {
            const auto retry = outcome.SelectNotice({false, true, false});
            update(retry);
            Check(retry == Notice::RetryConfirmation && !presentation.Active() &&
                !outcome.ConsumeOpening(retry), "retry confirmation consumed opening");
        }
        // Another detail owns the screen; the eligible day must survive until it closes.
        presentation.BeginUnsubmitted(deadline == 10 ? 20 : 10);
        update(notice);
        Check(presentation.GetFrame().comparison.day != deadline && audioStarts == before, "replaced active detail");
        presentation.Close();
        update(notice);
        Check(presentation.Active() && presentation.GetFrame().comparison.day == deadline, "wrong ceremony started");
        presentation.Update(.1f);
        const auto elapsed = presentation.GetFrame().ceremonyTime;
        for (int i = 0; i < 100; ++i) {
            outcome.Observe(deadline + 1, results, true, true);
            update(outcome.SelectNotice(visible));
            const auto view = rebuild(notice);
            Check(view.contestDetail && view.contestFrame.unsubmitted && view.contestFrame.ceremonyTime == elapsed,
                "redraw or observation restarted/advanced timeline");
        }
        presentation.Reveal();
        presentation.Close();
        for (int i = 0; i < 100; ++i) {
            outcome.Observe(deadline + 1, results, true, true);
            update(outcome.SelectNotice(visible));
            Check(rebuild(notice).contestOutcome && !presentation.Active(), "closed ceremony reopened");
        }
        Check(starts == before + 1 && audioStarts == starts, "ceremony/audio not exactly once per deadline");
        if (!final) Check(outcome.AcknowledgeMissed(deadline), "missed deadline not acknowledged");
    }
    outcome.Reset();
    outcome.Observe(11, results, true, true);
    update(outcome.SelectNotice({false, false, true}));
    Check(starts == 4 && audioStarts == 4 && presentation.Active(), "new season could not start its own ceremony");
    presentation.Close();
    outcome.Reset();
    results.back().contestDay = FarmContestEntrySystem::kContestDays.back();
    results.back().harvest = Record(2);
    outcome.Observe(31, results, true, true);
    const auto submitted = outcome.SelectNotice({true, false, false});
    update(submitted);
    Check(submitted == Notice::Season && !presentation.Active() && audioStarts == 4, "submitted final treated as missed");
    std::cout << "PASS: 3 missed deadlines, 100 refreshes per phase, one ceremony/audio start each, reset and submitted final\n";
}

void Run() {
    using Calendar=FarmContestSeasonSystem;
    FarmEconomySystem::ContestResults calendarRecords{};
    for (int today=1; today<=31; ++today) {
        const auto next=Calendar::Next(today,Calendar::Evaluate(today,calendarRecords));
        const auto period=FarmContestEntrySystem::Evaluate(today,nullptr);
        Check(next.day==period.contestDay && next.remaining==period.daysRemaining,"empty inventory must not hide the coming fair");
        farmui::View guide{};
        farmui::BuildStageGuideView(guide,FarmStageAccessSystem::Evaluate(today,true),next);
        Check(guide.Hit({830,595}).action==farmui::Action::ContestResults,"history unreachable");
        Check((guide.Hit({390,595}).action==farmui::Action::ContestPreview)==period.HasContest(),"desk hit");
        if (today>FarmContestEntrySystem::kContestDays.back()) {
            for (std::size_t j=0; j<guide.count; ++j)
                Check(guide.items[j].label!=farmui::Label::FairPrepare && guide.items[j].label!=farmui::Label::StageDateUnlock,
                    "season ended with active preparation");
            FarmContestOutcomeSystem ended;
            ended.Observe(today,calendarRecords,true,true);
            farmui::View result{};
            farmui::BuildContestOutcomeView(result,ended.GetFrame(),calendarRecords,false,false);
            bool reason=false;
            for (std::size_t j=0;j<result.count;++j) {
                Check(result.items[j].label!=farmui::Label::OutcomeSubmitHint,"closed deadline displayed a live command");
                reason |= result.items[j].label==farmui::Label::OutcomeNoScore;
            }
            Check(reason,"missing reason for unscored final");
        }
    }
    for (std::size_t i=0;i<calendarRecords.size();++i) {
        const int day=FarmContestEntrySystem::kContestDays[i];
        calendarRecords[i].contestDay=day;
        const auto hint=Calendar::Next(day,Calendar::Evaluate(day,calendarRecords));
        const bool more=i+1<calendarRecords.size();
        Check(hint.day==(more?FarmContestEntrySystem::kContestDays[i+1]:0),
            "filed event offered again on the same day");
        const auto tomorrow=Calendar::Next(day+1,Calendar::Evaluate(day+1,calendarRecords));
        farmui::View guide{};
        farmui::BuildStageGuideView(guide,FarmStageAccessSystem::Evaluate(day,true),hint);
        Check((guide.Hit({390,595}).action==farmui::Action::ContestPreview)==more && tomorrow.day==hint.day,
            "same-day late harvest must still have a route to the desk");
    }
    Check(!Calendar::Next(1,Calendar::Evaluate(1,calendarRecords)).season,"invalid future history");
    for (int day : FarmContestEntrySystem::kContestDays) for (float speed : {1.f,2.f,4.f}) {
        FarmDateSystem clock; clock.Initialize();
        Check(clock.RestoreSnapshot({day-1,59.5f,speed}),"deadline clock fixture");
        FarmContestDaySystem notices;
        notices.Advance(clock,4.f,{});
        Check(clock.GetDay()==day && notices.PendingDay()==day && clock.GetElapsedSecondsInDay()==0,"skipped deadline");
        notices.Advance(clock,60.f,{});
        Check(clock.GetDay()==day && notices.Acknowledge(day),"unread deadline elapsed");
        notices.Advance(clock,60.f/speed,{});
        Check(clock.GetDay()==day+1 && !notices.PendingDay(),"expired notification persisted");
    }
    for (auto warning : {farmui::Label::Ready,farmui::Label::FairPests,farmui::Label::FairMold,
        farmui::Label::FairBoth,farmui::Label::FairRecovering}) {
        farmui::View v{}; farmui::BuildContestDayNoticeView(v,30,warning);
        Check(v.items[v.count-1].label==(warning==farmui::Label::Ready?farmui::Label::ContestDayResume:warning)
            && v.Hit({700,520}).action==farmui::Action::ContestDayResume,"deadline/disease coexistence");
    }
    CheckCeremonyLifecycle();
    FarmContestOutcomeSystem system;
    FarmEconomySystem::ContestResults results{};
    for (int day : {1,10,11,20,21,30,31}) {
        system.Reset(); system.Observe(day,results,true,true);
        const auto frame=system.GetFrame();
        Check(frame.missedDay==(day==11 || day==20 ? 10 : day==21 || day==30 ? 20 : 0),"deadline boundary");
        Check(frame.season.finalized==(day==31),"season final boundary");
        if (frame.missedDay) {
            farmui::View view{}; farmui::BuildContestMissedView(view,frame); CheckView(view);
            Check(!system.AcknowledgeMissed(frame.missedDay+1),"stale acknowledgment");
            Check(system.AcknowledgeMissed(frame.missedDay),"acknowledgment");
            Check(!system.AcknowledgeMissed(frame.missedDay),"double acknowledgment");
            system.Observe(day,results,true,true); Check(!system.GetFrame().missedDay,"repeat notice");
        }
    }
    system.Reset(); system.Observe(11,results,true,true);
    system.Update(std::numeric_limits<float>::quiet_NaN()); system.Update(-1);
    Check(system.GetFrame().reveal==0,"bad time");
    float previous=0;
    for (int i=0;i<120;++i) {
        system.Update(1.0f/60); const float value=system.GetFrame().reveal;
        Check(value>=previous && value<=1,"monotonic reveal"); previous=value;
        system.Observe(11,results,true,true);
    }
    Check(previous==1,"reveal finish");
    system.Observe(11,results,false,true); Check(!system.GetFrame().missedDay && !system.GetFrame().season.valid,"free mode");
    system.Observe(21,results,true,true); Check(system.GetFrame().missedDay==20,"latest deadline only");
    system.AcknowledgeMissed(20); system.Observe(1,results,true,true); system.Observe(11,results,true,true);
    Check(system.GetFrame().missedDay==10,"rewind resets seen state");
    // The displayed action is captured before time advances, including the final reveal frame.
    for (int skipFrame = 0; skipFrame < 120; ++skipFrame) {
        system.Reset(); system.Observe(31,results,true,true);
        Check(system.ConsumeOpening(Notice::Season) && !system.ConsumeOpening(Notice::Season),"opening cue is once-only");
        system.Update(std::numeric_limits<float>::infinity());
        system.Update(std::numeric_limits<float>::quiet_NaN()); system.Update(-1);
        Check(system.GetFrame().reveal==0,"season invalid dt");
        float previousRows[3]{};
        for (int tick = 0; tick <= skipFrame; ++tick) {
            const auto before = system.GetFrame();
            farmui::View view{}; farmui::BuildContestOutcomeView(view,before,results,false,false); CheckView(view);
            const bool ready = before.controlsReveal>=1;
            const auto hit = view.Hit({900,624});
            Check(hit.action==(ready ? farmui::Action::SeasonRetry : farmui::Action::ContestOutcomeReveal),"skip/retry snapshot");
            Check(ready || view.Hit({500,624}).action==farmui::Action::None,"hidden title action");
            for (std::size_t i=0;i<before.rowReveal.size();++i) {
                Check(before.rowReveal[i]>=previousRows[i] && before.rowReveal[i]<=1,"row monotonic");
                if (i) Check(before.rowReveal[i]<=before.rowReveal[i-1],"row order");
                previousRows[i]=before.rowReveal[i];
            }
            for (std::size_t i=0;i<view.count;++i)
                if (view.items[i].enabled && view.items[i].request.action!=farmui::Action::None)
                    Check(ready || view.items[i].request.action==farmui::Action::ContestOutcomeReveal,"hidden actionable control");
            const int focused=view.NextActionable(-1,1);
            Check(focused>=0 && (ready || view.items[focused].request.action==farmui::Action::ContestOutcomeReveal),"focus gate");
            system.Update(1.0f/60);
            system.Observe(31,results,true,true);
            Check(!system.ConsumeOpening(Notice::Season),"observe replayed cue");
        }
        system.Reveal(); system.Reveal();
        Check(system.GetFrame().controlsReveal==1 && system.GetFrame().summaryReveal==1,"season skip completes");
        for (float row : system.GetFrame().rowReveal) Check(row==1,"skip rows");
        system.Observe(31,results,true,true);
        Check(system.GetFrame().controlsReveal==1 && !system.ConsumeOpening(Notice::Season),"detail return replayed ending");
        system.Reset(); Check(!system.ConsumeOpening(Notice::Season),"reset cue");
    }
    int combinations=0;
    // Submitted score combinations, missing entries and legacy rules never share a false verdict.
    for (int mask=0;mask<8;++mask) for (int points : {0,64,65,74,75,84,85,100}) for (bool staged : {false,true}) {
        results={};
        for (int i=0;i<3;++i) if ((mask & (1<<i))!=0) {
            auto& r=results[static_cast<std::size_t>(i)]; r.harvest=Record(i); r.contestDay=(i+1)*10;
            r.qualityPoints=(std::min)(60,points); r.sizePoints=points-r.qualityPoints;
        }
        system.Reset(); system.Observe(31,results,true,staged);
        const auto frame=system.GetFrame();
        Check(frame.season.finalized && !frame.missedDay,"final replaces missed notices");
        using Ending = FarmContestOutcomeSystem::Ending;
        const auto expectedEnding = !(mask & 4) ? Ending::Missed : !staged ? Ending::LegacyCompleted :
            points >= 85 ? Ending::Cleared : Ending::Failed;
        Check(frame.ending == expectedEnding, "ending classification");
        Check((frame.season.rating==FarmContestRating::Unrated)==(mask==0),"all missed is unrated");
        if (!staged) Check(frame.goals.back().status==FarmContestGoalStatus::Unknown,"legacy verdict");
        for (bool confirm : {false,true}) for (bool failed : {false,true}) {
            farmui::View view{}; farmui::BuildContestOutcomeView(view,frame,results,confirm,failed); CheckView(view);
            Check(view.Hit({80,600}).action==farmui::Action::None || !confirm,"confirmation exposes no farm controls");
        }
        system.Update(1000);
        Check(system.GetFrame().controlsReveal<1,"unbounded dt skipped ending");
        for (int tick=0;tick<120;++tick) system.Update(1.0f/60);
        Check(system.GetFrame().controlsReveal==1,"season finish");
        farmui::View complete{}; farmui::BuildContestOutcomeView(complete,system.GetFrame(),results,false,false); CheckView(complete);
        Check(complete.outcomePositive == (expectedEnding == Ending::Cleared), "success effect only for clear");
        const auto verdict = expectedEnding == Ending::Cleared ? farmui::Label::OutcomeFinalPassed :
            expectedEnding == Ending::Failed ? farmui::Label::OutcomeFinalFailed :
            expectedEnding == Ending::Missed ? farmui::Label::OutcomeFinalMissed : farmui::Label::OutcomeFinalLegacy;
        Check(complete.items[1].label == verdict, "ending label agreement");
        Check(complete.Hit({900,624}).action==farmui::Action::SeasonRetry,"retry missing after timeline");
        for (int i=0;i<3;++i) Check((complete.Hit({1000,230+86.0f*i}).action==farmui::Action::ContestDetail)==((mask&(1<<i))!=0),"detail availability");
        ++combinations;
    }
    results[0].contestDay=9; system.Observe(31,results,true,true);
    Check(!system.GetFrame().season.valid,"invalid summary");

    const auto root=std::filesystem::path("generated/codex_checks") / ("contest_outcome_"+
        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    farm::FarmGrid grid; Check(grid.Initialize(5,4),"grid");
    FarmEconomySystem economy; economy.Initialize();
    FarmCropSelectionSystem selection; selection.Initialize();
    FarmDateSystem date; date.Initialize();
    FarmProgressionSystem progression; progression.Initialize({},FarmProgressionMode::ContestSeason);
    FarmDocumentSystem docs; Check(docs.Initialize((root/"documents").string(),grid,economy,selection,&date,&progression),"documents");
    Check(!docs.ArchiveCompletedSeason(grid,economy,selection),"premature archive");
    Check(date.RestoreSnapshot({31,0,1}),"final day");
    Check(docs.SaveAs("Original result",grid,economy,selection),"original");
    const auto originalId=docs.GetActiveDocumentId(); const auto originalPath=docs.GetPath();
    nlohmann::json original; Check(JsonFile::Load(originalPath,original),"read original");
    Check(docs.ArchiveCompletedSeason(grid,economy,selection),"archive");
    const auto archiveId=docs.GetActiveDocumentId(); const auto archivePath=docs.GetPath();
    Check(archiveId!=originalId && date.GetDay()==31,"archive identity/state");
    nlohmann::json archive; Check(JsonFile::Load(archivePath,archive) && archive["date"]["day"]==31,"archive persisted");
    Check(docs.ArchiveCompletedSeason(grid,economy,selection) && docs.GetActiveDocumentId()!=archiveId,"unique repeated archive");
    Check(docs.Reset(grid,economy,selection),"new farm"); docs.BeginUnsavedSession();
    Check(docs.GetActiveDocumentId().empty() && docs.IsDirty() && !docs.FileExists(),"detached identity");
    Check(!docs.Save(grid,economy,selection),"unnamed save overwrote archive");
    Check(docs.SaveAs("New season",grid,economy,selection),"new save");
    nlohmann::json checkJson;
    Check(JsonFile::Load(originalPath,checkJson) && checkJson==original,"original changed");
    Check(JsonFile::Load(archivePath,checkJson) && checkJson==archive,"archive changed");
    Check(docs.Load(archiveId,grid,economy,selection) && date.GetDay()==31,"archive reload");
    Check(progression.IsContestSeason() && progression.StagePolicy().enabled,"archive mode");

    FarmDocumentSystem blocked;
    std::filesystem::create_directories(root/"blocked");
    { std::ofstream obstruction(root/"blocked/saves"); Check(obstruction.good(),"failure fixture"); obstruction << "not a directory"; }
    Check(!blocked.Initialize((root/"blocked").string(),grid,economy,selection,&date,&progression),"blocked init accepted");
    Check(date.RestoreSnapshot({31,0,1}),"blocked day");
    const auto generation=grid.GetGeneration(); const auto money=economy.GetMoney();
    Check(!blocked.ArchiveCompletedSeason(grid,economy,selection),"IO failure ignored");
    Check(grid.GetGeneration()==generation && date.GetDay()==31 && economy.GetMoney()==money,"IO failure mutated farm");

    // Separate native QA fixtures; synthetic data is not cultivation/balance evidence.
    for (int day : {11,31}) {
        FarmDocumentSystem fixture;
        Check(fixture.Initialize((root/("native_"+std::to_string(day))).string(),grid,economy,selection,&date,&progression),"fixture init");
        Check(date.RestoreSnapshot({day,0,1}),"fixture day");
        Check(fixture.SaveAs("Outcome QA",grid,economy,selection),"fixture save");
    }
    std::cout << "PASS: " << combinations << " outcome combinations, 120 skip positions, view layout/input gates, deadlines, ordered reveal/cues, archive isolation/failure/reload\nQA fixtures: " << root.string() << '\n';
}
}
int main() { try { Run(); } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; } }
