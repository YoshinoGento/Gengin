#include "farm/system/FarmCanalLessonSystem.h"
#include <cmath>

namespace farm {
struct FarmCanalLessonSystem::LessonState {
    struct Choose;
    struct Previewing;
    struct Flowing;
    struct Reached;
    explicit constexpr LessonState(Phase id) noexcept : phase(id) {}
    virtual ~LessonState() = default;
    virtual Response Handle(FarmCanalLessonSystem& lesson, Event event) const = 0;
    static Response Unhandled(Event event) {
        return event.action == Action::Back ? Response::Exit : Response::Ignored;
    }
    template<class T> static const LessonState& Get() {
        static const T instance;
        return instance;
    }
    const Phase phase;
};

struct FarmCanalLessonSystem::LessonState::Choose final : LessonState {
    Choose() : LessonState(Phase::Choose) {}
    Response Handle(FarmCanalLessonSystem& lesson, Event event) const override {
        if (event.action != Action::Preview && event.action != Action::Primary) return Unhandled(event);
        if (lesson.BuildCandidate(event.index)) {
            lesson.state_ = &Get<Previewing>();
            return Response::Handled;
        }
        return event.action == Action::Primary ? Response::Handled : Response::Ignored;
    }
};
struct FarmCanalLessonSystem::LessonState::Previewing final : LessonState {
    Previewing() : LessonState(Phase::Preview) {}
    Response Handle(FarmCanalLessonSystem& lesson, Event event) const override {
        if (event.action == Action::Connect || (event.action == Action::Primary && (lesson.WillReach() || lesson.CanExtend()))) {
            const bool reaches=lesson.WillReach();
            if (lesson.CommitCandidate()) {
                if (reaches) lesson.state_ = &Get<Flowing>();
                else { ++lesson.extensions_; lesson.state_ = &Get<Choose>(); }
                return Response::Handled;
            }
            return event.action == Action::Primary ? Response::Handled : Response::Ignored;
        }
        switch (event.action) {
        case Action::Preview:
        case Action::Cancel:
        case Action::Back:
        case Action::Primary:
            lesson.preview_.Cancel();
            lesson.rejected_ = false;
            lesson.state_ = &Get<Choose>();
            return event.action == Action::Preview ? lesson.state_->Handle(lesson,event) : Response::Handled;
        default: return Unhandled(event);
        }
    }
};
struct FarmCanalLessonSystem::LessonState::Flowing final : LessonState {
    Flowing() : LessonState(Phase::Flowing) {}
    Response Handle(FarmCanalLessonSystem& lesson, Event event) const override {
        if (event.action != Action::Tick) return Unhandled(event);
        if (!std::isfinite(event.seconds) || event.seconds <= 0) return Response::Ignored;
        lesson.Sample(event.seconds);
        if (lesson.received_ >= kNoticeableGain) lesson.state_ = &Get<Reached>();
        return Response::Handled;
    }
};
struct FarmCanalLessonSystem::LessonState::Reached final : LessonState {
    Reached() : LessonState(Phase::Reached) {}
    Response Handle(FarmCanalLessonSystem& lesson, Event event) const override {
        if (event.action != Action::TrySecond && event.action != Action::Primary) return Unhandled(event);
        if (lesson.target_ != kFirst) return event.action == Action::Primary ? Response::Exit : Response::Ignored;
        lesson.target_ = kSecond;
        lesson.before_ = lesson.Moisture();
        lesson.received_ = 0;
        lesson.moved_ = false;
        lesson.grid_.SetSelectedIndex(kSecond);
        lesson.rejected_ = false;
        lesson.state_ = &Get<Choose>();
        return Response::Handled;
    }
};

FarmCanalLessonSystem::FarmCanalLessonSystem() : state_(&LessonState::Get<LessonState::Choose>()) {}
int FarmCanalLessonSystem::FindLiveGap(const FarmGrid& grid) noexcept {
    // Teach only an unambiguous one-tile break on level ground; never remove a crop.
    constexpr int directions[][2] = {{1,0},{-1,0},{0,1},{0,-1}};
    for (int i=0; i<grid.GetTileCount(); ++i) {
        const auto* source=grid.GetTile(i);
        if (!source || source->feature!=FarmTileFeature::WaterSource) continue;
        for (const auto& d : directions) {
            const int x=i%grid.GetWidth()+2*d[0], y=i/grid.GetWidth()+2*d[1];
            if (x<0 || x>=grid.GetWidth() || y<0 || y>=grid.GetHeight()) continue;
            const int end=y*grid.GetWidth()+x, middle=(i+end)/2;
            const auto* gap=grid.GetTile(middle);
            const auto* canal=grid.GetTile(end);
            if (gap && canal && gap->feature==FarmTileFeature::None && gap->state==FarmTileState::Empty &&
                !gap->repellentPlant && canal->feature==FarmTileFeature::Canal && canal->waterAmount==0 &&
                source->heightLevel==gap->heightLevel && gap->heightLevel==canal->heightLevel) return middle;
        }
    }
    return -1;
}
bool FarmCanalLessonSystem::Begin() {
    preview_.Initialize(); water_.Initialize(); tools_.Initialize();
    work_ = FieldStep::None; held_ = FarmTool::Hoe;
    seedBed_=-1; picked_=false;
    extensions_=0; received_=0; moved_=observingIntake_=false;
    FarmRules rules{};
    rules.initialCarrotSeedCount = 1;
    practiceEconomy_.Initialize(rules);
    state_ = &LessonState::Get<LessonState::Choose>();
    target_ = kFirst; rejected_ = false; before_ = kDry;
    if (!grid_.Initialize(kWidth,kHeight)) return false;
    // The first crop is reachable by filling the gap; the second needs an extension.
    FarmTile channel{};
    channel.feature = FarmTileFeature::WaterSource; channel.waterAmount = 1;
    if (!grid_.SetTile(kGap-2,channel)) return false;
    channel.feature = FarmTileFeature::Canal;
    if (!grid_.SetTile(kGap-1,channel)) return false;
    channel.waterAmount = 0;
    if (!grid_.SetTile(kGap+1,channel)) return false;
    FarmTile plant{};
    plant.state = FarmTileState::Planted; plant.crop = CropType::Tomato;
    plant.growth = 0.55f; plant.moisture = kDry;
    if (!grid_.SetTile(kFirst,plant) || !grid_.SetTile(kSecond,plant)) return false;
    FarmTile rise{};
    rise.heightLevel=1;
    if (!grid_.SetTile(kGap+1+kWidth,rise)) return false;
    water_.Rebuild(grid_);
    return grid_.SetSelectedIndex(kGap);
}
bool FarmCanalLessonSystem::BuildCandidate(int index) {
    rejected_ = true;
    const auto* tile = grid_.GetTile(index);
    if (!tile || tile->feature != FarmTileFeature::None || tile->state != FarmTileState::Empty ||
        (target_ == kFirst && index != kGap)) return false;
    grid_.SetSelectedIndex(index);
    if (!preview_.Begin(grid_,index,FarmIrrigationPreviewOperation::ToggleCanal)) return false;
    rejected_ = false;
    return true;
}
bool FarmCanalLessonSystem::WillReach() const {
    const auto* prediction = preview_.GetPreviewIrrigation();
    return prediction && prediction->IsInIrrigationRange(target_);
}
bool FarmCanalLessonSystem::CanExtend() const {
    const auto* prediction=preview_.GetPreviewIrrigation();
    return target_==kSecond && prediction && prediction->IsSupplied(preview_.GetTileIndex());
}
bool FarmCanalLessonSystem::CommitCandidate() {
    if (!(WillReach() || CanExtend()) || !preview_.CanConfirm(grid_) || !tools_.ToggleSelectedCanal(grid_)) return false;
    before_ = Moisture();
    moved_=false; received_=0;
    const bool reached=WillReach();
    preview_.Cancel(); water_.Rebuild(grid_);
    if (reached) grid_.SetSelectedIndex(target_);
    return true;
}
void FarmCanalLessonSystem::Sample(float seconds) {
    water_.UpdateWater(grid_,seconds,1.f);
    const auto flows=water_.GetLastTileFlows(grid_);
    const auto* t=grid_.GetTile(target_);
    if (!t || t->state!=FarmTileState::Planted || t->crop!=CropType::Tomato ||
        static_cast<std::size_t>(target_)>=flows.size()) return;
    moved_ |= water_.GetLastStep(grid_).transferred>0;
    received_+=flows[target_].soilReceived;
}
bool FarmCanalLessonSystem::ToggleTargetIntake() {
    if (State()!=Phase::Reached || work_!=FieldStep::None || target_!=kSecond) return false;
    const auto* t=grid_.GetTile(target_);
    if (!t || !grid_.SetSelectedIndex(target_) || !tools_.SetSelectedIrrigation(grid_,!t->irrigationEnabled)) return false;
    before_=Moisture(); received_=0; observingIntake_=true;
    return true;
}
bool FarmCanalLessonSystem::UndoExtension() {
    if (State()!=Phase::Choose || target_!=kSecond || extensions_<=0 || !tools_.Undo()) return false;
    --extensions_; received_=0; moved_=false; rejected_=false; water_.Rebuild(grid_);
    return true;
}
FarmCanalLessonSystem::Frame FarmCanalLessonSystem::Read() const {
    const auto* t=grid_.GetTile(target_);
    return {State(),target_==kFirst,rejected_,WillReach(),before_,Moisture(),work_,held_,
        CanExtend(),extensions_>0,moved_,t && t->irrigationEnabled,observingIntake_,received_};
}
FarmCanalLessonSystem::Phase FarmCanalLessonSystem::State() const noexcept { return state_->phase; }
bool FarmCanalLessonSystem::Preview(int index) { return state_->Handle(*this,{Action::Preview,index}) == Response::Handled; }
bool FarmCanalLessonSystem::Connect() { return state_->Handle(*this,{Action::Connect}) == Response::Handled; }
bool FarmCanalLessonSystem::TrySecond() { return state_->Handle(*this,{Action::TrySecond}) == Response::Handled; }
void FarmCanalLessonSystem::Cancel() { state_->Handle(*this,{Action::Cancel}); rejected_ = false; }
void FarmCanalLessonSystem::Tick(float seconds) {
    if (work_!=FieldStep::None || !std::isfinite(seconds) || seconds<=0) return;
    if (State()==Phase::Reached && observingIntake_) Sample(seconds);
    else state_->Handle(*this,{Action::Tick,-1,seconds});
}
FarmCanalLessonSystem::Response FarmCanalLessonSystem::Primary() { return state_->Handle(*this,{Action::Primary,Selection()}); }
FarmCanalLessonSystem::Response FarmCanalLessonSystem::Back() { return state_->Handle(*this,{Action::Back}); }
void FarmCanalLessonSystem::Move(int dx, int dy) {
    if (State() == Phase::Choose || work_ != FieldStep::None)
        grid_.MoveSelection(dx,dy);
}
bool FarmCanalLessonSystem::BeginFieldWork() {
    if (State()!=Phase::Reached || work_!=FieldStep::None) return false;
    const auto* sample=grid_.GetTile(kFirst);
    const auto* growing=grid_.GetTile(kSecond);
    if (!sample || !growing) return false;
    auto ripe=*sample;
    auto wet=*growing;
    wet.moisture=1.f; // A second, still growing specimen; no damage or overwatering task is required.
    // A separate ripe plant teaches picking without faking growth of the freshly sown seed.
    ripe.growth=1.0f;
    if (!grid_.SetTile(kFirst,ripe) || !grid_.SetTile(kSecond,wet) || !grid_.SetSelectedIndex(kWorkTile)) return false;
    work_=FieldStep::Till; held_=FarmTool::Hoe; rejected_=false;
    return true;
}
void FarmCanalLessonSystem::Equip(FarmTool tool) {
    if (work_==FieldStep::None || work_==FieldStep::Done) return;
    if (tool<FarmTool::Hoe || tool>FarmTool::Harvest) return;
    held_=tool; rejected_=false;
}
void FarmCanalLessonSystem::CycleFieldTool(int step) {
    constexpr int count=static_cast<int>(FarmTool::Harvest)+1;
    Equip(static_cast<FarmTool>((static_cast<int>(held_)+step%count+count)%count));
}
bool FarmCanalLessonSystem::WorkAt(int index) {
    if (work_==FieldStep::None || work_==FieldStep::Done) return false;
    rejected_=true;
    const bool pick=held_==FarmTool::Harvest && !picked_;
    const bool till=held_==FarmTool::Hoe && work_==FieldStep::Till;
    const bool sow=held_==FarmTool::Seed && work_==FieldStep::Sow;
    const bool water=held_==FarmTool::Water && work_==FieldStep::Water && index==seedBed_;
    if (!(pick || till || sow || water) || !grid_.SetSelectedIndex(index) ||
        !tools_.ApplyToolDetailed(grid_,held_,CropType::Carrot,practiceEconomy_,kPracticeDay).Succeeded()) return false;
    if (pick) {
        picked_=true;
        if (work_==FieldStep::Pick) work_=FieldStep::Done;
    } else if (till) work_=FieldStep::Sow;
    else if (sow) { seedBed_=index; work_=FieldStep::Water; }
    else work_=picked_ ? FieldStep::Done : FieldStep::Pick;
    rejected_=false;
    return true;
}
float FarmCanalLessonSystem::Moisture() const {
    const auto* tile = grid_.GetTile(target_);
    return tile ? tile->moisture : 0.0f;
}
}
