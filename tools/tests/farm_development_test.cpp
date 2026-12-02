#include "farm/system/FarmDevelopmentSystem.h"
#include "farm/system/FarmProgressLessons.h"
#include "farm/system/FarmDiseaseLessons.h"
#include "farm/system/FarmPestSystem.h"
#include "farm/system/FarmPondBank.h"
#include "farm/system/FarmIrrigationLesson.h"
#include "farm/system/FarmDocumentSystem.h"
#include "farm/system/FarmIrrigationSystem.h"
#include "farm/render/FarmMeshLayout.h"
#include "3d/LineDrawer.h"
#include "io/JsonFile.h"
#include <chrono>
#include <atomic>
#include <filesystem>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <cstdlib>

// Fault injection is test-only: each vector allocation in Expand must be atomic.
int allocationsUntilFailure = -1;
void* operator new(std::size_t size) {
    if (allocationsUntilFailure == 0) throw std::bad_alloc{};
    if (allocationsUntilFailure > 0) --allocationsUntilFailure;
    if (void* result = std::malloc(size == 0 ? 1 : size)) return result;
    throw std::bad_alloc{};
}
void operator delete(void* value) noexcept { std::free(value); }
void operator delete(void* value, std::size_t) noexcept { std::free(value); }

// Pure mesh tests do not create a graphics device.
void LineDrawer::DrawLine(const Vector3&, const Vector3&, const Vector4&) {}
void LineDrawer::DrawWireCube(const Vector3&, float, const Vector4&) {}
void LineDrawer::DrawWireSphere(const Vector3&, float, const Vector4&, uint32_t) {}

namespace {
using D = FarmDevelopmentSystem;
void Check(bool ok, const char* message) { if (!ok) throw std::runtime_error(message); }
void Sales(FarmEconomySystem& economy, int sales) {
    auto snapshot = economy.CaptureSnapshot(); snapshot.lifetimeSales = sales;
    Check(economy.RestoreSnapshot(snapshot), "sales fixture");
}
void Money(FarmEconomySystem& economy, int money) {
    auto snapshot = economy.CaptureSnapshot(); snapshot.money = money;
    Check(economy.RestoreSnapshot(snapshot), "money fixture");
}
bool Expand(farm::FarmGrid& grid, FarmEconomySystem& economy) {
    return D::Expand(grid,economy,D::Inspect(grid,economy).quote);
}
FarmCropQualityResult Quality(farm::CropType crop) {
    FarmCropQualityResult q;
    q.crop=crop; q.basePrice=100; q.salePrice=150; q.score=90;
    q.maturity=1; q.waterBalance=.8f; q.terrainFit=.8f;
    q.nutrientBalance=.8f; q.nutrientKnown=true; q.harvestSize={1.25f,true};
    return q;
}
bool Same(const farm::FarmTile& a, const farm::FarmTile& b) {
    return a.heightLevel==b.heightLevel && a.feature==b.feature && a.state==b.state &&
        a.crop==b.crop && a.moisture==b.moisture && a.growth==b.growth && a.waterAmount==b.waterAmount &&
        a.irrigationEnabled==b.irrigationEnabled && a.soilNutrients==b.soilNutrients && a.pests==b.pests &&
        a.careHistory.drySeconds==b.careHistory.drySeconds && a.careHistory.lowSeconds==b.careHistory.lowSeconds &&
        a.careHistory.goodSeconds==b.careHistory.goodSeconds && a.careHistory.excessSeconds==b.careHistory.excessSeconds &&
        a.careHistory.efficiencySeconds==b.careHistory.efficiencySeconds &&
        a.careHistory.nutrientGrowth==b.careHistory.nutrientGrowth && a.careHistory.nutrientSupply==b.careHistory.nutrientSupply;
}
void Economy() {
    FarmEconomySystem economy; economy.Initialize();
    Check(!economy.SellAll().Succeeded() && economy.GetLifetimeSales()==0, "empty sale");
    Check(economy.AddHarvest(Quality(farm::CropType::Carrot),4,8), "harvest");
    Check(economy.AddHarvest(Quality(farm::CropType::Tomato),1,8), "reserved harvest");
    const int id=economy.GetHarvestRecord(1)->id;
    Check(economy.SetHarvestProtection(id,true,economy.GetInventoryGeneration()) &&
        economy.SetContestReservation(id,true,economy.GetInventoryGeneration()), "protect/reserve");
    Check(economy.PreviewSale().earnedMoney==600 && economy.GetLifetimeSales()==0, "preview adds sales");
    Check(economy.SellAll().earnedMoney==600 && economy.GetLifetimeSales()==600 &&
        economy.GetTotalCropCount()==1, "committed sale accounting");
    Check(!economy.SellAll().Succeeded() && economy.GetLifetimeSales()==600, "protected sale accounting");
    Check(economy.BuySeed(farm::CropType::Carrot).Succeeded() && economy.GetLifetimeSales()==600, "purchase reduces sales");
    auto snapshot=economy.CaptureSnapshot(); snapshot.money=INT_MAX;
    Check(economy.RestoreSnapshot(snapshot) && economy.AddHarvest(Quality(farm::CropType::Carrot)), "overflow fixture");
    Check(!economy.SellAll().Succeeded() && economy.GetLifetimeSales()==600, "failed sale added sales");
    snapshot=economy.CaptureSnapshot(); snapshot.money=0; snapshot.lifetimeSales=INT_MAX-1;
    Check(economy.RestoreSnapshot(snapshot) && economy.SellAll().Succeeded() &&
        economy.GetLifetimeSales()==INT_MAX, "sales saturation");
    snapshot=economy.CaptureSnapshot(); snapshot.lifetimeSales=-1;
    Check(!economy.RestoreSnapshot(snapshot) && economy.GetLifetimeSales()==INT_MAX, "negative sales accepted");
    economy.Initialize(); Check(economy.GetLifetimeSales()==0, "new game retains revenue");
}
void Expansion() {
    for (int sales : {0,499,500,1499,1500,INT_MAX})
        Check(D::Rank(sales)==(sales>=1500 ? 3 : sales>=500 ? 2 : 1), "rank boundary");
    farm::FarmGrid grid; Check(grid.Initialize(5,4), "grid");
    FarmEconomySystem economy; economy.Initialize();
    farm::FarmTile crop;
    crop.state=farm::FarmTileState::Planted; crop.crop=farm::CropType::Carrot; crop.growth=.4f;
    crop.moisture=.5f; crop.soilNutrients=.7f; crop.irrigationEnabled=false;
    crop.careHistory={1,2,3,4,5,.2f,.1f}; crop.pests={6,1};
    farm::FarmTile source; source.feature=farm::FarmTileFeature::WaterSource; source.waterAmount=.7f;
    Check(grid.SetTile(18,crop) && grid.SetTile(19,source) && grid.SetSelectedIndex(19), "tile fixture");
    farm::FarmGrid::Snapshot before; grid.CaptureSnapshot(before);
    Check(!Expand(grid,economy), "unearned expansion");
    Sales(economy,500);
    Check(!D::Inspect(grid,economy,true).canExpand && D::Inspect(grid,economy).remainingSales==1000, "view guards");
    Check(!Expand(grid,economy), "unaffordable expansion");
    Money(economy,5000);
    const auto quote=D::Inspect(grid,economy).quote;
    const int money=economy.GetMoney();
    Check(D::Expand(grid,economy,quote) && grid.GetHeight()==5 && grid.GetSelectedIndex()==19 &&
        economy.GetMoney()==money-D::kExpansionCosts[0], "first expansion");
    Check(!D::Expand(grid,economy,quote) && !Expand(grid,economy), "duplicate/unearned row");
    Sales(economy,1500);
    Check(Expand(grid,economy) && grid.GetHeight()==6 && economy.GetMoney()==money-2400, "second expansion payment");
    Check(!Expand(grid,economy), "maximum area exceeded");
    for (int i=0;i<30;++i)
        Check(Same(*grid.GetTile(i),i<20 ? before.tiles[i] : farm::FarmTile{}), "expansion changed existing cells/defaults");
    Check(!grid.RestoreSnapshot(before), "ordinary Undo changed dimensions");
    farm::FarmGrid::Snapshot expanded; grid.CaptureSnapshot(expanded);
    for (int type=0;type<5;++type) {
        auto bad=expanded;
        if(type==0) bad.width=INT_MAX;
        if(type==1) bad.selectedY=6;
        if(type==2) bad.tiles.pop_back();
        if(type==3) bad.tiles[0].moisture=std::numeric_limits<float>::quiet_NaN();
        if(type==4) bad.height=0;
        auto generation=grid.GetGeneration();
        Check(!grid.ReplaceSnapshot(bad) && grid.GetGeneration()==generation && Same(*grid.GetTile(18),crop), "invalid replace mutated grid");
    }
    farm::FarmGrid custom; Check(custom.Initialize(3,3), "custom");
    Check(!Expand(custom,economy), "custom size expansion");
    farm::FarmIrrigationSystem irrigation; irrigation.Initialize(); irrigation.Rebuild(grid);
    farm::FarmTile soil; soil.state=farm::FarmTileState::Tilled;
    farm::FarmTile canal; canal.feature=farm::FarmTileFeature::Canal; canal.waterAmount=.7f;
    Check(grid.SetTile(24,canal) && grid.SetTile(29,soil), "new canal/soil");
    irrigation.Rebuild(grid);
    Check(irrigation.UpdateWater(grid,.25f,1) && grid.GetTile(29)->moisture>0, "new row not irrigated");
}
void LessonProgress() {
    using L=farm::FarmProgressLessons; using N=L::Note; using C=farm::CropType;
    for (float speed:{1.f,2.f,4.f}) {
        farm::FarmGrid g; Check(g.Initialize(5,4),"baseline grid");
        FarmDateSystem date; date.Initialize(); Check(date.RestoreSnapshot({10,59,speed}),"day before unlock");
        FarmStagePolicy policy{true}; FarmStageAccessSystem access; access.Bind(date,policy);
        FarmEconomySystem e; e.Initialize(); e.BindStageAccess(access); Money(e,4000);
        farm::FarmSowingLesson use; L l;
        const auto tick=[&]{use.Bind(g.GetGeneration()); l.Observe(L::Inspect(g,e,date.GetDay()),use);};
        tick(); Check(l.Next()==N::None && !l.CropHint(C::Tomato,use),"no old news");
        auto failed=e.BuySeed(C::Tomato); use.Bought(failed); Check(!use.Used(C::Tomato),"locked purchase not skill");
        date.Update(1.f); Sales(e,500); tick();
        Check(l.Next(true)==N::None && l.Next()==N::Tomato && l.CropHint(C::Tomato,use),"hold then resume with actual unlock");
        l.Dismiss(N::Tomato,g.GetGeneration()+1); Check(l.Next()==N::Tomato,"stale dismiss");
        use.Bought(e.BuySeed(C::Tomato)); tick();
        Check(!l.CropHint(C::Tomato,use) && use.NeedsBagHint(C::Tomato) && l.Next()==N::Expansion,"purchase before reading, not sowing");
        Money(e,0); tick(); Check(l.Next()==N::Rank,"expired expansion not offered");
        Money(e,4000); tick(); l.Dismiss(N::Expansion,g.GetGeneration()); tick();
        Check(l.Next()==N::None && D::Inspect(g,e).canExpand,"dismiss not an expansion");
        Money(e,0); tick(); Money(e,4000); tick(); Check(l.Next()==N::None,"no duplicate");
        l.PlacedRepellent(); Check(!l.OfferRepellentHelp(),"successful installation remembered separately from presence");
        Check(Expand(g,e),"actual expansion"); use.AfterExpansion(g.GetGeneration());
        l.Expanded(L::Inspect(g,e,date.GetDay())); tick();
        Check(use.Used(C::Tomato) && !l.OfferRepellentHelp() && g.GetHeight()==5,"only actual expansion carries experience");
        date.Update(10*date.GetDayLengthSeconds()/speed); tick(); Check(l.Next()==N::Pumpkin,"next stage");
        l.Dismiss(N::Pumpkin,g.GetGeneration()); tick(); Check(l.Next()==N::None && l.CropHint(C::Pumpkin,use),"dismiss not mastery");
        Check(g.Initialize(5,4),"farm switch"); tick();
        Check(l.Next()==N::None && l.OfferRepellentHelp() && !use.Used(C::Tomato) && l.CropHint(C::Tomato,use),"load advanced farm with unknown history");
        Check(date.RestoreSnapshot({1,0,speed}),"rewind"); tick();
        date.Update(20*date.GetDayLengthSeconds()/speed); tick(); Check(l.Next()==N::BothCrops,"coalesced day jump");
        l.Dismiss(N::BothCrops,g.GetGeneration()); tick(); Check(l.Next()==N::Expansion,"other eligible news survives crop dismissal");
        l.Dismiss(N::Expansion,g.GetGeneration()); tick(); Check(l.Next()==N::None,"no replay after skip");
        policy.enabled=false; tick(); Check(!l.CropHint(C::Pumpkin,use) && l.Next()==N::None,"unrestricted mode");
    }
    std::cout<<"PASS: phase4 actual unlocks at 1x/2x/4x, coalescing, purchase before read, recheck, skip, expansion and load\n";
}

void ConsecutiveExpansionNews() {
    using Lessons=farm::FarmProgressLessons;
    using Note=Lessons::Note;
    farm::FarmGrid grid; Check(grid.Initialize(5,4),"chain farm");
    FarmDateSystem date; date.Initialize(); Check(date.RestoreSnapshot({21,0,1}),"chain date");
    FarmStagePolicy policy{true}; FarmStageAccessSystem access; access.Bind(date,policy);
    FarmEconomySystem economy; economy.Initialize(); economy.BindStageAccess(access);
    Sales(economy,1500); Money(economy,4000);
    Lessons lessons; farm::FarmSowingLesson use;
    const auto facts=[&]{return Lessons::Inspect(grid,economy,date.GetDay());};
    use.Bind(grid.GetGeneration()); lessons.Observe(facts(),use);
    Check(lessons.Next()==Note::None,"existing save must start quietly");
    lessons.ReadDevelopment();
    const auto firstGeneration=grid.GetGeneration();
    Check(Expand(grid,economy) && D::Inspect(grid,economy).canExpand,"second paid row should now be affordable");
    use.AfterExpansion(grid.GetGeneration()); lessons.Expanded(facts()); lessons.Observe(facts(),use);
    lessons.Dismiss(Note::Expansion,firstGeneration);
    Check(lessons.Next(true)==Note::None && lessons.Next()==Note::Expansion,"new paid row missed after confirmed expansion");
    farm::FarmDiseaseLessons health;
    auto pest=*grid.GetTile(0); pest.state=farm::FarmTileState::Planted; pest.crop=farm::CropType::Carrot;
    pest.pests.warningDay=21; Check(grid.SetTile(0,pest),"install simultaneous incident");
    auto next=[&]{ return lessons.Next(health.Inspect(grid).BlocksNews(true)); };
    Check(next()==Note::None,"pest hides current offer");
    Check(FarmPestSystem::Cure(grid,0,21) && next()==Note::Expansion,"still valid expansion resumes");
    Check(grid.SetTile(0,pest),"second incident");
    Money(economy,100); lessons.Observe(facts(),use);
    Check(next()==Note::None && FarmPestSystem::Cure(grid,0,21) && next()==Note::None,"quote expired while suppressed");
    Money(economy,3400); lessons.Observe(facts(),use); Check(lessons.Next()==Note::Expansion,"valid offer returns");
    lessons.ReadDevelopment(); lessons.Observe(facts(),use); Check(lessons.Next()==Note::None,"no duplicate for same row");
    Check(Expand(grid,economy),"second purchase");
    use.AfterExpansion(grid.GetGeneration()); lessons.Expanded(facts()); lessons.Observe(facts(),use);
    Check(grid.GetHeight()==6 && economy.GetMoney()==1600 && lessons.Next()==Note::None,"maximum area has no offer");
}

// Measure observers alone; neither water simulation nor drawing is in this interval.
void LessonCost() {
    farm::FarmGrid g; Check(g.Initialize(5,6),"benchmark field"); FarmEconomySystem e; e.Initialize();
    farm::FarmIrrigationSystem water; water.Initialize();
    farm::FarmTile t{}; t.state=farm::FarmTileState::Planted; t.crop=farm::CropType::Carrot;
    Check(g.SetTile(0,t),"benchmark bed"); farm::FarmIrrigationLesson irrigation; irrigation.Watch(g,water,0);
    farm::FarmProgressLessons progress; farm::FarmSowingLesson use; use.Bind(g.GetGeneration());
    constexpr int samples=100000; int sink=0;
    for (int pass=0;pass<4;++pass) for(int mode=0;mode<2;++mode) {
        const auto start=std::chrono::steady_clock::now();
        for(int i=0;i<samples;++i) {
            std::atomic_signal_fence(std::memory_order_seq_cst);
            if (mode) { progress.Observe(progress.Inspect(g,e,1),use); sink+=static_cast<int>(progress.Next()); }
            else { irrigation.Observe(g,water); sink+=irrigation.Learned(g); }
        }
        const double ns=std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-start).count()/samples;
        if(pass) std::cout<<"observer_ns_per_call "<<(mode?"progress":"irrigation_no_new_step")<<" "<<ns<<"\n";
    }
    Check(sink==0,"benchmark unexpectedly taught a lesson");
    // Leave one disconnected spur under observation. The simulation advances outside the timed interval.
    t={}; t.feature=farm::FarmTileFeature::Canal; Check(g.SetTile(6,t),"disconnected spur");
    water.Rebuild(g); irrigation.Watch(g,water,6);
    using Clock=std::chrono::steady_clock;
    constexpr int frames=4000;
    for (int speed:{1,2,4}) for (int pass=0;pass<4;++pass) {
        double canalNs=0,newsNs=0;
        for(int i=0;i<frames;++i) {
            const auto before=water.MeasurementRevision();
            water.UpdateWater(g,1.f/60,static_cast<float>(speed));
            Check(water.MeasurementRevision()!=before,"live step required");
            allocationsUntilFailure=0;
            const auto a=Clock::now();
            irrigation.Observe(g,water);
            const auto b=Clock::now();
            progress.Observe(progress.Inspect(g,e,1),use);
            const auto c=Clock::now();
            allocationsUntilFailure=-1;
            canalNs+=std::chrono::duration<double,std::nano>(b-a).count();
            newsNs+=std::chrono::duration<double,std::nano>(c-b).count();
            Check(!irrigation.Learned(g) && progress.Next()==farm::FarmProgressLessons::Note::None,"empty event generated");
        }
        if(pass) std::cout<<"live_observer_ns "<<speed<<"x "<<canalNs/frames<<" "<<newsNs/frames<<"\n";
    }
}
void PurchaseGuards() {
    farm::FarmGrid grid; Check(grid.Initialize(5,4), "guard grid");
    FarmEconomySystem economy; economy.Initialize(); Sales(economy,1500); Money(economy,6000);
    FarmDateSystem date; date.Initialize(); FarmStagePolicy policy{true};
    FarmStageAccessSystem access; access.Bind(date,policy); economy.BindStageAccess(access);
    for (int day : {1,10}) {
        Check(date.RestoreSnapshot({day,0,1}), "date fixture");
        const auto view=D::Inspect(grid,economy);
        Check(view.unlockDay==11 && !view.stageReady && !Expand(grid,economy), "early first expansion");
    }
    Check(date.RestoreSnapshot({11,0,1}), "day11");
    auto offer=D::Inspect(grid,economy);
    Check(offer.canExpand && offer.seedReserve==180 && offer.moneyAfter==5400, "day11 offer");
    const auto generation=grid.GetGeneration();
    for (int allocation=0;allocation<3;++allocation) {
        allocationsUntilFailure=allocation;
        const bool expanded=D::Expand(grid,economy,offer.quote);
        allocationsUntilFailure=-1;
        Check(!expanded && grid.GetGeneration()==generation && grid.GetHeight()==4 &&
            economy.GetMoney()==6000 && economy.GetInventoryGeneration()==offer.quote.inventoryGeneration,
            "allocation failure charged or mutated");
    }
    Check(D::Inspect(grid,economy).quote==offer.quote && economy.GetMoney()==6000, "inspect/cancel mutated state");
    auto bad=offer.quote; --bad.cost;
    Check(!D::Expand(grid,economy,bad), "tampered quote");
    Check(economy.BuySeed(farm::CropType::Carrot).Succeeded() && !D::Expand(grid,economy,offer.quote), "stale purchase accepted");
    offer=D::Inspect(grid,economy);
    Check(economy.RestoreSnapshot(economy.CaptureSnapshot()) && !D::Expand(grid,economy,offer.quote), "stale inventory accepted");
    offer=D::Inspect(grid,economy);
    Check(date.RestoreSnapshot({10,0,1}) && !D::Expand(grid,economy,offer.quote), "clock rewind ignored");
    Check(date.RestoreSnapshot({11,0,1}), "restore day11");
    Money(economy,779); Check(!Expand(grid,economy), "seed reserve not enforced");
    Money(economy,780); offer=D::Inspect(grid,economy);
    Check(D::Expand(grid,economy,offer.quote) && economy.GetMoney()==180 &&
        economy.GetInventoryGeneration()!=offer.quote.inventoryGeneration && economy.GetLifetimeSales()==1500,
        "exact first cost and reserve");
    Check(economy.BuySeed(farm::CropType::Tomato).Succeeded() &&
        economy.BuySeed(farm::CropType::Tomato).Succeeded() && economy.GetMoney()==0, "reserve cannot buy two seeds");
    Money(economy,6000);
    Check(date.RestoreSnapshot({20,0,1}) && !Expand(grid,economy) &&
        D::Inspect(grid,economy).unlockDay==21, "early second expansion");
    Check(date.RestoreSnapshot({21,0,1}), "day21");
    Money(economy,2079); Check(!Expand(grid,economy), "second reserve ignored");
    Money(economy,2080); Check(Expand(grid,economy) && economy.GetMoney()==280, "exact second cost");
    Check(date.RestoreSnapshot({1,0,1}) && grid.GetHeight()==6 && D::Inspect(grid,economy).maximumArea,
        "old expanded farm shrank");
    Check(grid.Initialize(5,4), "free fixture"); policy.enabled=false; Money(economy,5000);
    Check(D::Inspect(grid,economy).unlockDay==0 && Expand(grid,economy), "free/legacy date gate");
    auto snapshot=economy.CaptureSnapshot(); snapshot.money=INT_MAX; snapshot.seedPrices.fill(INT_MAX);
    Check(economy.RestoreSnapshot(snapshot) && D::Inspect(grid,economy).seedReserve==INT_MAX &&
        !Expand(grid,economy), "reserve overflow");
}
void Save() {
    farm::FarmGrid grid; Check(grid.Initialize(5,4), "save grid");
    FarmEconomySystem economy; economy.Initialize();
    FarmCropSelectionSystem selection; selection.Initialize();
    FarmDateSystem date; date.Initialize();
    FarmProgressionSystem progression; progression.Initialize({},FarmProgressionMode::FreeFarming);
    FarmDocumentSystem docs;
    const auto root=std::filesystem::path("generated/codex_checks") /
        ("development_save_"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    Check(docs.Initialize(root.string(),grid,economy,selection,&date,&progression), "docs init");
    Check(docs.SaveAs("Initial",grid,economy,selection), "initial save");
    const auto initialId=docs.GetActiveDocumentId();
    Sales(economy,1500);
    Money(economy,5000);
    Check(Expand(grid,economy) && Expand(grid,economy), "save expansion");
    farm::FarmTile tile; tile.state=farm::FarmTileState::Tilled; tile.soilNutrients=.9f;
    Check(grid.SetTile(29,tile) && grid.SetSelectedIndex(29) && docs.SaveAs("Expanded",grid,economy,selection), "expanded save");
    const auto id=docs.GetActiveDocumentId(), path=docs.GetPath();
    nlohmann::json saved;
    Check(JsonFile::Load(path,saved) && saved["schemaVersion"]==FarmDocumentSystem::kCurrentSchemaVersion && saved["economy"]["lifetimeSales"]==1500, "current schema");
    Check(docs.Load(initialId,grid,economy,selection) && grid.GetHeight()==4 && economy.GetLifetimeSales()==0, "smaller save load");
    Check(docs.Load(id,grid,economy,selection) && grid.GetHeight()==6 && grid.GetSelectedIndex()==29 &&
        Same(*grid.GetTile(29),tile) && economy.GetLifetimeSales()==1500 && economy.GetMoney()==2600, "expanded save load");
    for (int kind=0;kind<11;++kind) {
        auto bad=saved;
        if(kind==0) bad["economy"].erase("lifetimeSales");
        if(kind==1) bad["economy"]["lifetimeSales"]=-1;
        if(kind==2) bad["economy"]["lifetimeSales"]=4294967296ULL;
        if(kind==3) bad["economy"]["lifetimeSales"]=true;
        if(kind==4) bad["economy"]["lifetimeSales"]=1500.0;
        if(kind==5) bad["economy"]["lifetimeSales"]=nullptr;
        if(kind==6) bad["grid"]["width"]=4294967301ULL;
        if(kind==7) bad["grid"]["selectedIndex"]=30;
        if(kind==8) bad["grid"]["height"]=7;
        if(kind==9) bad["tiles"].erase(bad["tiles"].begin());
        if(kind==10) bad["schemaVersion"]=FarmDocumentSystem::kCurrentSchemaVersion + 1;
        const auto generation=grid.GetGeneration();
        Check(JsonFile::Save(path,bad) && !docs.Load(id,grid,economy,selection) && grid.GetGeneration()==generation &&
            grid.GetHeight()==6 && economy.GetLifetimeSales()==1500 && Same(*grid.GetTile(29),tile), "invalid load not atomic");
    }
    auto legacy=saved; legacy["schemaVersion"]=20; legacy["economy"].erase("lifetimeSales");
    Check(JsonFile::Save(path,legacy) && docs.Load(id,grid,economy,selection) && economy.GetLifetimeSales()==0 &&
        grid.GetHeight()==6 && economy.GetMoney()==2600, "legacy land or money changed");
    Check(JsonFile::Save(path,saved) && docs.Load(id,grid,economy,selection), "restore fixture");
    farm::FarmGrid fresh; Check(fresh.Initialize(5,4), "fresh grid");
    FarmEconomySystem freshEconomy; freshEconomy.Initialize();
    FarmDocumentSystem reopened;
    Check(reopened.Initialize(root.string(),fresh,freshEconomy,selection) && fresh.GetHeight()==6 &&
        freshEconomy.GetLifetimeSales()==1500, "startup expanded save");
    Check(docs.Reset(grid,economy,selection) && grid.GetHeight()==4 && farm::pond::IsBank(grid,grid.GetSelectedIndex()) &&
        economy.GetLifetimeSales()==0, "reset did not reset rank/area");
}
void MeshBounds() {
    farm::FarmGrid grid; Check(grid.Initialize(5,6), "mesh grid");
    farm::FarmVisualSystem visual; visual.Initialize({});
    std::size_t maximum=0;
    for (int pattern=0;pattern<8;++pattern) {
        for(int i=0;i<30;++i) {
            farm::FarmTile tile; tile.heightLevel=(i+i/5)%3;
            if(pattern<4) tile.state=pattern%2 ? farm::FarmTileState::Tilled : farm::FarmTileState::Empty;
            else if(pattern==4 || (i+i/5)%2) {
                tile.feature=farm::FarmTileFeature::Canal; tile.waterAmount=pattern==7 ? 0.f : .8f;
            }
            Check(grid.SetTile(i,tile), "mesh fixture");
        }
        std::size_t parts=0;
        for(int i=0;i<30;++i) {
            const auto mesh=farm::BuildFarmTileMeshParts(grid,i,visual);
            Check(mesh.count>0 && mesh.count<=mesh.parts.size(), "mesh capacity"); parts+=mesh.count;
            for(std::size_t j=0;j<mesh.count;++j) {
                const auto& p=mesh.parts[j];
                Check(std::isfinite(p.position.x) && std::isfinite(p.position.y) && std::isfinite(p.position.z) &&
                    p.scale.x>0 && p.scale.y>0 && p.scale.z>0, "invalid part geometry");
            }
            const auto center=visual.GetTileCenter(grid,i);
            Check(std::abs(center.x)+.715f<4 && center.z-.715f>3.2f && center.z+.715f<12.8f, "outside scenery keepout");
        }
        maximum=(std::max)(maximum,parts);
        Check(parts<=30*32, "expanded renderer budget");
    }
    std::cout << "30-cell mesh maximum in tested patterns: " << maximum << "/960\n";
}
}
int main() try {
    Economy(); Expansion(); PurchaseGuards(); Save(); MeshBounds(); LessonProgress(); ConsecutiveExpansionNews(); LessonCost();
    std::cout << "farm_development_test: PASS\n";
    return 0;
} catch(const std::exception& e) { std::cerr << "farm_development_test: " << e.what() << '\n'; return 1; }
