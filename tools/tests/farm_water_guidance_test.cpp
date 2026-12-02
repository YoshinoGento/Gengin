#include "farm/system/FarmGrowthSystem.h"
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
void Require(bool value, const char* message) {
    if (!value) throw std::runtime_error(message);
}
}

int main() try {
    using farm::FarmWaterStatus;
    using farm::FarmTileState;
    FarmGrowthSystem growth;
    growth.Initialize();
    Require(!growth.AnalyzeWater(nullptr, {}, FarmWaterStatus::None).visible, "null selection");
    farm::FarmTile tile;
    for (auto feature : {farm::FarmTileFeature::Canal, farm::FarmTileFeature::WaterSource}) {
        tile.feature = feature;
        Require(!growth.AnalyzeWater(&tile, {}, FarmWaterStatus::None).visible, "non soil");
    }
    tile.feature = farm::FarmTileFeature::None;
    Require(growth.AnalyzeWater(&tile, {}, FarmWaterStatus::None).advice == FarmWaterAdvice::Till, "empty");
    for (auto state : {FarmTileState::Tilled, FarmTileState::Watered}) {
        tile.state = state; tile.moisture = 1;
        Require(growth.AnalyzeWater(&tile, {}, FarmWaterStatus::Available).advice == FarmWaterAdvice::Plant, "no drying promise without crop");
    }
    tile.state = FarmTileState::Planted;
    int cases = 0;
    for (auto crop : {farm::CropType::TestCrop, farm::CropType::Carrot, farm::CropType::Tomato, farm::CropType::Pumpkin})
    for (float speed : {0.0f, 1.0f, 2.0f, 4.0f})
    for (bool enabled : {false, true})
    for (auto supply : {FarmWaterStatus::None, FarmWaterStatus::Available, FarmWaterStatus::Retained,
        FarmWaterStatus::Waiting, FarmWaterStatus::Dry}) {
        tile.crop = crop; tile.irrigationEnabled = enabled; tile.growth = 0.25f;
        const bool available = enabled && (supply == FarmWaterStatus::Available || supply == FarmWaterStatus::Retained);
        const float strength = available ? 0.9f : 0.0f;
        const auto profile = growth.Evaluate(tile, crop, speed, strength);
        for (float moisture : {0.0f, profile.goodMoistureMinimum * 0.9f,
            profile.goodMoistureMinimum, profile.goodMoistureMaximum, 1.0f}) {
            tile.moisture = moisture;
            const auto forecast = growth.Evaluate(tile, crop, speed, strength);
            const auto guidance = growth.AnalyzeWater(&tile, forecast, supply);
            const auto expected = moisture < profile.goodMoistureMinimum
                ? (available ? FarmWaterAdvice::CheckSupply : FarmWaterAdvice::Water)
                : moisture > profile.goodMoistureMaximum
                ? (available ? FarmWaterAdvice::CloseIntake : FarmWaterAdvice::AvoidWater)
                : FarmWaterAdvice::Monitor;
            Require(guidance.visible && guidance.intakeClosed == !enabled, "intake projection");
            Require(guidance.supply == supply && guidance.advice == expected, "crop/speed/moisture advice");
            Require(guidance.HasExcessMoisture() == (moisture > profile.goodMoistureMaximum), "excess warning");
            Require(tile.moisture == moisture && tile.growth == 0.25f && tile.irrigationEnabled == enabled, "read only");
            ++cases;
        }
        tile.growth = 1;
        Require(growth.AnalyzeWater(&tile, growth.Evaluate(tile, crop, speed, strength), supply).advice == FarmWaterAdvice::Harvest, "harvest takes priority");
        Require(!growth.AnalyzeWater(&tile, growth.Evaluate(tile, crop, speed, strength), supply).HasExcessMoisture(),
            "ready crop warning priority");
    }
    tile.growth = 0.5f;
    for (float invalid : {-1.0f, 2.0f, std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity()}) {
        tile.moisture = invalid;
        Require(growth.AnalyzeWater(&tile, {}, FarmWaterStatus::None).advice == FarmWaterAdvice::Unknown, "invalid moisture");
        tile.moisture = 0.5f; tile.growth = invalid;
        Require(growth.AnalyzeWater(&tile, {}, FarmWaterStatus::None).advice == FarmWaterAdvice::Unknown, "invalid growth");
        tile.growth = 0.5f;
    }
    auto forecast = growth.Evaluate(tile);
    forecast.profileCrop = farm::CropType::TestCrop;
    Require(growth.AnalyzeWater(&tile, forecast, FarmWaterStatus::None).advice == FarmWaterAdvice::Unknown, "mismatched forecast");
    tile.crop = farm::CropType::None;
    Require(growth.AnalyzeWater(&tile, forecast, FarmWaterStatus::None).advice == FarmWaterAdvice::Unknown, "invalid planted crop");
    using Bed = FarmBedWater;
    using Supply = FarmWaterStatus;
    tile.crop = farm::CropType::Carrot;
    tile.moisture = 0.f;
    auto bed = [&](Supply supply, float received, float rain, double seconds) {
        return growth.ReadBedWater(growth.Evaluate(tile),supply,received,rain,seconds);
    };
    for (float dt : {.016f,.064f}) {
        Require(bed(Supply::Available,.2f*dt,0,dt)==Bed::Canal,"delivery measured in simulation time");
        Require(bed(Supply::Retained,.2f*dt,0,dt)==Bed::Retained,"remaining canal stock");
        Require(bed(Supply::None,0,.2f*dt,dt)==Bed::Rain,"rain is not canal water");
        Require(bed(Supply::Available,.0001f*dt,0,dt)==Bed::Supplement,"insufficient flow");
        Require(bed(Supply::None,0,0,dt)==Bed::HandWater,"dry and isolated");
        Require(bed(Supply::Available,0,0,dt)==Bed::HandWater,"connected but no actual intake");
        Require(bed(Supply::Waiting,0,0,dt)==Bed::Waiting,"empty connected canal");
    }
    Require(bed(Supply::Available,1,0,0)==Bed::Waiting,"stale volume after edit");
    tile.moisture = growth.Evaluate(tile).goodMoistureMinimum;
    Require(bed(Supply::None,0,0,.016)==Bed::Moist,"hand-watered bed needs no refill");
    tile.moisture = 1;
    Require(bed(Supply::Available,1,0,.016)==Bed::Excess,"excess has priority");
    tile.state = FarmTileState::ReadyToHarvest;
    Require(bed(Supply::Available,1,0,.016)==Bed::None,"do not cover harvest guidance");
    std::cout << "PASS water guidance: " << cases << " crop/speed/intake/supply/moisture cases and guards\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
