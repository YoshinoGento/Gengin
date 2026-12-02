#include "farm/system/FarmBedMeter.h"
#include "farm/system/FarmCanalLessonSystem.h"
#include "farm/system/FarmHomeIntake.h"
#include "farm/system/FarmNextGoalSystem.h"
#include "farm/system/FarmMoldSystem.h"
#include "farm/system/FarmSowingLesson.h"
#include "farm/system/FarmProgressLessons.h"
#include "farm/system/FarmDiseaseLessons.h"
#include "farm/system/FarmFungicideSystem.h"

#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
using namespace farm;

void Check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

struct Field {
    FarmGrid grid;
    FarmEconomySystem economy;
    FarmGrowthSystem growth;
    FarmToolActionSystem tools;
    explicit Field(const FarmRules& rules = {}) {
        Check(grid.Initialize(3, 1), "initialize grid");
        economy.Initialize(rules);
        growth.Initialize(rules);
        tools.Initialize(rules);
    }
    auto Read(int index) const { return ReadBedMeter(grid, index, growth, tools, economy); }
    void Put(int index, const FarmTile& tile) { Check(grid.SetTile(index, tile), "install valid tile"); }
};

FarmTile Plant(CropType crop, float moisture, float growth) {
    FarmTile tile;
    tile.state = FarmTileState::Planted;
    tile.crop = crop;
    tile.moisture = moisture;
    tile.growth = growth;
    return tile;
}

void ProfilesAndSteps() {
    FarmRules rules;
    rules.carrotGrowth.goodMoistureMaximum = 0.88f; // A non-default profile exposes hard-coded water bands.
    Field f(rules);
    for (const auto crop : {CropType::TestCrop, CropType::Carrot, CropType::Tomato, CropType::Pumpkin}) {
        const auto maxGood = f.growth.Evaluate(Plant(crop, 0, 0)).goodMoistureMaximum;
        auto tile = Plant(crop, maxGood, 0);
        for (float moisture : {0.f, 0.25f, maxGood, 1.f}) {
            auto probe = Plant(crop, moisture, 0.462f);
            f.Put(0, probe);
            const auto status = f.growth.Evaluate(probe).moistureStatus;
            Check(f.Read(0)->lowMoisture == (status == FarmMoistureStatus::Dry || status == FarmMoistureStatus::Low),
                "dry cue must follow the actual crop profile");
        }
        for (int step = 0; step < 20; ++step) {
            tile.growth = (step + 0.5f) / 20.0f;
            f.Put(1, tile);
            const auto meter = f.Read(1).value();
            Check(meter.growthStep == step && !meter.harvestable, "immature bin");
            Check(meter.moisture == maxGood && !meter.excess, "upper good boundary is inclusive");
        }
        for (int step = 1; step <= FarmBedMeter::kFullStep; ++step) {
            const float edge = static_cast<float>(step) / FarmBedMeter::kFullStep;
            for (const float v : {std::nextafter(edge, 0.f), edge, std::nextafter(edge, 1.f)}) {
                tile.growth = v;
                f.Put(1, tile);
                const auto m = f.Read(1).value();
                Check(m.growthStep == (v < edge ? step-1 : step) && m.harvestable == (v == 1.f),
                    "boundary and adjacent floats must not enter the next bin early");
            }
        }
        tile.moisture = std::nextafter(maxGood, 1.0f);
        tile.growth = std::nextafter(1.0f, 0.0f);
        f.Put(1, tile);
        const auto last = f.Read(1).value();
        Check(last.moisture == tile.moisture && last.excess && last.growthStep == 19 && !last.harvestable,
            "above crop-specific boundary, one float below maturity");
    }
    Check(f.grid.GetSelectedIndex() == 0 && !f.tools.GetHistory().CanUndo(), "reading focus changed selection/history");
}

void CoachAndRemoval() {
    Field f;
    const int bed = 2;
    Check(!f.Read(-1) && !f.Read(f.grid.GetTileCount()), "invalid index");
    FarmTile soil;
    soil.moisture = 0.375f;
    f.Put(bed, soil);
    const auto bare = f.Read(bed).value();
    Check(bare.moisture == soil.moisture && bare.growthStep == -1 && !bare.excess && !bare.harvestable,
        "untilled soil still reports moisture");
    soil.state = FarmTileState::Tilled;
    soil.moisture = 0.6f;
    f.Put(bed, soil);
    const auto generation = f.grid.GetGeneration();
    const auto hint = [&] { return home::SeedForBed(f.grid, bed, generation, f.tools, f.economy, CropType::Carrot); };
    Check(hint().step == home::Step::BuySeed, "coach recommends seed purchase");
    const auto unplanted = f.Read(hint().tile).value();
    Check(unplanted.moisture == soil.moisture && unplanted.growthStep == -1 &&
        !unplanted.harvestable && !unplanted.excess, "buy hint must not fabricate crop progress");
    Check(f.economy.BuySeed(CropType::Carrot).Succeeded() && hint().step == home::Step::Sow, "coach ready to sow");
    Check(f.Read(hint().tile).value().growthStep == -1 && f.grid.GetSelectedIndex() != bed,
        "coach focus is not the selected tile");
    Check(f.grid.SelectTile(bed) && f.tools.ApplyTool(f.grid, FarmTool::Seed, CropType::Carrot, f.economy), "sow");
    Check(f.Read(bed).value().growthStep == 0, "actual seed starts at zero");
    Check(f.tools.Undo() && f.Read(bed).value().growthStep == -1, "removed seed must not linger");
    soil.state = FarmTileState::Watered;
    f.Put(bed, soil);
    Check(f.Read(bed).value().growthStep == -1, "legacy watered soil");
    soil.repellentPlant = true;
    f.Put(bed, soil);
    Check(!f.Read(bed), "repellent plant is not a crop bed");
    for (auto feature : {FarmTileFeature::Canal, FarmTileFeature::WaterSource}) {
        FarmTile channel;
        channel.feature = feature;
        f.Put(bed, channel);
        Check(!f.Read(bed), "water feature is not soil");
    }
    f.Put(bed, Plant(CropType::None, 0, 0));
    Check(!f.Read(bed), "planted state without a crop");
    Check(f.grid.Initialize(1, 1) && !f.Read(bed) && hint().step == home::Step::None,
        "removed focus after board replacement");
}

void InvalidSamples() {
    Field f;
    const auto planted = Plant(CropType::Carrot, 0.5f, 0.5f);
    f.Put(0, planted);
    for (float invalid : {-0.01f, 1.01f, (std::numeric_limits<float>::infinity)(),
        -(std::numeric_limits<float>::infinity)(), (std::numeric_limits<float>::quiet_NaN)()}) {
        for (auto field : {&FarmTile::moisture, &FarmTile::growth}) {
            auto bad = planted;
            bad.*field = invalid;
            Check(!f.grid.SetTile(0, bad), "grid must reject invalid input");
            // Fault injection into a non-const fixture: public writes cannot reach this reader guard.
            const_cast<FarmTile&>(*f.grid.GetTile(0)) = bad;
            Check(!f.Read(0), "invalid sample must not become a meter or integer step");
            f.Put(0, planted);
        }
    }
}

void MoistureGrowthAndMold() {
    Field f;
    f.Put(0, Plant(CropType::Tomato, 1.0f, 0.0f));
    const float dt = f.growth.GetMaxUpdateDeltaTime();
    bool warned = false;
    for (int i = 0; i < static_cast<int>(std::ceil(FarmMoldState::kOnsetSeconds / dt)); ++i) {
        if (i != 0) Check(f.tools.ApplyTool(f.grid, FarmTool::Water, CropType::None, f.economy), "hand water");
        Check(f.Read(0).value().moisture == 1.0f, "meter sees actual refill");
        Check(f.growth.Update(f.grid, dt, 1), "growth tick");
        const auto& tile = *f.grid.GetTile(0);
        const auto m = f.Read(0).value();
        Check(m.moisture == tile.moisture && m.moisture < 1 && m.excess &&
            m.growthStep == static_cast<int>(tile.growth * 20) && !m.harvestable, "post-uptake progress");
        warned |= tile.mold.Phase() == MoldPhase::Warning;
    }
    auto sick = *f.grid.GetTile(0);
    Check(warned && sick.mold.Phase() == MoldPhase::Sick, "sustained excess must cause mold");
    sick.moisture = 0.55f;
    const float healthyGain = f.growth.Evaluate(Plant(CropType::Tomato, sick.moisture, 0)).growthPerSecond * dt;
    const float sickGain = f.growth.Evaluate(sick).growthPerSecond * dt;
    sick.growth = 0.5f - (healthyGain + sickGain) * 0.5f;
    f.Put(0, sick);
    auto healthy = sick;
    healthy.mold = {};
    f.Put(1, healthy);
    Check(f.growth.Update(f.grid, dt, 1), "compare actual recovery and healthy ticks");
    const auto recovering = f.Read(0).value();
    Check(f.grid.GetTile(0)->mold.Phase() == MoldPhase::Recovering && !recovering.excess &&
        recovering.growthStep == 9 && f.Read(1).value().growthStep == 10, "mold slows actual progress, not a timer");
    for (int i = 0; i <= static_cast<int>(std::ceil(FarmMoldSystem::kRecoverySeconds / dt)); ++i)
        Check(f.growth.Update(f.grid, dt, 1), "recovery tick");
    const auto& cured = *f.grid.GetTile(0);
    Check(cured.mold.Phase() == MoldPhase::Healthy && !f.Read(0)->excess &&
        f.Read(0)->moisture == cured.moisture &&
        f.growth.Evaluate(cured).growthPerSecond == f.growth.Evaluate(*f.grid.GetTile(1)).growthPerSecond,
        "actual recovery restores normal growth at matching moisture");
}

void HarvestGates() {
    Field f;
    f.Put(1, Plant(CropType::Carrot, 1.0f, std::nextafter(1.0f, 0.0f)));
    Check(f.Read(1).value().growthStep == 19 && f.growth.Update(f.grid, f.growth.GetMaxUpdateDeltaTime(), 1) &&
        IsHarvestReady(*f.grid.GetTile(1)), "real growth tick crosses maturity");
    const auto inventoryBefore = f.economy.CaptureSnapshot();
    const auto readGate = [&](bool allowed) {
        const auto m = f.Read(1).value();
        Check(m.growthStep == 20, "mature ring lost growth when inventory blocked harvest");
        Check(m.harvestable == allowed && m.storageBlocked == !allowed && m.excess && m.moisture == f.grid.GetTile(1)->moisture,
            "only harvest permission changes on the same mature, excess bed");
    };
    const auto quality = f.tools.EvaluateHarvestQuality(*f.grid.GetTile(1));
    readGate(true);
    Check(f.grid.GetSelectedIndex() == 0 && f.economy.GetHarvestRecordCount() == 0 &&
        !f.tools.GetHistory().CanUndo(), "ripe projection mutated live state");
    Check(f.grid.SelectTile(1), "select ripe plant for actual commit");
    for (std::size_t i = 0; i < FarmEconomySystem::kMaxHarvestRecords; ++i)
        Check(f.economy.AddHarvest(quality), "fill records");
    readGate(false);
    Check(f.tools.ApplyToolDetailed(f.grid, FarmTool::Harvest, CropType::None, f.economy).status ==
        FarmToolActionStatus::InventoryFull, "ripe but full: real tool rejection");
    FarmNextGoalContext coach;
    coach.waterAdvice = FarmWaterAdvice::Harvest;
    Check(FarmNextGoalSystem::Evaluate(FarmNextGoalSystem::Inspect(f.grid, f.economy, coach)).kind ==
        FarmNextGoalKind::InventoryFull, "coach reports the full inventory");
    enum class Limit { Id, Value, Count };
    for (auto limit : {Limit::Id, Limit::Value, Limit::Count}) {
        auto limits = inventoryBefore;
        constexpr int maxInt = (std::numeric_limits<int>::max)();
        if (limit == Limit::Id) limits.nextHarvestRecordId = maxInt;
        else {
            const int slot = ToCropSlot(CropType::Carrot);
            limits.cropCounts[slot] = limit == Limit::Count ? maxInt : 1;
            limits.cropValues[slot] = limit == Limit::Value ? maxInt : 1;
        }
        Check(f.economy.RestoreSnapshot(limits), "restore valid economy boundary");
        Check(f.tools.EvaluateTool(f.grid, 1, FarmTool::Harvest, CropType::None, &f.economy).Succeeded(),
            "economy boundary is not caught by tool preview");
        readGate(false);
        Check(!f.tools.ApplyTool(f.grid, FarmTool::Harvest, CropType::None, f.economy) &&
            f.economy.GetHarvestRecordCount() == 0 && IsHarvestReady(*f.grid.GetTile(1)), "failed commit must match meter");
    }
    Check(f.economy.RestoreSnapshot(inventoryBefore), "restore capacity");
    readGate(true);
    const auto reject = [&](const FarmCropQualityResult& q, int count, int day) {
        Check(!f.economy.CanAddHarvest(q, count, day) && !f.economy.AddHarvest(q, count, day) &&
            f.economy.GetHarvestRecordCount() == 0, "storage preflight and commit must both reject");
    };
    reject({}, 1, 0);
    reject(quality, 0, 0);
    reject(quality, 1, -1);
    reject(quality, (std::numeric_limits<int>::max)(), 0);
    Check(f.tools.ApplyTool(f.grid, FarmTool::Harvest, CropType::None, f.economy) &&
        f.economy.GetHarvestRecordCount() == 1 && f.Read(1).value().growthStep == -1, "successful harvest removes growth");
}

void PracticeBoardMeters() {
    using Lesson = FarmCanalLessonSystem;
    Lesson lesson;
    FarmGrowthSystem growth;
    growth.Initialize();
    const auto read = [&](int index) {
        return ReadBedMeter(lesson.Board(), index, growth, lesson.Tools(), lesson.Economy(), Lesson::kPracticeDay).value();
    };
    Check(lesson.Begin(), "practice: begin");
    const int tomato = lesson.Target();
    Check(lesson.Preview(Lesson::kGap) && lesson.WillReach() && lesson.Connect(), "practice: connect valid preview");
    constexpr int ticksPerSecond = 60;
    for (int tick = 0; tick < 10 * ticksPerSecond && lesson.State() == Lesson::Phase::Flowing; ++tick)
        lesson.Tick(1.0f / ticksPerSecond);
    Check(lesson.State() == Lesson::Phase::Reached && read(tomato).moisture >= lesson.Before() + Lesson::kNoticeableGain,
        "practice: target meter reflects delivered water");
    Check(lesson.BeginFieldWork(), "practice: start field work");
    const int carrot = lesson.Selection();
    Check(carrot != tomato && lesson.WorkAt(carrot), "practice: till separate seed bed");
    lesson.Equip(FarmTool::Seed);
    Check(lesson.WorkAt(carrot), "practice: sow");
    const auto sown = read(carrot);
    const auto* seed = lesson.Board().GetTile(carrot);
    Check(seed && seed->crop == CropType::Carrot && sown.moisture == seed->moisture &&
        sown.growthStep == 0 && !sown.harvestable, "practice: freshly sown carrot has no harvest cue");
    const auto ripe = read(tomato);
    const auto* fruit = lesson.Board().GetTile(tomato);
    Check(fruit && fruit->crop == CropType::Tomato && ripe.moisture == fruit->moisture &&
        ripe.growthStep == 20 && ripe.harvestable, "practice: other bed is a harvestable ripe tomato");

    lesson.Equip(FarmTool::Water);
    Check(lesson.WorkAt(carrot) && lesson.Selection() == carrot, "practice: watering must not reveal the ripe target");
    const auto watered = read(carrot);
    Check(watered.moisture > sown.moisture && lesson.Board().GetTile(carrot)->growth == 0.f,
        "practice: watering increases moisture, not growth");
    lesson.Equip(FarmTool::Harvest);
    Check(lesson.WorkAt(tomato) && lesson.Read().work == Lesson::FieldStep::Done, "practice: harvest tomato");
    const auto soil = read(tomato);
    const auto* bed = lesson.Board().GetTile(tomato);
    Check(bed && bed->state == FarmTileState::Tilled && bed->crop == CropType::None && soil.moisture == bed->moisture &&
        soil.growthStep == -1 && !soil.harvestable && !soil.excess, "practice: harvested bed shows only soil moisture");
    const auto remaining = read(carrot);
    Check(remaining.growthStep == 0 && !remaining.harvestable && remaining.moisture == watered.moisture,
        "practice: picking the tomato did not change the carrot");
    Check(lesson.Begin() && lesson.Preview(Lesson::kGap) && lesson.Connect(),"restart practice");
    for (int i=0;i<600 && lesson.State()==Lesson::Phase::Flowing;++i) lesson.Tick(1.f/60);
    Check(lesson.BeginFieldWork(),"second practice field");
    const auto wet=read(Lesson::kSecond);
    Check(wet.excess && !wet.harvestable && wet.growthStep>0 && wet.growthStep<20,"optional growing overwatered specimen");
    lesson.Equip(FarmTool::Harvest);
    Check(!lesson.WorkAt(Lesson::kSecond) && lesson.WorkAt(tomato) && !lesson.WorkAt(tomato),"early harvest once only");
    lesson.Equip(FarmTool::Hoe);
    Check(lesson.WorkAt(0),"self-selected other bed");
    lesson.Equip(FarmTool::Seed);
    Check(lesson.WorkAt(0),"sow alternate bed");
    lesson.Equip(FarmTool::Water);
    Check(!lesson.WorkAt(tomato) && lesson.WorkAt(0) && lesson.FieldWork()==Lesson::FieldStep::Done,
        "keep early success; never require the removed ripe plant");
}

void SowingEvidence() {
    Field f;
    constexpr auto crop=CropType::Carrot;
    FarmSowingLesson e;
    e.Bind(f.grid.GetGeneration());
    e.Bought({});
    Check(!e.NeedsBagHint(crop) && !e.Independent(crop),"reading or cancel is not purchase");
    e.Bought(f.economy.BuySeed(crop));
    e.ChooseTool(FarmTool::Seed);
    e.ChooseTile(0);
    e.Sown(f.tools.ApplyToolDetailed(f.grid,FarmTool::Seed,crop,f.economy),f.grid);
    Check(e.NeedsBagHint(crop) && !e.Independent(crop),"failed sow on raw soil is not success");
    Check(f.tools.ApplyTool(f.grid,FarmTool::Hoe,crop,f.economy),"till for guided example");
    auto success=f.tools.ApplyToolDetailed(f.grid,FarmTool::Seed,crop,f.economy);
    Check(success.Succeeded(),"accepted seed");
    e.GuidedSow(f.grid,0,crop);
    Check(!e.NeedsBagHint(crop) && !e.Independent(crop),"guided is not autonomous");
    Check(f.tools.Undo(),"undo seed");
    e.Sown(success,f.grid);
    Check(!e.Independent(crop),"removed target is not evidence");
    e.Sown(f.tools.ApplyToolDetailed(f.grid,FarmTool::Seed,crop,f.economy),f.grid);
    Check(e.Independent(crop) && !e.NeedsBagHint(crop),"normal tool plus chosen bed succeeds");
    Check(f.tools.Undo() && e.Independent(crop),"undo farm state, not acquired skill");
    Check(f.grid.Initialize(3,1) && e.Bind(f.grid.GetGeneration()) && !e.Independent(crop) &&
        !e.NeedsBagHint(crop),"new document forgets previous session evidence");
}

void UndoNewCrop() {
    constexpr auto crop=CropType::Tomato;
    FarmRules rules; rules.initialTomatoSeedCount=1;
    Field f(rules);
    FarmProgressLessons news; FarmSowingLesson use;
    const auto observe=[&](int day) {
        use.Bind(f.grid.GetGeneration());
        const auto access=FarmStageAccessSystem::Evaluate(day,true);
        FarmProgressLessons::Facts facts{};
        facts.generation=f.grid.GetGeneration(); facts.day=day; facts.staged=access.restricted;
        facts.tomato=access.Allows(crop); facts.pumpkin=access.Allows(CropType::Pumpkin);
        news.Observe(facts,use);
    };
    observe(10); observe(11);
    Check(news.Next()==FarmProgressLessons::Note::Tomato,"unread tomato offer");
    Check(f.tools.ApplyTool(f.grid,FarmTool::Hoe,crop,f.economy),"prepare independent bed");
    use.ChooseTile(f.grid.GetSelectedIndex()); use.ChooseTool(FarmTool::Seed);
    use.Sown(f.tools.ApplyToolDetailed(f.grid,FarmTool::Seed,crop,f.economy),f.grid); observe(11);
    Check(use.Independent(crop) && news.Next()==FarmProgressLessons::Note::None,"early sow suppresses unread offer");
    Check(f.tools.Undo() && f.grid.GetSelectedTile()->crop==CropType::None && f.economy.GetSeedCount(crop)==1,"undo restores empty bed and seed");
    observe(11);
    Check(use.Independent(crop) && !news.CropHint(crop,use) && news.Next()==FarmProgressLessons::Note::None,"undo must not replay tutorial");
    Check(f.grid.Initialize(3,1),"replace document"); observe(11);
    Check(!use.Independent(crop) && news.CropHint(crop,use) && news.Next()==FarmProgressLessons::Note::None,"replacing a farm is not undo");
}

void DiseaseLessons() {
    Field f;
    FarmDiseaseLessons lessons;
    FarmProgressLessons news;
    FarmSowingLesson sowing;
    FarmProgressLessons::Facts facts{};
    facts.generation=f.grid.GetGeneration(); facts.day=10; facts.staged=true;
    news.Observe(facts,sowing); facts.day=11; facts.tomato=true; news.Observe(facts,sowing);
    auto bed=Plant(CropType::Carrot,1.f,0.02f);
    bed.pests.warningDay=11;
    bed.mold={FarmMoldState::kOnsetSeconds,1.f,true,false};
    f.Put(0,bed); f.Put(1,bed);
    auto issues=lessons.Inspect(f.grid);
    using Note=FarmProgressLessons::Note;
    Check(issues.pests==2 && issues.urgent==0 && news.Next(issues.BlocksNews(true))==Note::None,"pests and mold defer stock");
    const auto old=f.grid.GetHealthRevision();
    Check(!FarmPestSystem::Cure(f.grid,0,10) && !lessons.Learned().pestCured,"wrong incident");
    Check(FarmPestSystem::Cure(f.grid,0,11),"cure first");
    lessons.Cured(f.grid);
    Check(!lessons.Current(f.grid,f.grid.GetGeneration(),old) && lessons.Inspect(f.grid).pests==1 && lessons.Learned().pestCured,"other warning survives and stale button invalid");
    Check(FarmPestSystem::Cure(f.grid,1,11),"cure second");
    Check(lessons.Inspect(f.grid).BlocksNews(true),"mold still urgent");
    const auto step=[&](float speed=1.f){
        FarmMoldTransitions changes;
        f.growth.Update(f.grid,0.1f,speed,&changes); lessons.AfterGrowth(f.grid,changes); return changes;
    };
    Check(f.tools.SetSelectedIrrigation(f.grid,false),"close actual intake");
    lessons.Closed(f.grid,0);
    Check(lessons.Learned().intakeClosed && !lessons.Learned().recoveryObserved,"closing is not recovery");
    Check(f.tools.Undo() && f.grid.GetTile(0)->irrigationEnabled && lessons.Learned().intakeClosed,"undo state not experience");
    Check(f.tools.SetSelectedIrrigation(f.grid,false),"close again"); step();
    Check(lessons.Inspect(f.grid).waiting==0 && lessons.Inspect(f.grid).urgent==1 && !lessons.Learned().recoveryObserved,"wet but easing");
    auto changing=*f.grid.GetTile(0); changing.irrigationEnabled=true; changing.moisture=1.f; f.Put(0,changing);
    step(); Check(lessons.Inspect(f.grid).urgent==0,"re-exposure restores current warning");
    changing=*f.grid.GetTile(0); changing.moisture=.45f; f.Put(0,changing);
    for(int i=0;i<70 && !lessons.Learned().recoveryObserved;++i){
        auto other=*f.grid.GetTile(1); other.moisture=1.f; f.Put(1,other); step(2.f);
    }
    Check(lessons.Learned().recoveryObserved && lessons.Inspect(f.grid).urgent==1 && lessons.ShowRecovery(f.grid,0),"actual recovery and other sick bed");
    f.Put(1,{}); Check(!lessons.Inspect(f.grid).BlocksNews(true) && news.Next()==Note::Tomato,"current stock resumes");
    bed.pests.warningDay=12; bed.mold={}; f.Put(1,bed);
    Check(lessons.Inspect(f.grid).pests==1 && lessons.Learned().pestCured,"recurrence not another lesson");
    FarmDiseaseLessons fresh; fresh.Bind(f.grid); f.Put(1,{}); f.Put(1,Plant(CropType::Carrot,.4f,0));
    step(); Check(!fresh.Learned().recoveryObserved && !lessons.ShowRecovery(f.grid,0),"retargeted receipt discarded");
    auto warning=*f.grid.GetTile(1); warning.mold={FarmMoldState::kWarningSeconds,.8f,false,false};
    f.Put(1,warning); fresh.Inspect(f.grid); f.Put(1,{}); f.Put(1,Plant(CropType::Carrot,.4f,0));
    FarmMoldTransitions receipt; f.growth.Update(f.grid,.1f,4.f,&receipt); fresh.AfterGrowth(f.grid,receipt);
    Check(!fresh.Learned().recoveryObserved && !fresh.Learned().pestCured,"removal and replant are not cures");
    auto stress=Plant(CropType::Carrot,1.f,0.01f);
    stress.mold={2.f,.98f,false,true};
    f.Put(2,stress); f.growth.Update(f.grid,.1f,1.f,&receipt);
    Check(f.grid.GetTile(2)->mold.Phase()==MoldPhase::Healthy && f.grid.GetTile(2)->mold.exposure>2.f &&
        receipt.recovered<0,"relapse below warning threshold is not healing");
    Check(f.economy.BuyFungicide(1).Succeeded(),"buy prevention");
    stress.mold={FarmMoldState::kOnsetSeconds,1.f,true,false}; f.Put(2,stress);
    Check(!FarmFungicideSystem::Apply(f.grid,2,f.economy) && f.economy.GetFungicideCount()==1 &&
        !fresh.Learned().preventionApplied,"medicine is not a cure");
    stress.mold={FarmMoldState::kWarningSeconds,1.f,false,false}; f.Put(2,stress);
    Check(FarmFungicideSystem::Apply(f.grid,2,f.economy),"prevention before onset");
    fresh.AppliedPrevention(f.grid); f.growth.Update(f.grid,.1f,1.f,&receipt); fresh.AfterGrowth(f.grid,receipt);
    Check(fresh.Learned().preventionApplied && !fresh.Learned().recoveryObserved && !f.economy.GetFungicideCount() &&
        f.grid.GetTile(2)->mold.protectedSeconds>0,"prevention not a natural recovery");
    Check(f.grid.Initialize(3,1),"load other farm"); lessons.Inspect(f.grid);
    Check(!lessons.Learned().intakeClosed && !lessons.Learned().pestCured && !lessons.Learned().recoveryObserved,"no experience transferred to another farm");
    std::cout<<"PASS: Phase 5 real growth and pest receipts, relapse, multi-bed warnings, Undo, deferred stock and stale targets.\n";
}

void DiseaseObserverCost() {
    FarmGrid grid; Check(grid.Initialize(5,6),"benchmark field");
    FarmDiseaseLessons lessons;
    auto bed=Plant(CropType::Pumpkin,1.f,.2f); bed.mold={FarmMoldState::kOnsetSeconds,1.f,true,false};
    Check(grid.SetTile(29,bed),"benchmark active bed");
    constexpr int samples=100000;
    for(int run=-1;run<3;++run) {
        int checksum=0;
        const auto start=std::chrono::steady_clock::now();
        for(int i=0;i<samples;++i){
            grid.SetSelectedIndex(i%30);
            checksum+=lessons.Inspect(grid).urgent;
        }
        const auto elapsed=std::chrono::steady_clock::now()-start;
        Check(checksum==29*samples,"benchmark observed correct bed");
        if(run>=0) std::cout<<"health_cached_selection_ns="<<std::chrono::duration<double,std::nano>(elapsed).count()/samples<<"\n";
    }
}

void HarvestCommandArguments() {
    for (auto crop : {CropType::TestCrop, CropType::Carrot, CropType::Tomato, CropType::Pumpkin}) {
        for (int day : {-1, 0, 1, 10}) {
            Field f;
            f.Put(0, Plant(crop, 0.5f, 1.0f));
            const auto m = ReadBedMeter(f.grid, 0, f.growth, f.tools, f.economy, day).value();
            Check(m.growthStep == 20 && m.harvestable == (day >= 0), "command date changes permission, not growth");
            if (day == 0) Check(m.harvestable == f.Read(0).value().harvestable, "undated compatibility");
            const auto result = f.tools.ApplyToolDetailed(f.grid, FarmTool::Harvest, crop, f.economy, day);
            Check(m.harvestable == result.Succeeded(), "dated meter and actual command disagree");
            if (m.harvestable) {
                const auto* record = f.economy.GetLastStoredHarvest();
                Check(record && record->quality.crop == crop && record->quantity == 1 && record->harvestedDay == day,
                    "actual harvest quantity and day");
            } else {
                Check(f.economy.GetHarvestRecordCount() == 0 && IsHarvestReady(*f.grid.GetTile(0)),
                    "rejected dated harvest must leave mature plant intact");
            }
        }
    }
}
} // namespace

int main() try {
    ProfilesAndSteps();
    CoachAndRemoval();
    InvalidSamples();
    MoistureGrowthAndMold();
    HarvestGates();
    HarvestCommandArguments();
    PracticeBoardMeters();
    SowingEvidence();
    UndoNewCrop();
    DiseaseLessons();
    DiseaseObserverCost();
    std::cout << "PASS: 4 profiles x 20 bins; bare soil, coach, removed targets and 10 invalid samples; "
                 "watering and mold; ripe ring stays 20 across storage limits; dated harvest parity (4 crops x 4 days); "
                 "live practice board: carrot 0, ripe tomato 20, picked bed -1.\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr << "FAIL: " << e.what() << '\n';
    return 1;
}
