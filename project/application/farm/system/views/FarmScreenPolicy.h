#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace farm::presentation {
enum class Screen { FirstPerson, Guide, Lesson, Gap, Audio, Exhibition, Experience, Contest, Progress, Shop, Base };

struct ScreenAccess {
    bool firstPerson{}, guide{}, lesson{}, liveGap{}, audio{}, exhibition{}, experience{}, contest{};
    bool blockingProgress{}, briefing{}, shopOpen{}, shopAllowed{};
};

struct ScreenPlan {
    Screen screen;
    bool closeShop{};
    bool frameBriefing{};
};

// A covered surface must not run the transitions belonging to the layer below it.
[[nodiscard]] constexpr ScreenPlan ChooseScreen(const ScreenAccess& a) noexcept {
    if (a.firstPerson) return {Screen::FirstPerson};
    if (a.guide) return {Screen::Guide};
    if (a.lesson) return {Screen::Lesson};
    if (a.liveGap) return {Screen::Gap};
    if (a.audio) return {Screen::Audio};
    if (a.exhibition) return {Screen::Exhibition};
    if (a.experience) return {Screen::Experience};
    if (a.contest) return {Screen::Contest};
    if (a.blockingProgress) return {Screen::Progress, a.shopOpen, a.briefing};
    if (a.shopOpen && a.shopAllowed) return {Screen::Shop};
    return {Screen::Base, a.shopOpen};
}

// Count may shrink between a click and its application. Bound the cursor before stepping.
[[nodiscard]] constexpr int ListIndex(int index, std::size_t count, int step = 0) noexcept {
    if (!count) return 0;
    const auto last = static_cast<int>((std::min)(count - 1, std::size_t{(std::numeric_limits<int>::max)()}));
    const auto next = static_cast<std::int64_t>(std::clamp(index, 0, last)) + step;
    return static_cast<int>(std::clamp<std::int64_t>(next, 0, last));
}
} // namespace farm::presentation
