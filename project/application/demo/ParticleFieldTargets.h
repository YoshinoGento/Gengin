#pragma once

#include "math/Struct.h"
#include <algorithm>
#include <cmath>

namespace demo {
// Particle presets use a fixed world-space grid, independent of the editable farm.
class ParticleFieldTargets {
public:
    static constexpr float groundY = -1.92f;

    static Vector3 BurstPosition(int column) noexcept {
        return Center(std::clamp(column, 0, side - 1), side / 2);
    }

    int SelectedIndex() const noexcept { return selectedIndex_; }

    // A miss (including the space between tiles) preserves the last selected target.
    bool SelectAt(const Vector3& position) noexcept {
        constexpr float halfExtent = 1.05f;
        for (int z = 0; z < side; ++z) {
            for (int x = 0; x < side; ++x) {
                const auto center = Center(x, z);
                const float dx = position.x - center.x;
                const float dz = position.z - center.z;
                if (std::abs(dx) <= halfExtent && std::abs(dz) <= halfExtent &&
                    dx * dx + dz * dz < halfExtent * halfExtent * 2.f) {
                    selectedIndex_ = z * side + x;
                    return true;
                }
            }
        }
        return false;
    }

private:
    static constexpr int side = 3;
    static constexpr float spacing = 2.15f;
    static constexpr float centerZ = 8.f;
    static Vector3 Center(int x, int z) noexcept {
        return {(x - side / 2) * spacing, groundY, centerZ + (z - side / 2) * spacing};
    }
    int selectedIndex_ = 0;
};
}
