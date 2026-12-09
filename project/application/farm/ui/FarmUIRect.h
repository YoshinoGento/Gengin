#pragma once
#include "math/Struct.h"
#include <algorithm>
#include <cmath>

namespace farmui {
struct Rect {
    float x = 0, y = 0, width = 0, height = 0;
    [[nodiscard]] bool Contains(Vector2 p) const noexcept {
        return std::isfinite(p.x) && std::isfinite(p.y) &&
            p.x >= x && p.y >= y && p.x < x + width && p.y < y + height;
    }
};
inline constexpr float kFrameTextInset=16.f;
enum class TextAlign { Left, Center, Right };
[[nodiscard]] inline Rect FitText(const Rect& slot, Vector2 natural, TextAlign align, float inset=10.f) noexcept {
    if (!(slot.width>2*inset && slot.height>0 && natural.x>0 && natural.y>0)) return {};
    const float scale=(std::min)({1.f,(slot.width-2*inset)/natural.x,slot.height/natural.y});
    const float w=natural.x*scale, h=natural.y*scale;
    const float x=align==TextAlign::Left ? inset : align==TextAlign::Right ? slot.width-inset-w : (slot.width-w)*.5f;
    return {slot.x+x,slot.y+(slot.height-h)*.5f,w,h};
}
}
