#include "TitleScene.h"
#include "base/Framework.h"
#include "base/FrameClock.h"
#include "base/Logger.h"
#include "io/Input.h"
#include "SceneManager.h"
#include "title/TitlePresentationLayout.h"

void TitleScene::Initialize() {
    (void)InitializeIncrementally().Complete();
}

InitializationTask TitleScene::InitializeIncrementally() {
    auto* framework = Framework::GetInstance();
    const bool pondLayoutReady = pond_.Initialize();
    const bool worldReady = presentation_.Initialize() && co_await renderer_.InitializeIncrementally(framework->GetObject3dCommon(),
        framework->GetModelManager(),framework->GetTextureManager(),presentation_.GetFarm(),
        pondLayoutReady ? &pond_.GetLayout() : nullptr);
    ready_ = view_.Initialize(framework->GetSpriteCommon());
    co_await std::suspend_always{};
    settings_.Initialize();
    guide_={};
    pondReady_ = pondLayoutReady && worldReady &&
        pondRenderer_.Initialize(framework->GetDxCommon(),framework->GetSrvManager(),framework->GetTextureManager());
    if (!pondReady_)
        Logger::Warning("Title pond unavailable; start remains accessible with the original ripple.");
    co_await std::suspend_always{};
    if (!settingsView_.Initialize(framework->GetSpriteCommon())) Logger::Warning("Title settings view unavailable; keyboard controls remain active.");
    co_await std::suspend_always{};
    if (!audio_.Initialize(framework->GetAudio())) Logger::Warning("Title audio unavailable; continuing without sound.");
    co_await std::suspend_always{};
    if (!worldReady || !ready_) Logger::Log("TitleScene initialization failed: required title resources unavailable.\n");
    if (GetSceneManager() && GetSceneManager()->IsTransitionCoverPresented()) presentation_.CompleteEntryFade();
    renderer_.Update(presentation_.GetFrame());
    pond_.Update(0,presentation_.GetFrame());
    co_return worldReady && ready_;
}

void TitleScene::Finalize() {
    settings_.Save(); audio_.Finalize(); pondRenderer_.Finalize(); renderer_.Finalize();
    ready_ = pondReady_ = false;
}

void TitleScene::RequestStart() noexcept {
    if (guide_.Open() || settings_.GetFrame().open || presentation_.IsLeaving()) return;
    if (!pondReady_ || pond_.RequestStart()) presentation_.RequestStart();
}

void TitleScene::Update() {
    auto* framework = Framework::GetInstance();
    const auto* input = framework->GetInput();
    const auto* window = framework->GetWinApp();
    const auto* clock = framework->GetFrameClock();
    if (input && window && !presentation_.IsLeaving()) {
        auto command = settingsView_.ReadInput(*input,*window);
#ifdef USE_IMGUI
        command.pointer = viewportInput_.pointer;
        command.pointerValid = viewportInput_.pointerValid;
        command.pressed = viewportInput_.pressed;
        command.held = viewportInput_.held;
        if (!viewportFocused_) command = {};
        viewportInput_ = {};
#endif
        const bool consumed=guide_.Consume(command,settingsView_.HasGuide() && !settings_.GetFrame().open);
        if (!consumed && settings_.RequestsLandscape(command)) {
            if (!pondReady_ || pond_.RequestStart()) {
                startLandscape_ = true;
                presentation_.RequestStart();
            }
        } else if (!consumed && settings_.Update(command)) {
            if (!pondReady_ || pond_.RequestStart(settings_.GetWaterClick())) presentation_.RequestStart();
        }
    }
    presentation_.Update(clock ? clock->GetRealDeltaSeconds() : 0);
    const auto frame = presentation_.GetFrame();
    pond_.Update(clock ? clock->GetRealDeltaSeconds() : 0,frame);
    renderer_.Update(frame);
    audio_.Update(settings_.Apply(frame.audio));
    // A failed visual asset must not strand the player; start still reaches the game.
    if (presentation_.ConsumeStart() && GetSceneManager()) {
        const auto& path = pond_.GetStartPath();
        GetSceneManager()->ChangeSceneWithRipple(startLandscape_?"LANDSCAPE":"GAMEPLAY",path.impact,path);
    }
}

void TitleScene::Draw() {
    renderer_.Draw();
    const auto frame = presentation_.GetFrame();
    if (ready_) view_.DrawLogo(frame);
    if (pondReady_) pondRenderer_.Draw(pond_.GetFrame(),renderer_.GetReflectionSrv(),frame.uiAlpha);
    if (ready_) view_.DrawPrompt(frame);
    if (!presentation_.IsLeaving()) {
        if (!guide_.Open()) settingsView_.Draw(settings_.GetFrame());
        if (!settings_.GetFrame().open) settingsView_.DrawGuide(guide_.Open());
    }
}
