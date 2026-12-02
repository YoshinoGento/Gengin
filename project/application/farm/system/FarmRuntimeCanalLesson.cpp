#include "farm/system/FarmRuntimeController.h"
#include "farm/system/FarmRuntimeContext.h"
#include "farm/system/FarmDateSystem.h"
#include "farm/system/FarmInputSystem.h"
#include "farm/system/FarmProgressionSystem.h"
#include "farm/system/FarmCropSelectionSystem.h"
#include "farm/render/FarmSeedShopRenderer.h"
#include "editor/GamePlayEditorBridge.h"
#include "farm/system/FarmDocumentSystem.h"
#include "farm/system/FarmVisualSystem.h"
#include "base/Framework.h"
#include "base/FrameClock.h"
#include "io/Input.h"
#include <cmath>

void FarmRuntimeController::ObserveFieldInput(const farm::FarmGrid& grid,const farm::FarmIrrigationSystem& water,FarmTool tool,const FarmInputResult& input) {
    if (input.selectionChanged) sowing_.ChooseTile(grid.GetSelectedIndex());
    if (input.toolChanged) sowing_.ChooseTool(tool);
    sowing_.Sown(input.toolAction,grid);
    if (input.toolAction.Succeeded() && input.toolAction.tool==FarmTool::Seed) canalLearning_.Watch(grid,water,input.toolAction.tileIndex);
}

void FarmRuntimeController::RefreshHomeHint(const FarmRuntimeContext& s) {
    sowing_.ForgetChoices();
    s.farmIrrigationSystem.Rebuild(s.farmGrid);
    homeHint_=farm::home::Inspect(s.farmGrid,s.farmIrrigationSystem);
    waterRouteHintSeconds_=0.f;
    using Step=farm::home::Step;
    if ((homeHint_.step==Step::Source || homeHint_.step==Step::Canal || homeHint_.step==Step::Bank) &&
        lessonDevice_!=farmui::GuideDevice::Pad && canalLearning_.Learned(s.farmGrid)) homeHint_={};
    if ((homeHint_.step==Step::Till || homeHint_.step==Step::Ready) && lessonDevice_!=farmui::GuideDevice::Pad &&
        sowing_.Independent(s.farmCropSelectionSystem.GetSelectedCrop())) homeHint_={};
    if (HasBlockingHomeHint()) s.farmGrid.SetSelectedIndex(homeHint_.tile);
}

void FarmRuntimeController::GuideSeedForBed(const FarmRuntimeContext& s,int tile,std::uint64_t generation) {
    homeHint_=farm::home::SeedForBed(s.farmGrid,tile,generation,s.farmToolActionSystem,s.farmEconomySystem,
        s.farmCropSelectionSystem.GetSelectedCrop());
    if (homeHint_.step==farm::home::Step::BuySeed && !s.farmSeedShopRenderer.IsReady()) homeHint_={};
    if (homeHint_.step==farm::home::Step::Sow && !shop_.IsOpen() && lessonDevice_!=farmui::GuideDevice::Pad) {
        // Back in the ordinary field: no target teleport, automatic bag, or modal click capture.
        homeHint_={}; return;
    }
    if (homeHint_.tile>=0) s.farmGrid.SetSelectedIndex(homeHint_.tile);
    if (homeHint_.step==farm::home::Step::Sow && !shop_.IsOpen()) {
        s.farmCropSelectionSystem.SetSelectedCrop(homeHint_.crop);
        s.farmToolSystem.SetTool(FarmTool::Seed);
    }
}

bool FarmRuntimeController::UpdateHomeHint(const FarmRuntimeContext& s,const Input& input,bool click) {
    using A=farmui::Action;
    using S=farm::home::Step;
    using C=editor::GamePlayEditorCommandType;
    if (flow_.GetPhase()!=FarmPlayFlow::Phase::Playing || open_ || HasBlockingContestNotice() ||
        s.farmDocumentSystem.HasError() || s.farmProgressionSystem.IsCleared() ||
        s.host.IsTimelineScrubbing() || s.farmIrrigationPreviewSystem.IsActive()) {
        homeHint_={}; BuildView(s); return false;
    }
    if (shop_.IsOpen()) return false; // The register owns review, cancellation and payment.
    fieldInputConsumed_=wheelCaptured_=true;
    const auto action=click ? view_.Hit(pointer_).action : A::None;
    bool apply=action==A::HomeApply || input.TriggerKey(InputKey::Enter) || input.TriggerGamepadButton(InputGamepadButton::A);
    if (action==A::HomeLeave || input.TriggerKey(InputKey::Escape) || input.TriggerGamepadButton(InputGamepadButton::B)) {
        homeHint_={};
    } else {
        if (!apply && homeHint_.step!=S::BuySeed && click && !view_.Covers(pointer_) && s.host.IsViewportHovered()) {
            Vector3 origin{},direction{}; int hit=-1;
            apply=s.host.TryBuildViewportRay(origin,direction) && s.farmVisualSystem.TryPickTile(s.farmGrid,origin,direction,hit) && hit==homeHint_.tile;
        }
        if (!apply) return true;
        const auto shown=homeHint_;
        if (shown.step==S::BuySeed || shown.step==S::Sow) {
            GuideSeedForBed(s,shown.tile,shown.generation);
            if (shown==homeHint_) {
                if (shown.step==S::BuySeed) {
                    pointerTriggered_=click;
                    Execute(s,{A::OpenSeedShop});
                } else {
                    editor::GamePlayEditorCommand cmd{};
                    cmd.type=C::ApplyFarmTool; cmd.farmTool=FarmTool::Seed;
                    cmd.farmTileIndex=shown.tile; cmd.farmGeneration=shown.generation;
                    if (s.gamePlayEditorBridge.Execute(cmd)) {
                        sowing_.GuidedSow(s.farmGrid,shown.tile,shown.crop);
                        homeHint_={};
                    }
                }
            }
            frameCaptured_=true; BuildView(s); return true;
        }
        RefreshHomeHint(s);
        if (homeHint_==shown) {
            const auto run=[&](C type) {
                editor::GamePlayEditorCommand cmd{};
                cmd.type=type; cmd.farmTileIndex=shown.tile; cmd.farmGeneration=s.farmGrid.GetGeneration(); cmd.farmTool=FarmTool::Hoe;
                return s.gamePlayEditorBridge.Execute(cmd);
            };
            homeHint_={};
            if (shown.step==S::Till || shown.step==S::Ready) {
                if (shown.step==S::Ready || run(C::ApplyFarmTool))
                    GuideSeedForBed(s,shown.tile,s.farmGrid.GetGeneration());
            } else if (run(shown.step==S::Source ? C::BeginFarmWaterSourcePreview : C::BeginFarmCanalPreview)) {
                if (run(C::ConfirmFarmIrrigationPreview)) RefreshHomeHint(s);
                else s.farmIrrigationPreviewSystem.Cancel();
            }
        }
    }
    frameCaptured_=true; BuildView(s); return true;
}

bool FarmRuntimeController::UpdateLiveGap(const FarmRuntimeContext& s, const Input& input, bool click) {
    if (flow_.GetPhase()!=FarmPlayFlow::Phase::Briefing) { entryGap_.reset(); return false; }
    if (open_ || lesson_ || !s.farmProgressionSystem.IsFreeFarming() || s.farmDateSystem.GetDay()!=1 ||
        s.host.IsTimelineScrubbing() || s.farmIrrigationPreviewSystem.IsActive() || s.farmDocumentSystem.HasError()) return false;
    if (!entryGap_ || *entryGap_<0) return false;
    BuildView(s);
    using A=farmui::Action;
    A action=click ? view_.Hit(pointer_).action : A::None;
    if (input.TriggerKey(InputKey::Escape) || input.TriggerGamepadButton(InputGamepadButton::B)) action=A::GapSkip;
    else if (input.TriggerKey(InputKey::Enter) || input.TriggerKey(InputKey::Space) ||
        input.TriggerGamepadButton(InputGamepadButton::A)) action=A::GapDig;
    else if (click && !view_.Covers(pointer_) && s.host.IsViewportHovered()) {
        Vector3 origin{},direction{}; int hit=-1;
        if (s.host.TryBuildViewportRay(origin,direction) && s.farmVisualSystem.TryPickTile(s.farmGrid,origin,direction,hit)) {
            if (hit==*entryGap_) action=A::GapDig;
            else gapMissed_=true;
        }
    }
    if (action==A::GapDig || action==A::GapSkip) Execute(s,{action});
    BuildView(s); frameCaptured_=true;
    return true;
}

bool FarmRuntimeController::OffersCanalLesson(const FarmRuntimeContext& s) const {
    return flow_.GetPhase() == FarmPlayFlow::Phase::Briefing && !s.farmDocumentSystem.HasError() &&
        s.farmGrid.GetWidth() == farm::FarmCanalLessonSystem::kWidth &&
        s.farmGrid.GetHeight() == farm::FarmCanalLessonSystem::kHeight;
}

void FarmRuntimeController::ObserveLessonDevice(const Input& input,bool insideViewport) {
    using D=farmui::GuideDevice;
    using P=InputGamepadButton;
    using K=InputKey;
    for (const auto button : {P::DPadUp,P::DPadDown,P::DPadLeft,P::DPadRight,P::LeftShoulder,P::RightShoulder,P::A,P::B})
        if (input.TriggerGamepadButton(button)) { lessonDevice_=D::Pad; return; }
    for (const auto key : {K::ArrowUp,K::ArrowDown,K::ArrowLeft,K::ArrowRight,K::Q,K::E,K::G,K::Enter,K::Escape,K::Space})
        if (input.TriggerKey(key)) { lessonDevice_=D::Keys; return; }
    const auto motion=input.GetMouseDelta();
    constexpr float deliberateMotion=3.0f;
    if (insideViewport && (input.GetMouseWheelDelta()!=0 || input.TriggerMouseButton(InputMouseButton::Left) ||
        input.TriggerMouseButton(InputMouseButton::Right) || std::abs(motion.x)>=deliberateMotion || std::abs(motion.y)>=deliberateMotion))
        lessonDevice_=D::Mouse;
}

bool FarmRuntimeController::UpdateCanalLesson(const FarmRuntimeContext& s, const Input& input, bool insideViewport,
    bool click, farmui::Action hit, farm::FieldToolWheel previousWheel) {
    using A = farmui::Action;
    using Response = farm::FarmCanalLessonSystem::Response;
    const auto* framework = Framework::GetInstance();
    const auto* clock = framework ? framework->GetFrameClock() : nullptr;
    lesson_->Tick(clock ? clock->GetRealDeltaSeconds() : 0);
    const auto pressed = [&](InputKey key, InputGamepadButton pad) {
        return input.TriggerKey(key) || input.TriggerGamepadButton(pad);
    };
    const auto step = farm::ReadFieldStep(input, true);
    if (step.x || step.y) lesson_->Move(step.x, step.y);
    A action = click ? hit : A::None;
    using Lesson = farm::FarmCanalLessonSystem;
    const auto frame=lesson_->Read();
    wheelCaptured_=insideViewport && input.GetMouseWheelDelta()!=0;
    if (frame.work!=Lesson::FieldStep::None) {
        if (action==A::LessonExit || pressed(InputKey::Escape,InputGamepadButton::B) ||
            (frame.work==Lesson::FieldStep::Done && pressed(InputKey::Enter,InputGamepadButton::A))) {
            lesson_.reset();
            if (frame.work==Lesson::FieldStep::Done && !s.farmDocumentSystem.HasError() &&
                !s.farmProgressionSystem.IsCleared() && FrameFarm(s)) {
                flow_.Continue(); RefreshHomeHint(s);
            } else BeginFarmStart(s);
        } else if (frame.work!=Lesson::FieldStep::Done) {
            if (action==A::LessonEquip) lesson_->Equip(static_cast<FarmTool>(view_.Hit(pointer_).argument));
            else if (pressed(InputKey::Q,InputGamepadButton::LeftShoulder)) lesson_->CycleFieldTool(-1);
            else if (pressed(InputKey::E,InputGamepadButton::RightShoulder)) lesson_->CycleFieldTool(1);
            else if (pressed(InputKey::Enter,InputGamepadButton::A)) lesson_->WorkAt(lesson_->Selection());
            else if (click && s.host.IsViewportHovered() && !view_.Covers(pointer_)) {
                Vector3 origin{}, direction{}; int index=-1;
                if (s.host.TryBuildViewportRay(origin,direction) && s.farmVisualSystem.TryPickTile(lesson_->Board(),origin,direction,index))
                    lesson_->WorkAt(index);
            } else if (insideViewport && s.host.IsViewportHovered() && (!view_.Covers(pointer_) || hit==A::LessonEquip) &&
                !input.PushMouseButton(InputMouseButton::Left) && !input.ReleaseMouseButton(InputMouseButton::Left) &&
                !input.PushMouseButton(InputMouseButton::Right) && !input.PushMouseButton(InputMouseButton::Middle)) {
                fieldWheel_=previousWheel;
                const int turns=fieldWheel_.Sample(input.GetMouseWheelDelta());
                if (turns) lesson_->CycleFieldTool(turns);
            }
        }
        BuildView(s); frameCaptured_=true; return true;
    }
    if (pressed(InputKey::Q,InputGamepadButton::LeftShoulder) && frame.phase==Lesson::Phase::Reached)
        action=frame.first ? A::LessonAgain : A::LessonIntake;
    else if (pressed(InputKey::Q,InputGamepadButton::LeftShoulder) && frame.phase==Lesson::Phase::Choose && frame.canUndoExtension)
        action=A::LessonUndo;
    else if (pressed(InputKey::Escape,InputGamepadButton::B))
        action = lesson_->Back() == Response::Exit ? A::LessonExit : A::None;
    else if (input.TriggerMouseButton(InputMouseButton::Right)) action = A::LessonUndo;
    else if (pressed(InputKey::Enter,InputGamepadButton::A)) {
        const Response response = frame.phase==Lesson::Phase::Reached && lesson_->BeginFieldWork()
            ? Response::Handled : lesson_->Primary();
        if (response == Response::Exit) action = A::LessonExit;
        else if (response == Response::Handled) action = A::None;
    } else if (click && s.host.IsViewportHovered() && !view_.Covers(pointer_)) {
        Vector3 origin{},direction{}; int index = -1;
        if (s.host.TryBuildViewportRay(origin,direction) && s.farmVisualSystem.TryPickTile(lesson_->Board(),origin,direction,index))
            lesson_->Preview(index);
    }
    switch (action) {
    case A::LessonPreview: lesson_->Preview(lesson_->Selection()); break;
    case A::LessonConnect: lesson_->Connect(); break;
    case A::LessonUndo:
        if (frame.phase==Lesson::Phase::Choose) lesson_->UndoExtension(); else lesson_->Cancel();
        break;
    case A::LessonIntake: lesson_->ToggleTargetIntake(); break;
    case A::LessonAgain: lesson_->TrySecond(); break;
    case A::LessonField: lesson_->BeginFieldWork(); break;
    case A::LessonExit: lesson_.reset(); BeginFarmStart(s); break;
    default: break;
    }
    BuildView(s); frameCaptured_ = true; return true;
}
