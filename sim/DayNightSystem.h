#pragma once

#include "daynight/sim/DayNight.h"

#include "mealkit/core/Composition.h"

#include <string>
#include <string_view>
#include <vector>

// The registered system (sim/DayNightSystem.cpp, docs/index.md "Designer surface"): one clock for the match, with timed events
// from the project's assets/schedule/*.schedule files
namespace daynight {

struct Files {
    std::vector<std::string> names; // timed events
    std::vector<u32> minutes;       // when each one happens

    u32 find(std::string_view name) const {
        for (u32 i = 0; i < names.size(); ++i)
            if (names[i] == name) return i;
        return 0xFFFFFFFFu;
    }
};

// Reads .schedule texts. Also usable without composition.
bool read(Files& out, const std::vector<mealkit::systems::SourceFile>& files, mealkit::systems::FileNames& names, std::vector<std::string>& errors);

// State of the registered system
MEALKIT_STRUCT(DayNight) {
    MEALKIT_FIELD(Clock, clock, {}, "Clock");
};

inline const DayNight* daynightOf(const mealkit::systems::ComponentStore& parts) {
    return parts.find<DayNight>(mealkit::systems::kMatchKind, 0, "daynight");
}

} // namespace daynight
