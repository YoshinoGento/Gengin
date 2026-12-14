#include "farm/system/FarmRuntimeController.h"
#include "farm/system/FarmRuntimeContext.h"
#include "farm/system/FarmVisualSystem.h"
#include "farm/system/FarmCropSelectionSystem.h"
#include "farm/system/FarmProgressionSystem.h"
#include "farm/render/FarmArrivalRenderer.h"
#include "base/Framework.h"
#include "base/FrameClock.h"
#include "io/Input.h"
#ifdef FARM_TERRACE_WORKSHOP
#include "farm/lab/FarmCreativeMeadow.h"
#include "farm/lab/FarmMeadowExhibit.h"
#include "farm/system/FarmDocumentSystem.h"
#endif
#include <chrono>

namespace {
constexpr std::array<FarmTool,4> belt{FarmTool::Hoe,FarmTool::Seed,FarmTool::Water,FarmTool::Harvest};
constexpr std::array<farm::CropType,3> seeds{farm::CropType::Carrot,farm::CropType::Tomato,farm::CropType::Pumpkin};
enum Caption { Beyond, Bare, Tilled, Growing, Ripe, Dug, Sown, Watered, Picked, Wait, NoSeeds, WrongTool, FullWater, GripHint, ReleaseHint };
template<class T,size_t N> int Slot(const std::array<T,N>& slots,T value) {
    const auto it=std::find(slots.begin(),slots.end(),value);
    return it==slots.end()?0:static_cast<int>(it-slots.begin());
}
}

void FarmRuntimeController::UpdateTourSpeech(const Vector3& eye,const Matrix4x4& vp,float dt,bool hasNativeRoad) {
    talkVisible_=false;
    const auto* app=Framework::GetInstance();
    const auto* window=app ? app->GetWinApp() : nullptr;
    if(!hasNativeRoad || !tour_.active || !talkReady_ || !window || GetForegroundWindow()!=window->GetHwnd()) {
        roadTalk_.Interrupt(); roadVoice_.Stop(); return;
    }
    const auto bubble=roadTalk_.Step(tour_.traffic,eye,vp,dt);
    roadVoice_.Update(bubble,EffectVolume());
    if(!bubble) return;
    using Talk=farm::tour::RoadTalk;
    talkSprite_.SetTextureRect({0,float(Talk::height*bubble->line)},{Talk::width,Talk::height});
    talkSprite_.SetPosition(bubble->tip);
    talkSprite_.Update();
    talkVisible_=true;
}

bool FarmRuntimeController::TourAvailable(const FarmRuntimeContext& s) const {
    return s.farmArrivalRenderer.IsReady() && FarmDevelopmentSystem::StandardSize(s.farmGrid.GetWidth(),s.farmGrid.GetHeight()) &&
        !open_ && !terrain_ && !observation_ && !walk_.Active() && !s.host.IsTimelineScrubbing() &&
        !flow_.BlocksSimulation() && !lesson_ && !controlGuide_ && !shop_.IsOpen() && !contestPresentation_.Active() &&
        !HasBlockingContestNotice() && !s.farmCropSelectionSystem.IsOpen() && !s.farmIrrigationPreviewSystem.IsActive();
}

void FarmRuntimeController::EnterTour(const FarmRuntimeContext& s) {
    auto* app=Framework::GetInstance();
    if (!app || !s.window || tour_.active || !TourAvailable(s)) return;
#ifdef FARM_TERRACE_WORKSHOP
    if(s.farmVisualSystem.GetLayout().meadowExhibit && fps_.active) exhibitReturn_=s.host.ReadCameraPose();
    exhibitRestartSeconds_=0.f;
#endif
    tour_.Enter(fps_.active?fps_.saved:s.host.ReadCameraPose(),s.farmArrivalRenderer.River());
#ifdef FARM_TERRACE_TRIAL
    constexpr float z = farm::tour::pierEnd-.25f;
    tour_.pose = {{farm::tour::pierX, farm::tour::FootingHeight(farm::tour::pierX,z)+farm::tour::eyeHeight,z},
        {.10f,1.74f,0.f}};
#ifdef FARM_TERRACE_WORKSHOP
    if(s.farmVisualSystem.GetLayout().creativeMeadow) {
        const int center=(farm::meadow::spawnRow+2)*s.farmGrid.GetWidth()+s.farmGrid.GetWidth()/2;
        const auto delta=s.farmVisualSystem.GetTileCenter(s.farmGrid,center)-tour_.pose.position;
        tour_.pose.rotation={std::atan2(-delta.y,std::hypot(delta.x,delta.z)),std::atan2(delta.x,delta.z),0};
    }
#endif
#endif
    tourFeet_.Clear();
    roadTalk_.Start(static_cast<uint32_t>(std::chrono::steady_clock::now().time_since_epoch().count()));
    fpsAutoEnter_=false; fps_.active=false; carrotPull_.Cancel();
#ifdef FARM_TERRACE_WORKSHOP
    plot_.sow.Clear();
#endif
    s.host.SetFieldLens(true);
    app->SetFieldMouseLook(true);
    s.host.ApplyCameraPose(tour_.pose,false);
    fieldInputConsumed_=wheelCaptured_=frameCaptured_=true;
}

bool FarmRuntimeController::UpdateTour(const FarmRuntimeContext& s) {
    auto* app=Framework::GetInstance();
    if(!app || !app->GetFrameClock() || !s.window) return false;
    const bool focused=GetForegroundWindow()==s.window->GetHwnd();
    const auto pressed=[&](unsigned key){return focused && s.window->WindowKeyPressed(key);};
    const auto held=[&](unsigned key){return int(focused && s.window->WindowKeyHeld(key));};
    const bool available=TourAvailable(s);
    const float dt=app->GetFrameClock()->GetRealDeltaSeconds();
    if(available && !s.host.FarmScenery() && (!paused_ || tour_.active)) tour_.traffic.Step(dt);
    if(!tour_.active) {
        if(available && !paused_ && !fps_.active && pressed('G')){
            s.host.ChooseFarmScenery();fieldInputConsumed_=wheelCaptured_=frameCaptured_=true;return true;
        }
        if(!available || (!pressed(VK_F7) && !fpsAutoEnter_)) return false;
        EnterTour(s);
    } else if(!available || pressed(VK_F7) || pressed(VK_ESCAPE) || pressed('J')) {
        const bool gallery=available && pressed('J');
        app->SetFieldMouseLook(false); s.host.SetFieldLens(false);
        s.host.ApplyCameraPose(tour_.saved,false);
        tour_.active=false; fpsWaitRelease_=true;
#ifdef FARM_TERRACE_WORKSHOP
        if(exhibitReturn_) {
            if(available && !gallery) {
                fps_.active=true;
                plot_.flight.lastCanal=-1;
                s.host.SetFieldLens(true); app->SetFieldMouseLook(true);
                s.host.ApplyCameraPose(*exhibitReturn_,false);
            }
            exhibitReturn_.reset();
        }
#endif
        tourFeet_.Clear();
        if(gallery) { exhibition_.OpenGallery(); focusedItem_=-1; }
        Refresh(s);
    } else {
        app->SetFieldMouseLook(true);
        if(pressed('G')){
            app->SetFieldMouseLook(false);
            if(s.host.ChooseFarmScenery())tour_.Enter(tour_.saved,s.farmArrivalRenderer.River());
            app->SetFieldMouseLook(true);
            s.host.ApplyCameraPose(tour_.pose,false);
            fieldInputConsumed_=wheelCaptured_=frameCaptured_=true;
            return true;
        }
        if(pressed(VK_TAB)) tour_.ToggleFlight(s.host.FarmScenery());
        if(pressed('R') && !s.host.FarmScenery()) tour_.traffic.ChangeRoad();
        if(pressed('T')) tour_.ChangeTime();
        if(pressed('H')) tour_.help=!tour_.help;
        const auto look=s.window->SampleFieldLookDelta();
        tour_.Move(float(held('D')-held('A')),float(held('W')-held('S')),float(held(VK_SPACE)-held(VK_CONTROL)),
            float(look.x),float(look.y),held(VK_SHIFT)!=0,dt,pressed(VK_SPACE),s.host.FarmScenery());
        auto& p=tour_.pose.position;
        float soil{};
        const bool onSoil=s.farmVisualSystem.TryGetSoilHeight(s.farmGrid,p,soil);
        if(onSoil)
            p.y=(std::max)(p.y,soil+farm::tour::eyeHeight+tour_.altitude);
        tourFeet_.Update(dt);
        if(tour_.Contact()!=farm::tour::Visit::StepSound::None) tourFeet_.Emit(tour_,onSoil);
        s.host.ApplyCameraPose(tour_.pose,false);
    }
    fieldInputConsumed_=wheelCaptured_=frameCaptured_=true;
    return true;
}

bool FarmRuntimeController::UpdateFirstPerson(const FarmRuntimeContext& s,const Input& input) {
#ifdef FARM_TERRACE_WORKSHOP
    const bool meadow=s.farmVisualSystem.GetLayout().creativeMeadow;
#endif
    auto* app=Framework::GetInstance();
    const bool available=!open_ && !paused_ && !observation_ && !terrain_ && !walk_.Active() &&
        !s.host.IsTimelineScrubbing() && !flow_.BlocksSimulation() && !lesson_ && !controlGuide_ &&
        !shop_.IsOpen() && !HasBlockingContestNotice() && !s.farmProgressionSystem.IsCleared() &&
        !s.farmCropSelectionSystem.IsOpen() && !s.farmIrrigationPreviewSystem.IsActive();
    const bool focused=s.window && GetForegroundWindow()==s.window->GetHwnd();
    const auto pressed=[&](unsigned key){ return focused && s.window->WindowKeyPressed(key); };
    const auto held=[&](unsigned key){ return int(focused && s.window->WindowKeyHeld(key)); };
    const bool toggle=pressed(VK_F6) || input.TriggerMouseButton(InputMouseButton::Middle);
    if(fps_.active && (!available || toggle || pressed(VK_ESCAPE))) {
#ifdef FARM_TERRACE_WORKSHOP
        exhibitRestartSeconds_=0.f;
        plot_.sow.Clear();
#endif
        carrotPull_.Cancel();
        app->SetFieldMouseLook(false);
        fps_.active=false; fps_.target=-1; fpsWaitRelease_=true;
        s.host.SetFieldLens(false);
        s.host.ApplyCameraPose(fps_.saved,false);
        if (!FrameFarm(s,false)) s.host.ApplyCameraPose(fps_.saved,false);
        fieldInputConsumed_=true; Refresh(s);
        return true;
    }
    if(!fps_.active) {
        bool enter=fpsAutoEnter_ || toggle;
#ifdef FARM_TERRACE_WORKSHOP
        enter=enter || designStart_;
#endif
        if(!available || !enter) return false;
        fps_.Enter(s.farmGrid.GetWidth(),s.farmGrid.GetHeight(),s.host.ReadCameraPose());
        if (!fps_.active) return false;
        s.host.SetFieldLens(true);
        fpsAutoEnter_=false; fpsWaitRelease_=true; fpsNoticeSeconds_=0; fpsFrame_={};
        wheelNotice_.Clear(); hotbarSlot_=-1;
#ifdef FARM_TERRACE_WORKSHOP
        if(designEdition_) {
            plot_={};
            fps_.x=0; fps_.z=float(farm::design::pathRow);
            const auto& l=s.farmVisualSystem.GetLayout();
            fps_.pitch=std::atan2(farm::FirstPerson::eyeHeight,l.tileSize+l.tileGap);
            if(meadow) {
                fps_.x=(s.farmGrid.GetWidth()-1)*.5f; fps_.z=float(farm::meadow::spawnRow);
                plot_.third=false; plot_.flight.active=true; fps_.pitch=.89f;
                if(l.meadowExhibit) {
                    namespace ex=farm::meadow::exhibit;
                    const auto entry=ex::EntryView(s.farmGrid,s.farmVisualSystem);
                    fps_.x=ex::entryCell.x; fps_.z=ex::entryCell.y;
                    fps_.pitch=entry.rotation.x; fps_.yaw=entry.rotation.y;
                    plot_.flight.altitude=entry.position.y;
                    plot_.flight.brush=farm::design::Brush::Canal;
                }
            }
            if(designStart_) s.farmToolSystem.SetTool(FarmTool::Seed);
            designStart_=false;
        }
#endif
    }
    fieldInputConsumed_=wheelCaptured_=true;
    app->SetFieldMouseLook(true);
    const float dt=std::clamp(app->GetFrameClock()->GetRealDeltaSeconds(),0.f,.08f);
    if (!focused) { carrotPull_.Cancel(); fpsWaitRelease_=true; }
#ifdef FARM_TERRACE_WORKSHOP
    if(!focused) exhibitRestartSeconds_=0.f;
    if(s.farmVisualSystem.GetLayout().meadowExhibit && focused &&
       farm::meadow::exhibit::ConfirmRestart(exhibitRestartSeconds_,pressed(VK_F8),app->GetFrameClock()->GetRealDeltaSeconds()) &&
       s.host.ResetFarmSession()) {
        s.farmDocumentSystem.BeginUnsavedSession();
        fps_.active=false; fpsWaitRelease_=true; designStart_=true;
        app->SetFieldMouseLook(false); s.host.ApplyCameraPose(fps_.saved,false);
        return true;
    }
    if(designEdition_ && (!focused || pressed(VK_TAB) || (!meadow && !plot_.flight.active && pressed('V')))) {
        plot_.sow.Clear(); carrotPull_.Cancel(); fpsWaitRelease_=true;
        plot_.flight.lastCanal=-1;
        if(pressed(VK_TAB) && (!meadow || !plot_.flight.active || farm::meadow::CanStand(s.farmGrid,s.farmVisualSystem,{fps_.x,fps_.z}))) {
            plot_.flight.active=!plot_.flight.active;
            plot_.ResetCameraHeight();
            plot_.flight.altitude=0.f;
            fpsFrame_={};
            if(plot_.flight.active) fps_.pitch=1.f;
        } else if(focused && !meadow) plot_.third=!plot_.third;
    }
    const float oldX=fps_.x,oldZ=fps_.z;
#endif
    const bool armed=focused && !fpsWaitRelease_;
    if (!input.PushMouseButton(InputMouseButton::Left) && !input.PushMouseButton(InputMouseButton::Right) &&
        !held(VK_RETURN) && focused && !s.window->ReadLeftDrag().down) fpsWaitRelease_=false;
    // A desktop-coordinate click is not a raw relative mouse count.
    const auto mouse=armed?s.window->SampleFieldLookDelta():POINT{};
    constexpr float keyLook=570.f;
    float margin=.74f,rate=1.f;
#ifdef FARM_TERRACE_WORKSHOP
    if(meadow) margin=farm::meadow::travelMargin;
    if(s.farmVisualSystem.GetLayout().meadowExhibit && held(VK_SHIFT)) rate=farm::meadow::exhibit::fineSpeed;
#endif
    fps_.Step(float(held('D')-held('A')),float(held('W')-held('S')),
        rate*(mouse.x+(held(VK_RIGHT)-held(VK_LEFT))*dt*keyLook),
        rate*(mouse.y+(held(VK_DOWN)-held(VK_UP))*dt*keyLook),dt*rate,s.farmGrid.GetWidth(),s.farmGrid.GetHeight(),margin);
    const auto& visual=s.farmVisualSystem;
#ifdef FARM_TERRACE_WORKSHOP
    if(meadow) {
        if(!plot_.flight.active) {
            if(!farm::meadow::CanStand(s.farmGrid,visual,{fps_.x,oldZ})) fps_.x=oldX;
            if(!farm::meadow::CanStand(s.farmGrid,visual,{fps_.x,fps_.z})) fps_.z=oldZ;
        }
        auto eye=farm::meadow::Position(s.farmGrid,visual,{fps_.x,fps_.z});
        eye.y+=farm::FirstPerson::eyeHeight;
        if(!plot_.flight.active) eye=plot_.Position(s.farmGrid,visual,fps_,eye,{fps_.x-oldX,fps_.z-oldZ},0,false,dt).position;
        UpdateDesignFlight(s,input,eye,armed,dt);
        return true;
    }
#endif
    auto eye=visual.GetTileCenter(s.farmGrid,0);
    const auto& layout=visual.GetLayout();
    const float pitch=layout.tileSize+layout.tileGap;
    eye.x+=fps_.x*pitch; eye.z+=fps_.z*pitch;
    eye.y=layout.center.y;
    const bool onSoil=visual.TryGetSoilHeight(s.farmGrid,eye,eye.y);
#ifdef FARM_TERRACE_WORKSHOP
    if(designEdition_ && !onSoil) {
        const int x=static_cast<int>(std::round(fps_.x)), z=static_cast<int>(std::round(fps_.z));
        if(x>=0 && z>=0 && x<s.farmGrid.GetWidth() && z<s.farmGrid.GetHeight())
            eye.y=visual.GetTileCenter(s.farmGrid,z*s.farmGrid.GetWidth()+x).y;
    }
#else
    (void)onSoil;
#endif
    eye.y+=farm::FirstPerson::eyeHeight;
#ifdef FARM_TERRACE_WORKSHOP
    if(DesignFlying()) {
        UpdateDesignFlight(s,input,eye,armed,dt);
        return true;
    }
    if(designEdition_) {
        const auto camera=plot_.Position(s.farmGrid,visual,fps_,eye,{fps_.x-oldX,fps_.z-oldZ},
            fpsFrame_.swing,s.farmToolSystem.GetCurrentTool()==FarmTool::Hoe,dt);
        s.host.ApplyCameraPose(camera,false);
        fps_.target=farm::design::PlotView::Target(s.farmGrid,visual,camera,eye);
        fpsFrame_.thirdPerson=plot_.third;
    } else
#endif
    {
        s.host.ApplyCameraPose({eye,{fps_.pitch,fps_.yaw,0}},false);
        fps_.target=visual.PickWorkTarget(s.farmGrid,eye,fps_.Direction(),farm::FirstPerson::reach);
    }

    auto& tools=s.farmToolSystem;
    const int wheel=input.GetMouseWheelDelta();
    if(armed && wheel) tools.SetTool(belt[(Slot(belt,tools.GetCurrentTool())+(wheel>0?3:1))%4]);
    for(int i=0;armed && i<4;++i)
        if(pressed('1'+i)) tools.SetTool(belt[i]);
    auto crop=s.farmCropSelectionSystem.GetSelectedCrop();
    if(armed && (input.TriggerMouseButton(InputMouseButton::Right) || pressed('Q'))) {
        if (tools.GetCurrentTool()==FarmTool::Seed) crop=seeds[(Slot(seeds,crop)+1)%3];
        Execute(s,{farmui::Action::Crop,farm::ToCropSlot(crop)});
    }
    const auto tool=tools.GetCurrentTool();
#ifdef FARM_TERRACE_WORKSHOP
    if(designEdition_) {
        plot_.actor.carriesHoe=tool==FarmTool::Hoe;
        plot_.actor.carriesCan=tool==FarmTool::Water;
        plot_.actor.workTarget=(plot_.actor.carriesHoe || plot_.actor.carriesCan)?fps_.target:-1;
    }
#endif
    fpsFrame_.slot=tool==FarmTool::Hoe?0:tool==FarmTool::Water?1:tool==FarmTool::Harvest?5:2+Slot(seeds,crop);
    fpsFrame_.swing=(std::max)(0.f,fpsFrame_.swing-dt/.32f);
    fpsNoticeSeconds_-=dt;
    const auto* tile=s.farmGrid.GetTile(fps_.target);
    fpsFrame_.reached=tile!=nullptr;
    fpsFrame_.valid=false;
    int caption=Beyond;
    const bool ripeCarrot=armed && tool==FarmTool::Harvest && tile && tile->crop==farm::CropType::Carrot && farm::IsHarvestReady(*tile);
    const auto drag=s.window?s.window->ReadLeftDrag():WinApp::LeftDragSample{};
    const bool use=armed && (drag.began || pressed(VK_RETURN));
#ifdef FARM_TERRACE_WORKSHOP
    const bool sowMode=designEdition_ && tool==FarmTool::Seed;
    if(sowMode && armed) {
        std::optional<farm::design::SeedPress> click;
        if(use && tile) click=farm::design::SeedPress{s.farmGrid.GetGeneration(),fps_.target,crop};
        const auto ready=plot_.sow.Step(s.farmGrid.GetGeneration(),dt,click);
        if(ready && s.farmGrid.SetSelectedIndex(ready->tile)) {
            const auto receipt=CommitFieldTool(s,FarmTool::Seed,ready->crop);
            fpsNoticeSeconds_=2.2f;
            fpsNotice_=receipt.Succeeded()?Sown:receipt.status==FarmToolActionStatus::NoSeed?NoSeeds:WrongTool;
            if(receipt.Succeeded()) { plot_.sow.Planted(); fpsFrame_.swing=1.f; }
        }
    } else if(designEdition_) plot_.sow.Clear();
#else
    constexpr bool sowMode=false;
#endif
    const bool picked=carrotPull_.Step(ripeCarrot?fps_.target:-1,s.farmGrid.GetGeneration(),
        {armed && drag.began,drag.down},{armed && pressed(VK_RETURN),held(VK_RETURN)!=0},dt);
    fpsFrame_.gripping=CarrotGripPose().tension>0.f;
    if(tile) {
        const auto action=s.farmToolActionSystem.EvaluateTool(s.farmGrid,fps_.target,tool,crop,&s.farmEconomySystem);
        fpsFrame_.valid=action.Succeeded();
        caption=tile->crop!=farm::CropType::None?(tile->growth>=1.f?Ripe:Growing):
            tile->state==farm::FarmTileState::Tilled?Tilled:Bare;
        if(ripeCarrot) caption=fpsFrame_.gripping?ReleaseHint:GripHint;
        if(!sowMode && (picked || (!ripeCarrot && use))) {
            s.farmGrid.SetSelectedIndex(fps_.target);
            Execute(s,{farmui::Action::ApplyTool});
            if(action.Succeeded()) fpsFrame_.swing=1.f;
            fpsNoticeSeconds_=2.2f;
            if(action.Succeeded()) fpsNotice_=tool==FarmTool::Hoe?Dug:tool==FarmTool::Seed?Sown:tool==FarmTool::Water?Watered:Picked;
            else fpsNotice_=action.status==FarmToolActionStatus::NotReady?Wait:action.status==FarmToolActionStatus::NoSeed?
                NoSeeds:action.status==FarmToolActionStatus::AlreadyWatered?FullWater:WrongTool;
        }
    }
    fpsFrame_.message=fpsNoticeSeconds_>0 && !fpsFrame_.gripping?fpsNotice_:caption;
    return true;
}
