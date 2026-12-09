#include "farm/lab/FarmTerraceTrial.h"
#include "farm/system/FarmTourSystem.h"
#include "farm/system/FarmVisualSystem.h"
#include "3d/LineDrawer.h"
#include <cassert>
#include <cstdlib>
#include <iostream>

void LineDrawer::DrawLine(const Vector3&,const Vector3&,const Vector4&) { std::abort(); }
void LineDrawer::DrawWireCube(const Vector3&,float,const Vector4&) { std::abort(); }
void LineDrawer::DrawWireSphere(const Vector3&,float,const Vector4&,uint32_t) { std::abort(); }

int main() {
    using namespace farm;
    using namespace terrace;
    FarmGrid grid;
    assert(Start(grid));
    FarmVisualSystem visual;
    visual.Initialize({});
    FarmIrrigationSystem irrigation;
    irrigation.Initialize();
    irrigation.Rebuild(grid);
    assert(irrigation.GetWaterSourceCount()==1 && irrigation.GetSuppliedCanalCount()==height-1);
    for(int row=0;row<height;++row) {
        const int channel=row*width+channelColumn;
        assert(grid.GetTile(channel)->heightLevel==2*(row/2));
        if(channel!=source) assert(irrigation.GetUpstreamTileIndex(channel)==channel+width);
    }
    for(int tick=0;tick<60*90;++tick) {
        StepWater(grid,irrigation,1.f/60);
        const auto flow=irrigation.GetLastTileFlows(grid);
        assert(flow.size()==width*height);
        if(tick%60==0) for(int row:{1,3}) {
            const int child=row*width+channelColumn;
            assert(flow[child].incoming>0 && flow[child+width].outgoing>0);
            assert(visual.GetTileVisualData(grid,child).waterSurfaceCenter.y <
                   visual.GetTileVisualData(grid,child+width).waterSurfaceCenter.y);
        }
    }
    std::cout<<"Water: both downhill links flowing at each second over 90 s.\n";
    for(int hz:{30,60,120}) {
        tour::Visit visit;
        visit.Enter({});
        auto& p=visit.pose.position;
        p={tour::pierX,tour::eyeHeight+tour::FootingHeight(tour::pierX,tour::pierEnd),tour::pierEnd};
        const auto walkTo=[&](float x,float z) {
            for(int n=0;n<hz*15;++n) {
                const float dx=x-p.x,dz=z-p.z;
                if(std::hypot(dx,dz)<3.3f/hz) return;
                visit.pose.rotation.y=std::atan2(dx,dz);
                visit.Move(0,1,0,0,0,false,1.f/hz);
                float soil;
                if(visual.TryGetSoilHeight(grid,p,soil)) p.y=(std::max)(p.y,soil+tour::eyeHeight);
                assert(!visit.Airborne() && !visit.flying && tour::Walkable(p.x,p.z));
            }
            std::abort();
        };
        const auto bottom=visual.GetTileCenter(grid,walkingColumn);
        walkTo(tour::pierX,tour::pierStart-.35f);
        walkTo(tour::pierX,bottom.z);
        walkTo(bottom.x,bottom.z);
        for(int row=0;row<height;++row) {
            const auto tile=visual.GetTileCenter(grid,row*width+walkingColumn);
            walkTo(tile.x,tile.z);
            assert(std::abs((p.y-tour::eyeHeight)-tile.y)<.005f);
        }
        std::cout<<"Walk: pier to upper level without jumping at "<<hz<<" Hz.\n";
    }
}
