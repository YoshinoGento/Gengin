#pragma once
#ifdef FARM_TERRACE_WORKSHOP
#include "scene/BaseScene.h"
#include "farm/design/LandscapeActors.h"
#include "farm/design/LandscapeGround.h"
#include "farm/design/LandscapeHUD.h"
#include "title/TitleSkyRenderer.h"
#include "3d/LightingSystem.h"
class LandscapeDesignScene final : public BaseScene {
public:
    void Initialize() override;
    InitializationTask InitializeIncrementally() override;
    void Finalize() override;
    void Update() override;
    void Draw() override;
private:
    farm::land::World world_;farm::land::RoadTraffic traffic_;farm::land::Controls controls_;
    farm::land::GroundRenderer terrain_;farm::land::EditorHUD hud_;farm::land::Actors actors_;
    title::TitleSkyRenderer sky_;Camera camera_;float time_{};bool ready_{};
    LightingSystem* lighting_{};LightingSystem::DirectionalLight previousLight_{};
};
#endif
