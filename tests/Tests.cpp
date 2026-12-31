// Day and night module tests: the clock, phases, skipping, loading and its problems, the registered system, the view values.
#include "daynight/sim/DayNightSystem.h"
#include "daynight/view/DayNightView.h"

#include "mealkit/core/Composition.h"
#include "mealkit/core/Hash.h"
#include "mealkit/platform/Paths.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <type_traits>

static int g_failed = 0;
#define CHECK(x)                                                                                                       \
    do {                                                                                                               \
        if (!(x)) {                                                                                                    \
            std::printf("%s(%d): FAIL %s\n", __FILE__, __LINE__, #x);                                                  \
            ++g_failed;                                                                                                \
        }                                                                                                              \
    } while (0)

using namespace daynight;
using mealkit::f32;
namespace sys = mealkit::systems;

static_assert(std::is_trivially_copyable_v<Clock> && !mealkit::reflect::hasStringField<Clock>());

static bool mentions(const std::vector<std::string>& errors, const char* text) {
    for (const std::string& e : errors)
        if (e.find(text) != std::string::npos) return true;
    return false;
}

static void rules() {
    Tuning t;
    Clock c;
    reset(c, t);
    CHECK(minuteOf(c, t) == 8 * 60 && phase(c, t) == Phase::Day && c.day == 1);
    for (u32 m = 0; m < kDayMinutes; ++m) {
        set(c, t, m);
        CHECK(minuteOf(c, t) == m);
    }
    CHECK(phaseAt(0, t) == Phase::Night && phaseAt(360, t) == Phase::Dawn && phaseAt(1080, t) == Phase::Dusk && phaseAt(1200, t) == Phase::Night);

    // A whole day of ticks passes every minute exactly once and one midnight, at any speed
    for (const u32 speed : {100u, 250u, 37u}) {
        reset(c, t);
        c.speed = speed;
        u32 passed = 0, days = 0, noons = 0;
        const u64 ticks = (dayUnits(t) + speed - 1) / speed;
        for (u64 i = 0; i < ticks; ++i) {
            const Passed p = step(c, t);
            passed += p.count;
            days += p.newDay ? 1 : 0;
            noons += p.includes(720) ? 1 : 0;
        }
        CHECK(passed >= kDayMinutes && passed <= kDayMinutes + 2 && days == 1 && noons == 1 && c.day == 2);
    }
    c.speed = 0;
    CHECK(step(c, t).count == 0);

    reset(c, t);
    Passed p = skipTo(c, t, 6 * 60);
    CHECK(p.newDay && c.day == 2 && minuteOf(c, t) == 360 && p.includes(0) && p.includes(360) && p.includes(720) && !p.includes(420) && !p.includes(480));
    p = skipTo(c, t, 360);
    CHECK(p.count == kDayMinutes && c.day == 3 && p.includes(360));
}

static void loading() {
    Files files;
    sys::FileNames names;
    std::vector<std::string> errors;
    CHECK(read(files, {{"schedule/a.schedule", "@format schedule 1\nat open\n  time 8:05\n"}}, names, errors) && files.minutes[0] == 485);
    CHECK(!read(files, {{"schedule/b.schedule", "@format schedule 1\nat a\n  time 24:00\nat b\n  time 1:2\n"}}, names, errors) && files.names.empty());
    CHECK(mentions(errors, "can't read 'time 24:00'") && mentions(errors, "'b' needs a time"));
}

static void composed(const std::string& moduleFolder) {
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "mealkit_daynight_tests";
    fs::remove_all(dir);
    fs::create_directories(dir / "assets/schedule");
    fs::copy_file(fs::path(moduleFolder) / "assets/schedule/town.schedule", dir / "assets/schedule/town.schedule");
    const std::string before = mealkit::projectRoot();
    mealkit::setProjectRoot(dir.string());

    sys::Composition composition;
    std::vector<std::string> errors;
    CHECK(sys::parseComposition("@format compose 1\nkind Match\n  use daynight\n    dayLength 24\norder\n  daynight\n", "game.compose", composition, errors));
    sys::Runner runner;
    sys::ComponentStore parts;
    CHECK(runner.setup(composition, {}, parts, errors));
    for (const std::string& e : errors) std::printf("%s\n", e.c_str());
    const DayNight* d = daynightOf(parts);
    CHECK(d && d->clock.day == 1);
    // A game hour is a real second; from 8:00, half an hour later the shop opens
    runner.clearEvents();
    const u32 rate = mealkit::reflect::tickRate();
    for (u32 i = 0; i < rate; ++i) runner.step(parts, i);
    CHECK(runner.events().size() == 1 && std::strcmp(runner.events()[0].event.name, "open_shop") == 0);
    const auto act = [&](const char* action, f32 amount, const char* with) { return runner.actMatch(parts, "daynight", action, amount, rate, with); };
    runner.clearEvents();
    CHECK(act("skipTo", 0, "close_shop") && runner.events().size() == 2); // dusk at 18:00, close_shop at 19:00
    CHECK(!act("skipTo", 0, "nothing") && act("set", 23.5f, nullptr) && act("speed", 0, nullptr) && !act("set", 24, nullptr));
    ClockVm vm;
    Tuning t;
    t.dayLength = 24;
    fill(vm, d->clock, t);
    CHECK(vm.time == "23:30" && vm.night && vm.day == "1");

    mealkit::setProjectRoot(before);
    fs::remove_all(dir);
}

static void sky() {
    Tuning t;
    Clock c;
    set(c, t, 12 * 60);
    Sun s = sun(c, t);
    CHECK(std::fabs(s.elevation - 60.0f) < 0.1f && std::fabs(s.azimuth - 180.0f) < 0.1f && s.daylight == 1.0f);
    set(c, t, 0);
    CHECK(sun(c, t).elevation < -59.0f && sun(c, t).daylight == 0.0f);
    set(c, t, 7 * 60);
    CHECK(std::fabs(sun(c, t).daylight - 0.5f) < 0.01f && clockText(7 * 60 + 5) == "07:05");
}

int main() {
    rules();
    loading();
    composed(DAYNIGHT_MODULE_DIR);
    sky();
    if (g_failed) {
        std::printf("%d check(s) failed\n", g_failed);
        return 1;
    }
    std::printf("daynight tests passed\n");
    return 0;
}
