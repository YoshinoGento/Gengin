#pragma once
#include "farm/system/FarmIrrigationPreviewSystem.h"
#include "farm/system/FarmToolActionSystem.h"
#include "farm/system/FarmEconomySystem.h"

namespace farm {
// Practice owns its board and command history; no campaign objects are borrowed.
class FarmCanalLessonSystem final {
public:
    enum class Phase { Choose, Preview, Flowing, Reached };
    enum class Response { Ignored, Handled, Exit };
    enum class FieldStep { None, Till, Sow, Water, Pick, Done };
    struct Frame { Phase phase; bool first, rejected, reaches; float before, moisture;
        FieldStep work = FieldStep::None; FarmTool tool = FarmTool::Hoe;
        bool extension=false, canUndoExtension=false, moved=false, intakeOpen=true, observingIntake=false;
        float received=0; };
    static constexpr int kWidth = 5, kHeight = 4, kGap = 12, kFirst = 8, kSecond = 9;
    static constexpr float kDry = 0.08f, kNoticeableGain = 0.04f;
    static constexpr int kPracticeDay = 1;

    FarmCanalLessonSystem();
    bool Begin();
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
    bool WorkAt(int index);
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
    FarmToolActionSystem tools_; // Its undo commands borrow the practice grid and economy.
    FieldStep work_ = FieldStep::None;
    FarmTool held_ = FarmTool::Hoe;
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
