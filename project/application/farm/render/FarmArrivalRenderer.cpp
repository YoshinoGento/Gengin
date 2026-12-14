#include "farm/render/FarmArrivalRenderer.h"
#include "farm/render/FarmOutdoorLighting.h"
#include "3d/ModelManager.h"
#include "3d/Object3dCommon.h"
#include "3d/LightingSystem.h"
#include "3d/Camera.h"
#include "io/JsonFile.h"
#include <filesystem>

bool FarmArrivalRenderer::Initialize(Object3dCommon* common, ModelManager* models, TextureManager* textures) {
    return InitializeIncrementally(common,models,textures).Complete();
}
InitializationTask FarmArrivalRenderer::InitializeIncrementally(Object3dCommon* common, ModelManager* models, TextureManager* textures) {
    if (ready_) co_return true;
    if (!common || !models || !textures || !common->GetLightingSystem()) co_return false;
    constexpr std::array<const char*,Count> paths{"scenery","leaf","drop","wet","tools_wood","tools_metal",
        "packet_carrot","packet_tomato","packet_pumpkin","drop","drop","drop","drop",
        "pier_path","tour_road_0","tour_road_1","tour_pool","crown_0","crown_1","crown_2","crown_3","crown_4"};
    nlohmann::json manifest;
    if (!JsonFile::Load("Resources/farm/arrival/manifest.json",manifest) || !manifest.contains("crownPivots"))
        co_return false;
    const auto& pivots = manifest.at("crownPivots");
    farm::tour::RiverFootprint river;
    if(manifest.contains("riverBanks")) {
        const auto& rows=manifest.at("riverBanks");
        if(!rows.is_array() || rows.size()<2 || rows.size()>river.capacity) co_return false;
        for(const auto& row:rows) {
            if(!row.is_array() || row.size()!=4) co_return false;
            for(const auto& v:row)
                if(!v.is_number() || !std::isfinite(v.get<float>()) || std::abs(v.get<float>())>200.f) co_return false;
            if(!river.Append({row[0].get<float>(),row[1].get<float>()},{row[2].get<float>(),row[3].get<float>()})) co_return false;
        }
    }
    if (!pivots.is_array() || pivots.size()!=crownPivots_.size()) co_return false;
    for (std::size_t i=0; i<pivots.size(); ++i) {
        const auto& p=pivots[i];
        if (!p.is_array() || p.size()!=3) co_return false;
        for (const auto& v:p)
            if (!v.is_number() || !std::isfinite(v.get<float>()) || std::abs(v.get<float>())>200.f) co_return false;
        crownPivots_[i]={p[0].get<float>(),p[1].get<float>(),p[2].get<float>()};
    }
    std::array<Model*,Count> loaded{};
    for(std::size_t i=0;i<Count;++i) {
        const std::string path=std::string("farm/arrival/")+paths[i]+".obj";
        std::error_code error;
        if(!std::filesystem::is_regular_file(std::filesystem::path("Resources")/path,error)) co_return false;
        models->LoadModel(path); loaded[i]=models->GetModel(path);
        if(!loaded[i] || loaded[i]->HasSkinCluster()) co_return false;
        co_await std::suspend_always{};
    }
    const auto white=textures->LoadTexture2D("Resources/farm/white.png");
    const auto land=textures->LoadTexture2D("Resources/farm/arrival/meadow_land.png");
    const auto pathTexture=textures->LoadTexture2D("Resources/farm/arrival/pier_path.png");
    const auto seeds=textures->LoadTexture2D("Resources/ui/farm_seed_packets.png");
    const auto formal=textures->LoadTexture2D("Resources/ui/farm_seed_packets_formal.png");
    for(const auto texture:{white,land,pathTexture,seeds,formal})
        if(!texture.IsValid() || texture==textures->GetFallback2D()) co_return false;
    co_await std::suspend_always{};
    if(!grass_.Initialize(common,models,title::TitleGrassRenderer::Landscape::Farm)) co_return false;
    co_await std::suspend_always{};
    if(!sky_.Initialize(common->GetDxCommon(),textures)) co_return false;
    pondPass_=common->CreateStaticOpaquePass(river.Active()?L"Resources/shader/FarmScenicStream.PS.hlsl":L"Resources/shader/FarmScenicPond.PS.hlsl");
    if(!pondPass_) co_return false;
    if(!fireflies_.Initialize(*common->GetDxCommon())) co_return false;
    co_await std::suspend_always{};
    common_=common;
    for(std::size_t i=0;i<Count;++i) {
        auto& object=objects_[i];
        object.Initialize(common); object.SetModel(loaded[i]);
        object.SetTexture(i==PierPath ? pathTexture : i==Scenery || i==Leaf || i==Wood || i==StraightRoad || i==OrchardRoad || i>=Crown0 ? land : i==Carrot ? seeds :
            i==Tomato || i==Pumpkin ? formal : white);
        object.SetCullMode(0);
        object.SetSpecularType(Object3d::SpecularType::None);
        object.SetEnableLighting((i<=Metal && i!=Wet) || i>=PierPath);
        co_await std::suspend_always{};
    }
    for(const auto index:{Drop,Metal,Pool}) {
        objects_[index].SetSpecularType(Object3d::SpecularType::BlinnPhong);
        objects_[index].SetShininess(index==Drop ? 96.0f : 30.0f);
    }
    river_=river;
    ready_=true;
    co_return true;
}

void FarmArrivalRenderer::Prepare(Camera* camera, const FarmStartPresentationSystem::Frame& frame,
    bool supported, float deltaSeconds, const farm::FarmRainFrame& weather, const vegetation::WindFrame& wind,
    const farm::tour::Visit& visit,bool customSurroundings) {
    customSurroundings_=customSurroundings;
    visibleScene_=ready_ && supported && camera;
    if(!visibleScene_) return;
    using namespace farm::arrival;
    const float dt=std::isfinite(deltaSeconds) ? std::clamp(deltaSeconds,0.0f,.1f) : 0;
    ambientTime_=std::fmod(ambientTime_+dt,1000.0f);
    const float time=frame.arrival ? frame.arrivalTime : ambientTime_;
    const auto arrival=Sample(frame.arrival ? time : kDuration,{});
    // One light snapshot before both shadow/color passes. No mid-pass constant rewrites.
    auto* lights=common_->GetLightingSystem();
    auto light=lights->GetDirectionalLight();
    const float warm=frame.arrival ? .24f*(1-Smooth((time-kToolsEnd)/(kSettle-kToolsEnd))) : 0;
    light.color.y*=1-.12f*warm; light.color.z*=1-.40f*warm;
    title::Frame atmosphere;
    atmosphere.skyTop={.19f,.48f,.69f,1}; atmosphere.skyHorizon={.79f,.83f,.69f,1};
    atmosphere.cloudColor={.92f,.92f,.84f,1};
    atmosphere.groundExposure=.55f; atmosphere.grassWindXZ=wind.bend;
    const float overcast=std::isfinite(weather.cloud) ? std::clamp(weather.cloud,0.0f,1.0f) : 0;
    const auto tint=[overcast](const Vector4& clear,const Vector4& rainy) {
        return Vector4{clear.x+(rainy.x-clear.x)*overcast,clear.y+(rainy.y-clear.y)*overcast,
            clear.z+(rainy.z-clear.z)*overcast,1};
    };
    Vector3 worldSun{};
    if(visit.active) {
        const float elevation=std::sin(visit.angle), horizontal=std::cos(visit.angle);
        worldSun={horizontal*.80f,elevation,horizontal*.60f};
        const float day=std::clamp((elevation+.15f)/.62f,0.f,1.f);
        const float dusk=std::clamp(1-std::abs(elevation-.09f)/.37f,0.f,1.f);
        const auto mix=[](const Vector4& a,const Vector4& b,float t) {
            return Vector4{std::lerp(a.x,b.x,t),std::lerp(a.y,b.y,t),std::lerp(a.z,b.z,t),1};
        };
        atmosphere.skyTop=mix({.018f,.027f,.083f,1},atmosphere.skyTop,day);
        atmosphere.skyHorizon=mix(mix({.105f,.16f,.24f,1},atmosphere.skyHorizon,day),{.99f,.49f,.27f,1},dusk);
        atmosphere.cloudColor=mix({.13f,.17f,.24f,1},mix(atmosphere.cloudColor,{.95f,.66f,.50f,1},dusk),day);
        atmosphere.nightAmount=1-day;
        atmosphere.groundExposure=std::lerp(.12f,.55f,day);
        light.direction=worldSun*(elevation>=0?-1.f:1.f);
        light.color=mix({.43f,.58f,.92f,1},mix({1,.97f,.87f,1},{1,.64f,.38f,1},dusk),day);
        light.intensity=(.32f+day*.92f)*(1-overcast*.28f);
    }
    lights->SetDirectionalLight(light);
    atmosphere.skyTop=tint(atmosphere.skyTop,{.29f*(1-.76f*atmosphere.nightAmount),.36f*(1-.76f*atmosphere.nightAmount),.41f*(1-.76f*atmosphere.nightAmount),1});
    atmosphere.skyHorizon=tint(atmosphere.skyHorizon,{.52f,.59f,.61f,1});
    atmosphere.cloudColor=tint(atmosphere.cloudColor,{.48f,.54f,.57f,1});
    atmosphere.groundExposure*=1-.30f*overcast;
    atmosphere.grassPhase=wind.phase; atmosphere.skyYaw=time*.001f;
    // Keep celestial discs below the terrain; this opening uses dawn illumination, not another sky clock.
    atmosphere.sun.center={.5f,3}; atmosphere.moon.center={.5f,4};
    sky_.Update(atmosphere,*camera,false,visit.active?&worldSun:nullptr);
    sceneryLight_={atmosphere.skyHorizon,atmosphere.skyTop,visit.active?worldSun:farm::land::sunlight,atmosphere.groundExposure/.55f};
    if(!customSurroundings_){
        if(visit.active) grass_.Update(atmosphere,*camera,visit.GrassTrail());
        else grass_.Update(atmosphere,*camera);
        fireflies_.Prepare(*camera,atmosphere.nightAmount,ambientTime_);
    }
    visible_.fill(true);
    const auto pose=[&](Part part,const Vector3& position,const Vector3& scale,const Vector4& color,const Vector3& rotation=Vector3{}) {
        auto& object=objects_[part]; object.SetPosition(position); object.SetRotation(rotation);
        if(!object.SetScale(scale)) visible_[part]=false;
        object.SetColor(color);
    };
    pose(Scenery,{}, {1,1,1},{1,1,1,1});
    pose(PierPath,{}, {1,1,1},{1,1,1,1});
    visible_[StraightRoad]=visit.traffic.Route()==0;
    visible_[OrchardRoad]=!visible_[StraightRoad];
    pose(visible_[StraightRoad]?StraightRoad:OrchardRoad,{}, {1,1,1},{1,1,1,1});
    pose(Pool,{}, {1,1,1},{atmosphere.skyHorizon.x,atmosphere.skyHorizon.y,atmosphere.skyHorizon.z,atmosphere.nightAmount});
    // 25 seconds divides the ambient clock wrap exactly; the shader uses integer phase harmonics.
    const float wavePhase=std::fmod(ambientTime_,25.f)*(2.f*std::numbers::pi_v<float>/25.f);
    objects_[Pool].SetSurfaceFront({atmosphere.skyTop.x,atmosphere.skyTop.y,atmosphere.skyTop.z,wavePhase});
    objects_[Pool].SetStaticPassParameters(visit.active ? visit.WaterWaves() : graphics::StaticPassParameters{});
    for (std::size_t i=0;i<crownPivots_.size();++i) {
        const auto pivot=crownPivots_[i];
        pose(static_cast<Part>(Crown0+i),pivot,{1,1,1},{1,1,1,1},wind.Tilt(pivot,vegetation::kCrownResponse));
    }
    auto leafTilt = frame.arrival ? Vector3{} : wind.Tilt(kAnchor,.18f);
    leafTilt.z += arrival.leafAngle;
    pose(Leaf,kAnchor,{1,1,1},{.72f,.90f,.55f,1},leafTilt);
    pose(Drop,arrival.drop,{(std::max)(arrival.dropScale,.001f), (std::max)(arrival.dropScale,.001f), (std::max)(arrival.dropScale,.001f)},
        {.48f,.78f,.86f,1});
    visible_[Drop]=frame.arrival && arrival.dropScale>0;
    const auto impact=LeafTip(kRelease);
    const float patch=.025f+.18f*arrival.wetness;
    pose(Wet,{impact.x,kAnchor.y+.009f,impact.z},{patch,1,patch*.78f},{.13f,.095f,.055f,1});
    visible_[Wet]=frame.arrival && arrival.wetness>0;
    pose(Wood,kTools,{1,1,1},{.90f,.79f,.60f,1});
    pose(Metal,kTools,{1,1,1},{.48f,.59f,.59f,1});
    for(std::size_t i=0;i<3;++i)
        pose(static_cast<Part>(Carrot+i),{kTools.x-.33f+static_cast<float>(i)*.30f,kTools.y+.15f,kTools.z-.29f},
            {1,1,1},{1,1,1,1},{.16f,0,0});
    auto glint=arrival.drop; glint.x-=.018f; glint.y+=.014f; glint.z-=.035f;
    pose(Shine,glint,{.007f,.014f,.006f},{1,.98f,.86f,1}); visible_[Shine]=visible_[Drop];
    const float splashTime=time-kImpact;
    for(std::size_t i=0;i<3;++i) {
        const float x=static_cast<float>(i)-1;
        pose(static_cast<Part>(Splash1+i),{impact.x+x*splashTime*.48f,kAnchor.y+.015f+splashTime*.85f-splashTime*splashTime*3,
            impact.z+(.5f-std::abs(x))*splashTime}, {.012f,.018f,.012f},{.65f,.85f,.87f,1});
        visible_[Splash1+i]=frame.arrival && splashTime>=0 && splashTime<.26f;
    }
    const auto ambient=farm::BuildOutdoorAmbientTint(atmosphere.skyTop,atmosphere.skyHorizon);
    if(customSurroundings_){
        visible_[Scenery]=false;
        std::fill(visible_.begin()+PierPath,visible_.end(),false);
    }
    for(std::size_t i=0;i<Count;++i) if(visible_[i]) {
        objects_[i].SetOutdoorAmbient(ambient);
        objects_[i].Update(camera,0);
    }
}
void FarmArrivalRenderer::DrawSky() { if(visibleScene_) sky_.Draw(); }
void FarmArrivalRenderer::Draw() {
    if(!visibleScene_) return;
    for(std::size_t i=0;i<Count;++i) if(visible_[i]) {
        if(i==Pool) objects_[i].DrawStaticWithPipeline(pondPass_.Get());
        else objects_[i].Draw();
    }
    if(!customSurroundings_){
        grass_.Draw();
        fireflies_.Draw(common_->GetDxCommon()->GetCommandList());
    }
}
void FarmArrivalRenderer::DrawShadow() {
    if(!visibleScene_) return;
    for(std::size_t i=0;i<Count;++i)
        if(visible_[i] && (i==PierPath || i>=Crown0 || (i!=Wet && i!=Drop && i!=Shine && i<Splash1))) objects_[i].DrawShadow();
    if(!customSurroundings_)grass_.DrawShadow();
}
