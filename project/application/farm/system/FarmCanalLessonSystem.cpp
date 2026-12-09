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
bool FarmCanalLessonSystem::Begin(bool hoePractice) {
    preview_.Initialize(); water_.Initialize(); tools_.Initialize();
    work_ = FieldStep::None; equipment_.Initialize(); practiceShop_.Close(); practiceShelf_.Reset();
    hoeStep_=hoePractice ? HoeStep::Equip : HoeStep::Off; hoeSeconds_=0;
    practiceDay_=kPracticeDay; practiceSpeed_=1; pendingId_=0; pendingGeneration_=0;
    seedBed_=-1; picked_=false; waterHint_=false;
    extensions_=0; received_=0; moved_=observingIntake_=false;
    FarmRules rules{};
    rules.initialCarrotSeedCount = hoePractice ? 0 : 1;
    practiceEconomy_.Initialize(rules);
    state_ = &LessonState::Get<LessonState::Choose>();
    target_ = kFirst; rejected_ = false; before_ = kDry;
    if (!grid_.Initialize(kWidth,kHeight)) return false;
    if (hoePractice) {
        target_=kWorkTile;
        equipment_.SetTool(FarmTool::Water);
        water_.Rebuild(grid_);
        return grid_.SetSelectedIndex(target_);
    }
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
    return {State(),target_==kFirst,rejected_,WillReach(),before_,Moisture(),work_,HeldTool(),
        CanExtend(),extensions_>0,moved_,t && t->irrigationEnabled,observingIntake_,received_};
}
FarmCanalLessonSystem::Phase FarmCanalLessonSystem::State() const noexcept { return state_->phase; }
bool FarmCanalLessonSystem::Preview(int index) { return state_->Handle(*this,{Action::Preview,index}) == Response::Handled; }
bool FarmCanalLessonSystem::Connect() { return state_->Handle(*this,{Action::Connect}) == Response::Handled; }
bool FarmCanalLessonSystem::TrySecond() { return state_->Handle(*this,{Action::TrySecond}) == Response::Handled; }
void FarmCanalLessonSystem::Cancel() { state_->Handle(*this,{Action::Cancel}); rejected_ = false; }
void FarmCanalLessonSystem::Tick(float seconds) {
    if (hoeStep_!=HoeStep::Off) {
        if (!std::isfinite(seconds) || seconds<=0) return;
        constexpr float revealSeconds=.85f, loopSeconds=static_cast<float>(kFilmFrames)/kFilmFps;
        if ((hoeStep_==HoeStep::Reveal || hoeStep_==HoeStep::SowReveal) && (hoeSeconds_+=seconds)>=revealSeconds) {
            hoeStep_=hoeStep_==HoeStep::Reveal ? HoeStep::Tips : HoeStep::SeedTips; hoeSeconds_=0;
        } else if (hoeStep_==HoeStep::Tips || hoeStep_==HoeStep::SeedTips || hoeStep_==HoeStep::WaterTips || hoeStep_==HoeStep::HarvestTips)
            hoeSeconds_=std::fmod(hoeSeconds_+std::fmod(seconds,loopSeconds),loopSeconds);
        return;
    }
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
    work_=FieldStep::Till; equipment_.SetTool(FarmTool::Hoe); rejected_=false;
    return true;
}
bool FarmCanalLessonSystem::ContinueToSeeds() {
    if (hoeStep_!=HoeStep::Tips) return false;
    hoeStep_=HoeStep::FindShop; return true;
}
bool FarmCanalLessonSystem::ContinueToWater() {
    if (hoeStep_!=HoeStep::SeedTips) return false;
    hoeStep_=HoeStep::ReadWater; waterHint_=false; return true;
}
bool FarmCanalLessonSystem::PinsWaterMeter() const noexcept {
    return hoeStep_==HoeStep::EquipCan || hoeStep_==HoeStep::WaterBed || hoeStep_==HoeStep::WaterEnough;
}
namespace {
bool NeedsWater(FarmMoistureStatus status) noexcept {
    return status==FarmMoistureStatus::Dry || status==FarmMoistureStatus::Low;
}
}
bool FarmCanalLessonSystem::ReadWaterAt(int index,const FarmGrowthSystem& growth) {
    if (hoeStep_!=HoeStep::ReadWater || index!=target_) return false;
    const auto* tile=grid_.GetTile(index);
    if (!tile || tile->state!=FarmTileState::Planted || tile->crop!=CropType::Carrot) return false;
    const auto status=growth.Evaluate(*tile).moistureStatus;
    if (status==FarmMoistureStatus::Invalid) return false;
    hoeStep_=NeedsWater(status) ? HoeStep::EquipCan : HoeStep::WaterEnough;
    return true;
}
bool FarmCanalLessonSystem::PourAt(int index,const FarmGrowthSystem& growth,FarmToolActionResult& receipt) {
    if (hoeStep_!=HoeStep::WaterBed || HeldTool()!=FarmTool::Water || index!=target_) return false;
    const auto* tile=grid_.GetTile(index);
    if (!tile || tile->state!=FarmTileState::Planted || tile->crop!=CropType::Carrot ||
        !NeedsWater(growth.Evaluate(*tile).moistureStatus) || !grid_.SetSelectedIndex(index)) return false;
    receipt=tools_.ApplyToolDetailed(grid_,HeldTool(),CropType::Carrot,practiceEconomy_,kPracticeDay);
    if (!receipt.Succeeded() || !(receipt.moistureAfter>receipt.moistureBefore)) return false;
    const auto* after=grid_.GetTile(index);
    if (after && !NeedsWater(growth.Evaluate(*after).moistureStatus)) {
        hoeStep_=HoeStep::WaterEnough; waterHint_=false;
    } else waterHint_=true;
    return true;
}
bool FarmCanalLessonSystem::FinishWater() {
    if (hoeStep_==HoeStep::WaterBed) waterHint_=true;
    if (hoeStep_!=HoeStep::WaterEnough) return false;
    hoeStep_=HoeStep::WaterTips; hoeSeconds_=0; return true;
}
bool FarmCanalLessonSystem::BeginHarvestPractice() {
    if (hoeStep_!=HoeStep::WaterTips) return false;
    const auto* plot=grid_.GetTile(kHarvestExample);
    if (!plot || plot->state!=FarmTileState::Empty || plot->feature!=FarmTileFeature::None) return false;
    auto example=*plot;
    example.state=FarmTileState::Planted; example.crop=CropType::Tomato;
    example.growth=1.f; example.moisture=FarmRules{}.tomatoIdealHarvestMoisture;
    // Prepared specimen: record a full crop of growth under good moisture so the normal harvest can determine its size.
    constexpr FarmCropGrowthProfile profile=FarmRules{}.tomatoGrowth;
    static_assert(profile.growthPerSecondWet>0.f);
    constexpr float kSampleNutrientCoverage=.75f;
    example.careHistory.goodSeconds=1.f/profile.growthPerSecondWet;
    example.careHistory.efficiencySeconds=example.careHistory.goodSeconds;
    example.careHistory.nutrientGrowth=example.growth;
    example.careHistory.nutrientSupply=example.growth*kSampleNutrientCoverage;
    if (!grid_.SetTile(kHarvestExample,example)) return false;
    rejected_=false; hoeStep_=HoeStep::EquipBasket; return true;
}
bool FarmCanalLessonSystem::PickAt(int index,FarmToolActionResult& receipt) {
    if (hoeStep_!=HoeStep::PickRipe || HeldTool()!=FarmTool::Harvest || !grid_.SetSelectedIndex(index)) return false;
    receipt=tools_.ApplyToolDetailed(grid_,HeldTool(),CropType::None,practiceEconomy_,kPracticeDay);
    rejected_=receipt.status==FarmToolActionStatus::NotReady;
    if (receipt.status!=FarmToolActionStatus::Harvested) return false;
    hoeStep_=HoeStep::Picked; return true;
}
bool FarmCanalLessonSystem::OpenHarvestTips() {
    if (hoeStep_!=HoeStep::Picked) return false;
    hoeStep_=HoeStep::HarvestTips; hoeSeconds_=0; return true;
}
bool FarmCanalLessonSystem::ReturnFromHarvestTips() {
    if (hoeStep_!=HoeStep::HarvestTips) return false;
    hoeStep_=HoeStep::Picked; return true;
}
bool FarmCanalLessonSystem::OpenPracticeShelf() {
    if (hoeStep_!=HoeStep::Picked || !practiceEconomy_.GetLastStoredHarvest()) return false;
    practiceShelf_.Reset(); hoeStep_=HoeStep::Shelf; return true;
}
bool FarmCanalLessonSystem::ClosePracticeShelf() {
    if (hoeStep_!=HoeStep::Shelf && hoeStep_!=HoeStep::ShelfChecked) return false;
    hoeStep_=HoeStep::Picked; return true;
}
bool FarmCanalLessonSystem::InspectStoredHarvest(int id,std::uint64_t generation) {
    if (hoeStep_!=HoeStep::Shelf) return false;
    // This shelf contains the last harvest; protection does not replace the specimen.
    const auto* last=practiceEconomy_.GetLastStoredHarvest();
    if (!last || last->id!=id || !practiceShelf_.Select(practiceEconomy_,id,generation)) return false;
    hoeStep_=HoeStep::ShelfChecked; return true;
}
bool FarmCanalLessonSystem::SetPracticeProtection(int id,bool protect,std::uint64_t generation) {
    const auto* last=practiceEconomy_.GetLastStoredHarvest();
    if (hoeStep_!=HoeStep::ShelfChecked || !last || id!=last->id) return false;
    return tools_.CommitHarvestProtection(practiceEconomy_,id,protect,generation);
}
bool FarmCanalLessonSystem::PracticeHarvestHeld() const noexcept {
    if (hoeStep_!=HoeStep::ShelfChecked) return false;
    const auto* last=practiceEconomy_.GetLastStoredHarvest();
    if (!last || !last->saleProtected) return false;
    const auto desk=ReadPracticeDesk();
    return desk.stage==FarmContestSubmissionSystem::EntryStage::Held && desk.recordId==last->id;
}
bool FarmCanalLessonSystem::OpenPracticeDesk() {
    using Stage=FarmContestSubmissionSystem::EntryStage;
    if (hoeStep_!=HoeStep::ShelfChecked) return false;
    const auto desk=ReadPracticeDesk();
    const auto* last=practiceEconomy_.GetLastStoredHarvest();
    if (!last || last->id!=desk.recordId || (desk.stage!=Stage::Held && desk.stage!=Stage::Nominated)) return false;
    hoeStep_=HoeStep::ContestDesk; return true;
}
bool FarmCanalLessonSystem::ClosePracticeDesk() {
    if (hoeStep_!=HoeStep::ContestDesk || ReadPracticeDesk().stage==FarmContestSubmissionSystem::EntryStage::Submitted) return false;
    hoeStep_=HoeStep::ShelfChecked; return true;
}
bool FarmCanalLessonSystem::SetPracticeReservation(int id,bool reserve,std::uint64_t generation) {
    using Stage=FarmContestSubmissionSystem::EntryStage;
    if (hoeStep_!=(reserve ? HoeStep::ContestDesk : HoeStep::ShelfChecked)) return false;
    const auto desk=ReadPracticeDesk();
    if (desk.recordId!=id || desk.stage!=(reserve ? Stage::Held : Stage::Nominated)) return false;
    return tools_.CommitContestReservation(practiceEconomy_,id,reserve,generation);
}
bool FarmCanalLessonSystem::AdvanceToContestDay() {
    if (hoeStep_!=HoeStep::ContestDesk) return false;
    const auto desk=ReadPracticeDesk();
    if (desk.stage!=FarmContestSubmissionSystem::EntryStage::Nominated || desk.entry.contestDay<=practiceDay_) return false;
    practiceDay_=desk.entry.contestDay;
    hoeStep_=HoeStep::ShelfChecked;
    return true;
}
bool FarmCanalLessonSystem::ReviewSubmission(int id,std::uint64_t generation) {
    if (hoeStep_!=HoeStep::ContestDesk ||
        FarmContestSubmissionSystem::Evaluate(practiceEconomy_,practiceDay_)!=FarmContestSubmissionStatus::Ready ||
        !FarmContestSubmissionSystem::MatchReservation(practiceEconomy_,id,generation)) return false;
    pendingId_=id; pendingGeneration_=generation;
    hoeStep_=HoeStep::ConfirmSubmission;
    return true;
}
bool FarmCanalLessonSystem::FinishSubmission(bool confirm) {
    if (hoeStep_!=HoeStep::ConfirmSubmission) return false;
    const bool success=!confirm || tools_.CommitContestSubmission(practiceEconomy_,practiceDay_,pendingId_,pendingGeneration_);
    pendingId_=0; pendingGeneration_=0;
    hoeStep_=HoeStep::ContestDesk;
    return success;
}
int FarmCanalLessonSystem::FiledContestIndex() const noexcept {
    if (hoeStep_==HoeStep::ContestDesk) {
        const auto& results=practiceEconomy_.GetContestResults();
        for (std::size_t i=0;i<results.size();++i)
            if (results[i].contestDay==practiceDay_) return static_cast<int>(i);
    }
    return -1;
}
bool FarmCanalLessonSystem::BeginTomatoHeightPractice() {
    const auto filed=FiledContestIndex();
    const auto ideal=tools_.IdealSeedHeight(CropType::Tomato);
    if (filed<0 || practiceEconomy_.GetContestResults()[filed].harvest.quality.crop!=CropType::Tomato ||
        !ideal || *ideal>tools_.MaximumAllowedHeight()) return false;
    constexpr std::array beds{kHarvestExample,kWorkTile-1,kHarvestExample+kWidth};
    std::array<FarmTile,beds.size()> prepared{};
    for (std::size_t i=0;i<beds.size();++i) {
        const auto* tile=grid_.GetTile(beds[i]);
        if (!tile || tile->state==FarmTileState::Planted || tile->feature!=FarmTileFeature::None) return false;
        prepared[i]=*tile;
        prepared[i].state=FarmTileState::Tilled;
        prepared[i].heightLevel=i==0 ? (*ideal==0 ? 1 : *ideal-1) : *ideal;
        if (!FarmGrid::IsValidTile(prepared[i])) return false;
    }
    // All writes below were validated against this private, unchanged practice board.
    if (!practiceEconomy_.AddSeed(CropType::Tomato)) return false;
    for (std::size_t i=0;i<beds.size();++i) grid_.SetTile(beds[i],prepared[i]);
    grid_.SetSelectedIndex(kHarvestExample);
    target_=-1;
    hoeStep_=HoeStep::EquipTomato;
    return true;
}
void FarmCanalLessonSystem::FocusTomatoBed(int index) {
    if (hoeStep_==HoeStep::ChooseTomatoBed)
        target_=grid_.SetSelectedIndex(index) ? index : -1;
}
bool FarmCanalLessonSystem::SetPracticeSpeed(int speed) noexcept {
    if (!ShowsPracticeSpeed() || hoeStep_==HoeStep::SpeedDone || (speed!=1 && speed!=2 && speed!=4)) return false;
    practiceSpeed_=speed;
    if (hoeStep_==HoeStep::TomatoPlanted && speed>1) hoeStep_=HoeStep::WatchTomato;
    else if (hoeStep_==HoeStep::RestoreSpeed && speed==1) hoeStep_=HoeStep::SpeedDone;
    return true;
}
void FarmCanalLessonSystem::ObserveTomatoGrowth(float seconds,const FarmGrowthSystem& growth) {
    if (hoeStep_!=HoeStep::WatchTomato || !growth.Update(grid_,seconds,static_cast<float>(practiceSpeed_))) return;
    const auto* plant=grid_.GetTile(target_);
    if (plant && plant->crop==CropType::Tomato && plant->growth>=kFarmGrowthStageGrowingMinimum)
        hoeStep_=practiceSpeed_==1 ? HoeStep::SpeedDone : HoeStep::RestoreSpeed;
}
bool FarmCanalLessonSystem::OpenPracticeShop() {
    if (hoeStep_!=HoeStep::FindShop) return false;
    practiceShop_.Open(CropType::Carrot); hoeStep_=HoeStep::BuySeed; return true;
}
bool FarmCanalLessonSystem::ReviewSeed() {
    return hoeStep_==HoeStep::BuySeed && practiceEconomy_.GetSeedCount(CropType::Carrot)==0 &&
        practiceShop_.BeginConfirmation(practiceEconomy_);
}
bool FarmCanalLessonSystem::PaySeed() {
    return hoeStep_==HoeStep::BuySeed && practiceShop_.Confirm(practiceEconomy_).Succeeded();
}
void FarmCanalLessonSystem::ClosePracticeShop() {
    if (hoeStep_!=HoeStep::BuySeed) return;
    practiceShop_.Close();
    hoeStep_=practiceEconomy_.GetSeedCount(CropType::Carrot)>0 ? HoeStep::EquipBag : HoeStep::FindShop;
}
void FarmCanalLessonSystem::Equip(FarmTool tool) {
    if (tool<FarmTool::Hoe || tool>FarmTool::Harvest) return;
    if (hoeStep_==HoeStep::Equip || hoeStep_==HoeStep::Till) {
        hoeStep_=tool==FarmTool::Hoe ? HoeStep::Till : HoeStep::Equip;
    } else if (hoeStep_==HoeStep::EquipBag || hoeStep_==HoeStep::Sow) {
        hoeStep_=tool==FarmTool::Seed ? HoeStep::Sow : HoeStep::EquipBag;
    } else if (hoeStep_==HoeStep::EquipCan || hoeStep_==HoeStep::WaterBed) {
        hoeStep_=tool==FarmTool::Water ? HoeStep::WaterBed : HoeStep::EquipCan;
    } else if (hoeStep_==HoeStep::EquipBasket || hoeStep_==HoeStep::PickRipe) {
        hoeStep_=tool==FarmTool::Harvest ? HoeStep::PickRipe : HoeStep::EquipBasket;
    } else if (hoeStep_==HoeStep::EquipTomato || hoeStep_==HoeStep::ChooseTomatoBed) {
        hoeStep_=tool==FarmTool::Seed ? HoeStep::ChooseTomatoBed : HoeStep::EquipTomato;
    } else if (work_==FieldStep::None || work_==FieldStep::Done) return;
    equipment_.SetTool(tool); rejected_=false;
}
void FarmCanalLessonSystem::CycleFieldTool(int step) {
    if (hoeStep_!=HoeStep::Equip && hoeStep_!=HoeStep::Till && hoeStep_!=HoeStep::EquipBag && hoeStep_!=HoeStep::Sow &&
        hoeStep_!=HoeStep::EquipCan && hoeStep_!=HoeStep::WaterBed && hoeStep_!=HoeStep::EquipBasket && hoeStep_!=HoeStep::PickRipe &&
        hoeStep_!=HoeStep::EquipTomato && hoeStep_!=HoeStep::ChooseTomatoBed && (work_==FieldStep::None || work_==FieldStep::Done)) return;
    equipment_.CycleTools(step);
    Equip(HeldTool());
}
bool FarmCanalLessonSystem::WorkAt(int index,FarmToolActionResult* hoeReceipt) {
    const auto held=HeldTool();
    if (hoeStep_==HoeStep::ChooseTomatoBed && held==FarmTool::Seed) {
        if (!grid_.SetSelectedIndex(index) ||
            tools_.InspectSeedBed(grid_,index,CropType::Tomato,practiceEconomy_)!=FarmToolActionSystem::SeedBed::Ready) return false;
        const auto result=tools_.ApplyToolDetailed(grid_,held,CropType::Tomato,practiceEconomy_,practiceDay_);
        if (!result.Succeeded()) return false;
        if (hoeReceipt) *hoeReceipt=result;
        target_=index; hoeStep_=HoeStep::TomatoPlanted;
        return true;
    }
    if (hoeStep_!=HoeStep::Off) {
        const bool sow=hoeStep_==HoeStep::Sow && held==FarmTool::Seed;
        if ((!sow && (hoeStep_!=HoeStep::Till || held!=FarmTool::Hoe)) || index!=target_ || !grid_.SetSelectedIndex(index)) return false;
        const auto receipt=tools_.ApplyToolDetailed(grid_,held,CropType::Carrot,practiceEconomy_,kPracticeDay);
        if (!receipt.Succeeded()) return false;
        if (hoeReceipt) *hoeReceipt=receipt;
        hoeStep_=sow ? HoeStep::SowReveal : HoeStep::Reveal; hoeSeconds_=0;
        return true;
    }
    if (work_==FieldStep::None || work_==FieldStep::Done) return false;
    rejected_=true;
    const bool pick=held==FarmTool::Harvest && !picked_;
    const bool till=held==FarmTool::Hoe && work_==FieldStep::Till;
    const bool sow=held==FarmTool::Seed && work_==FieldStep::Sow;
    const bool water=held==FarmTool::Water && work_==FieldStep::Water && index==seedBed_;
    if (!(pick || till || sow || water) || !grid_.SetSelectedIndex(index) ||
        !tools_.ApplyToolDetailed(grid_,held,CropType::Carrot,practiceEconomy_,kPracticeDay).Succeeded()) return false;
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
