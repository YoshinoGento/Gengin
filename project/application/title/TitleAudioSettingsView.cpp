#include "title/TitleAudioSettingsView.h"
#include "ui/FieldSurfaceTexture.h"
#include "title/TitlePresentationLayout.h"
#include "title/TitleGuide.h"
#include "2d/TextureManager.h"
#include "io/Input.h"
#include "base/WinApp.h"
namespace title {
bool TitleAudioSettingsView::Initialize(SpriteCommon* common) {
    common_ = nullptr;
    if (!common) return false;
    const auto skin=fieldsign::LoadForScene();
    if (!skin.IsValid()) return false;
    for (auto& sprite : shapes_) if (!sprite.Initialize(common,skin.Index())) return false;
    for (auto& sprite : labels_) if (!sprite.Initialize(common,"Resources/title/audio_settings.png")) return false;
    for (auto& sprite : digits_) if (!sprite.Initialize(common,"Resources/title/audio_settings.png")) return false;
    auto* textures=TextureManager::GetInstance();
    if (textures) {
        const auto guide=textures->LoadTexture2D("Resources/title/before_play.png");
        guideReady_=guide.IsValid() && guide!=textures->GetFallback2D() && guideSprite_.Initialize(common,guide.Index());
    }
    common_ = common;
    return true;
}
AudioSettingsInput TitleAudioSettingsView::ReadInput(const Input& input, const WinApp& window) const {
    AudioSettingsInput result;
    result.toggle = input.TriggerKey(InputKey::Escape) || input.TriggerGamepadButton(InputGamepadButton::Start);
    result.back = input.TriggerGamepadButton(InputGamepadButton::B);
    result.landscape = input.TriggerKey(InputKey::G);
    result.confirm = input.TriggerKey(InputKey::Enter) || input.TriggerKey(InputKey::Space) || input.TriggerGamepadButton(InputGamepadButton::A);
    result.up = input.TriggerKey(InputKey::ArrowUp) || input.TriggerGamepadButton(InputGamepadButton::DPadUp);
    result.down = input.TriggerKey(InputKey::ArrowDown) || input.TriggerKey(InputKey::Tab) || input.TriggerGamepadButton(InputGamepadButton::DPadDown);
    result.left = input.TriggerKey(InputKey::ArrowLeft) || input.TriggerGamepadButton(InputGamepadButton::DPadLeft);
    result.right = input.TriggerKey(InputKey::ArrowRight) || input.TriggerGamepadButton(InputGamepadButton::DPadRight);
#ifndef USE_IMGUI
    const auto width = window.GetClientWidth(), height = window.GetClientHeight();
    if (width && height) {
        const auto mouse = input.GetMousePosition();
        result.pointer = {mouse.x*kWidth/static_cast<float>(width),mouse.y*kHeight/static_cast<float>(height)};
        result.pointerValid = true;
        result.pressed = input.TriggerMouseButton(InputMouseButton::Left);
        result.held = input.PushMouseButton(InputMouseButton::Left);
    }
#else
    (void)window;
#endif
    return result;
}
void TitleAudioSettingsView::Box(std::size_t index, Vector2 position, Vector2 size, const Vector4& color, const fieldsign::Region& uv) {
    auto& sprite = shapes_[index];
    sprite.SetTextureRect({uv.x,uv.y},{uv.w,uv.h},fieldsign::Border(uv));
    sprite.SetPosition(position); sprite.SetSize(size); sprite.SetColor(color); sprite.Update(); sprite.Draw();
}
void TitleAudioSettingsView::Label(std::size_t index, int row, Vector2 position, float width) {
    auto& sprite = labels_[index];
    sprite.SetTextureRect({0,row*40.0f},{width,40}); sprite.SetSize({width,40});
    sprite.SetPosition(position); sprite.Update(); sprite.Draw();
}
void TitleAudioSettingsView::Percent(std::size_t index, int value, Vector2 position) {
    const std::array<int,4> glyphs{value/100,(value/10)%10,value%10,10};
    for (std::size_t i=0; i<glyphs.size(); ++i) {
        if ((i==0 && value<100) || (i==1 && value<10)) continue;
        auto& sprite = digits_[index+i];
        sprite.SetTextureRect({glyphs[i]*24.0f,280},{24,32}); sprite.SetSize({24,32});
        sprite.SetPosition({position.x+i*24.0f,position.y}); sprite.Update(); sprite.Draw();
    }
}
void TitleAudioSettingsView::Draw(const AudioSettingsFrame& frame) {
    if (!common_) return;
    common_->PreDraw();
    constexpr Vector4 control{.15f,.23f,.19f,1}, accent=fieldsign::kWater;
    const auto buttonLabel=[this](std::size_t index,int row,const AudioSettingsRect& box,float width) {
        Label(index,row,{box.position.x+(box.size.x-width)*.5f,box.position.y+(box.size.y-40.f)*.5f},width);
    };
    Box(0,kAudioSettingsButton.position,kAudioSettingsButton.size,fieldsign::kWhite,fieldsign::kSignNormal);
    buttonLabel(0,4,kAudioSettingsButton,140);
    if (!frame.open) {
        Box(1,kLandscapeButton.position,kLandscapeButton.size,fieldsign::kWhite,fieldsign::kSignNormal);
        buttonLabel(1,9,kLandscapeButton,200);
        return;
    }
    Box(1,{0,0},{kWidth,kHeight},{0,0,0,.55f});
    Box(2,kAudioSettingsPanel.position,kAudioSettingsPanel.size,fieldsign::kWhite,fieldsign::kBoard); Label(1,0,{356,230},280);
    constexpr std::array<int,kAudioChannelCount> labelRows{1,2,8};
    for (std::size_t i=0; i<kAudioChannelCount; ++i) {
        const float y = kAudioSliderY[i], width = kAudioSliderWidth*frame.volume[i]*.01f;
        Label(2+i,labelRows[i],{356,y-20},176);
        Box(3+i*3,{kAudioSliderX,y-4},{kAudioSliderWidth,8},control);
        if (width>0) Box(4+i*3,{kAudioSliderX,y-4},{width,8},accent);
        Box(5+i*3,{kAudioSliderX+width-8,y-16},{16,32},frame.selected==static_cast<int>(i) ? Vector4{1,.9f,.48f,1}:accent);
        Percent(i*4,frame.volume[i],{800,y+26});
    }
    constexpr auto buttons = 3+kAudioChannelCount*3, labels = 2+kAudioChannelCount;
    Box(buttons,kAudioSettingsReset.position,kAudioSettingsReset.size,fieldsign::kWhite,
        fieldsign::Button(kAudioSettingsReset.size.x,kAudioSettingsReset.size.y,false,frame.selected==static_cast<int>(kAudioChannelCount)));
    buttonLabel(labels,6,kAudioSettingsReset,140);
    Box(buttons+1,kAudioSettingsBack.position,kAudioSettingsBack.size,fieldsign::kWhite,
        fieldsign::Button(kAudioSettingsBack.size.x,kAudioSettingsBack.size.y,false,frame.selected==static_cast<int>(kAudioChannelCount)+1));
    buttonLabel(labels+1,3,kAudioSettingsBack,92);
    if (frame.saveFailed) Label(labels+2,5,{660,230},280);
}
void TitleAudioSettingsView::DrawGuide(bool open) {
    if (!HasGuide()) return;
    common_->PreDraw();
    if (open) Box(0,{0,0},{kWidth,kHeight},{0,0,0,.60f});
    const auto& rect=open?kGuidePanel:kGuideButton;
    guideSprite_.SetTextureRect({0,open?0.f:kGuidePanel.size.y},rect.size);
    guideSprite_.SetSize(rect.size); guideSprite_.SetPosition(rect.position);
    guideSprite_.Update(); guideSprite_.Draw();
}
}
