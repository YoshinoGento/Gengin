#include "demo/ParticleFieldTargets.h"
#include "farm/lab/CanalLabControls.h"
#include <cstdio>
#include <limits>

using Layout = canal_lab::Layout;
using Button = Layout::Button;
static_assert(Layout::HitButton({35, 651}) == Button::Dig);
static_assert(Layout::HitButton({203, 705}) == Button::Dig);
static_assert(Layout::HitButton({204, 705}) == Button::Margin);
static_assert(Layout::HitButton({220, 705}) == Button::Bank);
static_assert(Layout::HitButton({1237, 651}) == Button::Restart);
static_assert(Layout::HitButton({1050, 650}) == Button::Outside);

int main() {
    demo::ParticleFieldTargets targets;
    for (int z = 0; z < 3; ++z) {
        for (int x = 0; x < 3; ++x) {
            const Vector3 center{(x - 1) * 2.15f, 400.f, 8.f + (z - 1) * 2.15f};
            if (!targets.SelectAt(center) || targets.SelectedIndex() != 3 * z + x) return 1;
        }
    }
    if (targets.SelectAt({1.075f, 0, 8}) ||
        targets.SelectAt({std::numeric_limits<float>::quiet_NaN(), 0, 8}) ||
        targets.SelectedIndex() != 8) return 1;
    const auto left = targets.BurstPosition(-1), right = targets.BurstPosition(3);
    if (left.x != -2.15f || right.x != 2.15f || left.z != 8.f || right.y != -1.92f) return 1;
    std::puts("PASS: particle preset positions, all nine hit targets, gaps, invalid hits and toolbar edges");
}
