#pragma once
#include "farm/data/FarmTourRoads.h"
#include "farm/system/FarmOverviewCamera.h"
#include "farm/system/FarmRiverFootprint.h"
#include <cstdint>
#include <numbers>

namespace farm::tour {
inline constexpr float groundY=-.235f, eyeHeight=1.48f;
inline float TerrainHeight(float x,float z) noexcept {
    // Same diagonal and lattice as generate_title_grass.terrain_height.
    const float x0=-50+5*std::floor((x+50)/5), z0=south+5*std::floor((z-south)/5);
    const auto h=[](float a,float b) {
        const float t=std::clamp((std::max)(std::abs(a)-18,b-32)/18,0.f,1.f);
        return groundY+t*t*(3-2*t)*(.45f+.16f*std::sin(a*.12f)+.12f*std::cos(b*.11f));
    };
    const float u=(x-x0)/5,v=(z-z0)/5, a=h(x0,z0),c=h(x0+5,z0+5);
    if(v>=u) {const float b=h(x0,z0+5); return a+(b-a)*v+(c-b)*u;}
    const float d=h(x0+5,z0); return a+(d-a)*u+(c-d)*v;
}
inline bool OnPier(float x,float z) noexcept {
    return std::abs(x-pierX)<=pierHalf && z>=pierStart && z<=pierEnd;
}
inline float FootingHeight(float x,float z) noexcept {
    return TerrainHeight(x,z)+(OnPier(x,z)?pierRise*std::clamp((z-pierStart)/pierRamp,0.f,1.f):0.f);
}
inline bool Walkable(float x,float z) noexcept {
    if(OnPier(x,z)) return true;
    const float px=(x+9)/3.7f,pz=(z-10)/2.45f;
    if(px*px+pz*pz<1.f) return false;
    constexpr std::array<Vector2,5> trunks{{{-13,22},{-22,36},{6,30},{18,25},{28,42}}};
    for(const auto tree:trunks) if(std::hypot(x-tree.x,z-tree.y)<.65f) return false;
    return true;
}
struct RoadPoint {float x,yaw;};
inline constexpr std::array<float,3> bodySizes{1.52f,1.60f,1.55f};
inline constexpr float laneOffset=.48f;
inline RoadPoint RoadAt(unsigned route,float z) noexcept {
    const auto& nodes=roads[route%roads.size()];
    const float t=(std::clamp(z,float(south),float(north))-south)/step;
    const auto i=(std::min)(size_t(t),nodes.size()-2);
    return {std::lerp(nodes[i],nodes[i+1],t-static_cast<float>(i)),std::atan2(nodes[i+1]-nodes[i],float(step))};
}
class Traffic {
public:
    struct Walker {float z{},distance{},speed{}; unsigned costume{}; int sign{};};
    static constexpr size_t capacity=6;
    const auto& People() const noexcept {return people_;}
    void Step(float dt) noexcept {
        if(!(dt>0) || !std::isfinite(dt)) return;
        dt=(std::min)(dt,.1f);
        if(!started_) {
            for(const float z:{2.f,13.f,34.f,-28.f}) Spawn(z);
            started_=true;
        }
        for(auto& p:people_) if(p.sign) {
            const float ds=p.speed*dt;
            p.distance+=ds; p.z+=p.sign*ds*std::cos(RoadAt(route_,p.z).yaw);
            if(p.z<=south || p.z>=north) p={};
        }
        delay_-=dt;
        if(delay_<=0) {
            Spawn(nextSign_>0?float(south):float(north));
            delay_=9.f+float(Random()%7);
        }
    }
    void ChangeRoad() noexcept {route_=(route_+1)%roads.size();}
    unsigned Route() const noexcept {return route_;}
private:
    uint32_t Random() noexcept {seed_=1664525u*seed_+1013904223u; return seed_;}
    void Spawn(float z) noexcept {
        for(const auto& p:people_) if(p.sign==nextSign_ && std::abs(p.z-z)<5.f) return;
        for(auto& p:people_) if(!p.sign) {
            // Same speed per lane: faster walkers cannot overtake through another body.
            p={z,float(Random()%9),nextSign_>0?1.36f:1.48f,Random()%3u,nextSign_};
            nextSign_=-nextSign_; break;
        }
    }
    std::array<Walker,capacity> people_{};
    uint32_t seed_=9173;
    int nextSign_=1;
    unsigned route_{};
    bool started_{};
    float delay_=9.f;
};
class Visit {
public:
    enum class StepSound { None, Earth, Timber };
    StepSound TakeStep() noexcept { const auto cue=step_; step_=StepSound::None; return cue; }
    bool active{}, flying{}, help=true;
    OverviewPose saved{}, pose{};
    Traffic traffic{};
    float altitude{},angle=.99f;
    void Enter(const OverviewPose& previous,const RiverFootprint& river={}) noexcept {
        river_=river;
        saved=previous; active=true; flying=false; landing_=false; help=true; altitude=0;
        step_=StepSound::None; stride_=0;
        pose={{5.4f,groundY+eyeHeight,2.f},{.11f,-.36f,0}};
    }
    void ChangeTime() noexcept {
        constexpr std::array<float,4> stops{.99f,2.97f,4.05f,6.42f};
        stop_=(stop_+1)%stops.size();
        target_=stops[stop_];
        while(target_<angle) target_+=2*std::numbers::pi_v<float>;
    }
    void Move(float side,float forward,float vertical,float lookX,float lookY,bool fast,float dt) noexcept {
        step_=StepSound::None;
        if(!active || !std::isfinite(dt) || dt<=0 || !std::isfinite(lookX) || !std::isfinite(lookY)) return;
        dt=(std::min)(dt,.08f);
        angle=(std::min)(target_,angle+dt*1.8f);
        if(angle>=2*std::numbers::pi_v<float> && target_>=2*std::numbers::pi_v<float>) {
            angle-=2*std::numbers::pi_v<float>;target_-=2*std::numbers::pi_v<float>;
        }
        auto& r=pose.rotation;
        r.y=std::remainder(r.y+lookX*.0024f,2*std::numbers::pi_v<float>);
        r.x=std::clamp(r.x+lookY*.0024f,-1.48f,1.48f);
        const float ds=(fast?9.f:3.2f)*dt/(std::max)(1.f,std::hypot(side,forward));
        auto& p=pose.position;
        if(landing_) {
            const float dx=landingSpot_.x-p.x,dz=landingSpot_.y-p.z;
            const float dist=std::hypot(dx,dz);
            const float stepXZ=landingSpeedXZ*dt;
            if(dist<=stepXZ) { p.x=landingSpot_.x; p.z=landingSpot_.y; }
            else { p.x+=dx*stepXZ/dist; p.z+=dz*stepXZ/dist; }
            altitude=(std::max)(0.f,altitude-landingSpeedY*dt);
            p.y=FootingHeight(p.x,p.z)+eyeHeight+altitude;
            if(dist<=stepXZ && altitude==0.f) { landing_=false; flying=false; }
            return;
        }
        const float x=std::clamp(p.x+ds*(side*std::cos(r.y)+forward*std::sin(r.y)),-48.f,48.f);
        const float z=std::clamp(p.z+ds*(forward*std::cos(r.y)-side*std::sin(r.y)),float(south+2),float(north-2));
        const float startX=p.x,startZ=p.z;
        if(flying || CanStand(x,p.z)) p.x=x;
        if(flying || CanStand(p.x,z)) p.z=z;
        altitude=flying?std::clamp(altitude+vertical*(fast?12.f:5.f)*dt,0.f,30.f):0;
        p.y=FootingHeight(p.x,p.z)+eyeHeight+altitude;
        if(!flying) {
            const float travelled=std::hypot(p.x-startX,p.z-startZ);
            if(travelled>0.f) {
                const bool wood=OnPier(p.x,p.z);
                const float stride=fast?1.65f:1.12f;
                stride_+=travelled;
                if(wood!=OnPier(startX,startZ) || stride_>=stride) {
                    step_=wood?StepSound::Timber:StepSound::Earth;
                    stride_=0;
                }
            }
        }
        if(flying && vertical<0 && altitude==0.f) BeginLanding();
    }
    void ToggleFlight() noexcept {
        stride_=0; step_=StepSound::None;
        if(landing_) { landing_=false; return; }
        if(flying) { BeginLanding(); return; }
        flying=true; altitude=2.4f;
    }
private:
    RiverFootprint river_{};
    bool CanStand(float x,float z) const noexcept { return Walkable(x,z) && !river_.Contains(x,z); }
    StepSound step_{StepSound::None};
    float stride_{};
    static constexpr float landingSpeedXZ=4.f, landingSpeedY=9.f;
    bool landing_{};
    Vector2 landingSpot_{};
    void BeginLanding() noexcept {
        const auto& p=pose.position;
        if(CanStand(p.x,p.z)) { landingSpot_={p.x,p.z}; landing_=true; return; }
        // The pond and trunks are isolated obstacles. Search only on a landing request, nearest ring first.
        constexpr float stride=.25f;
        constexpr int rings=24, rays=24;
        for(int i=1;i<=rings;++i) for(int j=0;j<rays;++j) {
            const float a=j*(2.f*std::numbers::pi_v<float>/rays);
            const float x=p.x+i*stride*std::cos(a), z=p.z+i*stride*std::sin(a);
            if(x>=-48.f && x<=48.f && z>=south+2 && z<=north-2 && CanStand(x,z)) {
                landingSpot_={x,z}; landing_=true; return;
            }
        }
    }
    float target_=.99f;
    size_t stop_{};
};
}
