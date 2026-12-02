#pragma once
#include <algorithm>
#include <cmath>

namespace farm {
// Playback time belongs to the guide. It never advances the farm or records a lesson.
struct WaterDemo {
    static constexpr int kFrames = 16;
    int frame = 0;
    float elapsed = 0;

    static constexpr float Duration(int i) noexcept {
        return i == 0 ? 2.f : i == 1 ? 2.5f : i == 14 ? 2.f : i == 15 ? 4.f : .125f;
    }
    void Tick(float dt) noexcept {
        if (!std::isfinite(dt) || dt<=0) return;
        elapsed+=(std::min)(dt,.25f);
        while (elapsed>=Duration(frame)) {
            elapsed-=Duration(frame);
            frame = (frame + 1) % kFrames;
        }
    }
};
}
