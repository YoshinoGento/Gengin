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
    ObserveCropWork(grid,water,input.toolAction);
}

void FarmRuntimeController::ObserveCropWork(const farm::FarmGrid& grid,const farm::FarmIrrigationSystem& water,const FarmToolActionResult& result) {
    const bool first=sowing_.GrowingFirstCrop(grid);
    sowing_.ObserveWork(result,grid);
    if (!result.Succeeded()) return;
    if (result.tool==FarmTool::Harvest) canalLearning_.ForgetPlant(result.tileIndex);
    if (result.tool!=FarmTool::Seed) return;
    canalLearning_.ForgetPlant(result.tileIndex);
    if (first && !sowing_.GrowingFirstCrop(grid)) {
        canalLearning_.WatchFirstPlant(grid,water,result.tileIndex);
        waterRouteHintSeconds_=0.f;
    } else canalLearning_.Watch(grid,water,result.tileIndex);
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
        homeHint_={}; Refresh(s); return false;
    }
    if (shop_.IsOpen()) return false; // The register owns review, cancellation and payment.
    fieldInputConsumed_=wheelCaptured_=true;
    const auto action=click ? view_.Hit(pointer_).action : A::None;
    if (action==A::OpenSeedShop && homeHint_.step!=S::BuySeed) {
        pointerTriggered_=true;
        Execute(s,{A::OpenSeedShop});
        frameCaptured_=true; Refresh(s); return true;
    }
    bool apply=action==A::HomeApply || action==A::OpenSeedShop || input.TriggerKey(InputKey::Enter) || input.TriggerGamepadButton(InputGamepadButton::A);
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
            frameCaptured_=true; Refresh(s); return true;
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
    frameCaptured_=true; Refresh(s); return true;
}

bool FarmRuntimeController::UpdateLiveGap(const FarmRuntimeContext& s, const Input& input, bool click) {
    if (flow_.GetPhase()!=FarmPlayFlow::Phase::Briefing) { entryGap_.reset(); return false; }
    if (open_ || lesson_ || !s.farmProgressionSystem.IsFreeFarming() || s.farmDateSystem.GetDay()!=1 ||
        s.host.IsTimelineScrubbing() || s.farmIrrigationPreviewSystem.IsActive() || s.farmDocumentSystem.HasError()) return false;
    if (!entryGap_ || *entryGap_<0) return false;
    Refresh(s);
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
    Refresh(s); frameCaptured_=true;
    return true;
}

bool FarmRuntimeController::OffersFirstCrop(const FarmRuntimeContext& s) const {
    return firstCropTrial_ && !fpsEdition_ && OffersCanalLesson(s) && s.farmDateSystem.GetDay()==1 &&
        s.farmProgressionSystem.StagePolicy().enabled && !s.farmDocumentSystem.IsPrepared() &&
        !s.farmDocumentSystem.FileExists() && s.farmDocumentSystem.GetActiveDocumentId().empty();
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

int FarmRuntimeController::PointedPracticeBed(const FarmRuntimeContext& s) const {
    Vector3 origin{},direction{}; int index=-1;
    if (!lesson_ || view_.Covers(pointer_) || !s.host.IsViewportHovered() || !s.host.TryBuildViewportRay(origin,direction) ||
        !s.farmVisualSystem.TryPickTile(lesson_->Board(),origin,direction,index)) return -1;
    return index;
}

bool FarmRuntimeController::UpdateHoePractice(const FarmRuntimeContext& s,const Input& input,bool inside,bool click,farm::FieldToolWheel previous) {
    using H=farm::FarmCanalLessonSystem::HoeStep;
    using A=farmui::Action;
    const auto* fw=Framework::GetInstance();
    const auto* clock=fw ? fw->GetFrameClock() : nullptr;
    const auto step=lesson_->HoePractice();
    const float dt=clock ? clock->GetRealDeltaSeconds() : 0;
    lesson_->Tick(dt);
    lesson_->ObserveTomatoGrowth(dt,s.farmGrowthSystem);
    const auto hit=inside ? view_.Hit(pointer_) : farmui::Request{};
    const bool accept=input.TriggerKey(InputKey::Enter) || input.TriggerGamepadButton(InputGamepadButton::A);
    const bool back=input.TriggerKey(InputKey::Escape) || input.TriggerGamepadButton(InputGamepadButton::B);
    const bool shelf=step==H::Shelf || step==H::ShelfChecked;
    const bool desk=step==H::ContestDesk;
    const bool confirming=step==H::ConfirmSubmission;
    auto choice=click ? hit : farmui::Request{};
    if (step==H::Picked || shelf || desk || confirming || lesson_->ShowsPracticeSpeed()) {
        const auto move=farm::ReadFieldStep(input,true);
        const int dir=move.x ? move.x : move.y;
        if (click) focusedItem_=-1;
        else if (dir) focusedItem_=view_.NextActionable(focusedItem_,dir>0 ? 1 : -1);
        if (!click && accept && focusedItem_>=0 && focusedItem_<static_cast<int>(view_.count))
            choice=view_.items[focusedItem_].request;
    }
    const auto pointedBed=[&]() { return inside ? PointedPracticeBed(s) : -1; };
    const bool leaveReceipt=back && desk && lesson_->ReadPracticeDesk().stage==FarmContestSubmissionSystem::EntryStage::Submitted;
    if (choice.action==A::LessonExit || (step==H::SpeedDone && accept) || leaveReceipt || (back && !shelf && !desk && !confirming && step!=H::HarvestTips && step!=H::BuySeed && !shopKeyFocus_)) {
        lesson_.reset(); focusedItem_=-1; shopKeyFocus_=false;
        s.host.ApplyCameraPose(practiceReturnPose_,!practiceReturnFollow_);
        s.host.SetUsePlayerCamera(practiceReturnFollow_);
    } else if (lesson_->ShowsPracticeSpeed()) {
        if (choice.action==A::Speed) lesson_->SetPracticeSpeed(choice.argument);
    } else if (step==H::Tips && (accept || (click && hit.action==A::LessonAgain))) {
        if (lesson_->ContinueToSeeds()) ui_.PreparePracticeFilm(farmui::FieldFilm::Seed);
    } else if (step==H::SeedTips && (accept || (click && hit.action==A::LessonAgain))) {
        lesson_->ContinueToWater();
    } else if (step==H::WaterTips && (accept || (click && hit.action==A::LessonAgain))) {
        lesson_->BeginHarvestPractice();
    } else if (confirming) {
        if (back || choice.action==A::Cancel || choice.action==A::Accept) {
            const bool confirm=!back && choice.action==A::Accept;
            if (lesson_->FinishSubmission(confirm) && confirm) OpenContestDetail(s,lesson_->FiledContestIndex(),false);
            focusedItem_=-1;
        }
    } else if (desk) {
        if (back || choice.action==A::HarvestDisplay) {
            lesson_->ClosePracticeDesk(); focusedItem_=-1;
        } else if (choice.action==A::ReserveContestHarvest &&
            lesson_->SetPracticeReservation(choice.argument,true,choice.inventoryGeneration)) focusedItem_=-1;
        else if (choice.action==A::LessonAgain && lesson_->AdvanceToContestDay()) focusedItem_=-1;
        else if (choice.action==A::SubmitContest && lesson_->ReviewSubmission(choice.argument,choice.inventoryGeneration)) focusedItem_=-1;
        else if (choice.action==A::ContestResults) OpenContestDetail(s,lesson_->FiledContestIndex(),true);
    } else if (shelf) {
        if (back || choice.action==A::Close) {
            lesson_->ClosePracticeShelf(); focusedItem_=-1;
        } else if (choice.action==A::HarvestDisplaySelect) {
            lesson_->InspectStoredHarvest(choice.argument,choice.inventoryGeneration);
        } else if (choice.action==A::ProtectHarvest || choice.action==A::UnprotectHarvest) {
            lesson_->SetPracticeProtection(choice.argument,choice.action==A::ProtectHarvest,choice.inventoryGeneration);
        } else if (choice.action==A::ContestPreview && choice.argument==1) {
            if (lesson_->OpenPracticeDesk()) focusedItem_=-1;
        } else if (choice.action==A::CancelContestReservation) {
            if (lesson_->SetPracticeReservation(choice.argument,false,choice.inventoryGeneration)) focusedItem_=-1;
        }
    } else if (step==H::Picked && choice.action==A::HarvestDisplay) {
        if (lesson_->OpenPracticeShelf()) focusedItem_=-1;
    } else if (step==H::HarvestTips && (back || accept || choice.action==A::LessonAgain)) {
        lesson_->ReturnFromHarvestTips(); focusedItem_=-1;
    } else if (step==H::Picked && choice.action==A::LessonAgain) {
        if (lesson_->OpenHarvestTips()) ui_.PreparePracticeFilm(farmui::FieldFilm::Harvest);
    } else if (step==H::ReadWater) {
        const auto move=farm::ReadFieldStep(input,true);
        if (move.x || move.y) lesson_->Move(move.x,move.y);
        const int index=lessonDevice_==farmui::GuideDevice::Mouse ? pointedBed() :
            (accept ? lesson_->Selection() : -1);
        lesson_->ReadWaterAt(index,s.farmGrowthSystem);
    } else if (((step==H::WaterBed || step==H::WaterEnough) && click && hit.action==A::LessonAgain) ||
            (step==H::WaterEnough && accept)) {
        if (lesson_->FinishWater()) ui_.PreparePracticeFilm(farmui::FieldFilm::Water);
    } else if (step==H::FindShop) {
        if (back) shopKeyFocus_=false;
        else if (input.TriggerKey(InputKey::P)) shopKeyFocus_=true;
        else if ((click && hit.action==A::OpenSeedShop) || (accept && (shopKeyFocus_ || lessonDevice_==farmui::GuideDevice::Pad))) {
            lesson_->OpenPracticeShop(); shopKeyFocus_=false;
        }
    } else if (step==H::BuySeed) {
        using Phase=FarmSeedShopSystem::Phase;
        const bool confirming=lesson_->PracticeShop().GetPhase()==Phase::Confirming;
        const bool bought=lesson_->Economy().GetSeedCount(farm::CropType::Carrot)>0;
        auto action=click ? hit.action : A::None;
        if (back) action=confirming ? A::ShopCancel : A::ShopClose;
        else if (accept) action=confirming ? A::ShopConfirm : bought ? A::ShopClose : A::ShopReview;
        if (action==A::ShopClose) lesson_->ClosePracticeShop();
        else if (action==A::ShopReview) lesson_->ReviewSeed();
        else if (action==A::ShopConfirm) lesson_->PaySeed();
        else if (action==A::ShopCancel) lesson_->CancelSeedQuote();
        else if (!bought) {
            if (action==A::ShopQuantity) lesson_->ChangeSeedQuantity(hit.argument);
            else if (input.TriggerKey(InputKey::ArrowUp) || input.TriggerGamepadButton(InputGamepadButton::DPadUp)) lesson_->ChangeSeedQuantity(1);
            else if (input.TriggerKey(InputKey::ArrowDown) || input.TriggerGamepadButton(InputGamepadButton::DPadDown)) lesson_->ChangeSeedQuantity(-1);
        }
    } else if (step==H::Equip || step==H::Till || step==H::EquipBag || step==H::Sow || step==H::EquipCan || step==H::WaterBed ||
            step==H::EquipBasket || step==H::PickRipe || step==H::EquipTomato || step==H::ChooseTomatoBed) {
        const auto crop=(step==H::EquipTomato || step==H::ChooseTomatoBed) ? farm::CropType::Tomato : farm::CropType::Carrot;
        const int wheel=input.GetMouseWheelDelta();
        const bool canScroll=inside && !click && !input.PushMouseButton(InputMouseButton::Left) &&
            !input.PushMouseButton(InputMouseButton::Right) && !input.PushMouseButton(InputMouseButton::Middle) &&
            (!view_.Covers(pointer_) || farmui::HUDLayout::ToolTray(false).Contains(pointer_));
        if (canScroll) fieldWheel_=previous;
        if (click && hit.action==A::Tool) lesson_->Equip(static_cast<FarmTool>(hit.argument));
        else if (click && hit.action==A::Crop && hit.argument==farm::ToCropSlot(crop)) lesson_->Equip(FarmTool::Seed);
        else if (canScroll && wheel) {
            lesson_->CycleFieldTool(fieldWheel_.Sample(wheel));
        } else if (input.TriggerKey(InputKey::Num1)) lesson_->Equip(FarmTool::Hoe);
        else if (input.TriggerKey(InputKey::Num2)) lesson_->Equip(FarmTool::Water);
        else if (input.TriggerKey(InputKey::Num3)) lesson_->Equip(FarmTool::Seed);
        else if (input.TriggerKey(InputKey::Num4)) lesson_->Equip(FarmTool::Harvest);
        else if (input.TriggerKey(InputKey::Q) || input.TriggerGamepadButton(InputGamepadButton::LeftShoulder)) lesson_->CycleFieldTool(-1);
        else if (input.TriggerKey(InputKey::E) || input.TriggerGamepadButton(InputGamepadButton::RightShoulder)) lesson_->CycleFieldTool(1);
        else if (step==H::Till || step==H::Sow || step==H::WaterBed || step==H::PickRipe || step==H::ChooseTomatoBed) {
            const auto move=farm::ReadFieldStep(input,true);
            if (move.x || move.y) lesson_->Move(move.x,move.y);
            int index=-1;
            if (step==H::ChooseTomatoBed) {
                const int focus=lessonDevice_==farmui::GuideDevice::Mouse ? pointedBed() : lesson_->Selection();
                lesson_->FocusTomatoBed(focus);
                if (click || accept) index=focus;
            } else index=accept ? lesson_->Selection() : click ? pointedBed() : -1;
            FarmToolActionResult result{};
            if (index>=0) {
                const bool applied=step==H::PickRipe ? lesson_->PickAt(index,result) :
                    step==H::WaterBed ? lesson_->PourAt(index,s.farmGrowthSystem,result) : lesson_->WorkAt(index,&result);
                if (applied) {
                    s.host.PlayPracticeStroke(result,lesson_->Board());
                    if (step==H::PickRipe) focusedItem_=-1;
                }
            }
        }
    }
    Refresh(s); fieldInputConsumed_=wheelCaptured_=frameCaptured_=true;
    return true;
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
        Refresh(s); frameCaptured_=true; return true;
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
    Refresh(s); frameCaptured_ = true; return true;
}
