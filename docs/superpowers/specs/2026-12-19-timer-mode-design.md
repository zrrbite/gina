# Timer mode

Design, 2026-12-19. Martin approved it as proposed in conversation ("Let's
just go with that and we can adjust").

## Intent

gina began as the Gina's coffee console. It is growing modes, and the first
one after coffee is a timer for the steps of a sourdough bake (autolyse, the
folds, bulk, the proof), "so we know when to do certain steps". It stands on
its own so Martin can use it now, before a bread scale or the sourdough
recipes exist. Martin's words: "It's a different mode from coffee, and we
should probably have the same menu that we have for weight in the coffee
mode. same animation, same background, same everything."

When a step's time is up, his phone gets a notification ("A notification on
my phone would be nice").

## What Martin decided

- **Its own mode,** usable now.
- **The same rolling list** as the coffee sizes, with the same animation,
  background and seasons.
- **One step at a time, mixed and matched:** pick any step, and it counts
  down. Complete recipes that follow a schedule come later, with the
  sourdough mode.
- **Several timers at once,** because the folds happen during bulk.
- **ntfy for the phone** ("go with ntfy for now and we can revise later").
- **No sleep while a timer runs** ("when the timer is active the sleep mode
  should be disabled").
- **It has nothing to do with the Gina, or with any scale:** "its not
  related to the Gina (coffee only), we'll use a different bt scale for
  baking, and the timer is not related to any scale".

## Goals

- **A mode list at the top:** COFFEE and TIMER, in the same rolling list as
  the sizes. SCALE and SOURDOUGH join it later.
- **The console starts in the mode used last.**
- **The timer list:** each step big, its time under it, the same scenes
  behind it.
- **The same themes as every other mode** (Martin: "The timer gets the
  same themes as the rest of the modes, seasonal, christmas etc"). Every
  season's scenes appear behind the mode list and the timer list as they
  do behind the sizes: Christmas's snow, sleigh, nativity and tree-felling
  family, New Year's rockets, and the rest. The screensaver keeps its
  seasons. The Christmas catching game is played on the mode list, since
  on the timer list left and right set the time (my call).
- **Like the iPhone's Timers** (Martin: "for iphones you get a list of
  timers. So we can create new ones and get an overview over current ones.
  And we'll get a notification for each, maybe with a title", and "a list
  of "recent" ones too just like on iphone"). The timer list has three
  parts, in one rolling list: the running timers first, each with its
  countdown big (the overview), then the recent ones, then the steps.
- **Up to three timers at once,** the same step twice if need be. They're
  shown in the top bar in every mode.
- **A title of one's own:** `/timer 40 oven` starts a 40-minute timer
  called OVEN; its push says "OVEN done" (my call, from "maybe with a
  title").
- **Recents:** the last five timers started, each title and time once,
  newest first, saved across restarts.
- **When a timer ends:**
  - a push through ntfy;
  - the screen wakes;
  - the step shows big until a key is pressed.
- **While any timer runs,** the screen never switches off. The screensaver
  may come on, and it shows the countdowns.
- **Running timers survive a restart** of the console, including a deploy's
  restart.
- **No scale needed.** The timer mode works with no scale connected or
  even chosen. It shows no weight and no scale battery, and the title bar
  says TIMER, not GINA.
- **The scale is left as it is** (my call). The timer mode doesn't touch
  the link: the screensaver still lets go of the Gina after its two
  minutes, as today, so a screen kept on through a 12-hour cold retard
  doesn't keep her connected and flatten her battery. A pour on the Gina
  while the timer list is open brings up the brew screen, as it does over
  every screen now. The Devices list never opens by itself in the timer
  mode.

## Non-goals

- Recipes and schedules, baker's percentages, weighing flour: the
  sourdough mode, later.
- Sounds on the Pi (it has no speaker), and alerts through the phone's
  Bluetooth (the Pi's radio is the scale's, and a phone shows no alert
  without an app of ours).
- More than three timers.
- Editing the step list from the screen. The steps and their times are in
  the code for now; the times can be changed per run with the arrows.

## Anti-goals

- **Losing a timer.** A restart, the screensaver, a coffee brew or the
  screen going off must never drop or pause one.
- **A timer that ends unseen** because the screen was off.
- **Making coffee worse.** A pour still starts a brew from any screen,
  the timer's included, as now, and the coffee screens look and behave as before. The
  only changes for coffee are one more Esc to go to sleep from the sizes,
  and the timers' countdowns in its top bar.
- **Tying the timer to a scale.** Nothing in the timer mode waits for,
  needs or shows a scale.

## The screens

My calls throughout, as proposed and approved.

**The mode list:** headline "WHAT'S ON?", with these items:

- COFFEE, "the brew";
- TIMER, "the steps of a bake".

Up and down choose, Enter or Space opens one. Esc puts the console to
sleep, as Esc on the sizes does today. The sizes, and the Barista/Wife
screen when the guide is on, are COFFEE's first screen. From COFFEE's first
screen, Esc goes up to the mode list.

**The timer list:** headline "TIMERS". One rolling list, top to bottom:

1. **The running timers,** soonest first: the countdown big and bright
   ("12:30"), and under it the title and length ("FOLD · 30 min"). Enter
   or Space stops one.
2. **The recent timers,** newest first: the time big but dimmed
   ("40:00"), and under it the title and length ("OVEN · 40 min"). Enter
   or Space starts it again.

This follows the iPhone's Timers screen, from Martin's screenshot
(`IMG_7292.png`): a running timer's countdown in white over its length,
then "Recents", each time big in grey over its length, with a play
button. Its pause button is left out for now: a bake needs stop, not
pause.
3. **The steps,** below. Their starting times come from Martin's
   `sourdough-science` notes:

| Step | Time |
|---|---|
| AUTOLYSE | 45 min |
| FOLD | 45 min (Martin, after the first bake; it was 30) |
| BULK | 6 h (Martin, after the first bake; it was 3 h) |
| BENCH REST | 20 min |
| PROOF | 1 h |
| COLD RETARD | 12 h |
| LEVAIN | 5 h |

```
 TIMER  FOLD 12:30 · BULK 2:41:00

                           TIMERS
                  2:41:00   BULK · 3 h          (running)

            1 2 : 3 0                            (big, chosen)
            FOLD · 30 min

                  OVEN  40 min                  (recent)
                  AUTOLYSE  45 min              (the steps)

 ↑↓ choose  ←→ time  Space start/stop  Esc back
```

- **Up and down** choose a step.
- **Left and right** change the chosen step's or recent timer's time before starting it: by
  5 minutes up to an hour, by 15 minutes above, from 5 minutes to 24 hours.
  The change lasts until the console restarts.
- **Enter or Space** starts the chosen step or recent timer, and the
  cursor stays on it. With three running, it says so and starts nothing.
- **Coming into the list,** the cursor is on the first recent one, or on
  the first step if there are none.
- **Esc** goes up to the mode list.

**The top bar,** in every mode, shows the running timers soonest first,
like "FOLD 12:30 · BULK 2:41:00": minutes and seconds under an hour, and
hours, minutes and seconds above. When the bar is too narrow, the soonest
timer comes first and the rest are dropped.

**A timer that ends:**

- **On the screen:** whatever is open, a full screen comes up over it with
  the step in big letters, "is done", and how long it ran. Any key puts it
  away.
- **Two ending at once:** they queue, and each key puts one away.
- **During a brew** (a timer from earlier, ending while coffee is open):
  it waits until the brew screen is done with, so it never covers a pour.

**The screensaver** carries on as now, with one line of countdowns added.

## Notifications

- **ntfy**, through its public server.
- **The setting:** `ntfy`, a topic name, empty by default (off). Set it
  with `/set ntfy <topic>`. The topic name is the only secret, so the help
  says to pick something unguessable.
- **The push:** when a timer ends, the console POSTs to
  `https://ntfy.sh/<topic>`, with the title `FOLD done` and the body
  `30 min, started 14:05`.
- **It never blocks the screen:** the console runs `curl` as a separate
  process and doesn't wait for it. A failed push is written to the trace,
  and the timer still shows as done on the screen.
- **A test push:** `/ntfy test` sends one, so the phone can be checked
  without waiting for a timer.

## Saved timers

- **Where:** `~/.config/gina/timers`, next to the settings. One line per
  running timer: the step, its length in seconds, and its end as Unix time.
- **When it's written:** whenever a timer starts, stops or ends.
- **At startup:** the console reads it back. A timer whose end has already
  passed while the console was down ends at once, so it still shows and
  still pushes, with a note that it ended while the console was off.

## Sleep

My calls, after the builder check.

- **While any timer runs, or a "done" screen hasn't been put away,** the
  screen-off timeout doesn't apply. A cold retard that ends at 4 a.m. is
  still on the screen at 7.
- **The screensaver still comes on** after its two minutes. Its line shows
  the countdowns, and "FOLD done 04:12" for a done screen not yet put
  away. A key puts the saver away and shows the done screen.
  *(Changed 2026-12-22, at Martin's word: while a timer runs or a done
  screen hasn't been put away, the screensaver no longer comes on by
  itself. The Gina is still let go at its time. Esc on WHAT'S ON? still
  puts it up.)*
  *(Changed 2026-12-27: a done screen no longer holds the screen. The
  screensaver and screen-off come at their usual times after the alarm,
  and waking the screen shows it again.)*
- **A timer ending wakes the screen:** the backlight and the screensaver,
  and its done screen comes up. It doesn't pick up the scale: that waits
  for a key, a tap or the next pour, so a timer ending in the night never
  connects the Gina.
- **Esc on the mode list** starts the screensaver at once while a timer
  runs, and puts the console to sleep when none does. The footer still
  says "Esc sleep".
- **The screensaver keeps the mode.** Coming back from it, the timer
  list is where you left it, ready for the next fold. The screen going
  off, which only happens with no timer running, returns to COFFEE's
  first screen, as it does today.

## How it's built

One sensible way: inside gina-console. A separate program couldn't share
the menus and the scenes, which is the point.

- **`console/kitchen`** (built as `console/kitchen`, not `console/core`: the timers aren't the Gina's): a pure `timers` module.
  - It holds the running timers (step, length, end time), their start,
    stop and end, what is due, how they read in the top bar, and saving
    and reading the file's lines.
  - It has no clock of its own: every call is given the time, so the tests
    drive it.
  - The step list and its times live here too.
- **`console/kitchen`:** an ntfy message builder, so the title, body and URL
  are tested. Running `curl` stays in the app.
- **`console/app`:**
  - the mode list and the timer list on top of `rollingList`, with the
    same scene flags as the sizes;
  - the top bar's countdowns;
  - the "done" screen;
  - the keys;
  - the sleep rule;
  - the screensaver's line;
  - the setting.
- **Tests:**
  - the core modules in their own suites;
  - the screens in `test_screen.cpp`, the way the sizes are tested.

## Left to the builder

- **Names in the code.** The existing "mode" in the code is the
  Barista/Wife screen, so the new one needs another name in code (my
  call: `activity`).
- Exactly how the done screen and the mode list look, within the sketches
  above.
- How the arrows change a time while the list is scrolling.

## After the first bake (2026-12-19)

Martin, using it on his dough the same day:

- FOLD starts at 45 minutes and BULK at 6 hours.
- "an option where you can input your own timer": NEW TIMER, under the
  running ones and where the list opens. ← → set its time (a minute at a
  time up to 10, so a pizza's 7 works; 5 up to an hour; 15 above), Enter
  opens the line to type its name with `/timer <minutes> ` filled in.
  Enter alone calls it TIMER. With three running it says so at once.
- "Can i delete recents and current timers? right now i can only stop
  them?": a running timer has no pause, so stopping one removes it, and
  the screen says "removed". Backspace removes a running timer or a recent
  one; the steps and NEW TIMER stay. A held Backspace removes one, not a
  run of them.
- A push when a timer starts (quiet), and a page with the countdowns at
  `http://raspberrypi.local:8080` (`tools/timer_page.py`).
- "a timer that progresses, so i can time the entire dough process", seen
  on every screen, the coffee brew's too: a stopwatch. STOPWATCH sits under
  NEW TIMER; Enter, a name, Enter (or `/stopwatch dough`). One at a time,
  not one of the three timers. Running, it's at the top of the list and
  first in the top bar, marked with a + (`DOUGH +2:14:05`), and a countdown
  gives way before it does; it keeps the screen from going dark like a
  timer, goes on through a restart (its own file, `stopwatch`) and past a
  day (`26:14:05`). No pause. Enter or Backspace stops it: its total on the
  screen and as a quiet push (`DOUGH: 26 h 14 min`, `started 09:12`). A log
  of bakes can come later if Martin wants one.

Later that evening:

- A time typed on NEW TIMER is the one meant (`80`, `1:20 bulk`), and a
  timer's end also chimes the Sonos speakers (`/set sonos`, the README).
- The steps leave the timer mode (Martin: "so we only have timer and
  stopwatch"); a baking mode with recipes, on this library, is to take
  them: AUTOLYSE 45 min, FOLD 45, BULK 6 h, BENCH REST 20, PROOF 1 h,
  COLD RETARD 12 h, LEVAIN 5 h. TIMER says "timers and a stopwatch" on
  WHAT'S ON?.
- A timer or stopwatch just started is the cursor's (Martin: "when we
  create a new timer let that be the new focus"), not NEW TIMER under it;
  the double-press guard now covers a start as well as a stop, so the
  Enter that started it, pressed twice, doesn't remove it.
