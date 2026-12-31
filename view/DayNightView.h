#pragma once

#include "daynight/sim/DayNight.h"

#include <cmath>
#include <string>

// What a game shows of the clock: the time as text (assets/ui/clock.ui), and where the sun is for its sky and light.
// View only: floats here never go back into the simulation.
namespace daynight {

MEALKIT_VIEWMODEL(ClockVm) {
    MEALKIT_FIELD(std::string, time, {}, "\"08:30\"");
    MEALKIT_FIELD(std::string, day, {}, "Day number");
    MEALKIT_FIELD(bool, night, false, "It is night");
};

inline std::string clockText(u32 minute) {
    const u32 h = minute / 60 % 24, m = minute % 60;
    return std::string(h < 10 ? "0" : "") + std::to_string(h) + (m < 10 ? ":0" : ":") + std::to_string(m);
}

inline void fill(ClockVm& vm, const Clock& clock, const Tuning& t) {
    vm.time = clockText(minuteOf(clock, t));
    vm.day = std::to_string(clock.day);
    vm.night = phase(clock, t) == Phase::Night;
}

struct Sun {
    mealkit::f32 elevation = 0; // degrees above the horizon, below 0 at night
    mealkit::f32 azimuth = 0;   // degrees: 90 at 6:00 (east), 180 at noon, 270 at 18:00
    mealkit::f32 daylight = 0;  // 0 night .. 1 day, moving through dawn and dusk
};

// `noon` is how high the sun stands at 12:00. Smooth within a minute when `between` is the share of the next tick.
inline Sun sun(const Clock& clock, const Tuning& t, mealkit::f32 between = 0.0f, mealkit::f32 noon = 60.0f) {
    const double units = static_cast<double>(dayUnits(t));
    const double time = static_cast<double>(clock.time) + static_cast<double>(clock.speed) * static_cast<double>(between);
    const float minute = static_cast<float>(std::fmod(time / units, 1.0) * kDayMinutes);
    Sun s;
    s.azimuth = minute / kDayMinutes * 360.0f;
    s.elevation = -noon * std::cos(s.azimuth * 3.14159265f / 180.0f);
    const auto ramp = [](float x, float from, float to) {
        if (to <= from) return x >= to ? 1.0f : 0.0f;
        const float k = (x - from) / (to - from);
        return k < 0.0f ? 0.0f : k > 1.0f ? 1.0f : k;
    };
    s.daylight = ramp(minute, static_cast<float>(t.dawnHour * 60), static_cast<float>(t.dayHour * 60)) *
                 (1.0f - ramp(minute, static_cast<float>(t.duskHour * 60), static_cast<float>(t.nightHour * 60)));
    return s;
}

} // namespace daynight
