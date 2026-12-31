#pragma once

#include "mealkit/core/Reflect.h"

// Day and night (docs/index.md): a clock that turns game ticks into minutes of a day, and tells when the day reaches a
// minute. The state (Clock) is integers only, so it hashes, snapshots and rolls back like any other field. What happens at
// night is the game's job.
namespace daynight {

using mealkit::u32;
using mealkit::u64;
using mealkit::u8;

inline constexpr u32 kDayMinutes = 24 * 60;

// Minutes of the day when each part begins. They must rise: dawn < day < dusk < night
MEALKIT_STRUCT(Tuning) {
    MEALKIT_FIELD(u32, dayLength, 600, "Real seconds per game day|range=10..86400");
    MEALKIT_FIELD(u32, startHour, 8, "Hour the match starts at|range=0..23");
    MEALKIT_FIELD(u32, dawnHour, 6, "Dawn begins|range=0..23");
    MEALKIT_FIELD(u32, dayHour, 8, "Day begins|range=0..23");
    MEALKIT_FIELD(u32, duskHour, 18, "Dusk begins|range=0..23");
    MEALKIT_FIELD(u32, nightHour, 20, "Night begins|range=0..23");
};

MEALKIT_ENUM(Phase, u8, Dawn, Day, Dusk, Night)

// time is counted in hundredths of a tick, so speeds such as 250 % stay exact
MEALKIT_STRUCT(Clock) {
    MEALKIT_FIELD(u64, time, 0, "Time into the day");
    MEALKIT_FIELD(u32, day, 1, "Day number, from 1");
    MEALKIT_FIELD(u32, speed, 100, "Speed in percent (0: stopped)");
};

// The length of a day in the units of Clock::time
inline u64 dayUnits(const Tuning& t) {
    const u64 seconds = t.dayLength ? t.dayLength : 1;
    return seconds * mealkit::reflect::tickRate() * 100;
}

// 0..1439
inline u32 minuteOf(const Clock& c, const Tuning& t) {
    const u64 units = dayUnits(t);
    return static_cast<u32>((c.time % units) * kDayMinutes / units);
}

inline Phase phaseAt(u32 minute, const Tuning& t) {
    if (minute >= t.nightHour * 60 || minute < t.dawnHour * 60) return Phase::Night;
    if (minute >= t.duskHour * 60) return Phase::Dusk;
    if (minute >= t.dayHour * 60) return Phase::Day;
    return Phase::Dawn;
}

inline Phase phase(const Clock& c, const Tuning& t) { return phaseAt(minuteOf(c, t), t); }

// Sets the time of day (minutes), keeping the day number
inline void set(Clock& c, const Tuning& t, u32 minute) {
    const u64 units = dayUnits(t);
    // Rounded up, so minuteOf gives this minute and not the one before
    c.time = (static_cast<u64>(minute % kDayMinutes) * units + kDayMinutes - 1) / kDayMinutes;
}

inline void reset(Clock& c, const Tuning& t) {
    c = {};
    set(c, t, t.startHour * 60);
}

// The minutes the clock went through in one step: (from, from + count], wrapping at midnight
struct Passed {
    u32 from = 0;
    u32 count = 0;
    bool newDay = false;

    bool includes(u32 minute) const {
        const u32 after = (minute + kDayMinutes - from) % kDayMinutes; // 0 is `from` itself: a whole day away
        return (after ? after : kDayMinutes) <= count;
    }
};

// Once per tick
inline Passed step(Clock& c, const Tuning& t) {
    const u64 units = dayUnits(t);
    c.time %= units; // the day may have been made shorter while the match runs
    Passed passed;
    passed.from = minuteOf(c, t);
    if (!c.speed) return passed;
    const u64 next = c.time + c.speed;
    const u64 before = c.time * kDayMinutes / units;
    const u64 after = next * kDayMinutes / units;
    passed.count = static_cast<u32>(after - before < kDayMinutes ? after - before : kDayMinutes);
    if (next >= units) {
        passed.newDay = true;
        ++c.day;
    }
    c.time = next % units;
    return passed;
}

// Jumps forward to a minute (a whole day when it is now), for sleeping in a bed
inline Passed skipTo(Clock& c, const Tuning& t, u32 minute) {
    Passed passed;
    passed.from = minuteOf(c, t);
    const u32 ahead = (minute % kDayMinutes + kDayMinutes - passed.from) % kDayMinutes;
    passed.count = ahead ? ahead : kDayMinutes;
    passed.newDay = passed.from + passed.count >= kDayMinutes;
    if (passed.newDay) ++c.day;
    set(c, t, minute);
    return passed;
}

} // namespace daynight
