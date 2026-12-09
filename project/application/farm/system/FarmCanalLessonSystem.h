#pragma once
#include "farm/system/FarmIrrigationPreviewSystem.h"
#include "farm/system/FarmToolActionSystem.h"
#include "farm/system/FarmEconomySystem.h"
#include "farm/system/FarmSeedShopSystem.h"
#include "farm/system/FarmGrowthSystem.h"
#include "farm/system/FarmHarvestDisplaySystem.h"
#include "farm/system/FarmContestSubmissionSystem.h"

namespace farm {
// Practice owns its board and command history; no campaign objects are borrowed.
class FarmCanalLessonSystem final {
public:
    enum class Phase { Choose, Preview, Flowing, Reached };
    enum class Response { Ignored, Handled, Exit };
    enum class FieldStep { None, Till, Sow, Water, Pick, Done };
    enum class HoeStep { Off, Equip, Till, Reveal, Tips, FindShop, BuySeed, EquipBag, Sow, SowReveal, SeedTips,
        ReadWater, EquipCan, WaterBed, WaterEnough, WaterTips, EquipBasket, PickRipe, Picked, HarvestTips, Shelf, ShelfChecked, ContestDesk, ConfirmSubmission,
        EquipTomato, ChooseTomatoBed, TomatoPlanted, WatchTomato, RestoreSpeed, SpeedDone };
    static constexpr int kFilmFrames=36, kFilmFps=12, kFilmColumns=6;
    struct Frame { Phase phase; bool first, rejected, reaches; float before, moisture;
        FieldStep work = FieldStep::None; FarmTool tool = FarmTool::Hoe;
        bool extension=false, canUndoExtension=false, moved=false, intakeOpen=true, observingIntake=false;
        float received=0; };
    static constexpr int kWidth = 5, kHeight = 4, kGap = 12, kFirst = 8, kSecond = 9;
    static constexpr float kDry = 0.08f, kNoticeableGain = 0.04f;
    static constexpr int kPracticeDay = 1;

    FarmCanalLessonSystem();
    bool Begin(bool hoePractice=false);
    bool ContinueToSeeds();
    bool OpenPracticeShop();
    void ClosePracticeShop();
    bool ReviewSeed();
    void CancelSeedQuote() { practiceShop_.CancelConfirmation(); }
    void ChangeSeedQuantity(int step) { practiceShop_.ChangeQuantity(step); }
    bool PaySeed();
    bool ContinueToWater();
    bool ReadWaterAt(int index,const FarmGrowthSystem& growth);
    bool PourAt(int index,const FarmGrowthSystem& growth,FarmToolActionResult& receipt);
    bool FinishWater();
    static constexpr int kHarvestExample=kFirst;
    bool BeginHarvestPractice();
    bool PickAt(int index,FarmToolActionResult& receipt);
    bool OpenHarvestTips();
    bool ReturnFromHarvestTips();
    bool OpenPracticeShelf();
    bool ClosePracticeShelf();
    bool InspectStoredHarvest(int id,std::uint64_t generation);
    bool SetPracticeProtection(int id,bool protect,std::uint64_t generation);
    bool PracticeHarvestHeld() const noexcept;
    bool OpenPracticeDesk();
    bool ClosePracticeDesk();
    bool SetPracticeReservation(int id,bool reserve,std::uint64_t generation);
    bool AdvanceToContestDay();
    bool ReviewSubmission(int id,std::uint64_t generation);
    bool FinishSubmission(bool confirm);
    int FiledContestIndex() const noexcept;
    bool BeginTomatoHeightPractice();
    bool SetPracticeSpeed(int speed) noexcept;
    void ObserveTomatoGrowth(float seconds,const FarmGrowthSystem& growth);
    int PracticeSpeed() const noexcept { return practiceSpeed_; }
    bool ShowsPracticeSpeed() const noexcept {
        return hoeStep_==HoeStep::TomatoPlanted || hoeStep_==HoeStep::WatchTomato ||
            hoeStep_==HoeStep::RestoreSpeed || hoeStep_==HoeStep::SpeedDone;
    }
    void FocusTomatoBed(int index);
    int PracticeDay() const noexcept { return practiceDay_; }
    const FarmEconomySystem::HarvestRecord* PendingTomato() const noexcept {
        return FarmContestSubmissionSystem::MatchReservation(practiceEconomy_,pendingId_,pendingGeneration_);
    }
    FarmContestSubmissionSystem::Desk ReadPracticeDesk() const noexcept {
        return FarmContestSubmissionSystem::InspectDesk(practiceEconomy_,practiceDay_);
    }
    FarmHarvestDisplaySystem::Snapshot ReadPracticeShelf() const {
        return practiceShelf_.Read(practiceEconomy_,practiceDay_,FarmHarvestDisplaySystem::Selection::Explicit);
    }
    bool NeedsMoreWaterHint() const noexcept { return waterHint_; }
    bool PinsWaterMeter() const noexcept;
    const FarmSeedShopSystem& PracticeShop() const noexcept { return practiceShop_; }
    HoeStep HoePractice() const noexcept { return hoeStep_; }
    int FilmFrame() const noexcept { return static_cast<int>(hoeSeconds_*kFilmFps)%kFilmFrames; }
    FarmTool HeldTool() const noexcept { return equipment_.GetCurrentTool(); }
    static int FindLiveGap(const FarmGrid& grid) noexcept;
    bool Preview(int index);
    bool WillReach() const;
    void Cancel();
    bool Connect();
    void Tick(float seconds);
    bool TrySecond();
    bool ToggleTargetIntake();
    bool UndoExtension();
    bool BeginFieldWork();
    bool WorkAt(int index,FarmToolActionResult* hoeReceipt=nullptr);
    void Equip(FarmTool tool);
    void CycleFieldTool(int step);
    Response Primary();
    Response Back();
    void Move(int dx, int dy);
    int Selection() const { return grid_.GetSelectedIndex(); }
    int Target() const { return target_; }
    FieldStep FieldWork() const noexcept { return work_; }
    Phase State() const noexcept;
    bool Rejected() const { return rejected_; }
    float Moisture() const;
    float Before() const { return before_; }
    Frame Read() const;
    const FarmGrid& Board() const { return grid_; }
    const FarmToolActionSystem& Tools() const { return tools_; }
    const FarmEconomySystem& Economy() const { return practiceEconomy_; }
    const FarmIrrigationSystem& Water() const { return water_; }
    const FarmIrrigationPreviewSystem& Prediction() const { return preview_; }
private:
    struct LessonState;
    enum class Action { Preview, Cancel, Connect, Tick, TrySecond, Primary, Back };
    struct Event { Action action; int index = -1; float seconds = 0; };
    bool BuildCandidate(int index);
    bool CommitCandidate();
    bool CanExtend() const;
    void Sample(float seconds);
    FarmGrid grid_;
    FarmIrrigationSystem water_;
    FarmIrrigationPreviewSystem preview_;
    FarmEconomySystem practiceEconomy_;
    FarmSeedShopSystem practiceShop_;
    FarmHarvestDisplaySystem practiceShelf_;
    FarmToolActionSystem tools_; // Its undo commands borrow the practice grid and economy.
    FieldStep work_ = FieldStep::None;
    FarmToolSystem equipment_;
    HoeStep hoeStep_=HoeStep::Off;
    int practiceDay_=kPracticeDay, pendingId_=0;
    int practiceSpeed_=1;
    std::uint64_t pendingGeneration_=0;
    float hoeSeconds_=0;
    bool waterHint_=false;
    static constexpr int kWorkTile = kGap-kWidth;
    int seedBed_ = -1;
    bool picked_ = false;
    int extensions_ = 0;
    float received_ = 0;
    bool moved_ = false, observingIntake_ = false;
    const LessonState* state_; // Static, immutable; board and progress live in this session.
    int target_ = kFirst;
    float before_ = kDry;
    bool rejected_ = false;
};
}
