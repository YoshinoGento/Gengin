#pragma once
#include "farm/render/FarmFarmerModel.h"

inline void CheckDesignPlaytest() {
    using namespace farm;
    FarmGrid grid; Check(grid.Initialize(7,16),"playtest board");
    FarmVisualSystem visual; visual.Initialize({});
    for(int i=0;i<grid.GetTileCount();++i) {
        FarmTile tile{}; tile.heightLevel=(i*7)%6;
        Check(grid.SetTile(i,tile),"create terraces");
    }
    // Compare the optimized picker with the soil triangles, not another bounding-box picker.
    const float pitch=visual.GetLayout().tileSize+visual.GetLayout().tileGap;
    for(int i=0;i<grid.GetTileCount();i+=3) {
        auto origin=visual.GetTileCenter(grid,i); origin.y+=4.f;
        for(float dx:{0.f,pitch*.5f}) for(const Vector3 dir:std::array<Vector3,4>{{{0,-1,0},{.14f,-1,.20f},{-.3f,-1,.1f},{0,.1f,1}}}) {
            auto eye=origin; eye.x+=dx;
            float nearest=std::numeric_limits<float>::max(); int wanted=-1;
            for(int j=0;j<grid.GetTileCount();++j) {
                float hit{};
                if(TryPickFarmSoilSurface(BuildFarmSoilSurface(grid,j,visual),eye,dir,hit) && hit<nearest) {
                    wanted=j; nearest=hit;
                }
            }
            int actual=-1; float hit{};
            Check(visual.TryPickTile(grid,eye,dir,actual,&hit)==(wanted>=0) && actual==wanted &&
                (wanted<0 || std::abs(hit-nearest)<.0001f),"terrace ray changed");
        }
    }
    design::PlotView view; view.third=false;
    FirstPerson player; player.Enter(7,16,{});
    auto eye=visual.GetTileCenter(grid,0); eye.y+=FirstPerson::eyeHeight;
    constexpr float dt=1.f/60.f;
    const auto step=[&](Vector2 displacement) {return view.Position(grid,visual,player,eye,displacement,0,false,dt);};
    float last=step({}).position.y;
    for(float change:{5.f,-5.f}) {
        eye.y+=change*visual.GetLayout().heightStep;
        for(int i=0;i<90;++i) {
            const auto p=step(i<20?Vector2{.04f,0}:Vector2{});
            Check(std::abs(p.position.y-last)<.054f && (p.position.y-last)*change>=0.f,"camera step or overshoot");
            Check(p.position.x==eye.x && p.position.z==eye.z &&
                  std::abs(view.actor.feet.y+FirstPerson::eyeHeight-eye.y)<.00001f,"horizontal lag or floating feet");
            if(i==16) Check(view.actor.yaw>1.f,"sideways walk faces old direction");
            last=p.position.y;
        }
        Check(std::abs(last-eye.y)<.0001f && view.actor.stride==0 && view.actor.kneePhase==0,"settling");
    }
    for(bool hoe:{false,true}) {
        int count=0,hoes=0,boots=0;
        view.actor.carriesHoe=hoe;
        VisitFieldWorker(view.actor,[&](const FarmMeshPart& p){
            Check(std::isfinite(p.position.y) && std::isfinite(p.pitch),"invalid joint");
            ++count; hoes+=p.shape==FarmMeshShape::FarmerHoe; boots+=p.shape==FarmMeshShape::SpectatorBoot;
        });
        Check(count==(hoe?8:7) && hoes==int(hoe) && boots==2,"field worker rig");
    }
    view.actor.carriesHoe=false; view.actor.carriesCan=true;
    for(float yaw:{0.f,.6f,1.57f,3.14f,-1.57f}) for(float age:{0.f,.12f,.50f,.94f}) {
        view.actor.yaw=yaw; int cans=0;
        VisitFieldWorker(view.actor,[&](const FarmMeshPart& p) {
            if(p.shape!=FarmMeshShape::WateringCan) return;
            ++cans;
            const auto transform=[&](float x,float y) {
                const float a=y*std::cos(p.pitch), b=y*std::sin(p.pitch);
                const float c=x*std::cos(p.yaw)+b*std::sin(p.yaw);
                return p.position+Vector3{c*std::cos(p.roll)-a*std::sin(p.roll),
                    c*std::sin(p.roll)+a*std::cos(p.roll),b*std::cos(p.yaw)-x*std::sin(p.yaw)}*p.scale.x;
            };
            const auto can=handtool::Can(view.actor,age);
            const auto nozzle=transform(.604f,.220f)-can.rose;
            const auto handle=transform(0,.339f)-handtool::Palm(view.actor,can.arm);
            Check(std::hypot(nozzle.x,nozzle.y,nozzle.z)<.0001f &&
                  std::hypot(handle.x,handle.y,handle.z)<.0001f,"can mesh detached from wrist or nozzle");
        },0.f,age);
        Check(cans==1,"carried can count");
    }
    std::cout<<"PASS: terrace rays, camera settling, grounded rig, gait, hoe and can grip/nozzle\n";
}
