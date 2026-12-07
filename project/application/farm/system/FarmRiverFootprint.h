#pragma once
#include "farm/system/FarmOverviewCamera.h"
#include <array>

namespace farm::tour {
// Immutable after scene initialization; the tour copies this small footprint on entry.
class RiverFootprint {
public:
    static constexpr size_t capacity=96;
    bool Append(Vector2 left,Vector2 right) noexcept {
        if(count_==capacity || !(std::hypot(right.x-left.x,right.y-left.y)>.05f)) return false;
        rows_[count_++]={left,right};
        for(const auto p:{left,right}) {
            minX_=(std::min)(minX_,p.x); maxX_=(std::max)(maxX_,p.x);
            minZ_=(std::min)(minZ_,p.y); maxZ_=(std::max)(maxZ_,p.y);
        }
        return true;
    }
    bool Active() const noexcept { return count_>=2; }
    bool Contains(float x,float z) const noexcept {
        if(!Active() || x<minX_ || x>maxX_ || z<minZ_ || z>maxZ_) return false;
        const auto inside=[x,z](Vector2 a,Vector2 b,Vector2 c) {
            const auto edge=[x,z](Vector2 p,Vector2 q) { return (q.x-p.x)*(z-p.y)-(q.y-p.y)*(x-p.x); };
            const float ab=edge(a,b),bc=edge(b,c),ca=edge(c,a);
            return (ab>=0 && bc>=0 && ca>=0) || (ab<=0 && bc<=0 && ca<=0);
        };
        for(size_t i=1;i<count_;++i) {
            const auto& a=rows_[i-1]; const auto& b=rows_[i];
            if(inside(a.left,a.right,b.right) || inside(a.left,b.right,b.left)) return true;
        }
        return false;
    }
private:
    struct Row { Vector2 left,right; };
    std::array<Row,capacity> rows_{};
    size_t count_{};
    float minX_=1000,maxX_=-1000,minZ_=1000,maxZ_=-1000;
};
}
