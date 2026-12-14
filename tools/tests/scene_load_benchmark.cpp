#include "Game.h"
#include "scene/SceneManager.h"
#include "scene/LandscapeDesignScene.h"
#include "scene/GamePlayScene.h"
#include "scene/TitleScene.h"
#include "base/Logger.h"
#include "base/DirectXCommon.h"
#include "base/LoadTiming.h"
#include <Windows.h>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string_view>
#include "landscape_bank_capture.h"
#include "gameplay/GamePlaySessionSystem.h"
#include "farm/system/FarmScenerySystem.h"

static bool CaptureFarmSurroundings(Game& game,bool linked,bool firstPerson=true){
    using namespace farm::land;
    if(!std::filesystem::current_path().filename().string().starts_with("farm_scenery_qa"))return false;
    FarmScenerySystem link;
    if(link.Remembered() || std::filesystem::exists(link.Library().Path(1)))return false;
    std::filesystem::create_directories("Settings/runtime");
    if(firstPerson)std::ofstream("Settings/runtime/first_person.flag").close();
    if(linked){
        auto w=std::make_unique<World>();
        Board board=w->Cells();
        for(int i=0;i<count;++i){
            if(Z(i)<1 && std::abs(X(i))<10)board[i]={30,Cover::Grass,3};
            if(std::abs(X(i))<4 && Z(i)>4 && Z(i)<12)board[i]={-10,Cover::Spring,0,1};
        }
        if(!w->Replace(board,maxLevel) || !Save(*w,link.Library().Path(1),false,"QA") ||
           !link.Apply(1,{0,8,4,3}))return false;
    }
    auto owner=std::make_unique<GamePlayScene>();
    auto session=std::make_unique<GamePlaySessionSystem>(*owner,game.GetSceneManager());
    if(!session->InitializeIncrementally().Complete() || !session->IsFarmGameMode() ||
        (session->FarmScenery()!=nullptr)!=linked)return false;
    const bool ok=ReadTestFrame(game,linked?"linked.ppm":"original.ppm",[&]{session->Draw();});
    session->Finalize();return ok;
}

// Separate entry point: executes production initialization/draw without injecting OS input.
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR args, int) {
    using Clock = std::chrono::steady_clock;
    if (!std::filesystem::is_regular_file("scene_load_profile.enabled") ||
        std::filesystem::current_path().generic_string().find("generated/codex_checks/") == std::string::npos) return 2;
    std::ofstream result("scene_load_benchmark_result.txt");
    if (!result) return 2;
    Game game;
    const bool design=std::string_view(args)=="--landscape";
    constexpr std::array designRoute{"LANDSCAPE","MAIN_MENU","GAMEPLAY","TITLE"};
    loading::enabled = true;
    bool initialized = false;
    try {
        game.Initialize();
        initialized = true;
        if(std::string_view(args).starts_with("--farm-scenery-") || std::string_view(args)=="--normal-farm-frame"){
            const bool ok=CaptureFarmSurroundings(game,std::string_view(args)=="--farm-scenery-linked",
                                                  std::string_view(args)!="--normal-farm-frame");
            initialized=false;game.Finalize();result<<(ok?"PASS":"FAILED")<<'\n';return ok?0:1;
        }
        const bool roads=std::string_view(args)=="--road-capture";
        if(roads || std::string_view(args)=="--bank-capture"){
            const bool ok=CaptureLandscapeTerrain(game,roads?"road-widths.ppm":"stepped-channel.ppm",roads);
            initialized=false;game.Finalize();result<<(ok?"PASS":"FAILED")<<'\n';return ok?0:1;
        }
        auto* scenes = game.GetSceneManager();
        const auto started = Clock::now();
        unsigned requested = 0, completed = 0, settledFrames = 0;
        bool sawLoading = false;
        while (!game.IsEndRequest() && completed < 4) {
            if (Clock::now()-started > std::chrono::seconds(120)) throw std::runtime_error("benchmark timeout");
            game.Update();
            game.Draw();
            if (requested > completed) {
                sawLoading |= scenes->GetCurrentScene() == nullptr;
                if (sawLoading && scenes->GetCurrentScene()) {
                    if(design){
                        auto* scene=scenes->GetCurrentScene();
                        const bool matched=completed==0?dynamic_cast<LandscapeDesignScene*>(scene)!=nullptr:
                            completed==2?dynamic_cast<GamePlayScene*>(scene)!=nullptr:dynamic_cast<TitleScene*>(scene)!=nullptr;
                        if(!matched)throw std::runtime_error("unexpected normal edition scene");
                        result<<"arrived="<<designRoute[completed]<<'\n';
                    }
                    ++completed;
                    settledFrames = 0;
                    result << "completed=" << completed << '\n';
                    const auto& shaders = game.GetDxCommon()->GetShaderCompileStats();
                    result << "shaders: requests=" << shaders.requests << ", compiles=" << shaders.compiles
                        << ", hits=" << shaders.hits << ", bytes=" << shaders.retainedBytes
                        << ", compileMs=" << shaders.compileMs << '\n';
                    result.flush();
                    for (std::size_t i = 0; i < loading::counters.size(); ++i) {
                        const auto& c = loading::counters[i];
                        result << "asset: " << loading::kStageNames[i] << ", calls=" << c.calls
                            << ", ms=" << c.totalMs << ", maxMs=" << c.maximumMs << '\n';
                    }
                    result.flush();
                }
            } else if (++settledFrames > 45) {
                loading::Reset();
                if(design && !requested && !dynamic_cast<TitleScene*>(scenes->GetCurrentScene()))
                    throw std::runtime_error("normal edition did not start at title");
                if (scenes->ChangeSceneWithRipple(design?designRoute[requested]:(requested%2 == 0 ? "GAMEPLAY" : "TITLE"), {.64f,.82f})) {
                    ++requested;
                    sawLoading = false;
                }
            }
        }
        // Finish the final reveal and its GPU submission before normal teardown.
        for (int i=0;i<60 && !game.IsEndRequest();++i) { game.Update(); game.Draw(); }
        initialized = false;
        game.Finalize();
        result << (completed == 4 ? "PASS" : "INTERRUPTED") << '\n';
        return completed == 4 ? 0 : 3;
    } catch (const std::exception& error) {
        result << "FAILED: " << error.what() << '\n';
        if (initialized) {
            try { game.Finalize(); }
            catch (...) { result << "FAILED: cleanup\n"; }
        }
        return 1;
    }
}
