#pragma once
#include "farm/system/FarmActionParticles.h"
#include "farm/system/FarmTourSystem.h"

namespace farm::tour {
// Cosmetic particles only: they do not water a tile or participate in Undo.
class Footfalls {
public:
    static constexpr size_t capacity=48;
    std::span<const FieldParticle> Read() const noexcept { return {grains_.data(),count_}; }
    void Clear() noexcept { count_=0; }
    void Update(float dt) noexcept {
        if(!std::isfinite(dt) || dt<=0) return;
        dt=(std::min)(dt,.08f);
        for(size_t i=0;i<count_;) {
            auto& p=grains_[i];
            p.age+=dt;
            const float g=p.kind==FieldGrain::FootSpray ? 9.8f : (p.kind==FieldGrain::FootSheet?0.f:.38f);
            p.position=p.position+p.velocity*dt;
            p.position.y-=.5f*g*dt*dt; p.velocity.y-=g*dt;
            if(p.age>=p.life || p.position.y<p.floor) { p=grains_[--count_]; continue; }
            ++i;
        }
    }
    void Emit(const Visit& visit,bool soil) noexcept {
        const auto cue=visit.Contact();
        const bool wet=cue==Visit::StepSound::Water;
        const auto& eye=visit.pose.position;
        if(!wet && (cue!=Visit::StepSound::Earth || (!soil && !OnDirt(eye.x,eye.z,visit.traffic.Route())))) return;
        // Contact starts at the support surface, independent of look direction.
        const float floor=eye.y-eyeHeight-visit.altitude+.025f;
        const bool heavy=visit.JustLanded();
        const float rotation=static_cast<float>(++serial_%71)*2.39996f;
        if(wet) { Splash(visit,rotation); return; }
        const int n=heavy?8:3;
        for(int i=0;i<n && count_<capacity;++i) {
            const float a=rotation+2.39996f*i, k=static_cast<float>((i*17+serial_)%23)/22.f;
            const float c=std::cos(a),s=std::sin(a);
            const float speed=.65f*(.50f+.50f*k)*(heavy?1.f:.68f);
            auto& p=grains_[count_++]; p={};
            p.kind=FieldGrain::Dust;
            p.position={eye.x+.09f*c,floor+.025f,eye.z+.09f*s};
            p.velocity={speed*c,.47f*(.72f+.55f*k)*(heavy?1.f:.68f),speed*s};
            p.floor=floor; p.life=.50f+.22f*k; p.radius=.077f*(.74f+.45f*k);
            p.angle=a; p.tone=k;
        }
    }
private:
    void Splash(const Visit& visit,float phase) noexcept {
        const auto hit=visit.WaterWaves().front();
        const float y=TerrainHeight(hit.x,hit.y)+.033f;
        const float daylight=std::clamp((std::sin(visit.angle)+.18f)/.65f,0.f,1.f);
        const int sheets=visit.JustLanded()?3:1;
        for(int i=0;i<sheets && count_<capacity;++i) {
            auto& p=grains_[count_++]; p={};
            p.kind=FieldGrain::FootSheet; p.position={hit.x,y,hit.y}; p.floor=y;
            p.radius=.10f+.16f*hit.w; p.angle=phase+2.2f*i;
            p.life=.14f+.12f*hit.w+.017f*i; p.tone=daylight;
        }
        // Sheets break into small uneven fans, not a circle of identical solid beads.
        unsigned seed=serial_*747796405u;
        const auto random=[&seed] { seed=1664525u*seed+1013904223u; return float(seed>>8)*(1.f/16777216.f); };
        const int drops=visit.JustLanded()?12:(hit.w>.5f?6:3);
        for(int i=0;i<drops && count_<capacity;++i) {
            const float a=phase+2.2f*(i%sheets)+(random()-.5f)*1.55f;
            const float c=std::cos(a),s=std::sin(a), speed=(.6f+random()*1.10f)*hit.w;
            auto& p=grains_[count_++]; p={};
            p.kind=FieldGrain::FootSpray; p.position={hit.x+.07f*c,y+.028f,hit.y+.07f*s};
            p.velocity={c*speed,(1.15f+random()*1.6f)*hit.w,s*speed};
            p.radius=.009f+.009f*random(); p.life=.62f; p.floor=y;
            p.tone=daylight;
        }
    }
    static bool OnDirt(float x,float z,unsigned route) noexcept {
        const float road=std::abs(x-RoadAt(route,z).x);
        if(road>=.22f && road<.96f) return true;
        // Only the clear centre of the baked pier path raises dust, not its grassy verge.
        constexpr std::array<Vector2,10> trail{{{5.4f,2},{3,1.72f},{.1f,1.62f},{-3,1.48f},{-5.5f,1.42f},
            {-7.35f,2.15f},{-8.62f,3.3f},{-9.5f,4.65f},{pierX,5.7f},{pierX,pierStart}}};
        for(size_t i=1;i<trail.size();++i) {
            const auto a=trail[i-1],b=trail[i];
            const float dx=b.x-a.x,dz=b.y-a.y;
            const float t=std::clamp(((x-a.x)*dx+(z-a.y)*dz)/(dx*dx+dz*dz),0.f,1.f);
            if(std::hypot(x-a.x-t*dx,z-a.y-t*dz)<.57f) return true;
        }
        return false;
    }
    std::array<FieldParticle,capacity> grains_{};
    size_t count_{};
    unsigned serial_{};
};
}
