#pragma once
#include "farm/system/FarmTourSystem.h"
#include "farm/data/FarmTourClips.h"
#include "math/Matrix.h"
#include <optional>

namespace farm::tour {
class RoadTalk {
public:
    static constexpr unsigned linesPerCostume=4;
    static constexpr int width=272,height=76;
    static_assert(clips.size()==linesPerCostume*bodySizes.size());
    struct Bubble { unsigned line; Vector2 tip; float gain; };
    static constexpr float nearRadius=3.f, farRadius=13.f;
    static float Gain(float distance) noexcept {
        if (!(distance>=0 && distance<farRadius)) return 0;
        const float t=std::clamp((farRadius-distance)/(farRadius-nearRadius),0.f,1.f);
        return t*t*(3.f-2.f*t);
    }
    void Interrupt() noexcept { slot_=Traffic::capacity; remaining_=0; wait_=.35f; }
    void Start(uint32_t seed) noexcept {
        random_=seed; slot_=Traffic::capacity; wait_=.35f; remaining_=0;
        previous_.fill(linesPerCostume);
    }
    [[nodiscard]] static std::optional<Vector2> Project(const Vector3& point,const Matrix4x4& vp) noexcept {
        const auto clip=[&](int j){return point.x*vp.m[0][j]+point.y*vp.m[1][j]+point.z*vp.m[2][j]+vp.m[3][j];};
        const float w=clip(3),z=clip(2);
        if(!(w>.1f && z>=0 && z<=w)) return {};
        const Vector2 tip{640*(1+clip(0)/w),360*(1-clip(1)/w)};
        if(!(tip.x>=width*.5f+4 && tip.x<=1280-width*.5f-4 && tip.y>=height+4 && tip.y<622)) return {};
        return tip;
    }
    std::optional<Bubble> Step(const Traffic& traffic,const Vector3& eye,const Matrix4x4& vp,float dt) noexcept {
        if(!std::isfinite(dt) || dt<0) return {};
        dt=(std::min)(dt,.1f);
        const auto& people=traffic.People();
        const auto bubbleFor=[&](size_t i)->std::optional<Bubble> {
            const auto& p=people[i];
            if(!p.sign || p.costume>=bodySizes.size()) return {};
            const float x=RoadAt(traffic.Route(),p.z).x+laneOffset*p.sign;
            const Vector3 head{x,TerrainHeight(x,p.z)+.025f+1.11f*bodySizes[p.costume],p.z};
            const float dx=head.x-eye.x,dy=head.y-eye.y,dz=head.z-eye.z;
            const float gain=Gain(std::sqrt(dx*dx+dy*dy+dz*dz));
            if(gain>0) if(auto tip=Project(head,vp)) return Bubble{line_,*tip,gain};
            return {};
        };
        if(slot_<people.size()) {
            remaining_-=dt;
            if(remaining_>0 && people[slot_].costume==line_/linesPerCostume)
                if(auto bubble=bubbleFor(slot_)) return bubble;
            slot_=people.size(); wait_=1.8f+.1f*float(Next()%22);
        }
        if((wait_-=dt)>0) return {};
        std::array<size_t,Traffic::capacity> eligible{}; size_t count=0;
        for(size_t i=0;i<people.size();++i) if(bubbleFor(i)) eligible[count++]=i;
        if(!count) {wait_=.16f;return {};}
        slot_=eligible[Next()%count];
        const auto costume=people[slot_].costume;
        const auto prev=previous_[costume];
        unsigned local=prev==linesPerCostume?Next()%linesPerCostume:(prev+1+Next()%(linesPerCostume-1))%linesPerCostume;
        previous_[costume]=local; line_=costume*linesPerCostume+local;
        remaining_=(std::max)(2.25f,clips[line_].seconds+.16f);
        return bubbleFor(slot_);
    }
private:
    uint32_t Next() noexcept {random_=1664525u*random_+1013904223u;return random_>>8;}
    std::array<unsigned,bodySizes.size()> previous_{};
    size_t slot_=Traffic::capacity;
    uint32_t random_=1;
    unsigned line_{};
    float wait_{},remaining_{};
};
}
