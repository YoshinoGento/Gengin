#pragma once
#include "farm/lab/FarmDesignFlight.h"
#include "farm/system/FarmFirstPerson.h"
#include "farm/system/FarmVisualSystem.h"
#include "farm/system/FarmWalkSystem.h"
#include <optional>
#include <utility>

namespace farm::design {
inline constexpr int pathRow=1, seedRow=2, plotLevel=2;
inline constexpr float sowSeconds=.32f;

// Only seed a new trial board; document loading still owns restoration.
inline bool Prepare(FarmGrid& grid) {
    if(grid.GetWidth()<5 || grid.GetHeight()<=seedRow) return false;
    FarmGrid::Snapshot board;
    grid.CaptureSnapshot(board);
    for(int x=0;x<grid.GetWidth();++x) {
        board.tiles[pathRow*grid.GetWidth()+x].heightLevel=plotLevel;
        auto& bed=board.tiles[seedRow*grid.GetWidth()+x];
        bed.heightLevel=plotLevel;
        bed.state=FarmTileState::Tilled;
    }
    return grid.ReplaceSnapshot(board);
}

struct SeedPress { uint64_t generation; int tile; CropType crop; };
class SowBuffer {
public:
    // The first pending click wins. Holding a button never manufactures another intent.
    std::optional<SeedPress> Step(uint64_t generation,float dt,const std::optional<SeedPress>& click) {
        if(pending_ && pending_->generation!=generation) Clear();
        remaining_=(std::max)(0.f,remaining_-std::clamp(dt,0.f,.08f));
        const bool valid=click && click->generation==generation;
        if(remaining_<=0.f) {
            if(pending_) return std::exchange(pending_,valid?click:std::nullopt);
            return valid?click:std::nullopt;
        }
        if(!pending_ && valid) pending_=click;
        return std::nullopt;
    }
    void Planted() noexcept { remaining_=sowSeconds; }
    void Clear() noexcept { remaining_=0; pending_.reset(); }
private:
    std::optional<SeedPress> pending_;
    float remaining_{};
};

class PlotView {
public:
    bool third=true;
    FarmerPose actor{};
    SowBuffer sow;
    Flight flight;
    void ResetCameraHeight() noexcept { cameraY_.reset(); }

    OverviewPose Position(const FarmGrid& grid,const FarmVisualSystem& visual,
                          const FirstPerson& player,const Vector3& eye,Vector2 motion,float swing,bool hoe,float dt) {
        actor.feet=eye; actor.feet.y-=FirstPerson::eyeHeight;
        const float travel=std::hypot(motion.x,motion.y);
        const float step=std::clamp(dt,0.f,.08f);
        constexpr float turnSpeed=9.f;
        const float facing=travel>.0001f && swing<=0.f?std::atan2(motion.x,motion.y):player.yaw;
        actor.yaw+=std::clamp(std::remainder(facing-actor.yaw,2.f*std::numbers::pi_v<float>),-turnSpeed*step,turnSpeed*step);
        phase_=std::remainder(phase_+travel*7.f,2.f*std::numbers::pi_v<float>);
        constexpr float gaitBlendPerSecond=8.f;
        const float walking=travel>0.f?1.f:0.f;
        weight_+=std::clamp(walking-weight_,-gaitBlendPerSecond*step,gaitBlendPerSecond*step);
        actor.stride=weight_*std::sin(phase_);
        actor.fieldWorker=true;
        actor.kneePhase=weight_*std::cos(phase_);
        actor.bladeDepth=std::sin(std::clamp(swing,0.f,1.f)*std::numbers::pi_v<float>);
        actor.carriesHoe=hoe;
        // Feet use the actual surface; only the eye absorbs sharp changes at terrace lips.
        if(!cameraY_) cameraY_=eye.y;
        constexpr float catchUp=12.f, maxVerticalSpeed=3.2f;
        const float deltaY=(eye.y-*cameraY_)*(-std::expm1(-catchUp*step));
        *cameraY_+=std::clamp(deltaY,-maxVerticalSpeed*step,maxVerticalSpeed*step);
        if(std::abs(*cameraY_-eye.y)<.0001f) cameraY_=eye.y;
        const Vector3 easedEye{eye.x,*cameraY_,eye.z};
        if(!third) return {easedEye,{player.pitch,player.yaw,0}};
        constexpr float behind=2.f, shoulder=1.26f, lift=.85f;
        const float sy=std::sin(player.yaw),cy=std::cos(player.yaw);
        Vector3 camera{eye.x-sy*behind+cy*shoulder,easedEye.y+lift,eye.z-cy*behind-sy*shoulder};
        float soil{};
        if(visual.TryGetSoilHeight(grid,camera,soil)) camera.y=(std::max)(camera.y,soil+.20f);
        const float pitch=visual.GetLayout().tileSize+visual.GetLayout().tileGap;
        const float focusDistance=std::hypot(FirstPerson::eyeHeight,pitch);
        const auto delta=easedEye+player.Direction()*focusDistance-camera;
        return {camera,{std::atan2(-delta.y,std::hypot(delta.x,delta.z)),std::atan2(delta.x,delta.z),0}};
    }

    static int Target(const FarmGrid& grid,const FarmVisualSystem& visual,const OverviewPose& camera,const Vector3& eye) {
        const float p=camera.rotation.x,y=camera.rotation.y;
        const Vector3 direction{std::sin(y)*std::cos(p),-std::sin(p),std::cos(y)*std::cos(p)};
        int tile=-1; float distance{};
        if(!visual.TryPickTile(grid,camera.position,direction,tile,&distance)) return -1;
        const auto delta=camera.position+direction*distance-eye;
        const float reach=std::hypot(delta.x,std::hypot(delta.y,delta.z));
        if(reach>FirstPerson::reach || reach<.001f) return -1;
        int first=-1; float hit{};
        if(!visual.TryPickTile(grid,eye,delta*(1.f/reach),first,&hit) || first!=tile) return -1;
        return tile;
    }
private:
    float phase_{};
    float weight_{};
    std::optional<float> cameraY_;
};
}
