#pragma once
#include "farm/data/FarmRules.h"
#include "io/JsonFile.h"
#include <limits>

namespace farm {
struct FarmStartingSeeds {
    int carrot = 9;
    int tomato = 6;
    int pumpkin = 6;

    static bool Load(const std::string& path, FarmStartingSeeds& output) {
        nlohmann::json data;
        if (!JsonFile::Load(path, data) || !data.is_object()) return false;
        const auto read = [&](const char* key, int& count) {
            const auto it = data.find(key);
            if (it == data.end() || !it->is_number_unsigned()) return false;
            const auto value = it->get<nlohmann::json::number_unsigned_t>();
            if (value > (std::numeric_limits<int>::max)()) return false;
            count = static_cast<int>(value);
            return true;
        };
        FarmStartingSeeds candidate;
        if (!read("carrot", candidate.carrot) || !read("tomato", candidate.tomato) ||
            !read("pumpkin", candidate.pumpkin)) return false;
        output = candidate;
        return true;
    }

    void Apply(FarmRules& rules) const noexcept {
        rules.initialCarrotSeedCount = carrot;
        rules.initialTomatoSeedCount = tomato;
        rules.initialPumpkinSeedCount = pumpkin;
    }
};
}
