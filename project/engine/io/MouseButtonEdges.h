#pragma once
#include <array>
#include <cstddef>

namespace engine::input {

// One frame snapshot: short press/release pulses survive, multiple clicks coalesce.
class MouseButtonEdges final {
public:
    static constexpr int kCount = 5;
    MouseButtonEdges() noexcept { Reset(); }
    void BeginFrame() noexcept { edges_ = {}; }
    void Reset() noexcept { states_.fill(&up_); BeginFrame(); }
    void Synchronize(std::array<bool, kCount> held) noexcept {
        Reset();
        for (int i = 0; i < kCount; ++i) {
            if (held[i]) states_[i] = &waitForRelease_;
        }
    }
    void Apply(int index, bool down) noexcept {
        if (!Valid(index)) return;
        states_[index] = &states_[index]->Sample(down, edges_[index]);
    }
    [[nodiscard]] bool Held(int index) const noexcept { return Valid(index) && states_[index] == &down_; }
    [[nodiscard]] bool Pressed(int index) const noexcept { return Valid(index) && edges_[index].pressed; }
    [[nodiscard]] bool Released(int index) const noexcept { return Valid(index) && edges_[index].released; }
private:
    struct Edges { bool pressed{}, released{}; };
    struct State {
        virtual const State& Sample(bool down, Edges& frame) const noexcept = 0;
    protected:
        ~State() = default;
    };
    struct Up final : State {
        const State& Sample(bool down, Edges& frame) const noexcept override {
            if (!down) return *this;
            frame.pressed = true;
            return down_;
        }
    };
    struct Down final : State {
        const State& Sample(bool down, Edges& frame) const noexcept override {
            if (down) return *this;
            frame.released = true;
            return up_;
        }
    };
    // A press that started outside the game has no matching gameplay release.
    struct WaitForRelease final : State {
        const State& Sample(bool down, Edges&) const noexcept override {
            if (down) return *this;
            return up_;
        }
    };
    inline static const Up up_{};
    inline static const Down down_{};
    inline static const WaitForRelease waitForRelease_{};
    static bool Valid(int index) noexcept { return index >= 0 && index < kCount; }
    std::array<const State*, kCount> states_{};
    std::array<Edges, kCount> edges_{};
};

} // namespace engine::input
