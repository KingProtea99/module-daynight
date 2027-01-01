# Day and Night

A game clock: a day takes as long as you set, dawn, dusk and your own times happen as events, and the module says where the sun should be.

- Version 0.1.1, engine 0.9.74 or later, requires the `sim` engine module
- State: `daynight::Clock`
- Code: `sim/DayNight.h` (rules), `sim/DayNightSystem.cpp` (registered system), `view/DayNightView.h` (clock and sun), `editor/Demo.cpp` (demo in the editor)

## Adding

```
tools\module.ps1 add -Project <your project> daynight
```

## Timed events

Copy `modules/daynight/docs/examples/town.schedule` to your project's `assets/schedule/` and edit it.

```
@format schedule 1

at open_shop
  time 08:30
```

## Designer surface

```
kind Match
  use daynight
    dayLength 600
    startHour 8
    nightHour 20
order
  daynight
```

| Setting | Meaning (default) |
|---|---|
| `dayLength` | Real seconds per game day (600) |
| `startHour` | Hour the match starts at (8) |
| `dawnHour`, `dayHour`, `duskHour`, `nightHour` | When each part begins (6, 8, 18, 20); keep them rising |

| | Names |
|---|---|
| Events | `dawn`, `day`, `dusk`, `night`, `newDay`, `time` (`from` picks a name from the schedule). |
| Actions | `set` (amount: the hour, 18.5 is 18:30; no events), `speed` (amount: a multiplier, 0 stops), `skipTo` (with a schedule name, or amount as the hour; the events on the way happen) |

Waves that start at night:

```
row night_raid
when daynight.night
run waves.start
```

## From code

```cpp
#include "daynight/sim/DayNight.h"
MEALKIT_FIELD(daynight::Clock, clock, {}, "Clock");

daynight::reset(state.clock, tuning.daynight);
const auto passed = daynight::step(state.clock, tuning.daynight); // once per tick
if (passed.includes(20 * 60)) nightFalls();
```

## Clock and sun

`assets/ui/clock.ui` shows the day and time: `daynight::fill(vm, clock, tuning)`.

`daynight::sun(clock, tuning)` gives `elevation` and `azimuth` in degrees and `daylight` from 0 (night) to 1. The module doesn't touch your sky or lights: set them from these values in your view code. Read the settings there with `runner.matchSettings<daynight::Tuning>("daynight")`.

## Version history

- 0.1.2: the game text in Japanese, Chinese (Simplified and Traditional), Spanish, French, German and Brazilian Portuguese (machine translated)
- 0.1.0: first version
