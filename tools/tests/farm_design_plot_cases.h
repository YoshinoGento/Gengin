#pragma once
#include "farm/lab/FarmDesignPlot.h"
#include "farm/data/FarmStartingSeeds.h"

inline void CheckDesignPlot() {
    using namespace farm;
    FarmGrid grid;
    Check(grid.Initialize(5,6) && design::Prepare(grid),"design fixture");
    FarmVisualSystem visual; visual.Initialize({{0,.05f,8},1.25f,.08f});
    FarmToolActionSystem actions; actions.Initialize();
    FarmRules rules; FarmStartingSeeds{}.Apply(rules);
    FarmEconomySystem economy; economy.Initialize(rules);
    const auto generation=grid.GetGeneration();
    design::PlotView view;
    FirstPerson player; player.Enter(5,6,{});
    const auto& layout=visual.GetLayout();
    player.pitch=std::atan2(FirstPerson::eyeHeight,layout.tileSize+layout.tileGap);
    auto target=[&](int column) {
        auto eye=visual.GetTileCenter(grid,5*design::pathRow+column);
        Check(visual.TryGetSoilHeight(grid,eye,eye.y),"walking row height");
        eye.y+=FirstPerson::eyeHeight;
        const auto pose=view.Position(grid,visual,player,eye,{},0,false,1.f/60.f);
        return view.Target(grid,visual,pose,eye);
    };
    const auto type=[](int x){return x==2?CropType::Tomato:CropType::Carrot;};
    int planted=0;
    auto commit=[&](const std::optional<design::SeedPress>& press){
        if(!press) return;
        Check(grid.SetSelectedIndex(press->tile) &&
            actions.ApplyToolDetailed(grid,FarmTool::Seed,press->crop,economy).Succeeded(),"commit seed");
        view.sow.Planted(); ++planted;
    };
    for(int x=0;x<5;++x) {
        const int tile=target(x);
        Check(tile==design::seedRow*5+x && grid.GetTile(tile)->heightLevel==2,"reticle row");
        view.third=false; Check(target(x)==tile,"same first person target"); view.third=true;
        const design::SeedPress click{generation,tile,type(x)};
        const int before=planted;
        commit(view.sow.Step(generation,.01f,click));
        Check(planted==before+(x==0),"expect buffered click while swinging");
        if(planted==before) {
            static_cast<void>(target((x+1)%5)); // Aim moves after the press.
            bool delivered=false;
            for(int frame=0;frame<30 && !delivered;++frame) {
                commit(view.sow.Step(generation,1.f/60.f,{})); delivered=planted!=before;
            }
            Check(delivered,"timeout waiting for queued seed");
        }
        Check(grid.GetTile(tile)->crop==type(x),"queued seed or position changed");
    }
    Check(planted==5 && economy.GetSeedCount(CropType::Carrot)==rules.initialCarrotSeedCount-4 &&
        economy.GetSeedCount(CropType::Tomato)==rules.initialTomatoSeedCount-1,"duplicate charge");
    const design::SeedPress click{generation,10,CropType::Carrot};
    Check(!view.sow.Step(generation,0,click),"press during final swing");
    view.sow.Clear();
    Check(!view.sow.Step(generation,.08f,{}),"cancel on switch");
    view.sow.Planted(); (void)view.sow.Step(generation,0,click);
    for(int frame=0;frame<8;++frame)
        Check(!view.sow.Step(generation+1,.08f,{}),"discard old board");
    view.sow.Planted();
    const design::SeedPress first{generation,10,CropType::Tomato},second{generation,11,CropType::Carrot};
    Check(!view.sow.Step(generation,.08f,first) && !view.sow.Step(generation,.08f,second),"one waiting slot");
    (void)view.sow.Step(generation,.08f,{});
    const auto a=view.sow.Step(generation,.08f,second);
    const auto b=view.sow.Step(generation,.01f,{});
    Check(a && b && a->tile==first.tile && b->tile==second.tile,"new edge on dequeue frame");
    const float previousX=player.x,previousZ=player.z;
    player.Step(0,0,40,10,.05f,5,6);
    Check(player.x==previousX && player.z==previousZ,"look moved feet");
    auto& flight=view.flight;
    flight.altitude=9.f;
    flight.MoveVertical(2.f,0.f,0,.05f);
    Check(flight.altitude==9.f,"hover drift");
    flight.MoveVertical(3.f,0.f,-1,100.f);
    Check(flight.altitude==3.f,"below edited ground");
    flight.MoveVertical(3.f,0.f,1,100.f);
    Check(flight.altitude==16.f,"flight ceiling");
    auto aerial=visual.GetTileCenter(grid,10);
    aerial.y=flight.altitude;
    int picked=-1;
    Check(visual.TryPickTile(grid,aerial,{0,-1,0},picked) && picked==10,"aerial pick beyond planting reach");
    flight.brush=design::Brush::Canal;
    Check(!flight.CanEdit(grid,actions,10,false) && !flight.CanEdit(grid,actions,-1,false),"crop or miss bulldozed");
    flight.lastCanal=19;
    Check(!flight.Connected(20,5) && !flight.Connected(17,5) && flight.Connected(24,5),"stroke crosses gap or wraps");
    Check(grid.SetSelectedIndex(15) && flight.CanEdit(grid,actions,15,false) && actions.ToggleSelectedCanal(grid) &&
        !flight.CanEdit(grid,actions,15,false) && flight.CanEdit(grid,actions,15,true),"canal paint toggled existing tile");
    flight.brush=design::Brush::Intake;
    Check(!flight.CanEdit(grid,actions,15,true) && !flight.CanEdit(grid,actions,10,false) &&
        flight.CanEdit(grid,actions,16,false),"source overwrites crop or canal");
    flight.brush=design::Brush::Height;
    Check(!flight.CanEdit(grid,actions,15,true),"below height zero");
    for(int h=0;h<5;++h) Check(flight.CanEdit(grid,actions,15,false) && actions.RaiseSelectedTile(grid),"raise 0 to 5");
    Check(!flight.CanEdit(grid,actions,15,false) && actions.Undo() && grid.GetTile(15)->heightLevel==4 &&
        actions.Redo() && grid.GetTile(15)->heightLevel==5,"height five, undo, redo");
}
