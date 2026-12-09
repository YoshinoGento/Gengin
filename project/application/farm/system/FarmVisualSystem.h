#pragma once

#include "farm/system/FarmToolActionSystem.h"
#include "math/Struct.h"

#include <algorithm>
#include <cmath>
#include <vector>

class LineDrawer;

namespace farm {

inline constexpr float kFarmSoilRidgeHeight = .024f;
inline constexpr float kFarmBedBaseWidth=.70f, kFarmBedTopWidth=.45f;
// Central cross-section of the raised bed, away from its tapered ends.
inline float FarmBedLift(float xInHalfTiles) noexcept {
    return kFarmSoilRidgeHeight*std::clamp((kFarmBedBaseWidth-std::abs(xInHalfTiles))/
        (kFarmBedBaseWidth-kFarmBedTopWidth),0.f,1.f);
}

class FarmGrid;
class FarmIrrigationSystem;
class FarmIrrigationForecast;

struct FarmVisualLayout {
	Vector3 center = { 0.0f, 0.05f, 8.0f };
	float tileSize = 1.25f;
	float tileGap = 0.18f;
	float heightStep = 0.18f;
	float waterBottomOffset = 0.025f;
	float waterMaxDepth = 0.12f;
	float pondLipRise = 0.0f; // Rendered elevation of the external reservoir, not extra tile stock.
	bool creativeMeadow = false;
	bool meadowExhibit = false;
};

// Value-only presentation contract. Mesh/Material ownership stays with the renderer.
struct FarmTileVisualData {
	bool valid = false;
	Vector3 center{};
	float halfExtent = 0.0f;
	float soilWetness = 0.0f;
	FarmTileFeature feature = FarmTileFeature::None;
	CropType crop = CropType::None;
	FarmCropGrowthStage cropStage = FarmCropGrowthStage::None;
	Vector3 cropAnchor{};
	float cropScale = 1.0f;
	float waterFill = 0.0f;
	bool showWaterSurface = false;
	Vector3 waterSurfaceCenter{};
	float waterHalfExtent = 0.0f;
};

// Read-only world representation shared by rendering and viewport picking.
class FarmVisualSystem final {
public:
	void Initialize(const FarmVisualLayout& layout, const FarmRules& rules = {}) noexcept;

	[[nodiscard]] Vector3 GetTileCenter(const FarmGrid& grid, int tileIndex) const noexcept;
	[[nodiscard]] Vector3 BoardCenter(const FarmGrid& grid) const noexcept;
	[[nodiscard]] FarmTileVisualData GetTileVisualData(const FarmGrid& grid, int tileIndex) const noexcept;
	[[nodiscard]] float GetCropRenderScale(const FarmTile& tile) const noexcept;
	[[nodiscard]] bool TryPickTile(
		const FarmGrid& grid,
		const Vector3& rayOrigin,
		const Vector3& rayDirection,
		int& outTileIndex, float* hitDistance = nullptr) const noexcept;
	[[nodiscard]] int PickWorkTarget(const FarmGrid& grid,const Vector3& eye,const Vector3& direction,float reach) const noexcept;

	void Draw(
		const FarmGrid& grid,
		const FarmIrrigationSystem& irrigationSystem,
		const FarmToolActionResult& selectedAction,
		LineDrawer& lineDrawer,
		const std::vector<int>* irrigationPreviewChangedTiles = nullptr,
		bool debugGuides = true, bool wireCrops = true,
		const FarmIrrigationForecast* forecast = nullptr) const;

	[[nodiscard]] const FarmVisualLayout& GetLayout() const noexcept { return layout_; }
	[[nodiscard]] bool TryGetSoilHeight(const FarmGrid& grid, const Vector3& position, float& height) const noexcept;

private:
	FarmVisualLayout layout_{};
	FarmCropSizeSystem cropSizeSystem_{};
};

} // namespace farm
