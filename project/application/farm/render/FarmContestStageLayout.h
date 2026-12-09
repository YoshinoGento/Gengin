#pragma once
#include "farm/core/FarmTypes.h"
#include "farm/render/FarmMeshLayout.h"
#include "farm/ui/FarmUIRect.h"
#include "farm/system/FarmContestPresentationSystem.h"
#include "math/Struct.h"
#include "title/TitlePresentationSystem.h"

// Validated comparison values only; both specimens use one volume-to-linear scale.
struct FarmContestStageLayout {
    static constexpr float kWidth = 1280, kHeight = 720;
    static constexpr float kCameraDistance = 12, kFovY = .75f, kYaw = .35f;
    static constexpr float kCameraPullback = .35f;
    [[nodiscard]] static float CameraDistance(float reveal) noexcept {
        return kCameraDistance + kCameraPullback*(1-std::clamp(reveal,0.f,1.f));
    }
    static constexpr float kSpecimenHeight = 1.35f, kSummarySpecimenHeight = 1.55f, kSpecimenBaseline = 480;
    using Page = FarmContestPresentationSystem::Page;
    [[nodiscard]] static constexpr bool UsesHarvestedMesh(farm::CropType crop) noexcept {
        return crop==farm::CropType::Tomato || crop==farm::CropType::Pumpkin;
    }
    struct Pose {
        Vector3 position{}, bodyScale{}, leafScale{};
        float leafY = 0;
    };
    struct CeremonyCamera { Vector3 position; float pitch; };
    static constexpr Vector3 kCeremonyLightDirection{.45f,-.82f,.35f};
    static constexpr Vector4 kCeremonyLightColor{1.f,.96f,.88f,1.f};
    static constexpr float kCeremonyLightIntensity=1.35f, kCeremonyShadowStrength=.82f;
    static constexpr Vector3 kCeremonyFocus{-3.3f,1.2f,0};
    static constexpr float kCeremonySpecimenHeight=2.40f, kCeremonyPitch=.13f;
    static constexpr float kResultLeft=920;
    static constexpr farmui::Rect kResultReviewButton{944,410,288,44};
    static constexpr float kResultPanelTop=160.f;
    [[nodiscard]] static float ResultPanelHeight(const FarmContestPresentationSystem::Frame& frame) noexcept {
        return frame.comparison.valid && frame.comparison.staged && frame.comparison.passed ?
            kResultReviewButton.y+kResultReviewButton.height+farmui::kFrameTextInset-kResultPanelTop : 260.f;
    }
    // Rigid plaque on the table front, left of the rosette; shared by wood and printed face.
    static constexpr Vector3 kNamePosition{-3.85f,.60f,-1.28f};
    static constexpr Vector3 kNameScale{1.5f,.6f,1.f};
    static constexpr Vector3 kPaperScale{1.50f,1.15f,1.f};
    static constexpr float kPaperTilt=-.12f;
    [[nodiscard]] static constexpr Vector3 PaperPosition(float reveal) noexcept {
        return {-1.06f,.60f+(1-reveal)*.40f,-1.23f};
    }
    [[nodiscard]] static title::Frame CeremonySky(const FarmContestPresentationSystem::Frame& frame) noexcept {
        title::Frame sky;
        sky.skyTop = {.10f,.43f,.75f,1};
        sky.skyHorizon = {.60f,.79f,.86f,1};
        sky.cloudColor = {.92f,.96f,1.f,1};
        sky.skyYaw = frame.cloudOffset.x;
        sky.cloudLift = frame.cloudOffset.y;
        // The ceremony's daylight source is behind the camera, outside this authored sky view.
        sky.sun.center = sky.moon.center = {.5f,-2.f};
        return sky;
    }
    [[nodiscard]] static CeremonyCamera CeremonyView(const FarmContestPresentationSystem::Frame& frame) noexcept {
        const float settle = frame.adviceReveal;
        const float distance = 14.f - 4.5f * frame.specimenReveal + .4f * settle;
        const float clear=frame.finalClear ? 1-frame.resultReveal : 0;
        return {{-1.3f-1.6f*clear,4.1f-.5f*frame.specimenReveal+.1f*settle+.12f*clear,-distance-.4f*clear}, kCeremonyPitch};
    }
    // Project the printed quad into the same logical viewport used for mouse and focus.
    [[nodiscard]] static farmui::Rect PaperBounds(const FarmContestPresentationSystem::Frame& frame) noexcept {
        const auto camera=CeremonyView(frame);
        const auto center=PaperPosition(frame.adviceReveal);
        const float focal=kHeight*.5f/std::tan(kFovY*.5f);
        float left=kWidth, right=0, top=kHeight, bottom=0;
        for (const float edgeY:{-.34f,.34f}) {
            const float y=center.y-camera.position.y+edgeY*kPaperScale.y*std::cos(kPaperTilt);
            const float z=center.z-camera.position.z+edgeY*kPaperScale.y*std::sin(kPaperTilt);
            const float depth=z*std::cos(camera.pitch)-y*std::sin(camera.pitch);
            if (!(depth>0)) return {};
            const float pixels=focal/depth;
            const float py=kHeight*.5f-(y*std::cos(camera.pitch)+z*std::sin(camera.pitch))*pixels;
            top=(std::min)(top,py); bottom=(std::max)(bottom,py);
            const float px=kWidth*.5f+(center.x-camera.position.x)*pixels;
            left=(std::min)(left,px-.45f*kPaperScale.x*pixels);
            right=(std::max)(right,px+.45f*kPaperScale.x*pixels);
        }
        return {left,top,right-left,bottom-top};
    }
    [[nodiscard]] static Pose CeremonySpecimen(farm::CropType crop, float multiplier) noexcept {
        auto pose = Specimen(crop,multiplier,(std::max)(3.f,multiplier),0,Page::Result);
        const float fit = kCeremonySpecimenHeight/kSummarySpecimenHeight;
        pose.bodyScale = {pose.bodyScale.x*fit,pose.bodyScale.y*fit,pose.bodyScale.z*fit};
        pose.leafScale = {pose.leafScale.x*fit,pose.leafScale.y*fit,pose.leafScale.z*fit};
        const float base=(std::min)(pose.position.y,pose.leafY);
        pose.leafY=.94f+(pose.leafY-base)*fit;
        pose.position = {-3.3f,.94f+(pose.position.y-base)*fit,0};
        return pose;
    }
    [[nodiscard]] static float UnitsPerPixel() noexcept {
        return 2*kCameraDistance*std::tan(kFovY*.5f)/kHeight;
    }
    [[nodiscard]] static Pose Specimen(farm::CropType crop, float multiplier, float largest, int side,
        Page page = Page::Size) noexcept {
        const float height = page==Page::Result ? kSummarySpecimenHeight : kSpecimenHeight;
        const float scale = std::cbrt(multiplier)*height/std::cbrt((std::max)(1.f,largest));
        const bool carrot = crop==farm::CropType::Carrot;
        const bool pumpkin = crop==farm::CropType::Pumpkin;
        Pose pose;
        const float x = side==0 ? 320.f : 960.f;
        const float baseline = kSpecimenBaseline;
        pose.position = {(x-kWidth*.5f)*UnitsPerPixel(), (kHeight*.5f-baseline)*UnitsPerPixel(), 0};
        if (crop==farm::CropType::Tomato) {
            // Harvested skin and calyx are authored together relative to the tabletop.
            pose.bodyScale=pose.leafScale={scale,scale,scale};
            pose.leafY=pose.position.y;
        } else if (carrot || pumpkin) {
            farm::FarmTileVisualData plant{};
            plant.valid=true; plant.crop=crop; plant.cropStage=farm::FarmCropGrowthStage::Ready;
            plant.cropScale=scale/(carrot ? .70f : pumpkin ? .75f : 1.f);
            const auto meshes=farm::BuildFarmCropMeshParts(plant,1.f);
            // Rebase the complete mature plant to the stand, keeping its joint and proportions.
            const auto& body=meshes.parts[0]; const auto& foliage=meshes.parts[1];
            const float lift=pose.position.y-(std::min)(body.position.y,foliage.position.y);
            pose.bodyScale=body.scale; pose.leafScale=foliage.scale;
            pose.position.y=lift+body.position.y; pose.leafY=lift+foliage.position.y;
        } else {
            pose.bodyScale={.65f*scale,.75f*scale,.65f*scale};
            pose.leafScale={.4f*scale,.4f*scale,.4f*scale};
            pose.leafY=pose.position.y+pose.bodyScale.y*.96f;
        }
        return pose;
    }
};
