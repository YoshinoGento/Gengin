#include "LandscapeDesignScene.h"
#ifdef FARM_TERRACE_WORKSHOP
#include "base/Framework.h"
#include "base/FrameClock.h"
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
    ready_=true;Update();co_return true;
}
void LandscapeDesignScene::Finalize(){
    if(lighting_){lighting_->SetDirectionalLight(previousLight_);lighting_=nullptr;}
    Framework::GetInstance()->SetFieldMouseLook(false);ready_=false;
}
void LandscapeDesignScene::Update(){
    if(!ready_)return;
    auto* app=Framework::GetInstance();auto* win=app->GetWinApp();
    const float dt=std::clamp(app->GetFrameClock()->GetRealDeltaSeconds(),0.f,.10f);
    app->SetFieldMouseLook(GetForegroundWindow()==win->GetHwnd());
    controls_.Update(world_,*win,*app->GetInput(),dt);
    if(GetForegroundWindow()==win->GetHwnd()){time_+=dt;traffic_.Step(world_,dt);}
    if(win->GetClientHeight())camera_.SetAspectRatio(float(win->GetClientWidth())/win->GetClientHeight());
    camera_.SetTranslate(controls_.eye);camera_.SetRotate({controls_.tilt,controls_.yaw,0});camera_.Update();
    title::Frame day{};day.skyHorizon=farm::land::skyHorizon;day.skyTop=farm::land::skyZenith;
    day.cloudColor={.92f,.92f,.84f,1};day.skyYaw=time_*.001f;
    sky_.Update(day,camera_,false,&farm::land::sunlight);actors_.Update(world_,traffic_,camera_);hud_.Update(world_,controls_);
}
void LandscapeDesignScene::Draw(){
    if(!ready_)return;
    auto* app=Framework::GetInstance();sky_.Draw();terrain_.Draw(world_,camera_,controls_.target,controls_.Footprint(),time_);
    auto* common=app->GetObject3dCommon();common->BeginObjectPass();actors_.Draw();common->EndObjectPass();
    app->GetSpriteCommon()->PreDraw();hud_.Draw();
}
#endif
