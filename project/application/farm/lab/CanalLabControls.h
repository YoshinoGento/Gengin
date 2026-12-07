#pragma once
#include "CanalLabSystem.h"
#include "math/Struct.h"
class Input;
class WinApp;
namespace canal_lab {
struct Layout {
    static constexpr float W = 84, H = 60, X = 178, Y = 148, Bar = 640;
    static constexpr float canvasWidth = 1280, canvasHeight = 720;
    enum class Button { Outside, Margin, Dig, Bank, Restart };
    // Coordinates are in the authored toolbar texture, not window pixels.
    static constexpr Button HitButton(Vector2 p) {
        if (p.y < Bar + 11 || p.y > Bar + 65)
            return Button::Outside;
        if (p.x >= 35 && p.x <= 203)
            return Button::Dig;
        if (p.x >= 220 && p.x <= 388)
            return Button::Bank;
        if (p.x >= 1050 && p.x <= 1237)
            return Button::Restart;
        return Button::Margin;
    }
    static Vector2 Origin(Point p) { return {X + p.x * W, Y + p.y * H}; }
};
class Controls {
  public:
    static constexpr float impactSeconds = .36f;
    void Update(System&, const Input&, const WinApp&, float dt);
    Tool Selected() const { return mode_; }
    Point Cursor() const { return cursor_; }
    Vector2 Tip() const { return tip_; }
    float Impact() const { return impact_; }
    bool Casting() const { return actionTool_ == Tool::Bank; }

  private:
    void UpdateKeyboard(System&, const Input&, float dt);
    void Act(System&, Point, Point, Tool);
    void Restart(System&);
    Tool mode_ = Tool::Dig, actionTool_ = Tool::Dig;
    Point cursor_{5, -1}, anchor_{};
    Vector2 tip_{}, lastMouse_{-1, -1};
    float impact_ = 0, repeat_ = 0;
    bool stroke_ = false, right_ = false, keyboard_ = false;
};
} // namespace canal_lab
