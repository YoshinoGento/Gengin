#pragma once
#include "farm/design/LandscapeWorld.h"
namespace farm::land {
// The pixel shader filters these centre samples in world space, independently of the terrain mesh.
struct WaterLook {
    float bank=-.55f,stream=0;
};
inline WaterLook SampleWaterLook(const World& w,int i){
    if(w.Distance(i)<0)return {};
    int n=0;
    for(int d=0;d<4;++d)n+=w.Distance(Neighbour(i,d))>=0;
    return {n<4?.50f:1.55f,n<=2?1.f:n==3?.23f:0.f};
}
}
