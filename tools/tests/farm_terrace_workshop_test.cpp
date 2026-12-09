#include "farm/lab/FarmTerraceTrial.h"
#include "farm/system/FarmDevelopmentSystem.h"
#include "farm/system/FarmDocumentSystem.h"
#include "farm/system/FarmToolActionSystem.h"
#include "farm/system/FarmVisualSystem.h"
#include "3d/LineDrawer.h"
#include <chrono>
#include <filesystem>
#include <iostream>
#include <stdexcept>

void LineDrawer::DrawLine(const Vector3&,const Vector3&,const Vector4&) {}
void LineDrawer::DrawWireCube(const Vector3&,float,const Vector4&) {}
void LineDrawer::DrawWireSphere(const Vector3&,float,const Vector4&,uint32_t) {}
static void Check(bool ok,const char* message) { if(!ok) throw std::runtime_error(message); }
#include "farm_design_plot_cases.h"
#include "farm_design_playtest_cases.h"
#include "farm/lab/FarmCreativeMeadow.h"
#include "farm/lab/FarmMeadowExhibit.h"

static void CheckMeadowExhibit() {
    using namespace farm;
    namespace ex=meadow::exhibit;
    FarmGrid grid;
    Check(grid.Initialize(5,6) && !ex::Prepare(grid),"reject incompatible exhibit board");
    Check(grid.Initialize(7,16) && design::Prepare(grid) && ex::Prepare(grid),"exhibit preset");
    FarmVisualSystem visual; FarmVisualLayout layout; layout.creativeMeadow=layout.meadowExhibit=true; visual.Initialize(layout);
    const auto pose=ex::EntryView(grid,visual);
    FirstPerson viewer; viewer.pitch=pose.rotation.x; viewer.yaw=pose.rotation.y;
    int target=-1;
    Check(visual.TryPickTile(grid,pose.position,viewer.Direction(),target) && target==ex::At(ex::gapRow),"first click must hit gap");
    Check(BuildFarmTileMeshParts(grid,7*14,visual).count==0 && BuildFarmTileMeshParts(grid,target,visual).count>0 &&
          BuildFarmTileMeshParts(grid,ex::At(ex::outletRow)-1,visual).count>0,"preserve path and raised ground");
    FarmToolActionSystem tools; tools.Initialize();
    FarmIrrigationSystem water; water.Initialize(); water.Rebuild(grid);
    const auto step=[&] {terrace::StepWater(grid,water,1.f/60);};
    const auto guide=[&] {return ex::Read(grid,water,target,true);};
    for(int i=0;i<600;++i) step();
    Check(guide()==ex::Guide::Dig && !water.IsSupplied(ex::At(ex::outletRow)) &&
          grid.GetTile(ex::At(ex::outletRow))->waterAmount==0,"no fake flow before opening");
    Check(grid.SetSelectedIndex(target) && tools.ToggleSelectedCanal(grid),"open gap with ordinary edit");
    bool arrived=false;
    for(int i=0;i<1800 && !arrived;++i) {step(); arrived=guide()==ex::Guide::Delivered;}
    Check(arrived,"guide requires measured delivery");
    Check(tools.Undo(),"undo gap"); step();
    Check(!water.IsSupplied(ex::At(ex::outletRow)) && guide()==ex::Guide::Dig,"undone channel cannot claim delivery");
    Check(ex::Read(grid,water,-1,true)==ex::Guide::Outside,"protected view");
    float countdown=0;
    Check(!ex::ConfirmRestart(countdown,true,0) && !ex::ConfirmRestart(countdown,false,3.1f) &&
          !ex::ConfirmRestart(countdown,true,0) && ex::ConfirmRestart(countdown,true,.1f) && countdown==0,
          "restart needs two intentional presses before timeout");
    std::cout<<"PASS: exhibit opening ray, scenic ground, dry gap, actual downhill delivery, undo, restart guard\n";
}

static void CheckCreativeMeadow() {
    using namespace farm;
    FarmGrid grid; Check(grid.Initialize(7,16),"meadow board");
    FarmVisualSystem visual; FarmVisualLayout layout; layout.creativeMeadow=true; visual.Initialize(layout);
    const auto origin=visual.GetTileCenter(grid,0);
    const float pitch=layout.tileSize+layout.tileGap;
    FarmToolActionSystem tools; tools.Initialize(); using C=FarmToolActionSystem::GroundCover;
    const int bed=9*7+3;
    Check(!workshop::InMeadow(7,41) && workshop::InMeadow(7,42) && !workshop::InMeadow(7,112),"edit boundary");
    Check(tools.PaintCover(grid,bed,C::Bed) && tools.PaintCover(grid,bed,C::Path) &&
          grid.GetTile(bed)->footpath && grid.GetTile(bed)->feature==FarmTileFeature::None &&
          tools.Undo() && grid.GetTile(bed)->state==FarmTileState::Tilled && !grid.GetTile(bed)->footpath &&
          tools.Redo() && tools.PaintCover(grid,bed,C::Grass),"cover undo or erase");
    FirstPerson player; player.Enter(7,16,{}); player.x=3; player.z=meadow::spawnRow;
    const auto walk=[&](float x,float z) {
        const float tx=(x-origin.x)/pitch,tz=(z-origin.z)/pitch;
        for(int i=0;i<1300;++i) {
            float dx=tx-player.x,dz=tz-player.z;
            if(std::hypot(dx,dz)<.04f) return true;
            const float n=std::hypot(dx,dz);
            player.Step(dx/n,dz/n,0,0,1.f/60,7,16,meadow::travelMargin);
            if(!meadow::CanStand(grid,visual,{player.x,player.z})) return false;
        }
        return false;
    };
    Check(walk(0.f,4.f) && walk(tour::pierX,4.f) && walk(tour::pierX,tour::pierEnd-.2f),"meadow to pier blocked");
    auto foot=meadow::Position(grid,visual,{player.x,player.z});
    Check(tour::OnPier(foot.x,foot.z) && std::abs(foot.y-tour::FootingHeight(foot.x,foot.z))<.001f,"not standing on pier");
    std::cout<<"PASS: cover edit/erase/undo, protected bounds, continuous walk from meadow to deck\n";
}

int main() try {
    CheckMeadowExhibit();
    CheckCreativeMeadow();
    CheckDesignPlaytest();
    CheckDesignPlot();
    std::cout<<"PASS: upper terrace, both camera rays, five queued seeds, crop change, inventory and cancellation\n";
    using D=FarmDevelopmentSystem;
    farm::FarmGrid grid;
    Check(grid.Initialize(5,6),"start");
    FarmEconomySystem economy; economy.Initialize();
    FarmToolActionSystem tools; tools.Initialize();
    FarmDateSystem date; date.Initialize();
    FarmStagePolicy policy{false};
    FarmStageAccessSystem access; access.Bind(date,policy); tools.BindStageAccess(access);
    farm::FarmVisualSystem visual; visual.Initialize({});
    farm::FarmTile crop; crop.state=farm::FarmTileState::Planted; crop.crop=farm::CropType::Carrot;
    crop.moisture=.4f; crop.growth=.3f;
    Check(grid.SetTile(29,crop) && grid.SetSelectedIndex(29),"crop");
    const auto position=visual.GetTileCenter(grid,29);
    const int money=economy.GetMoney();
    for(const int tiles:{48,70,84,98,112}) {
        const auto offer=D::Inspect(grid,economy);
        Check(offer.nextTiles==tiles && offer.cost==0 && D::Expand(grid,economy,offer.quote),"expand");
        Check(!D::Expand(grid,economy,offer.quote) && economy.GetMoney()==money,"stale quote");
        const int index=grid.GetWidth()*5+4;
        const auto center=visual.GetTileCenter(grid,index);
        Check(grid.GetTileCount()==tiles && grid.GetSelectedIndex()==index && grid.GetTile(index)->crop==crop.crop &&
            std::abs(center.x-position.x)<.0001f && std::abs(center.z-position.z)<.0001f,"existing land shifted");
    }
    Check(!D::Inspect(grid,economy).canExpand && grid.GetWidth()==7 && grid.GetHeight()==16,"cap");
    // Make the channel entirely in the new land, using the same commands as the runtime.
    const int top=15*7+6;
    for(int step=0;step<=5;++step) {
        Check(grid.SetSelectedIndex(top-step*7),"select");
        for(int h=0;h<5-step;++h) Check(tools.RaiseSelectedTile(grid),"raise");
        if(step==0) {
            Check(!tools.RaiseSelectedTile(grid) && tools.LowerSelectedTile(grid) &&
                tools.Undo() && grid.GetTile(top)->heightLevel==5,"height limits or undo");
            Check(tools.ToggleSelectedWaterSource(grid),"add source");
        } else {
            if(step==5) Check(!tools.LowerSelectedTile(grid),"below zero");
            Check(tools.ToggleSelectedCanal(grid),"dig canal");
        }
    }
    Check(grid.SetSelectedIndex(0) && tools.ToggleSelectedCanal(grid),"isolated ditch");
    farm::FarmIrrigationSystem irrigation; irrigation.Initialize(); irrigation.Rebuild(grid);
    constexpr int outlet=top-5*7;
    bool reached=false;
    for(int i=0;i<3600;++i) {
        farm::terrace::StepWater(grid,irrigation,1.f/60.f);
        const auto flows=irrigation.GetLastTileFlows(grid);
        if(flows.size()==112 && flows[outlet].incoming>0) reached=true;
    }
    Check(reached && grid.GetTile(0)->waterAmount==0.f,"downhill/disconnected flow");
    FarmCropSelectionSystem selection; selection.Initialize();
    FarmProgressionSystem progress; progress.Initialize({},FarmProgressionMode::FreeFarming);
    const auto path=std::filesystem::path("generated/terrace_workshop/test") /
        ("save_"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    FarmDocumentSystem docs;
    Check(tools.PaintCover(grid,10*7+2,FarmToolActionSystem::GroundCover::Path),"save path");
    Check(docs.Initialize(path.string(),grid,economy,selection,&date,&progress) &&
        docs.SaveAs("Terraces",grid,economy,selection),"save");
    farm::FarmGrid reopened; Check(reopened.Initialize(5,6),"reopen fixture");
    FarmDocumentSystem reader; FarmEconomySystem fresh; fresh.Initialize();
    Check(reader.Initialize(path.string(),reopened,fresh,selection) && reopened.GetTileCount()==112 &&
        reopened.GetTile(top)->feature==farm::FarmTileFeature::WaterSource &&
        reopened.GetTile(top)->heightLevel==5 && reopened.GetTile(outlet)->feature==farm::FarmTileFeature::Canal &&
        reopened.GetTile(5*7+4)->crop==crop.crop && reopened.GetTile(10*7+2)->footpath,"startup lost expanded farm");
    std::cout<<"PASS: 30->48->70->84->98->112, anchored crop, height limits/undo, downhill flow, isolated ditch, document reopen\n";
    return 0;
} catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
