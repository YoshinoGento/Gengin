#pragma once
#include "farm/ui/FarmRuntimeUI.h"
#include "farm/ui/FarmHUDLayout.h"

namespace farmui {
enum class SpeedPlacement { TopBar, RightRail };

inline void BuildSpeedChoices(View& view, SpeedPlacement placement, bool enabled, bool running, float speed) {
    constexpr std::array labels{Label::SpeedCompact1, Label::SpeedCompact2, Label::SpeedCompact4};
    constexpr std::array speeds{1, 2, 4};
    for (int i=0;i<static_cast<int>(speeds.size());++i) {
        const Rect bounds=placement==SpeedPlacement::RightRail ? HUDLayout::UtilitySlot(2+i) :
            Rect{392.f+60.f*i,30,56,40};
        view.Add(labels[i],bounds,{Action::Speed,speeds[i]},enabled,
            enabled && running && speed==static_cast<float>(speeds[i]));
    }
}
}
