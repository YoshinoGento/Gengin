#include "farm/system/FarmBedMeter.h"
#include "farm/system/FarmCanalLessonSystem.h"
#include "farm/system/FarmContestSubmissionSystem.h"
#include "farm/system/FarmContestPresentationSystem.h"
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

void HoePractice() {
    FarmCanalLessonSystem lesson;
    using H=FarmCanalLessonSystem::HoeStep;
    for (bool wheel:{false,true}) {
        Check(lesson.Begin(true) && lesson.HoePractice()==H::Equip && lesson.HeldTool()==FarmTool::Water,"fresh practice starts unequipped");
        const int bed=lesson.Target(), other=bed+1;
        Check(!lesson.WorkAt(bed),"clicking the bed before equipping is not completion");
        if (wheel) lesson.CycleFieldTool(-1); else lesson.Equip(FarmTool::Hoe);
        Check(lesson.HoePractice()==H::Till,"wheel and icon both arm the real hoe");
        lesson.Equip(FarmTool::Water);
        Check(lesson.HoePractice()==H::Equip && !lesson.WorkAt(bed),"changing away disarms");
        lesson.Equip(FarmTool::Hoe);
        Check(!lesson.WorkAt(other) && !lesson.WorkAt(-1) && lesson.Board().GetTile(other)->state==FarmTileState::Empty,"wrong tile unchanged");
        FarmToolActionResult receipt{};
        Check(lesson.WorkAt(bed,&receipt) && receipt.Succeeded() && receipt.tileIndex==bed &&
            lesson.Board().GetTile(bed)->state==FarmTileState::Tilled && !lesson.WorkAt(bed),"one committed till");
        lesson.Tick(.1f);
        Check(lesson.HoePractice()==H::Reveal,"result visible before tips");
        lesson.Tick(1.f); lesson.Tick(.5f);
        const auto frame=lesson.FilmFrame();
        lesson.Tick(3.f);
        Check(lesson.HoePractice()==H::Tips && frame==6 && lesson.FilmFrame()==frame,"clip advances and wraps");
        const auto carrot=CropType::Carrot;
        const int money=lesson.Economy().GetMoney(), price=lesson.Economy().GetSeedPrice(carrot);
        Check(!lesson.OpenPracticeShop() && lesson.ContinueToSeeds() && lesson.OpenPracticeShop(),"shop follows the hoe tip");
        Check(!lesson.PaySeed() && lesson.ReviewSeed(),"quote before payment");
        lesson.CancelSeedQuote(); lesson.ClosePracticeShop();
        Check(lesson.HoePractice()==H::FindShop && lesson.Economy().GetMoney()==money && !lesson.WorkAt(bed),"cancel is not purchase");
        Check(lesson.OpenPracticeShop() && lesson.ReviewSeed() && lesson.PaySeed() && !lesson.PaySeed() && !lesson.ReviewSeed(),"one payment");
        Check(lesson.Economy().GetSeedCount(carrot)==1 && lesson.Economy().GetMoney()==money-price,"practice economy charged");
        lesson.ClosePracticeShop();
        Check(lesson.HoePractice()==H::EquipBag && !lesson.WorkAt(bed),"no automatic equipping");
        lesson.Equip(FarmTool::Seed); lesson.Equip(FarmTool::Water);
        Check(lesson.HoePractice()==H::EquipBag,"changing away disarms seed");
        if (wheel) lesson.CycleFieldTool(1); else lesson.Equip(FarmTool::Seed);
        Check(lesson.HoePractice()==H::Sow && !lesson.WorkAt(other) && lesson.Economy().GetSeedCount(carrot)==1,"wrong bed does not consume seed");
        Check(lesson.WorkAt(bed,&receipt) && receipt.Succeeded() && receipt.tool==FarmTool::Seed && !lesson.WorkAt(bed) &&
            lesson.Board().GetTile(bed)->crop==carrot && lesson.Economy().GetSeedCount(carrot)==0,"real sow on the tilled bed");
        lesson.Tick(1.f); lesson.Tick(.5f);
        Check(lesson.HoePractice()==H::SeedTips && lesson.FilmFrame()==6,"seed tip after successful sow");
        FarmRules rules{};
        if (wheel) rules.carrotGrowth.goodMoistureMinimum=.25f;
        FarmGrowthSystem growth; growth.Initialize(rules);
        Check(lesson.ContinueToWater() && !lesson.PinsWaterMeter() && !lesson.ReadWaterAt(other,growth) &&
            !lesson.ReadWaterAt(-1,growth) && !lesson.PourAt(bed,growth,receipt),"water lesson starts by finding the planted bed");
        Check(lesson.ReadWaterAt(bed,growth) && lesson.PinsWaterMeter() && !lesson.FinishWater(),"reading alone does not water");
        lesson.Equip(FarmTool::Water); lesson.Equip(FarmTool::Hoe);
        Check(!lesson.PourAt(bed,growth,receipt),"wrong tool does not water");
        if (wheel) lesson.CycleFieldTool(1); else lesson.Equip(FarmTool::Water);
        Check(!lesson.PourAt(other,growth,receipt) && !lesson.FinishWater() && lesson.NeedsMoreWaterHint(),"wrong bed or finishing dry is not success");
        int count=0;
        for (;count<12 && lesson.HoePractice()==H::WaterBed;++count) {
            const float before=lesson.Moisture();
            Check(lesson.PourAt(bed,growth,receipt) && receipt.tool==FarmTool::Water &&
                receipt.moistureBefore==before && receipt.moistureAfter==lesson.Moisture(),"one real watering receipt");
            const auto meter=ReadBedMeter(lesson.Board(),bed,growth,lesson.Tools(),lesson.Economy());
            Check(meter && meter->moisture==receipt.moistureAfter && meter->growthStep==0 && !meter->excess &&
                (meter->lowMoisture==(lesson.HoePractice()==H::WaterBed)),"display and completion share the crop profile");
        }
        const float damp=lesson.Moisture();
        Check(count==(wheel ? 3 : 4) && !lesson.PourAt(bed,growth,receipt) && lesson.Moisture()==damp &&
            lesson.FinishWater() && !lesson.PinsWaterMeter() && !lesson.FinishWater(),"stop at the crop's good range, not a full ring");
        lesson.Tick(.5f); lesson.Tick(3.f);
        Check(lesson.HoePractice()==H::WaterTips && lesson.FilmFrame()==6,"watering tips loop after finishing");
        std::cout<<"watering practice: "<<count<<" pours, soil="<<damp<<", growth=0\n";
        const int ripe=lesson.kHarvestExample;
        Check(ripe!=bed && lesson.Economy().GetHarvestRecordCount()==0 && !lesson.OpenHarvestTips() &&
            lesson.BeginHarvestPractice() && !lesson.BeginHarvestPractice(),"one separate harvest example per practice");
        const auto meterAt=[&](int i){return ReadBedMeter(lesson.Board(),i,growth,lesson.Tools(),lesson.Economy(),lesson.kPracticeDay);};
        const auto young=meterAt(bed), mature=meterAt(ripe);
        Check(young && young->growthStep==0 && !young->harvestable && mature && mature->harvestable &&
            mature->growthStep==FarmBedMeter::kFullStep && !lesson.PickAt(ripe,receipt),"compare actual readiness before choosing the basket");
        if (wheel) { lesson.CycleFieldTool(1); lesson.CycleFieldTool(1); } else lesson.Equip(FarmTool::Harvest);
        Check(lesson.HoePractice()==H::PickRipe && !lesson.PickAt(-1,receipt) && !lesson.PickAt(bed,receipt) &&
            receipt.status==FarmToolActionStatus::NotReady && lesson.Rejected() && lesson.Economy().GetHarvestRecordCount()==0,
            "immature carrot stays on the bed; no produce added");
        lesson.Equip(FarmTool::Water);
        Check(!lesson.PickAt(ripe,receipt),"changing away disarms basket");
        lesson.Equip(FarmTool::Harvest);
        Check(lesson.PickAt(ripe,receipt) && receipt.harvestedTile && receipt.harvestedTile->crop==CropType::Tomato &&
            !lesson.PickAt(ripe,receipt) && lesson.Economy().GetHarvestRecordCount()==1,"one real harvest");
        const auto* record=lesson.Economy().GetLastStoredHarvest();
        const auto soil=meterAt(ripe);
        Check(record && record->quality.crop==CropType::Tomato && record->quantity==1 && record->harvestedDay==lesson.kPracticeDay &&
            soil && soil->growthStep<0 && !soil->harvestable && lesson.Moisture()==damp &&
            lesson.Board().GetTile(bed)->growth==0.f && lesson.Economy().GetMoney()==money-price,"soil, wallet and stored specimen agree");
        Check(lesson.OpenHarvestTips() && !lesson.OpenHarvestTips(),"tips only after harvest");
        lesson.Tick(.5f); lesson.Tick(3.f);
        Check(lesson.HoePractice()==H::HarvestTips && lesson.FilmFrame()==6,"harvest film loops");
        Check(!lesson.OpenPracticeShelf() && lesson.ReturnFromHarvestTips() && lesson.OpenPracticeShelf(),"return to the field before opening storage");
        const auto shelf=lesson.ReadPracticeShelf();
        Check(shelf.count==1 && shelf.selectedSlot==-1 && shelf.records[0].id==record->id &&
            shelf.records[0].quality.crop==CropType::Tomato,"the actual harvest is on the shelf, not preselected");
        FarmHarvestDisplaySystem mainShelf;
        Check(mainShelf.Read(lesson.Economy(),lesson.kPracticeDay).selectedSlot==0,"campaign keeps its initial selection");
        Check(!lesson.SetPracticeProtection(record->id,true,shelf.generation),"opening a shelf cannot hold an unselected tomato");
        Check(!lesson.InspectStoredHarvest(record->id+1,shelf.generation) &&
            !lesson.InspectStoredHarvest(record->id,shelf.generation+1) && lesson.HoePractice()==H::Shelf &&
            lesson.ClosePracticeShelf() && !lesson.InspectStoredHarvest(record->id,shelf.generation),"wrong item, stale request or closing is not inspection");
        Check(lesson.OpenPracticeShelf() && lesson.ReadPracticeShelf().selectedSlot==-1 &&
            lesson.InspectStoredHarvest(record->id,shelf.generation) && lesson.HoePractice()==H::ShelfChecked,"explicit selection confirms the stored tomato");
        const auto checked=lesson.ReadPracticeShelf();
        Check(checked.selectedSlot==0 && checked.records[0].quantity==1 && checked.records[0].harvestedDay==lesson.kPracticeDay &&
            lesson.Economy().GetInventoryGeneration()==shelf.generation && !checked.records[0].saleProtected &&
            checked.reservationId==0 && !lesson.InspectStoredHarvest(record->id,shelf.generation),"inspection does not sell, reserve, or produce a second harvest");
        const int id=record->id;
        const auto generation=checked.generation;
        Check(record->quality.harvestSize.known && !lesson.PracticeHarvestHeld() && !lesson.OpenPracticeDesk() &&
            !lesson.SetPracticeProtection(id+1,true,generation) && !lesson.SetPracticeProtection(id,true,generation+1),
            "normal harvest size is known; stale and wrong requests do not protect");
        Check(lesson.SetPracticeProtection(id,true,generation) && lesson.PracticeHarvestHeld() &&
            !lesson.SetPracticeProtection(id,true,generation),"one protection commit makes a held candidate");
        const auto held=lesson.ReadPracticeShelf();
        const auto desk=FarmContestSubmissionSystem::InspectDesk(lesson.Economy(),lesson.kPracticeDay);
        Check(held.records[0].id==id && held.records[0].saleProtected && held.records[0].quantity==1 &&
            desk.stage==FarmContestSubmissionSystem::EntryStage::Held && desk.recordId==id &&
            held.reservationId==0 && lesson.Economy().PreviewSale(CropType::Tomato).soldCount==0,
            "the actual crop is protected from sale, not nominated or removed");
        for (const auto& entry:lesson.Economy().GetContestResults())
            Check(entry.contestDay==0,"holding must not create a contest result");
        Check(lesson.ClosePracticeShelf() && lesson.OpenPracticeShelf() && lesson.InspectStoredHarvest(id,held.generation) &&
            lesson.PracticeHarvestHeld() && lesson.SetPracticeProtection(id,false,held.generation) && !lesson.PracticeHarvestHeld() &&
            lesson.Economy().PreviewSale(CropType::Tomato).soldCount==1 &&
            lesson.SetPracticeProtection(id,true,held.generation),"reopening, releasing and holding again reflect current inventory");
        using Stage=FarmContestSubmissionSystem::EntryStage;
        const auto current=lesson.ReadPracticeShelf().generation;
        const int moneyAtDesk=lesson.Economy().GetMoney();
        Check(!lesson.SetPracticeReservation(id,true,current) && lesson.OpenPracticeDesk(),"booking requires the reception desk");
        const auto offered=lesson.ReadPracticeDesk();
        Check(!lesson.BeginTomatoHeightPractice() && !lesson.AdvanceToContestDay() && !lesson.ReviewSubmission(id,current),"an unbooked practice crop cannot start a follow-up, advance or file");
        Check(offered.stage==Stage::Held && offered.recordId==id && offered.entry.crop==CropType::Tomato &&
            offered.entry.contestDay==FarmContestEntrySystem::kContestDays.front() &&
            offered.entry.daysRemaining==offered.entry.contestDay-lesson.kPracticeDay &&
            lesson.Economy().GetContestReservationId()==0,"opening the desk only previews the actual crop and date");
        Check(!lesson.SetPracticeReservation(id+1,true,current) && !lesson.SetPracticeReservation(id,true,current+1) &&
            lesson.ClosePracticeDesk() && lesson.OpenPracticeDesk() && lesson.SetPracticeReservation(id,true,current),
            "the same current tomato can be booked after returning to reception");
        const auto booked=lesson.ReadPracticeShelf();
        Check(lesson.ReadPracticeDesk().stage==Stage::Nominated && booked.reservationId==id && booked.count==1 &&
            booked.records[0].saleProtected && booked.records[0].quantity==1 && lesson.Economy().GetMoney()==moneyAtDesk &&
            FarmContestSubmissionSystem::Evaluate(lesson.Economy(),lesson.kPracticeDay)==FarmContestSubmissionStatus::NotContestDay &&
            !lesson.SetPracticeReservation(id,true,booked.generation) && !lesson.SetPracticeReservation(id,false,booked.generation),
            "booking neither duplicates nor consumes the tomato, and is not a submission");
        for (const auto& result:lesson.Economy().GetContestResults()) Check(result.contestDay==0,"booking creates no receipt");
        Check(lesson.ClosePracticeDesk() && !lesson.SetPracticeReservation(id,false,booked.generation+1) &&
            lesson.SetPracticeReservation(id,false,booked.generation) && lesson.PracticeHarvestHeld() && lesson.OpenPracticeDesk() &&
            lesson.SetPracticeReservation(id,true,lesson.ReadPracticeShelf().generation) && lesson.ClosePracticeDesk() &&
            lesson.OpenPracticeDesk() && lesson.ReadPracticeDesk().stage==Stage::Nominated,"cancel keeps protection; a second visit remembers the booking");
        const auto ticket=lesson.Economy().GetInventoryGeneration();
        Check(!lesson.ReviewSubmission(id,ticket) && !lesson.FinishSubmission(true) && lesson.AdvanceToContestDay() &&
            lesson.PracticeDay()==offered.entry.contestDay && lesson.HoePractice()==H::ShelfChecked &&
            lesson.ReadPracticeShelf().reservationId==id && lesson.ReadPracticeShelf().records[0].harvestedDay==lesson.kPracticeDay,
            "skip only the practice calendar; keep the original reservation and harvest date");
        Check(!lesson.ReviewSubmission(id,ticket) && lesson.OpenPracticeDesk() && !lesson.AdvanceToContestDay() &&
            lesson.ReadPracticeDesk().entry.daysRemaining==0 && !lesson.ReviewSubmission(id+1,ticket) &&
            !lesson.ReviewSubmission(id,ticket+1) && lesson.ReviewSubmission(id,ticket),"open the day-of desk and review the exact reserved specimen");
        Check(lesson.PendingTomato() && lesson.PendingTomato()->id==id && lesson.ReadPracticeDesk().stage==Stage::Nominated &&
            lesson.Economy().GetContestResults()[0].contestDay==0 && lesson.FinishSubmission(false) && !lesson.PendingTomato() &&
            !lesson.FinishSubmission(true) && lesson.Economy().GetTotalCropCount()==1 && lesson.FiledContestIndex()<0,"review and cancel do not consume or file");
        Check(lesson.ReviewSubmission(id,ticket) && lesson.FinishSubmission(true) && !lesson.PendingTomato() &&
            lesson.ReadPracticeDesk().stage==Stage::Submitted && lesson.Economy().GetContestReservationId()==0 &&
            lesson.Economy().GetTotalCropCount()==0 && lesson.ReadPracticeShelf().count==0 &&
            lesson.Economy().GetMoney()==moneyAtDesk,"confirmation consumes exactly one tomato and produces a real receipt");
        const auto& filed=lesson.Economy().GetContestResults()[0];
        Check(filed.contestDay==offered.entry.contestDay && filed.harvest.id==id && filed.harvest.harvestedDay==lesson.kPracticeDay &&
            filed.harvest.quality.crop==CropType::Tomato && filed.harvest.quality.harvestSize.multiplier==offered.entry.size.multiplier &&
            !lesson.FinishSubmission(true) && !lesson.ReviewSubmission(id,ticket) && !lesson.AdvanceToContestDay(),
            "receipt identifies the original harvest; no double filing or time travel");
        const auto inventoryAfterFiling=lesson.Economy().GetInventoryGeneration();
        const auto review=FarmContestComparisonSystem::Build(lesson.FiledContestIndex(),lesson.PracticeDay(),
            lesson.Economy().GetContestResults(),true,lesson.Tools().MaximumHarvestSize(filed.harvest.quality.crop));
        Check(review.valid && review.day==filed.contestDay && review.quality.crop==filed.harvest.quality.crop &&
            review.qualityPoints==filed.qualityPoints && review.sizePoints==filed.sizePoints &&
            review.target==kFarmStageRulesV1.front().passingPoints && review.passed==(review.total>=review.target),
            "practice shows the submitted tomato's scores and the normal contest verdict");
        FarmContestPresentationSystem show; show.Begin(review,false); show.Reveal();
        Check(show.SelectPage(1) && show.GetFrame().comparison.quality.score==filed.harvest.quality.score &&
            show.SelectPage(2) && show.GetFrame().comparison.grams==FarmContestComparisonSystem::ToGrams(CropType::Tomato,offered.entry.size.multiplier),
            "quality and size pages refer to the same filed harvest");
        show.Close(); show.Begin(review,true);
        Check(show.Complete() && show.GetFrame().comparison.total==filed.qualityPoints+filed.sizePoints &&
            lesson.Economy().GetInventoryGeneration()==inventoryAfterFiling && lesson.Economy().GetTotalCropCount()==0,"rereading does not resubmit");
        std::cout<<"Practice result: "<<review.grams<<"g, quality "<<review.qualityPoints<<"/60, size "<<review.sizePoints
            <<"/40, total "<<review.total<<"/100, line "<<review.target<<", passed="<<review.passed<<"\n";
        Check(review.qualityAdvice.focus==FarmQualityFocus::Terrain && review.qualityAdvice.lowestPercent==50 &&
            lesson.BeginTomatoHeightPractice() && !lesson.BeginTomatoHeightPractice() &&
            lesson.Economy().GetSeedCount(CropType::Tomato)==1,"terrain critique leads to one practice seed");
        const int lower=lesson.kHarvestExample, choice=wheel ? lower+lesson.kWidth : bed-1;
        Check(!lesson.WorkAt(choice),"must equip before sowing");
        lesson.Equip(FarmTool::Seed);
        Check(!lesson.WorkAt(-1) && !lesson.WorkAt(lower) && !lesson.WorkAt(bed) && !lesson.WorkAt(0) &&
            lesson.Economy().GetSeedCount(CropType::Tomato)==1 && lesson.HoePractice()==H::ChooseTomatoBed,
            "invalid, other height, occupied and bare sites consume no seed");
        FarmToolActionResult planted{};
        lesson.FocusTomatoBed(choice);
        Check(lesson.Target()==choice && lesson.Selection()==choice && lesson.Economy().GetSeedCount(CropType::Tomato)==1,
            "hover, field outline and readout follow the same bed without spending seed");
        lesson.FocusTomatoBed(-1);
        Check(lesson.Target()==-1 && lesson.Selection()==choice,"leaving the board clears hover but keeps keyboard selection");
        Check(lesson.WorkAt(choice,&planted) && planted.Succeeded() && planted.tileIndex==choice &&
            lesson.Board().GetTile(choice)->crop==CropType::Tomato &&
            lesson.Board().GetTile(choice)->heightLevel==lesson.Tools().IdealSeedHeight(CropType::Tomato) &&
            lesson.HoePractice()==H::TomatoPlanted && !lesson.WorkAt(choice) && !lesson.BeginTomatoHeightPractice() &&
            lesson.Economy().GetSeedCount(CropType::Tomato)==0 && lesson.Board().GetTile(bed)->crop==CropType::Carrot &&
            lesson.Economy().GetContestResults()[0].harvest.id==id && lesson.Economy().GetMoney()==moneyAtDesk,
            "either suitable bed accepts exactly one seed, preserving the carrot, receipt and money");
        lesson.ObserveTomatoGrowth(1.f,growth);
        Check(lesson.Board().GetTile(choice)->growth==0 && lesson.SetPracticeSpeed(1) && !lesson.SetPracticeSpeed(3) &&
            lesson.HoePractice()==H::TomatoPlanted,"no growth or completion before choosing fast playback");
        Check(lesson.SetPracticeSpeed(2),"start two-times practice");
        lesson.ObserveTomatoGrowth(0,growth);
        Check(lesson.Board().GetTile(choice)->growth==0,"a speed click alone does not advance the plant");
        for(int i=0;i<4;++i) lesson.ObserveTomatoGrowth(.05f,growth);
        Check(lesson.Board().GetTile(choice)->growth>0 && lesson.SetPracticeSpeed(4),"advance only the practice board");
        for(int i=0;i<1200 && lesson.HoePractice()==H::WatchTomato;++i) lesson.ObserveTomatoGrowth(.05f,growth);
        Check(lesson.HoePractice()==H::RestoreSpeed && lesson.Board().GetTile(choice)->growth>=kFarmGrowthStageGrowingMinimum &&
            lesson.SetPracticeSpeed(1) && lesson.HoePractice()==H::SpeedDone && !lesson.SetPracticeSpeed(4) &&
            lesson.Economy().GetContestResults()[0].harvest.id==id,"restore normal speed after real growth, without altering the contest receipt");
        Check(lesson.Begin(true) && lesson.FiledContestIndex()<0 && lesson.PracticeDay()==lesson.kPracticeDay && !lesson.OpenPracticeDesk() && !lesson.OpenPracticeShelf() &&
            lesson.ReadPracticeShelf().count==0 && lesson.Economy().GetContestResults()[0].contestDay==0,"restarting resets the practice date, shelf and receipt");
    }
    Check(lesson.Begin() && lesson.HoePractice()==H::Off && !lesson.SetPracticeSpeed(2) && lesson.PracticeSpeed()==1,"canal lesson remains separate");
    std::cout<<"PASS: hoe practice selection, target, commit, reveal, film loop and restart.\n";
}

void SowingEvidence() {
    Field f;
    constexpr auto crop=CropType::Carrot;
    FarmSowingLesson e;
    e.Bind(f.grid.GetGeneration());
    e.Bought({});
    Check(e.NeedsShopIntroduction() && !e.NeedsBagHint(crop) && !e.Independent(crop),"reading or cancel is not purchase");
    e.Bought(f.economy.BuySeed(crop));
    Check(!e.NeedsShopIntroduction(),"first paid purchase retires the shop outline");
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
        !e.NeedsBagHint(crop) && e.NeedsShopIntroduction(),"new document forgets previous session evidence");
    e.BeginFirstCrop(f.grid);
    const auto act=[&](int i,FarmTool tool){
        f.grid.SetSelectedIndex(i);
        const auto result=f.tools.ApplyToolDetailed(f.grid,tool,crop,f.economy);
        e.ObserveWork(result,f.grid);
        return result.Succeeded();
    };
    Check(!act(1,FarmTool::Seed) && e.FirstBed(f.grid)<0,"failed action cannot complete first crop");
    Check(act(1,FarmTool::Hoe) && e.FirstBed(f.grid)==1,"remember the chosen plot");
    Check(f.tools.Undo() && e.FirstBed(f.grid)<0,"undo invalidates a tilled target");
    Check(act(1,FarmTool::Hoe) && act(2,FarmTool::Hoe) && e.FirstBed(f.grid)==2,"can choose another plot");
    Check(f.economy.BuySeed(crop).Succeeded() && e.FirstBed(f.grid)==2,"payment preserves plot, not sowing");
    Check(act(1,FarmTool::Seed) && !e.GrowingFirstCrop(f.grid),"actual sowing on a different bed counts");
    e.BeginFirstCrop(f.grid);
    Check(f.grid.Initialize(3,1) && !e.GrowingFirstCrop(f.grid) && e.FirstBed(f.grid)<0,"old farm cannot guide new plot");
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
    HoePractice();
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
