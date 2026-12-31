// Registers daynight for module composition (docs/index.md "Designer surface")
#include "daynight/sim/DayNightSystem.h"

#include "mealkit/core/SystemRegistry.h"
#include "mealkit/core/TextFormat.h"

namespace daynight {

using mealkit::f32;
using mealkit::systems::Components;
using mealkit::systems::Context;
using mealkit::systems::FileNames;
using mealkit::systems::kNoObject;
using mealkit::systems::SourceFile;

namespace {

inline constexpr mealkit::text::Format kFormat{"schedule", 1};

enum Event : u32 { kDawn, kDay, kDusk, kNight, kNewDay, kTime };
enum Action : u32 { kSet, kSpeed, kSkipTo };

// "08:30" or "8:30"
bool clockTime(const std::string& text, u32& minute) {
    const size_t colon = text.find(':');
    if (colon == std::string::npos || colon < 1 || colon > 2 || text.size() != colon + 3) return false;
    u32 hours = 0, minutes = 0;
    for (size_t i = 0; i < text.size(); ++i) {
        if (i == colon) continue;
        if (text[i] < '0' || text[i] > '9') return false;
        u32& n = i < colon ? hours : minutes;
        n = n * 10 + static_cast<u32>(text[i] - '0');
    }
    if (hours > 23 || minutes > 59) return false;
    minute = hours * 60 + minutes;
    return true;
}

} // namespace

bool read(Files& out, const std::vector<SourceFile>& files, FileNames& names, std::vector<std::string>& errors) {
    const size_t before = errors.size();
    out = {};
    for (const SourceFile& f : files) {
        std::vector<mealkit::text::Block> blocks;
        mealkit::text::readBlocks(f.text, kFormat, f.asset, "at", blocks, errors);
        for (const mealkit::text::Block& b : blocks) {
            const std::string where = f.asset + "(" + std::to_string(b.line) + "): ";
            if (out.find(b.name) != 0xFFFFFFFFu) {
                errors.push_back(where + "another file has a time '" + b.name + "' too");
                continue;
            }
            u32 minute = 0;
            bool timed = false;
            for (const auto& [key, value] : b.fields) {
                if (key == "time" && clockTime(value, minute)) timed = true;
                else errors.push_back(where + "can't read '" + key + " " + value + "'");
            }
            if (!timed) errors.push_back(where + "'" + b.name + "' needs a time, such as 'time 08:30'");
            out.names.push_back(b.name);
            out.minutes.push_back(minute);
        }
    }
    if (errors.size() != before) out = {};
    names.with = out.names;
    names.events = out.names;
    return errors.size() == before;
}

namespace {

// The events of the minutes just passed, in the order the clock reached them
void report(Context& c, const DayNight& d, const Passed& passed) {
    if (!passed.count) return;
    const Files& files = c.dataAs<Files>();
    const Tuning& t = c.tuningAs<Tuning>();
    const u32 parts[] = {t.dawnHour * 60, t.dayHour * 60, t.duskHour * 60, t.nightHour * 60};
    for (u32 i = 1; i <= passed.count; ++i) {
        const u32 minute = (passed.from + i) % kDayMinutes;
        const f32 day = static_cast<f32>(d.clock.day);
        if (minute == 0) c.emit(kNewDay, 0, kNoObject, day);
        for (u32 p = 0; p < 4; ++p)
            if (minute == parts[p]) c.emit(kDawn + p, 0, kNoObject, day);
        for (u32 e = 0; e < files.names.size(); ++e)
            if (minute == files.minutes[e]) c.emit(kTime, 0, kNoObject, day, files.names[e].c_str());
    }
}

void attach(Context& c, DayNight& d, u32) { reset(d.clock, c.tuningAs<Tuning>()); }

void stepAll(Context& c, Components<DayNight> all) {
    all.forEach([&](DayNight& d, u32) { report(c, d, step(d.clock, c.tuningAs<Tuning>())); });
}

// set: amount is the hour (18.5 is 18:30), without events. speed: amount is a multiplier (0 stops). skipTo: with a timed
// event's name, or amount as the hour when it has none; the events passed on the way happen.
bool act(Context& c, DayNight& d, u32, u32 action, f32 amount) {
    const Tuning& t = c.tuningAs<Tuning>();
    switch (action) {
    case kSet:
        if (!(amount >= 0.0f && amount < 24.0f)) return false; // const-ok: hours of a day
        set(d.clock, t, static_cast<u32>(amount * 60.0f));
        return true;
    case kSpeed:
        if (!(amount >= 0.0f && amount <= 1000.0f)) return false; // const-ok: keeps a tick well under a day
        d.clock.speed = static_cast<u32>(amount * 100.0f);
        return true;
    case kSkipTo: {
        u32 minute = 0;
        if (c.name && *c.name) {
            const Files& files = c.dataAs<Files>();
            const u32 i = files.find(c.name);
            if (i >= files.minutes.size()) return false;
            minute = files.minutes[i];
        } else {
            if (!(amount >= 0.0f && amount < 24.0f)) return false; // const-ok: hours of a day
            minute = static_cast<u32>(amount * 60.0f);
        }
        report(c, d, skipTo(d.clock, t, minute));
        return true;
    }
    default: return false;
    }
}

} // namespace

MEALKIT_SYSTEM(daynight, "daynight") {
    system.component<DayNight>();
    system.tuningType<Tuning>();
    system.files<Files, &read>("schedule", ".schedule");
    system.match = true;
    system.events = {"dawn", "day", "dusk", "night", "newDay", "time"};
    system.actions = {"set", "speed", "skipTo"};
    system.onInit<DayNight, &attach>();
    system.onStep<DayNight, &stepAll>();
    system.onAct<DayNight, &act>();
}

} // namespace daynight
