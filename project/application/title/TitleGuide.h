#pragma once
#include "title/TitleAudioSettingsSystem.h"

namespace title {
inline constexpr AudioSettingsRect kGuideButton{{900,164},{344,48}};
inline constexpr AudioSettingsRect kGuidePanel{{200,186},{880,348}};
inline constexpr AudioSettingsRect kGuideClose{{kGuidePanel.position.x+808,kGuidePanel.position.y+16},{52,48}};

class TitleGuide {
public:
    bool Open() const noexcept { return open_; }
    bool Consume(const AudioSettingsInput& input, bool available) noexcept {
        const bool click=input.pressed && input.pointerValid;
        if (open_) {
            if (input.back || input.toggle || (click && kGuideClose.Contains(input.pointer))) open_=false;
            return true; // Closing must not also count as a click-to-start.
        }
        open_=available && click && kGuideButton.Contains(input.pointer);
        return open_;
    }
private:
    bool open_{};
};
}
