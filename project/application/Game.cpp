#include "Game.h"

#include "base/DirectXCommon.h"
#include "base/FrameClock.h"
#include "base/ImGuiManager.h"
#include "base/Logger.h"
#include "base/SrvManager.h"
#ifdef USE_IMGUI
#include "editor/EditorShell.h"
#endif
#include "effect/PostEffectSystem.h"
#include "2d/Sprite.h"
#include "scene/SceneFactory.h"
#include "scene/SceneManager.h"

#include <cassert>

Game::Game() = default;
Game::~Game() = default;

void Game::Initialize() {
	Framework::Initialize();

	postEffectSystem_ = std::make_unique<PostEffectSystem>();
	if (!postEffectSystem_->Initialize(GetDxCommon(), GetSrvManager())) {
		Logger::Log("Game::Initialize failed to initialize PostEffectSystem.");
		assert(false && "PostEffectSystem initialization failed");
	}
#ifdef USE_IMGUI
	editorShell_ = std::make_unique<EditorShell>();
	editorShell_->Initialize();
#endif

	sceneFactory_ = std::make_unique<SceneFactory>();
	sceneManager_ = std::make_unique<SceneManager>(*sceneFactory_);
	sceneManager_->InitializeTransitions(GetDxCommon(),GetSrvManager(),GetAudio());
	sceneManager_->ChangeScene("TITLE");
}

void Game::Finalize() {
#ifdef USE_IMGUI
	if (editorShell_) {
		editorShell_->Finalize();
		editorShell_.reset();
	}
#endif

	sceneManager_.reset();
	sceneFactory_.reset();
	if (postEffectSystem_) {
		postEffectSystem_->Finalize();
		postEffectSystem_.reset();
	}
	Framework::Finalize();
}

void Game::Update() {
	Framework::Update();
	sceneManager_->BeginFrame();


	postEffectSystem_->Update(GetFrameClock()->GetFrameDeltaSeconds());

	ImGuiManager::GetInstance()->Begin();
	bool pauseScene=false;
#ifdef USE_IMGUI
	pauseScene=editorShell_ && editorShell_->RuleLabOpen();
	if (editorShell_) {
		editorShell_->Draw(
			sceneManager_->GetCurrentScene(),
			GetInput(),
			GetSrvManager(),
			postEffectSystem_.get());
		pauseScene=pauseScene || editorShell_->RuleLabOpen();
		if(pauseScene)SetFieldMouseLook(false);
	}
#endif

	// Publish this frame's viewport and its input owner before consuming gameplay input.
	if(!pauseScene)sceneManager_->PrepareFixedUpdate();
	while (GetFrameClock()->ConsumeFixedStep()) {
		if(!pauseScene)sceneManager_->FixedUpdate(GetFrameClock()->GetFixedDeltaSeconds());
	}
	if(!pauseScene)sceneManager_->Update();
	ImGuiManager::GetInstance()->End();
}

#if defined(FARM_TEST_FRAME_TIMING)
void EndFarmTestFrame(ID3D12GraphicsCommandList* list);
#endif
void Game::Draw() {
	GetDxCommon()->PreDraw();
	GetSrvManager()->PreDraw();

	// The scene is rendered into the offscreen RenderTexture first.
	sceneManager_->Draw();

	const BaseScene* currentScene = sceneManager_->GetCurrentScene();
	const SceneClipPlanes clips = currentScene ? currentScene->GetPostEffectClipPlanes() : SceneClipPlanes{};
	postEffectSystem_->Execute(clips.nearClip, clips.farClip);


	// ImGui is composited on the swapchain after the gamma-corrected game image.
	ImGuiManager::GetInstance()->Draw();
	GetDxCommon()->RestoreRenderTextureToRenderTarget();
#if defined(FARM_TEST_FRAME_TIMING)
	EndFarmTestFrame(GetDxCommon()->GetCommandList());
#endif
	GetDxCommon()->PostDraw();
}
