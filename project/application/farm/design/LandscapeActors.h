#pragma once
#include "farm/design/LandscapeTraffic.h"
#include "farm/design/LandscapeDaylight.h"
#include "farm/render/FarmOutdoorLighting.h"
#include "farm/render/FarmFarmerModel.h"
#include "3d/ModelManager.h"
#include "3d/Object3d.h"
namespace farm::land {
class Actors {
public:
    bool Initialize(Object3dCommon* common,ModelManager* manager,TextureManager* tex){
        auto atlas=tex->LoadTexture2D("Resources/farm/farmer/spectator_albedo.png");
        if(!atlas.IsValid() || atlas==tex->GetFallback2D())return false;
        for(int i=int(FarmMeshShape::SpectatorStraw);i<int(FarmMeshShape::Count);++i){
            manager->LoadModel(kFarmMeshPaths[i]);models_[i]=manager->GetModel(kFarmMeshPaths[i]);if(!models_[i])return false;
        }
        const auto ambient=BuildOutdoorAmbientTint(skyZenith,skyHorizon);
        for(auto& o:parts_){o.Initialize(common);o.SetTexture(atlas);o.SetCullMode(0);
            o.SetEnableLighting(true);o.SetOutdoorAmbient(ambient);o.SetSpecularType(Object3d::SpecularType::None);}
        manager->LoadModel("farm/design/horizon.obj");auto* model=manager->GetModel("farm/design/horizon.obj");
        horizon_.Initialize(common);horizon_.SetModel(model);
        horizon_.SetTexture(tex->LoadTexture2D("Resources/farm/arrival/meadow_land.png"));
        horizon_.SetEnableLighting(false);horizon_.SetCullMode(0);return model!=nullptr;
    }
    void Update(const World& world,const RoadTraffic& traffic,Camera& camera){
        active_=0;horizon_.Update(&camera,0.f);
        for(const auto& p:traffic.People()){
            if(!Inside(p.from) || !Inside(p.to))continue;
            const float x=std::lerp(X(p.from),X(p.to),p.t),z=std::lerp(Z(p.from),Z(p.to),p.t);
            const float yaw=std::atan2(X(p.to)-X(p.from),Z(p.to)-Z(p.from));
            VisitRoadWalker(p.style,p.stride,{x,world.Floor(x,z)+.025f,z},yaw,[&](const FarmMeshPart& piece){
                if(active_>=parts_.size())return;
                auto& obj=parts_[active_++];auto* model=models_[int(piece.shape)];
                if(obj.GetModel()!=model)obj.SetModel(model);
                obj.SetPosition(piece.position);obj.SetScale(piece.scale);obj.SetRotation({piece.pitch,piece.yaw,piece.roll});
                obj.Update(&camera,0.f);
            });
        }
    }
    void Draw(){horizon_.Draw();for(size_t i=0;i<active_;++i)parts_[i].Draw();}
private:
    Object3d horizon_;std::array<Object3d,6*7> parts_{};
    std::array<Model*,int(FarmMeshShape::Count)> models_{};size_t active_{};
};
}
