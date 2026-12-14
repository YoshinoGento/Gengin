#pragma once
#include "farm/design/LandscapeWorld.h"

namespace farm::land {
// Bounds are world-space, including the half tile at each edge, not tile indices.
struct FieldBounds {
    float x,z,halfWidth,halfDepth;
    bool operator==(const FieldBounds&) const = default;
};

inline Cell ProjectCell(Cell c,int i,const FieldBounds& field) {
    constexpr float apron=2.5f, treeReach=5.0f;
    const float dx=std::abs(X(i)-field.x)-field.halfWidth;
    const float dz=std::abs(Z(i)-field.z)-field.halfDepth;
    // One ring for shared terrain corners, plus space for tools and the field edge.
    const float clearance=(std::max)(dx,dz)-apron-pitch;
    if(clearance<=0)return BareGround();
    if(clearance<treeReach)c.tree=0;
    // The working camera looks north. A tall wall or canopy in its sightline
    // can hide crops without ever crossing the physical plot boundary.
    if(Z(i)<field.z && dx<treeReach+apron){
        const int ceiling=static_cast<int>(clearance*.25f/rise);
        c.height=static_cast<std::int8_t>((std::min)(int(c.height),ceiling));
        if(c.tree && clearance*.25f<float(c.height)*rise+9.f)c.tree=0;
    }
    return c;
}

inline Board ProtectField(const Board& source,const FieldBounds& field) {
    Board result;
    for(int i=0;i<count;++i)result[i]=ProjectCell(source[i],i,field);
    return result;
}
}
