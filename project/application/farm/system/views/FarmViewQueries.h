#pragma once
#include "farm/system/FarmContestPresentationSystem.h"
#include <cstdio>
#include <optional>
#include <string>

struct FarmRuntimeContext;
namespace farm::presentation {
inline bool OffersHeightPractice(const FarmContestPresentationSystem::Frame &frame) noexcept {
    const auto &data = frame.comparison;
    return frame.complete && frame.page == FarmContestPresentationSystem::Page::Quality && data.valid &&
           data.quality.crop == farm::CropType::Tomato && data.qualityAdvice.focus == FarmQualityFocus::Terrain;
}
template <class... Args> std::string Numbers(const char *format, Args... args) {
    char buffer[96]{};
    std::snprintf(buffer, sizeof(buffer), format, args...);
    return buffer;
}
std::optional<FarmHarvestWeightReview> LatestWeight(const FarmRuntimeContext &context);
} // namespace farm::presentation
