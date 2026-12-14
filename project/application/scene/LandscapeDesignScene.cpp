#include "LandscapeDesignScene.h"
#include "scene/SceneManager.h"
#include "base/Framework.h"
#include "base/FrameClock.h"
#include "base/GameCanvas.h"
#include "farm/ui/LandscapeRecords.h"
#include "farm/rules/GardenRule.h"
void LandscapeDesignScene::Initialize(){(void)InitializeIncrementally().Complete();}
InitializationTask LandscapeDesignScene::InitializeIncrementally(){
    auto* app=Framework::GetInstance();auto* tex=TextureManager::GetInstance();
    if(!terrain_.Initialize(app->GetDxCommon(),tex,app->GetModelManager()))co_return false;
    co_await std::suspend_always{};
    if(!sky_.Initialize(app->GetDxCommon(),tex) || !actors_.Initialize(app->GetObject3dCommon(),app->GetModelManager(),tex))co_return false;
    co_await std::suspend_always{};
    if(!hud_.Initialize(app->GetSpriteCommon(),tex))co_return false;
    lighting_=app->GetObject3dCommon()->GetLightingSystem();
    if(!lighting_)co_return false;
    previousLight_=lighting_->GetDirectionalLight();
    lighting_->SetDirectionalLight({{1,.97f,.87f,1},farm::land::sunlight*(-1.f),1.f});
    camera_.SetFovY(.98f);
    for(int i=0;i<280;++i)traffic_.Step(world_,.1f);
    ready_=true;UpdateView();co_return true;
}
void LandscapeDesignScene::Finalize(){
    if(lighting_){lighting_->SetDirectionalLight(previousLight_);lighting_=nullptr;}
    Framework::GetInstance()->SetFieldMouseLook(false);ready_=false;
}
void LandscapeDesignScene::Update(){
    if(!ready_)return;
    auto* app=Framework::GetInstance();auto* win=app->GetWinApp();
    const float dt=std::clamp(app->GetFrameClock()->GetRealDeltaSeconds(),0.f,.10f);
    controls_.Update(world_,*win,*app->GetInput(),dt,viewport_?&*viewport_:nullptr);
    const auto record=controls_.TakeRecordRequest();
    if(record!=farm::land::RecordRequest::None){
        app->SetFieldMouseLook(false);
        farmui::ShowLandscapeRecord(win->GetHwnd(),record,controls_,world_);
        UpdateView();return;
    }
    if(controls_.TakeTitleRequest() && GetSceneManager() &&
       GetSceneManager()->ChangeSceneWithRipple("MAIN_MENU")){
        app->SetFieldMouseLook(false);return;
    }
    app->SetFieldMouseLook(controls_.UsesMouseLook() && (!viewport_ || viewport_->focused) && GetForegroundWindow()==win->GetHwnd());
    if(GetForegroundWindow()==win->GetHwnd()){time_+=dt;traffic_.Step(world_,dt);}
    UpdateView();
}
void LandscapeDesignScene::UpdateView(){
    camera_.SetAspectRatio(float(graphics::canvas::width)/graphics::canvas::height);
    camera_.SetTranslate(controls_.eye);camera_.SetRotate({controls_.tilt,controls_.yaw,0});camera_.Update();
    title::Frame day{};day.skyHorizon=farm::land::skyHorizon;day.skyTop=farm::land::skyZenith;
    day.cloudColor={.92f,.92f,.84f,1};day.skyYaw=time_*.001f;
    sky_.Update(day,camera_,false,&farm::land::sunlight);actors_.Update(world_,traffic_,camera_);hud_.Update(world_,controls_);
}
void LandscapeDesignScene::Draw(){
    if(!ready_)return;
    auto* app=Framework::GetInstance();sky_.Draw();
    farm::land::LandscapeLight light;
    if(farm::land::Inside(controls_.target)){
        const auto s=farm::rules::Inspect(world_.Cells()[controls_.target],controls_.target);
        light.markTarget=farm::rules::Mark(s.design,s.game);
    }
    terrain_.Draw(world_,camera_,controls_.target,controls_.Footprint(),time_,farm::land::SquareBrush(controls_.brush),light);
    auto* common=app->GetObject3dCommon();common->BeginObjectPass();actors_.Draw();common->EndObjectPass();
    app->GetSpriteCommon()->PreDraw();hud_.Draw();
}
