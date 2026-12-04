#include <cassert>
#include "farm_test_edit.h"
#include "farm_forecast_fixture.h"
#include "farm/core/FarmGrid.h"
#include "farm/system/FarmIrrigationSystem.h"
#include "farm/system/FarmCanalLessonSystem.h"
#include "farm/system/FarmIrrigationLesson.h"
#include "farm/system/FarmFieldInput.h"
#include "farm/system/FarmHomeIntake.h"
#include "farm/system/FarmSeedShopSystem.h"
#include "farm/system/FarmIrrigationPreviewSystem.h"
#include "farm/system/FarmToolActionSystem.h"
#include "farm/system/FarmEconomySystem.h"
#include "farm/system/FarmGrowthComparisonSystem.h"
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
void Check(bool ok, const char* what) { if (!ok) throw std::runtime_error(what); }
}
int main() try {
    using namespace farm;
    {
        FarmCanalLessonSystem l;
        using P=FarmCanalLessonSystem::Phase;
        const auto wait=[&] {
            for(int n=0;n<1800 && l.State()==P::Flowing;++n) l.Tick(1.f/60);
            Check(l.State()==P::Reached && l.Read().received>=l.kNoticeableGain,"receipt from target, not topology");
        };
        Check(l.Begin() && l.Preview(l.kGap) && l.Connect() && l.Read().received==0,"confirmation is not delivery");
        wait();
        Check(l.TrySecond() && l.Read().received==0 && !l.Read().moved,"second design starts without evidence from the first bed");
        Check(l.Preview(18) && !l.Read().extension && !l.WillReach() && !l.Connect(),"connected neighbor but uphill");
        l.Cancel();
        Check(l.Preview(6) && l.Read().extension && !l.WillReach() && l.Connect() && l.State()==P::Choose,
              "can commit a useful unfinished route");
        Check(l.UndoExtension() && !l.UndoExtension() && l.Board().GetTile(6)->feature==FarmTileFeature::None,
              "undo only own extension");
        for(int i:{6,1,2,3,4}) Check(l.Preview(i) && l.Connect(),"alternate north route");
        wait();
        const float before=l.Moisture();
        Check(l.ToggleTargetIntake() && !l.Read().intakeOpen,"close just the bed intake");
        for(int n=0;n<60;++n) l.Tick(1.f/60);
        Check(l.Moisture()==before && l.Read().received==0 && l.Board().GetTile(4)->waterAmount>0,"closed bed, wet ditch");
        Check(l.ToggleTargetIntake() && l.Read().received==0,"opening not receipt");
        for(int n=0;n<60;++n) l.Tick(1.f/60);
        Check(l.Read().received>0 && l.Moisture()>before && l.BeginFieldWork(),"resumed and optional observation exits");
    }
    {
        FarmGrid g; Check(g.Initialize(5,2),"remote bed fixture");
        FarmTile c{}; c.feature=FarmTileFeature::WaterSource; c.waterAmount=1; Check(g.SetTile(0,c),"source");
        c.feature=FarmTileFeature::Canal; c.waterAmount=0; Check(g.SetTile(2,c) && g.SetTile(3,c),"dry downstream canal");
        FarmTile b{}; b.state=FarmTileState::Planted; b.crop=CropType::Carrot; Check(g.SetTile(8,b),"distant crop");
        FarmIrrigationSystem w; w.Initialize(); FarmIrrigationLesson e;
        FarmIrrigationPreviewSystem p; p.Initialize();
        Check(p.Begin(g,1,FarmIrrigationPreviewOperation::ToggleCanal) && p.Forecast().NewlyConnectedCrop(g)==8,"upstream edit nominates downstream bed");
        p.Cancel(); Check(p.Forecast().NewlyConnectedCrop(g)<0 && !e.Learned(g),"cancel clears nomination");
        Check(g.SetTile(1,c),"confirm upstream gap"); e.Watch(g,w,8); e.Observe(g,w);
        Check(!e.Learned(g),"no skill on topology alone");
        for(int n=0;n<600 && !e.Learned(g);++n) { w.UpdateWater(g,1.f/60,1); e.Observe(g,w); }
        Check(e.Learned(g),"remote actual receipt after upstream reconnection");
    }
    for(float speed:{1.f,4.f}) {
        FarmGrid g; Check(g.Initialize(3,2),"observer board");
        FarmIrrigationSystem w; w.Initialize(); FarmIrrigationLesson e;
        FarmTile bed{}, ditch{}, source{};
        bed.state=FarmTileState::Planted; bed.crop=CropType::Carrot;
        ditch.feature=FarmTileFeature::Canal; source.feature=FarmTileFeature::WaterSource;
        source.waterAmount=1;
        Check(g.SetTile(1,ditch) && g.SetTile(4,bed),"dry disconnected");
        e.Watch(g,w,1); w.UpdateWater(g,.1f,speed,.001f); e.Observe(g,w);
        Check(w.GetLastTileFlows(g)[4].rainReceived>0 && !e.Learned(g),"rain is not canal delivery");
        FarmEconomySystem economy; economy.Initialize(); FarmToolActionSystem tools; tools.Initialize();
        Check(g.SelectTile(4) && tools.ApplyTool(g,FarmTool::Water,CropType::Carrot,economy),"water by hand");
        e.Observe(g,w); Check(!e.Learned(g),"manual water is not irrigation");
        Check(g.SetTile(0,source),"connect source");
        e.Watch(g,w,1); e.Observe(g,w); Check(!e.Learned(g),"no receipt upon construction");
        w.UpdateWater(g,.1f,speed);
        Check(w.GetLastTileFlows(g)[4].soilReceived>0,"real receipt on planted neighbor");
        Check(e.Observe(g,w) && e.Learned(g) && e.HasCurrentReceipt(g) && !e.Observe(g,w),
            "ordinary design delivers once at tested speed");
        FarmIrrigationLesson fresh; fresh.Watch(g,w,4); fresh.Observe(g,w);
        Check(!fresh.Learned(g),"already wet bed and old step not skill");
        Check(g.SelectTile(4) && tools.SetSelectedIrrigation(g,false) && tools.Undo(),"edit and undo");
        Check(w.GetLastTileFlows(g).empty() && !e.HasCurrentReceipt(g),
            "undo invalidates displayed receipt without clearing prior experience");
        w.UpdateWater(g,.1f,speed); fresh.Observe(g,w); Check(!fresh.Learned(g),"old watch cancelled");
        fresh.Watch(g,w,4); Check(g.SetTile(4,{}),"crop disappears");
        w.UpdateWater(g,.1f,speed); fresh.Observe(g,w); Check(!fresh.Learned(g),"no credit for removed plant");
        Check(g.Initialize(3,2) && !e.Learned(g),"document generation resets learning");
    }
    std::cout<<"PASS: alternate canal, uphill, undo, actual receipts, rain/manual exclusions, intake close/reopen 1x/4x\n";
    for (float speed : {1.f,4.f}) {
        FarmGrid g; Check(g.Initialize(4,2),"first-day board");
        FarmTile source{}, ditch{}, crop{};
        source.feature=FarmTileFeature::WaterSource; source.waterAmount=1;
        ditch.feature=FarmTileFeature::Canal;
        crop.state=FarmTileState::Planted; crop.crop=CropType::Carrot;
        constexpr int other=5, target=6;
        Check(g.SetTile(0,source) && g.SetTile(1,ditch) && g.SetTile(other,crop) && g.SetTile(target,crop),"two beds");
        FarmIrrigationSystem water; water.Initialize();
        FarmIrrigationLesson lesson; lesson.WatchFirstPlant(g,water,target);
        lesson.Watch(g,water,other); water.UpdateWater(g,.1f,speed,.001f);
        const auto flows=water.GetLastTileFlows(g);
        Check(flows.size()>target && flows[other].soilReceived>0 && flows[target].soilReceived==0 &&
            flows[target].rainReceived>0 && !lesson.Observe(g,water),"wrong bed and rain are not a receipt");
        FarmIrrigationPreviewSystem preview; preview.Initialize();
        Check(preview.Begin(g,2,FarmIrrigationPreviewOperation::ToggleCanal) && !lesson.Observe(g,water),"preview is not water");
        preview.Cancel();
        Check(lesson.NeedsFirstDelivery(g) && g.SetTile(2,ditch) && !lesson.Observe(g,water),"confirm is not water");
        water.UpdateWater(g,.1f,speed);
        Check(lesson.Observe(g,water) && lesson.HasCurrentReceipt(g) && !lesson.NeedsFirstDelivery(g) &&
            !lesson.Observe(g,water),"only first measured transfer earns feedback");
        FarmIrrigationLesson preconnected; preconnected.WatchFirstPlant(g,water,target);
        Check(!preconnected.Observe(g,water),"cannot reuse previous plant's transfer");
        Check(g.SetTile(target,{}),"remove target"); lesson.Observe(g,water); preconnected.Observe(g,water);
        Check(g.SetTile(target,crop) && lesson.FirstPlant(g)<0 && !lesson.HasCurrentReceipt(g) &&
            !preconnected.NeedsFirstDelivery(g),"replanted bed cannot inherit the receipt");
        preconnected.WatchFirstPlant(g,water,target);
        preconnected.EndFirstDay(); preconnected.Watch(g,water,other);
        water.UpdateWater(g,.1f,speed);
        Check(preconnected.FirstPlant(g)<0 && preconnected.Observe(g,water),"next day resumes ordinary observations");
        preconnected.WatchFirstPlant(g,water,target);
        Check(g.Initialize(4,2) && preconnected.FirstPlant(g)<0,"other farm cannot inherit target");
    }
    std::cout<<"PASS: first plant only, unrelated delivery, preview/cancel/confirm, replant and generation at 1x/4x\n";
    {
        FarmGrid grid; Check(grid.Initialize(3,2),"seed visit board");
        FarmTile soil; soil.state=FarmTileState::Tilled;
        constexpr int bed=4;
        Check(grid.SetTile(0,soil) && grid.SetTile(bed,soil),"two indistinguishable beds");
        const auto generation=grid.GetGeneration();
        FarmToolActionSystem tools; tools.Initialize();
        FarmEconomySystem economy; economy.Initialize();
        auto next=[&](CropType crop) { return home::SeedForBed(grid,bed,generation,tools,economy,crop); };
        const auto money=economy.GetMoney();
        auto visit=next(CropType::Carrot);
        Check(visit==home::Hint{home::Step::BuySeed,bed,CropType::Carrot,generation},"no seeds: offer shop for pinned bed");
        FarmSeedShopSystem shop; shop.Open(visit.crop);
        Check(shop.BeginConfirmation(economy),"review only");
        shop.CancelConfirmation(); shop.Close();
        Check(next(CropType::Carrot)==visit && economy.GetMoney()==money && !economy.GetTotalSeedCount(),"leave unpaid and retry");
        shop.Open(CropType::Tomato); Check(shop.BeginConfirmation(economy),"review alternate crop");
        auto paid=shop.Confirm(economy); Check(paid.Succeeded(),"buy selected seed");
        auto sow=next(paid.crop);
        Check(sow==home::Hint{home::Step::Sow,bed,CropType::Tomato,generation} && next(CropType::Carrot)==sow,
            "use owned seed before suggesting another purchase");
        Check(grid.SetSelectedIndex(bed) && tools.ApplyTool(grid,FarmTool::Seed,sow.crop,economy),"plant pinned bed");
        Check(economy.GetMoney()==money-paid.spentMoney && economy.GetSeedCount(sow.crop)==0 &&
            grid.GetTile(0)->state==FarmTileState::Tilled && grid.GetTile(bed)->crop==paid.crop &&
            next(sow.crop).step==home::Step::None,"one seed once in original bed");
        Check(grid.Initialize(3,2) && grid.SetTile(bed,soil) && next(sow.crop).step==home::Step::None,"discard replaced field");
        FarmRules broke{}; broke.initialMoney=0; economy.Initialize(broke);
        Check(home::SeedForBed(grid,bed,grid.GetGeneration(),tools,economy,CropType::Carrot).tile<0,"no unaffordable guide loop");
        std::cout<<"PASS: seed handoff, cancelled sale, chosen crop, original bed, single debit, stale and unaffordable targets\n";
    }
    {
        using home::Step;
        FarmGrid g; FarmIrrigationSystem water; water.Initialize();
        FarmToolActionSystem actions; actions.Initialize();
        auto hint=[&]{water.Rebuild(g); return home::Inspect(g,water);};
        Check(hint().step==Step::None,"no home target on empty grid");
        Check(g.Initialize(5,4),"new home");
        auto p=hint();
        Check(p.step==Step::Source && p.tile%5==0 && g.GetSelectedIndex()==0,"read-only intake recommendation");
        Check(g.SetSelectedIndex(p.tile) && actions.ToggleSelectedWaterSource(g),"home source");
        auto q=hint();
        Check(q.step==Step::Canal && q.tile==p.tile+1 && g.SetSelectedIndex(q.tile) && actions.ToggleSelectedCanal(g),"home ditch");
        auto b=hint();
        Check(b.step==Step::Till && water.GetSupplyingCanalIndex(b.tile)==q.tile,"home bed linked to real ditch");
        FarmEconomySystem economy; economy.Initialize();
        Check(g.SetSelectedIndex(b.tile) && actions.ApplyTool(g,FarmTool::Hoe,CropType::Carrot,economy),"home till");
        Check(hint()==home::Hint{Step::Ready,b.tile},"existing bed is not tilled again");
        Check(actions.SetSelectedIrrigation(g,false) && hint().tile!=b.tile,"never promise a closed bed water");
        Check(pond::Start(g),"pond home");
        p=hint();
        Check(p.step==Step::Bank && pond::IsBank(g,p.tile) && g.GetTile(p.tile-1)->feature==FarmTileFeature::Canal,"real intake facing canal");
        Check(g.SetSelectedIndex(p.tile) && actions.ToggleSelectedCanal(g) && pond::IsOpen(g,p.tile),"open actual pond");
        b=hint(); Check(b.step==Step::Till && water.GetSupplyingCanalIndex(b.tile)>=0,"pond supplies bed");
        Check(g.Initialize(1,2) && hint().step==Step::None,"no space for source ditch bed");
        Check(g.Initialize(3,1),"steep field");
        FarmTile source; source.feature=FarmTileFeature::WaterSource;
        FarmTile hill; hill.heightLevel=1;
        Check(g.SetTile(0,source) && g.SetTile(1,hill) && hint().step==Step::None,"no uphill or duplicate source suggestion");
    }
    {
        FarmGrid g; assert(g.Initialize(5,4));
        FarmTile source{}, dry{}, crop{};
        source.feature=FarmTileFeature::WaterSource; source.waterAmount=1;
        dry.feature=FarmTileFeature::Canal;
        crop.state=FarmTileState::Tilled; crop.irrigationEnabled=true;
        assert(g.SetTile(5,source) && g.SetTile(7,dry) && g.SetTile(12,crop));
        assert(FarmCanalLessonSystem::FindLiveGap(g)==6 && g.GetTile(6)->feature==FarmTileFeature::None);
        assert(g.SetTile(6,crop) && FarmCanalLessonSystem::FindLiveGap(g)==-1);
        assert(g.SetTile(6,{}) && g.SetSelectedIndex(6));
        FarmToolActionSystem tools; tools.Initialize(); assert(tools.ToggleSelectedCanal(g));
        FarmIrrigationSystem water; water.Initialize(); water.Rebuild(g);
        assert(FarmCanalLessonSystem::FindLiveGap(g)==-1 && water.IsInIrrigationRange(12));
        const auto before=g.GetTile(12)->moisture;
        for (int i=0;i<240;++i) water.UpdateWater(g,1.f/60.f,1.f);
        assert(g.GetTile(12)->moisture>before);
    }
    {
        namespace F = forecast_fixture;
        using Op = FarmIrrigationPreviewOperation;
        FarmGrid g; Check(F::Build(g), "branch fixture");
        FarmIrrigationPreviewSystem p; p.Initialize();
        const auto& forecast = p.Forecast();
        Check(p.Begin(g,F::branch,Op::PlaceCanalPath), "branch preview");
        const auto summary = forecast.Summary();
        Check(summary.fields == 3 && summary.stronger == 1 && summary.weaker == 1, "branch gain and loss");
        const auto gain = *forecast.Inspect(F::gains), loss = *forecast.Inspect(F::loses);
        Check(gain.before == 0 && gain.after > 0 && loss.before > loss.after && loss.after > 0, "direction");
        Check(forecast.Inspect(F::closed)->after == 0 && !forecast.Inspect(-1) &&
            !forecast.Inspect(20) && !forecast.Inspect(F::branch) && !forecast.Inspect(4), "intake and bounds");
        Check(g.GetTile(F::branch)->feature == FarmTileFeature::None && g.GetTile(F::gains)->moisture == .32f,
            "no simulated moisture in preview");
        const auto rev = p.CandidateRevision();
        Check(!p.VisitCanalPathTile(g,F::closed) && rev == p.CandidateRevision(), "blocked segment keeps forecast");
        Check(p.VisitCanalPathTile(g,7) && p.CandidateRevision() != rev && p.VisitCanalPathTile(g,F::branch),
            "extension and retraction");
        Check(forecast.Inspect(F::gains)->after == gain.after && forecast.Inspect(F::loses)->after == loss.after, "restored prefix");
        FarmToolActionSystem tools; tools.Initialize();
        Check(p.CanConfirm(g) && tools.PlaceCanalPath(g,p.GetChangedTileIndices()) && !p.CanConfirm(g), "commit and detect stale candidate");
        p.Cancel(); Check(!forecast.Inspect(F::gains) && forecast.Summary().stronger == 0, "clear markers");
        FarmIrrigationSystem actual; actual.Initialize(); actual.Rebuild(g);
        Check(std::lround(100*actual.GetIrrigationStrength(F::gains)) == gain.after &&
            std::lround(100*actual.GetIrrigationStrength(F::loses)) == loss.after, "commit matches preview");
        Check(p.Begin(g,F::gains,Op::RaiseTerrain) && p.Forecast().Inspect(F::gains)->after == 0, "no uphill delivery");
        Check(p.Begin(g,10,Op::ToggleWaterSource) && p.Forecast().Inspect(F::loses)->after == 0 &&
            p.GetPreviewIrrigation()->GetWaterStatus(*p.GetPreviewGrid(),F::loses) == FarmWaterStatus::Retained,
            "retained water is not a lasting source");
        std::cout << "PASS: forecast branch gain/loss, closed intake, height, retained water, prefix, parity\n";
    }
    {
        FarmCanalLessonSystem lesson;
        using P = FarmCanalLessonSystem::Phase;
        using R = FarmCanalLessonSystem::Response;
        Check(lesson.Begin() && !lesson.Water().IsInIrrigationRange(lesson.Target()), "lesson starts dry");
        Check(lesson.Back() == R::Exit && lesson.Primary() == R::Handled && lesson.State() == P::Preview,
            "choose default and exit");
        Check(!lesson.Preview(-1) && lesson.State() == P::Choose && lesson.Rejected() && !lesson.WillReach(),
            "invalid replacement discards previous candidate");
        lesson.Cancel(); Check(!lesson.Rejected(), "cancel dismisses rejection");
        Check(lesson.Primary() == R::Handled && lesson.Back() == R::Handled && lesson.State() == P::Choose,
            "back cancels without exiting the preview");
        Check(!lesson.Preview(-1) && !lesson.Preview(10) && !lesson.Connect(), "invalid or occupied");
        Check(lesson.Preview(12) && lesson.WillReach(), "first prediction");
        lesson.Tick(1);
        Check(lesson.Board().GetTile(12)->feature == FarmTileFeature::None &&
            lesson.Moisture() == lesson.kDry, "no simulation or edit in preview");
        lesson.Cancel(); Check(!lesson.Connect(), "cancel does not commit");
        for (int i = 0; i < 2; ++i) {
            Check(lesson.Preview(i == 0 ? 12 : 14) && lesson.Connect() && !lesson.Connect(), "commit exactly once");
            lesson.Tick(0); Check(lesson.Moisture() == lesson.kDry, "no instantaneous gain");
            for (int step = 0; step < 60 * 10 && lesson.State() != P::Reached; ++step) lesson.Tick(1.f/60);
            Check(lesson.State() == P::Reached && lesson.Moisture() >= lesson.Before()+lesson.kNoticeableGain, "real delivery");
            if (i == 0) {
                Check(lesson.TrySecond() && lesson.Moisture() == lesson.kDry, "independent second crop");
                Check(lesson.Preview(0) && !lesson.WillReach() && !lesson.Connect(), "disconnected preview");
            }
        }
        Check(!lesson.TrySecond(), "lesson ends after second crop");
        Check(lesson.Primary() == R::Exit && lesson.Back() == R::Exit, "completion exits");
        Check(lesson.BeginFieldWork() && !lesson.BeginFieldWork(), "practice starts exactly once");
        const int plot=lesson.Selection();
        Check(!lesson.WorkAt(-1) && lesson.WorkAt(plot) && !lesson.WorkAt(plot), "till once at target");
        FieldToolWheel wheel;
        const auto scroll=[&](int delta){ if (const int turns=wheel.Sample(delta)) lesson.CycleFieldTool(turns); };
        scroll(-60); scroll(0);
        Check(lesson.Read().tool==FarmTool::Hoe, "partial notch does not change tool");
        scroll(-60);
        Check(lesson.Read().tool==FarmTool::Water, "one downward notch advances one tool");
        scroll(240);
        Check(lesson.Read().tool==FarmTool::Harvest, "upward wheel wraps across hoe");
        scroll(-360);
        Check(lesson.Read().tool==FarmTool::Seed && lesson.Read().work==FarmCanalLessonSystem::FieldStep::Sow &&
            lesson.Selection()==plot, "scroll changes selection only");
        Check(lesson.WorkAt(plot) && lesson.Board().GetTile(plot)->crop==CropType::Carrot, "sow practice seed");
        const float dry=lesson.Board().GetTile(plot)->moisture;
        lesson.CycleFieldTool(-1);
        Check(lesson.WorkAt(plot) && lesson.Board().GetTile(plot)->moisture>dry, "water sown plot");
        lesson.Equip(FarmTool::Harvest);
        Check(!lesson.WorkAt(plot) && lesson.WorkAt(lesson.kFirst) && !lesson.WorkAt(lesson.Selection()) &&
            lesson.Read().work==FarmCanalLessonSystem::FieldStep::Done, "only ripe practice plant is harvested");
        Check(lesson.Begin() && lesson.Target() == lesson.kFirst && lesson.Primary() == R::Handled &&
            lesson.Primary() == R::Handled && lesson.State() == P::Flowing, "restart and confirm by keyboard");
        Check(lesson.Primary() == R::Ignored && lesson.Back() == R::Exit, "flowing input policy");
        for (const float dt : {-1.f, std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN()})
            lesson.Tick(dt);
        Check(lesson.Moisture() == lesson.kDry && lesson.State() == P::Flowing, "invalid elapsed time");
        for (int step = 0; step < 600 && lesson.State() == P::Flowing; ++step) lesson.Tick(1.f/60);
        Check(lesson.Primary() == R::Handled && lesson.Target() == lesson.kSecond && lesson.Preview(0) &&
            lesson.Primary() == R::Handled && lesson.State() == P::Choose, "next crop and disconnected primary cancels");
        std::cout << "Canal lesson: preview, cancel, disconnected route and two watered crops passed\n";
    }
    for (float speed : {1.f, 2.f, 4.f}) {
        FarmGrid grid; Check(grid.Initialize(3, 2), "initialize");
        FarmTile source; source.feature = FarmTileFeature::WaterSource; source.waterAmount = 1;
        FarmTile canal; canal.feature = FarmTileFeature::Canal; canal.waterAmount = 1;
        FarmTile soil; soil.state = FarmTileState::Planted; soil.crop = CropType::Carrot;
        soil.moisture = 0.2f; soil.growth = 0.1f;
        Check(grid.SetTile(0, source) && grid.SetTile(1, canal) && grid.SetTile(2, soil) &&
            grid.SetTile(4, soil), "fixture");
        FarmIrrigationSystem water; water.Initialize(); water.Rebuild(grid);
        FarmToolActionSystem tools; tools.Initialize();
        Check(!tools.CanSetIrrigation(grid, 0), "reject source intake");
        Check(grid.SetSelectedIndex(2), "selection");
        Check(water.UpdateWater(grid, 0.1f, speed), "initial delivery");
        Check(water.GetLastTileFlows(grid)[2].soilReceived > 0, "open delivery");
        const float moisture = grid.GetTile(2)->moisture, stock = grid.GetTile(1)->waterAmount;
        Check(tools.SetSelectedIrrigation(grid, false), "close");
        Check(grid.GetTile(2)->moisture == moisture && grid.GetTile(1)->waterAmount == stock, "close preserves water");
        Check(!water.GetLastStep(grid).valid, "invalidate stale measurements");
        Check(water.GetAvailableIrrigationStrength(grid, 2) == 0 && water.GetAvailableCanalIndex(grid, 2) == -1,
            "closed forecast");
        Check(water.GetWaterStatus(grid, 2) == FarmWaterStatus::None, "closed status");
        Check(!tools.SetSelectedIrrigation(grid, false) && tools.GetHistory().GetUndoCount() == 1, "no-op history");
        for (int step = 0; step < 10; ++step) {
            water.UpdateWater(grid, 0.1f, speed);
            const auto summary = water.GetLastStep(grid);
            Check(summary.valid && std::isfinite(summary.balanceError) && std::abs(summary.balanceError) < 1e-4, "conservation");
            const auto flows = water.GetLastTileFlows(grid);
            Check(flows[2].soilReceived == 0 && flows[4].soilReceived > 0, "independent intake");
            Check(grid.GetTile(2)->moisture == moisture, "closed moisture retained");
        }
        assert(EditFarmTile(grid, 2, [&](auto& candidate) { candidate.growth = 0.4f; }));
        assert(EditFarmTile(grid, 2, [&](auto& candidate) { candidate.moisture = 0.15f; }));
        const float evolvedStock = grid.GetTile(1)->waterAmount;
        Check(tools.Undo() && grid.GetTile(2)->irrigationEnabled, "undo flag");
        Check(grid.GetTile(2)->growth == 0.4f && grid.GetTile(2)->moisture == 0.15f &&
            grid.GetTile(1)->waterAmount == evolvedStock, "undo does not rewind simulation");
        Check(tools.Redo() && !grid.GetTile(2)->irrigationEnabled, "redo flag");
        FarmEconomySystem economy; economy.Initialize();
        Check(tools.ApplyTool(grid, FarmTool::Water, CropType::Carrot, economy), "manual water while closed");
        Check(!grid.GetTile(2)->irrigationEnabled && grid.GetTile(2)->moisture > 0.15f, "manual water retained flag");
        Check(tools.SetSelectedIrrigation(grid, true), "reopen");
        water.UpdateWater(grid, 0.1f, speed);
        Check(water.GetLastTileFlows(grid)[2].soilReceived > 0, "reopened delivery");
        assert(EditFarmTile(grid, 2, [&](auto& candidate) { candidate.heightLevel = 1; }));
        water.Rebuild(grid);
        Check(water.GetAvailableIrrigationStrength(grid, 2) == 0, "no uphill supply");
        assert(EditFarmTile(grid, 2, [&](auto& candidate) { candidate.heightLevel = 0; }));
        Check(grid.SetTile(0, FarmTile{}), "remove source"); water.Rebuild(grid);
        Check(water.GetWaterStatus(grid, 2) == FarmWaterStatus::Retained, "disconnected reservoir available");
        Check(tools.SetSelectedIrrigation(grid, false), "close retained");
        Check(water.GetAvailableIrrigationStrength(grid, 2) == 0, "closed retained blocked");
        Check(!tools.CanSetIrrigation(grid, -1) && !tools.CanSetIrrigation(grid, 6) &&
            !tools.CanSetIrrigation(grid, 1), "bounds and feature guard");
        Check(grid.SetSelectedIndex(1) && !tools.SetSelectedIrrigation(grid, false), "reject canal");
        Check(grid.SetSelectedIndex(2), "reselect");
        FarmIrrigationPreviewSystem preview; preview.Initialize();
        Check(preview.Begin(grid, 5, FarmIrrigationPreviewOperation::RaiseTerrain), "preview");
        Check(preview.CanConfirm(grid), "preview initially valid");
        Check(tools.SetSelectedIrrigation(grid, true) && !preview.CanConfirm(grid), "stale preview");
        Check(tools.SetSelectedIrrigation(grid, false), "snapshot flag");
        FarmGrid::Snapshot snapshot; grid.CaptureSnapshot(snapshot);
        Check(grid.RestoreSnapshot(snapshot) && !grid.GetTile(2)->irrigationEnabled, "snapshot retains flag");
        Check(!tools.Undo(), "reject stale generation");
        Check(grid.Initialize(3, 2) && grid.GetTile(2)->irrigationEnabled, "reset defaults on");
    }
    FarmGrid empty; FarmToolActionSystem tools; tools.Initialize();
    Check(!tools.SetSelectedIrrigation(empty, false), "empty grid");
    FarmGrid compared; Check(compared.Initialize(2, 1), "comparison grid");
    FarmTile crop; crop.state = FarmTileState::Planted; crop.crop = CropType::Carrot;
    Check(compared.SetTile(0,crop) && compared.SetTile(1,crop), "comparison crops");
    FarmGrowthComparisonSystem comparison; comparison.Initialize();
    Check(comparison.Pin(compared,0,0) && comparison.Pin(compared,1,1) && comparison.Start(compared), "comparison start");
    Check(compared.SetSelectedIndex(0) && tools.SetSelectedIrrigation(compared,false), "comparison intake edit");
    comparison.ObserveBeforeStep(compared);
    Check(comparison.GetView(compared).status == FarmComparisonStatus::Invalidated, "comparison invalidated by editing");
    std::cout << "PASS: intake delivery/conservation 1x2x4x, manual water, history, migration state, stale preview and comparison\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << "FAIL: " << error.what() << '\n'; return 1;
}
