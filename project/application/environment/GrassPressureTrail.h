#pragma once
#include "math/Struct.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace vegetation {
class GrassPressureTrail {
public:
    using Samples=std::array<Vector4,7>;
    const Samples& Read() const noexcept { return samples_; }

    void Step(Vector2 foot,bool grounded,float dt) noexcept {
        constexpr float recoverySeconds=8.f, spacing=.70f;
        // Sample zero tracks the body, not the keys or camera. Older contacts stay in world space.
        for(size_t i=1;i<samples_.size();++i)
            samples_[i].w=(std::max)(0.f,samples_[i].w-dt/recoverySeconds);
        if(!grounded) {
            if(samples_[0].w>0) Stamp(samples_[0]);
            samples_[0]={}; anchored_=false;
            return;
        }
        const bool standing=samples_[0].w>0 && samples_[0].x==foot.x && samples_[0].y==foot.y;
        if(!anchored_ || standing || std::hypot(foot.x-anchor_.x,foot.y-anchor_.y)>=spacing) {
            Stamp({foot.x,foot.y,0,1});
            anchored_=true; anchor_=foot;
        }
        samples_[0]={foot.x,foot.y,0,1};
    }
private:
    void Stamp(const Vector4& sample) noexcept {
        if(samples_[1].w>0 && std::hypot(sample.x-samples_[1].x,sample.y-samples_[1].y)<.22f) {
            samples_[1]=sample; return;
        }
        for(size_t i=samples_.size()-1;i>1;--i) samples_[i]=samples_[i-1];
        samples_[1]=sample;
    }
    Samples samples_{};
    Vector2 anchor_{};
    bool anchored_{};
};
}
