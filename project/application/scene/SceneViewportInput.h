#pragma once
#include "math/Struct.h"

namespace scene {
struct ViewportPointerInput {
    Vector2 position{};
    bool valid = false;
    bool pressed = false;
    bool held = false;
    bool focused = false;
    Vector2 sourceResolution{};
};

// Optional capability for scenes accepting virtual-screen pointer notifications from the editor.
class ViewportInputTarget {
public:
    virtual ~ViewportInputTarget() = default;
    virtual bool NeedsCenteredGameView() const noexcept { return false; }
    virtual void SetViewportPointerInput(const ViewportPointerInput& input) noexcept = 0;
};
}
