#pragma once

#include "2d/TextureManager.h"
#include "environment/VegetationWind.h"
#include "farm/render/FarmMeshLayout.h"
#include "farm/system/FarmBrushPlaySystem.h"
#include "farm/system/FarmCarrotPull.h"
#include <memory>
#include <vector>
#ifdef FARM_TERRACE_WORKSHOP
#include "farm/lab/FarmWorkshopLand.h"
#endif

class Object3d;
class Object3dCommon;
class ModelManager;
class Model;
class Camera;

namespace farm {

class FarmGrid;
class FarmHarvestVisualSystem;
class FarmPestVisualSystem;
struct FarmerPose;
namespace tour { class Traffic; }

class FarmRenderer {
public:
	FarmRenderer();
	~FarmRenderer();
	FarmRenderer(const FarmRenderer&) = delete;
	FarmRenderer& operator=(const FarmRenderer&) = delete;
	bool Initialize(Object3dCommon* common, ModelManager* models, Texture2DHandle whiteTexture);
	void SetVisible(bool visible) { visible_ = visible; }
	bool IsVisible() const { return visible_; }
	void Prepare(const FarmGrid& grid, const FarmVisualSystem& visual, Camera* camera,
        int hoveredTileIndex = -1, const FarmHarvestVisualSystem* harvest = nullptr, bool showSelection = true,
        const FarmPestVisualSystem* pests = nullptr, const vegetation::WindFrame& wind = {},
        const FarmBrushPlaySystem* brush = nullptr,const FarmActionParticles* actions = nullptr,const FarmerPose* farmer = nullptr,
        const Vector3* pondHoeTip = nullptr, const CarrotGrip& grip = {},std::span<const FarmIrrigationTileFlow> flow={},
        std::span<const Vector4> waterSamples={},std::span<const Vector4> waterPorts={},float waterClock=0,int guidedTile=-1,
        const tour::Traffic* traffic=nullptr);
    std::optional<FarmBrushContact> PickBrushContact(const FarmGrid& grid,const FarmVisualSystem& visual,
        int groundTile,const Vector3& origin,const Vector3& unitRay) const;
	void Draw();
    size_t DrawLayer(bool water,ID3D12PipelineState* staticPipeline=nullptr);
	void DrawShadow();
	int GetLastDrawTileCount() const { return lastDrawTileCount_; }
	int GetPartCount() const { return static_cast<int>(parts_.size()); }
	bool IsReady() const { return common_ != nullptr; }
	bool IsLimitExceeded() const { return limitExceeded_; }
	bool HasCropMeshes() const { return cropsReady_; }

private:
	bool visible_ = true;
	int lastDrawTileCount_ = 0;
	// Thirty editable cells, including the worst-case 32 surface parts per cell.
#ifdef FARM_TERRACE_WORKSHOP
    static constexpr std::size_t kMaximumParts = workshop::capacity * std::tuple_size_v<decltype(FarmTileMeshParts::parts)>;
#else
	static constexpr std::size_t kMaximumParts = 30 * 32;
#endif
	static constexpr std::size_t kMaximumTargetParts = 16;
#ifdef FARM_TERRACE_WORKSHOP
    static constexpr std::size_t kMaximumCropParts = workshop::capacity *
        (std::tuple_size_v<decltype(FarmCropMeshParts::parts)> + std::tuple_size_v<decltype(FarmRepellentMeshParts::parts)>);
#else
	static constexpr std::size_t kMaximumCropParts = kMaximumParts * 2;
#endif
	static constexpr std::size_t kMaximumHarvestParts = 40;
	Object3dCommon* common_ = nullptr; // Framework-owned, outlives scene.
	std::array<Model*,kFarmMeshPaths.size()> meshModels_{}; // ModelManager-owned; shared by all tiles.
	bool cropsReady_ = false;
	Texture2DHandle whiteTexture_{};
    Texture2DHandle farmerPalette_{};
    Texture2DHandle spectatorAlbedo_{};
	std::vector<std::unique_ptr<Object3d>> objects_;
	std::vector<FarmMeshPart> parts_;
    struct LiveCrop { size_t part; int tile; CropType crop; };
    std::vector<LiveCrop> liveCrops_;
    const FarmGrid* preparedBoard_{};
    uint64_t preparedGeneration_{};
	bool limitExceeded_ = false;
};

} // namespace farm
