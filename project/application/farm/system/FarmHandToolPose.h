#pragma once
#include "farm/system/FarmWalkSystem.h"
#include "farm/system/FarmHoeStroke.h"
#include "farm/system/FarmWateringPose.h"
#include "farm/data/FarmTourRig.h"
#include <numbers>

namespace farm::handtool {
inline constexpr float workerScale=1.10f, handLength=.334f, palmForward=.030f;
inline float Bob(const FarmerPose& w) noexcept { return .010f*w.stride*w.stride; }
inline Vector3 Palm(const FarmerPose& w,float arm) noexcept {
    const float forward=-handLength*std::sin(arm)+palmForward*std::cos(arm);
    const float height=tour::rig::shoulder+Bob(w)-handLength*std::cos(arm)-palmForward*std::sin(arm);
    const float sy=std::sin(w.yaw),cy=std::cos(w.yaw);
    return w.feet+Vector3{tour::rig::shoulderX*cy+forward*sy,height,forward*cy-tour::rig::shoulderX*sy}*workerScale;
}
struct Swing { float arm{},pitch{}; };
inline Swing Hoe(float age,float stride) noexcept {
    using namespace hoeing;
    const float raise=watering::Smooth(age/kLift);
    const float drop=watering::Smooth((age-kLift-kHang)/kDown);
    const float back=watering::Smooth((age-kHit-kPlant)/kPull);
    const float idle=-.32f-.20f*stride;
    return {std::lerp(std::lerp(std::lerp(idle,-1.86f,raise),-.62f,drop),idle,back),
            std::lerp(std::lerp(std::lerp(-1.f,-2.75f,raise),-.76f,drop),-1.f,back)};
}
inline constexpr float hoeScale=1.52f;
inline Vector3 BladeAtContact(const FarmerPose& w) noexcept {
    const auto h=Hoe(hoeing::kHit,0);
    constexpr float y=-.515f,z=-.129f;
    const float forward=hoeScale*(y*std::sin(h.pitch)+z*std::cos(h.pitch));
    return Palm(w,h.arm)+Vector3{forward*std::sin(w.yaw),hoeScale*(y*std::cos(h.pitch)-z*std::sin(h.pitch)),forward*std::cos(w.yaw)};
}
struct HandCan { Vector3 pivot,rotation,rose; float arm; };
inline constexpr float canScale=.78f;
inline HandCan Can(const FarmerPose& w,float age) noexcept {
    const float pour=watering::Smooth(age/watering::kTip)*(1.f-watering::Smooth((age-watering::kReleaseEnd)/watering::kRetract));
    const float arm=std::lerp(-.34f-.14f*w.stride,-1.12f,pour);
    const float yaw=w.yaw-std::numbers::pi_v<float>/2,tip=-.14f-.91f*pour;
    const float c=std::cos(tip),s=std::sin(tip),cy=std::cos(yaw),sy=std::sin(yaw);
    const auto local=[&](float x,float y) {return Vector3{(x*c-y*s)*cy,x*s+y*c,-(x*c-y*s)*sy}*canScale;};
    // OBJ handle and rose share this roll-then-yaw transform. Object3d accepts XYZ Euler angles.
    const auto pivot=Palm(w,arm)-local(0,.339f);
    return {pivot,{std::atan2(s*sy,cy),std::asin(std::clamp(c*sy,-1.f,1.f)),std::atan2(s,c*cy)},
        pivot+local(.604f,.220f),arm};
}
}
