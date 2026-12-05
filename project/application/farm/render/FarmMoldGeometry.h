#pragma once
#include "farm/render/FarmRainGeometry.h"
#include "farm/system/FarmMoldVisualSystem.h"

namespace farm::mold {
using rain::Vertex;
inline constexpr int kPuffs = 7;
inline constexpr std::array<Vector3,6> kRim{{{1,0,0},{.5f,.866f,0},{-.5f,.866f,0},
    {-1,0,0},{-.5f,-.866f,0},{.5f,-.866f,0}}};
// Narrow lobes lie either in the furrow or on the ridge top, never suspended over a furrow.
struct Lobe { float x,z,rx,rz; bool ridge; };
inline constexpr std::array<Lobe,7> kMat{{
    {-.78f,-.13f,.065f,.26f,false},{-.78f,.12f,.06f,.21f,false},
    {.78f,-.19f,.06f,.22f,false},{.78f,.11f,.065f,.25f,false},
    {0,.27f,.115f,.24f,true},{-.28f,-.04f,.13f,.17f,true},{.28f,.18f,.13f,.15f,true}}};
inline constexpr std::size_t kFanVertices = kRim.size()*3;
inline constexpr std::size_t kVertexCount = FarmMoldFrame::kBeds*(kMat.size()+kPuffs)*kFanVertices;

inline constexpr std::array<Vector2,8> kShieldEdge{{{0,1},{.84f,.70f},{.76f,-.24f},{.46f,-.69f},
                                                    {0,-1},{-.46f,-.69f},{-.76f,-.24f},{-.84f,.70f}}};
inline constexpr std::size_t kShieldVertices=2*kShieldEdge.size()*3+6;
static_assert(kShieldVertices<=kMat.size()*kFanVertices);
inline void Shield(std::span<Vertex> out, const FarmMoldFrame::Bed& b, const Vector3& right, const Vector3& up) noexcept {
    // A camera-facing sign to the right of the plant, away from the moisture dial.
    const auto point=[&](float x,float y) {
        const float dx=(.52f+.25f*x)*b.unit, dy=.25f*y*b.unit;
        return Vector3{b.root.x+right.x*dx+up.x*dy,b.root.y+.55f*b.unit+right.y*dx+up.y*dy,
            b.root.z+right.z*dx+up.z*dy};
    };
    std::size_t n=0;
    const auto face=[&](float factor,const Vector4& ink) {
        for (std::size_t i=0;i<kShieldEdge.size();++i) {
            const auto a=kShieldEdge[i], c=kShieldEdge[(i+1)%kShieldEdge.size()];
            out[n++]={point(0,0),ink}; out[n++]={point(a.x*factor,a.y*factor),ink};
            out[n++]={point(c.x*factor,c.y*factor),ink};
        }
    };
    face(1.f,{1.f,.97f,.76f,1}); face(.77f,{.025f,.24f,.20f,1});
    constexpr Vector4 leaf{.91f,1.f,.78f,1};
    for (auto p:std::array<Vector2,6>{{{-.35f,-.27f},{-.18f,.22f},{.39f,.38f},
                                      {-.35f,-.27f},{.39f,.38f},{.10f,-.18f}}}) out[n++]={point(p.x,p.y),leaf};
}

// Feather to transparent at the edges using vertex alpha; no texture or billboard descriptor.
inline void Fan(std::span<Vertex> out, std::size_t& n, const Vector3& center, const Vector3& u, const Vector3& v, float opacity) noexcept {
    const Vector4 ivory{.94f,.93f,.85f,opacity};
    const auto edge = [&](const Vector3& r) -> Vertex {
        return {{center.x+u.x*r.x+v.x*r.y,center.y+u.y*r.x+v.y*r.y,center.z+u.z*r.x+v.z*r.y},
            {.89f,.89f,.83f,0}};
    };
    for (std::size_t i=0; i<kRim.size(); ++i) {
        out[n++]={center,ivory}; out[n++]=edge(kRim[i]); out[n++]=edge(kRim[(i+1)%kRim.size()]);
    }
}

inline std::size_t Build(std::span<Vertex> out, const FarmMoldFrame& frame, const Vector3& right, const Vector3& up) noexcept {
    if (frame.count > frame.beds.size() || !rain::Finite(right) || !rain::Finite(up)) return 0;
    std::size_t n = 0;
    for (std::size_t i=0; i<frame.count; ++i) {
        const auto& b = frame.beds[i];
        if (!rain::Finite(b.root) || !std::isfinite(b.unit) || b.unit <= 0) continue;
        if (b.shield) {
            if (out.size()-n<kShieldVertices) break;
            Shield(out.subspan(n,kShieldVertices),b,right,up); n+=kShieldVertices;
            continue;
        }
        if (!std::isfinite(b.stain) || b.stain <= 0 || b.stain > 1) continue;
        const bool puff = b.puff >= 0 && b.puff < 1;
        if (out.size()-n < (kMat.size()+(puff?kPuffs:0))*kFanVertices) break;
        const float hand = b.index%2 ? 1.f : -1.f;
        constexpr float lift = .003f; // Avoid coplanar depth on soil and ridges.
        for (const auto& l : kMat)
            Fan(out,n,{b.root.x+l.x*b.unit,b.root.y+lift+(l.ridge?kFarmSoilRidgeHeight:0),b.root.z+hand*l.z*b.unit},
                {l.rx*b.unit,0,0},{0,0,l.rz*b.unit},b.stain*.93f);
        if (!puff) continue;
        for (unsigned j=0; j<kPuffs; ++j) {
            const unsigned seed = static_cast<unsigned>(b.index)*43u + j*5u;
            const float delay = rain::Hash(seed+1)*.14f;
            const float t = (b.puff-delay)/(1.f-delay);
            if (t < 0) continue;
            const float ease = t*(2.f-t);
            // Low slow lift, slight sideways drift and independently staggered arrival.
            const float angle = (static_cast<float>(j)+rain::Hash(seed+2)*.65f)*(6.2831853f/kPuffs);
            const float radius = b.unit*(.13f+(.21f+.20f*rain::Hash(seed+3))*ease);
            const float wobble = .12f*std::sin(t*4.f+j);
            const Vector3 center{b.root.x+std::cos(angle+wobble)*radius,
                b.root.y+kFarmSoilRidgeHeight+b.unit*(.035f+(.22f+.22f*rain::Hash(seed+4))*ease),
                b.root.z+std::sin(angle+wobble)*radius};
            const float size = b.unit*(.064f+.057f*ease);
            const float alpha = .9f*(std::min)(1.f,t/.13f)*(1.f-t*t);
            Fan(out,n,center,{right.x*size,right.y*size,right.z*size},
                {up.x*size*.87f,up.y*size*.87f,up.z*size*.87f},alpha);
        }
    }
    return n;
}
}
