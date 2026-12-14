#pragma once
#include "base/InitializationTask.h"
#include "farm/design/LandscapeDaylight.h"
#include "environment/VegetationWind.h"
#include "farm/render/FarmFireflyRenderer.h"
#include "farm/system/FarmStartPresentationSystem.h"
#include "farm/system/FarmRainPresentationSystem.h"
#include "farm/system/FarmTourSystem.h"
#include "title/TitleGrassRenderer.h"
#include "title/TitleSkyRenderer.h"
#include "3d/Object3d.h"
#include <array>

class Camera;
class ModelManager;
class Object3dCommon;

// Scene-owned decoration; all geometry is outside the supported editable plot.
class FarmArrivalRenderer final {
public:
    bool Initialize(Object3dCommon* common, ModelManager* models, TextureManager* textures);
    InitializationTask InitializeIncrementally(Object3dCommon* common, ModelManager* models, TextureManager* textures);
    void Prepare(Camera* camera, const FarmStartPresentationSystem::Frame& frame,
        bool supported, float deltaSeconds, const farm::FarmRainFrame& weather, const vegetation::WindFrame& wind,
        const farm::tour::Visit& visit,bool customSurroundings=false);
    const farm::land::LandscapeLight& SceneryLight() const noexcept {return sceneryLight_;}
    float AmbientTime() const noexcept {return ambientTime_;}
    void DrawSky();
    void Draw();
    void DrawShadow();
#ifdef FARM_TERRACE_WORKSHOP
    void SetFieldFootprint(const Vector4& bounds) noexcept { grass_.SetFieldFootprint(bounds); }
#endif
    [[nodiscard]] bool IsReady() const noexcept { return ready_; }
    const farm::tour::RiverFootprint& River() const noexcept { return river_; }
private:
    farm::tour::RiverFootprint river_{};
    enum Part : std::size_t { Scenery, Leaf, Drop, Wet, Wood, Metal, Carrot, Tomato, Pumpkin, Shine,
        Splash1, Splash2, Splash3, PierPath, StraightRoad, OrchardRoad, Pool, Crown0, Crown1, Crown2, Crown3, Crown4, Count };
    std::array<Vector3,Count-Crown0> crownPivots_{};
    Object3dCommon* common_ = nullptr; // Framework-owned, outlives this renderer.
    Microsoft::WRL::ComPtr<ID3D12PipelineState> pondPass_;
    std::array<Object3d,Count> objects_;
    std::array<bool,Count> visible_{};
    title::TitleGrassRenderer grass_;
    FarmFireflyRenderer fireflies_;
    title::TitleSkyRenderer sky_;
    float ambientTime_ = 0;
    farm::land::LandscapeLight sceneryLight_{};
    bool customSurroundings_{};
    bool ready_ = false, visibleScene_ = false;
};
