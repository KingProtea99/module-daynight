// The sun over a village: phases, speed, sleeping, and a shop that opens and closes by the clock.
#include "daynight/sim/DayNight.h"

#include "mealkit/editor/ModuleDemo.h"

#include <cmath>

namespace {

using mealkit::u32;
using namespace daynight;

constexpr const char* kPhases[] = {"Dawn", "Day", "Dusk", "Night"};
constexpr ImU32 kSky[] = {IM_COL32(190, 120, 130, 255), IM_COL32(96, 165, 224, 255), IM_COL32(205, 110, 70, 255), IM_COL32(22, 28, 58, 255)};

} // namespace

MEALKIT_MODULE_DEMO(daynight_demo, "daynight", "Watch a day pass, and sleep through the night") {
    static mealkit::editor::ModuleDemo demo = mealkit::editor::ModuleDemo::atGameRate();
    static Tuning tuning;
    static Clock clock;
    static bool open = false;

    const u32 steps = demo.begin(window, "A game clock with dawn, day, dusk and night, the same on every machine.");
    if (demo.restarted()) {
        tuning = {};
        tuning.dayLength = 24;
        tuning.startHour = 6;
        reset(clock, tuning);
        open = false;
    }
    const auto pass = [&](const Passed& p) {
        if (p.includes(9 * 60)) open = true, demo.event("09:00  the shop opens");
        if (p.includes(18 * 60)) open = false, demo.event("18:00  the shop closes");
        if (p.newDay) demo.event("day %u begins", clock.day);
    };
    for (u32 i = 0; i < steps; ++i) {
        demo.nextTick();
        const Phase was = phase(clock, tuning);
        pass(step(clock, tuning));
        if (phase(clock, tuning) != was) demo.event("%s", kPhases[static_cast<u32>(phase(clock, tuning))]);
    }

    demo.beginMain();
    const u32 minute = minuteOf(clock, tuning);
    const Phase now = phase(clock, tuning);
    char words[96];
    std::snprintf(words, sizeof(words), "Day %u    %02u:%02u    %s", clock.day, minute / 60, minute % 60, kPhases[static_cast<u32>(now)]);
    demo.section(words);
    const auto c = demo.canvas("##sky", 0.0f, ImGui::GetFontSize() * 15.0f);
    const float w = c.size.x, h = c.size.y, ground = h * 0.78f;
    c.draw->AddRectFilled(c(0, 0), c(w, h), kSky[static_cast<u32>(now)]);
    // The sun from 06:00 to 18:00, the moon the other half
    const bool sun = minute >= 6 * 60 && minute < 18 * 60;
    const float part = static_cast<float>((minute + kDayMinutes - (sun ? 6 * 60 : 18 * 60)) % kDayMinutes) / (12.0f * 60.0f);
    const ImVec2 at = c(w * (0.06f + 0.88f * part), ground - std::sin(part * 3.14159f) * ground * 0.85f);
    c.draw->AddCircleFilled(at, ImGui::GetFontSize() * 1.1f, sun ? IM_COL32(255, 220, 90, 255) : IM_COL32(220, 226, 240, 255));
    c.draw->AddRectFilled(c(0, ground), c(w, h), IM_COL32(48, 92, 62, 255));
    for (int i = 0; i < 4; ++i) {
        const float x = w * (0.12f + 0.22f * static_cast<float>(i)), s = h * 0.13f;
        c.draw->AddRectFilled(c(x, ground - s), c(x + s * 1.3f, ground), IM_COL32(110, 82, 64, 255));
        c.draw->AddTriangleFilled(c(x - s * 0.2f, ground - s), c(x + s * 0.65f, ground - s * 1.8f), c(x + s * 1.5f, ground - s), IM_COL32(150, 62, 52, 255));
        const bool lit = i == 1 ? open : now == Phase::Night || now == Phase::Dusk;
        c.draw->AddRectFilled(c(x + s * 0.5f, ground - s * 0.65f), c(x + s * 0.85f, ground - s * 0.3f), lit ? IM_COL32(255, 214, 120, 255) : IM_COL32(40, 34, 40, 255));
    }
    demo.endCanvas(c);
    ImGui::TextUnformatted(open ? "The shop is open" : "The shop is closed");
    demo.endMain();

    demo.beginSide();
    demo.section("Speed");
    if (demo.button("Stop", -FLT_MIN)) clock.speed = 0, demo.event("clock stopped");
    if (demo.button("Normal", -FLT_MIN)) clock.speed = 100, demo.event("normal speed");
    if (demo.button("Three times as fast", -FLT_MIN)) clock.speed = 300, demo.event("speed 300%%");
    demo.section("Do something");
    if (demo.button("Sleep until 07:00", -FLT_MIN)) {
        demo.event("slept until 07:00");
        pass(skipTo(clock, tuning, 7 * 60));
    }
    demo.endSide();

    demo.lookFor({{"Let a day pass", "The sky, the lamps and the shop follow the clock."}, {"Sleep until 07:00", "The clock jumps forward and nothing on the way is missed."}});
    demo.events();
    demo.code("const daynight::Passed passed = daynight::step(world.clock, tuning.daynight); // every tick\n"
              "if (passed.includes(9 * 60)) openShop();");
}
