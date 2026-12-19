# Baking mode

Design, 2026-12-19, from a conversation with Martin. Where something is my
call rather than his, it says so.

## Intent

gina-console has COFFEE and TIMER. A third mode, BAKING, holds recipes; its
first one is SOURDOUGH. Two things in it:

- **The recipe, worked out.** Martin types the flour in grams and the water
  in percent; the console gives the water in grams, the sourdough and the
  salt, in baker's percentages.
- **Timers that match the steps,** easy to control, on the timer module
  TIMER already uses. The steps left TIMER earlier today (Martin: "the
  baking mode (new), which has recipes etc, will use the timer module"),
  and come back here as a bake's own steps. Martin: "giving access to easy
  to control timers that match the steps would be a good first try". More
  instructions may come later.

## What Martin decided

- **Three modes on WHAT'S ON?:** COFFEE, TIMER, BAKING. BAKING has sub
  items; SOURDOUGH is the first.
- **The recipe:** flour in grams and water in percent are typed in. The
  sourdough is 20 % of the flour and the salt 2 %. Everything is a share of
  the flour typed: the sourdough's own flour and water are not counted
  ("We wont factor in the sour dough water, since it also varies a bit").
  500 g at 75 % is 375 g water, 100 g sourdough, 10 g salt. No line showing
  the hydration with the sourdough counted.
- **The steps, after the recipe:**
  1. PREFERMENT, 20 minutes;
  2. FIRST STRETCH, 30 minutes;
  3. COIL FOLD, an hour each, again and again, until Martin decides to cold
     retard;
  4. COLD RETARD, which starts no timer ("its not that sensitive. The user
     remembers themselves, for now").
- **Steps are skippable** ("a) is not always something you want to do IF
  your levain is super active"): any step can be started at any time,
  whatever came before it.
- **One set of timers** ("Baking just uses the timer module"): a step's
  timer blends in with the others. TIMERS' list shows the bake's running
  steps among the other running timers, soonest first, and they stop there
  like any other. A timer for something else, started on TIMERS or with
  `/timer 40 oven` from any screen, SOURDOUGH's included, runs alongside
  the bake's, in the same list and the same top bar.
- **Moving on is up to Martin.** Nothing starts by itself; as proposed and
  not objected to: when a step's alarm ends and is put away, the cursor
  waits on the next step, so one press starts it.

## Goals

- BAKING on WHAT'S ON?, opening the BAKING list, with SOURDOUGH on it.
- The SOURDOUGH screen: the recipe's two numbers to set, its amounts always
  in view, and the four steps.
- A step's timer is an ordinary timer: top bar, done screen, phone push,
  the Sonos alarm, the countdown page, saved across restarts. It counts
  toward the three that can run at once.
- The recipe and the bake's place (how many folds) survive a restart, a
  deploy's included.
- The console starts in the mode used last, SOURDOUGH included.

## Non-goals

- Weighing the ingredients on a scale. Typed only. The Bookoo comes at
  Christmas; weighing in step by step can come after.
- Other recipes, or changing the 20 % and 2 % on the screen.
- Instructions or text for the steps beyond their names.
- A timer for the cold retard.
- Counting the sourdough's flour and water in the hydration.

## Anti-goals

- **A step that must be done** before another can start.
- **Losing the bake** (the fold count, a running step) on a restart, the
  screensaver, a brew or the screen going off.
- **Making TIMER or COFFEE worse.** TIMER's list, recents and keys behave as
  today. The bake's steps don't crowd TIMER's recents.
- **A fridge that rings.** Going to the cold retard must not leave a fold's
  alarm to go off an hour later.

## Approaches

- **Picked: the sums and the steps in `console/kitchen`, the screens in
  `console/app`, the steps' timers from the same `kitchen::Timers` set.**
  `kitchen` is where what isn't the Gina's lives, and it's tested without a
  screen. My call; Martin talked about outcomes and left the how.
- A separate `baking` library: a second home for the same kind of code.
- Baking with its own timers: a second top bar, done screen and alarm, the
  opposite of "use the timer module".

## The screens

My calls, within the sketch Martin saw and didn't object to.

**WHAT'S ON?** gets a third item, BAKING, "recipes and their steps". Up and
down move one item at a time. Its saved name in `~/.config/gina/activity`
is `baking`.

**The BAKING list:** headline "WHAT ARE WE BAKING?", one item, SOURDOUGH,
"by baker's percentages". The same rolling list, scenes and seasons as the
other lists. Enter or Space opens SOURDOUGH; Esc goes up to WHAT'S ON?, on
BAKING.

**SOURDOUGH:** headline "SOURDOUGH". Under it, always in view, one line of
amounts: `500 g flour · 375 g water · 100 g sourdough · 10 g salt`. Below
that, one rolling list, the same as TIMERS' (bright labels, closer gap):

| Item | Big | Under it |
|---|---|---|
| FLOUR | `500 g` | `flour` |
| WATER | `75 %` | `water · 375 g` |
| PREFERMENT | `PREFERMENT` | `20 min` |
| FIRST STRETCH | `FIRST STRETCH` | `30 min` |
| COIL FOLD | `COIL FOLD` | `1 h · 2 done` |
| COLD RETARD | `COLD RETARD` | `the folds are done` |

A step whose timer is running shows the countdown big instead, with its
title and length under it (`41:12` over `COIL FOLD 2 · 1 h`), as TIMERS
shows a running timer.

```
 SOURDOUGH  COIL FOLD 2 41:12

                           SOURDOUGH
        500 g flour · 375 g water · 100 g sourdough · 10 g salt

                    FIRST STRETCH  30 min

               4 1 : 1 2                         (big, chosen)
               COIL FOLD 2 · 1 h

                    COLD RETARD  the folds are done

 ↑↓ choose  ←→ amount  Space start  Esc back
```

The keys:

- **Up and down** choose.
- **Left and right, on FLOUR or WATER,** change it: the flour by 50 g, from
  100 g to 5000 g; the water by 1 %, from 50 % to 120 %. Elsewhere they do
  nothing.
- **Enter or Space on FLOUR or WATER** opens the line to type in, filled
  with `/flour ` or `/water `. `/flour 650` and `/water 78` also work typed
  from any screen. Whole numbers in those ranges; anything else says the
  range and changes nothing.
- **Enter or Space on a step** starts its timer: the step's name, its time.
  **One step at a time** (my call, after the builder check): the bake has
  at most one timer running, and starting any step, the same one or
  another, replaces it. Skipping ahead ends the step skipped, so an earlier
  step's alarm never rings under a later one, and a bake takes one of the
  three timers at most. Starting the running step again starts it from its
  full time (a fold done early). The double-press guard of TIMERS (0.8 s)
  applies, so one Enter pressed twice doesn't start it twice.
- **Backspace on a running step** removes its timer, as on TIMERS.
- **Esc** goes up to the BAKING list.
- With three timers running and none of them the bake's, a step says
  "three timers are running: stop one first" and starts nothing. If one of
  them is the bake's, the start replaces it as above.

**The folds** are numbered: the timer of the second is `COIL FOLD 2`, so the
alarm and the phone say which fold is due. Starting a COIL FOLD counts one
more; removing its timer with Backspace counts one fewer. Starting one
while one runs (a fold done early) counts one more.

**The cursor:**

- Opening SOURDOUGH: on the running step, if one runs; else on the step
  after the last one that ran, if a bake is under way; else on FLOUR.
- After a start, it stays on the step, which now shows its countdown.
- When a step's timer ends, the cursor moves to the next step (PREFERMENT
  to FIRST STRETCH, FIRST STRETCH to COIL FOLD, COIL FOLD stays), so once
  the done screen is put away one press starts it.
- **Putting away a step's done screen opens SOURDOUGH** on that next step,
  whatever was open under it (my call, after the builder check: the step
  can end while COFFEE or TIMERS is open, and the fold shouldn't be several
  presses away with dough on the hands). Only a bake step's done screen
  does this; an ordinary timer's leaves the screen as it was. During a
  brew, the done screen waits as it does today, and opens SOURDOUGH when
  it's put away after.
- **The screen going off** returns to COFFEE's first screen and saves
  `coffee`, as today (my call: the bake doesn't keep the screen on). The
  done screen keeps the screen on until it's put away, as TIMER has it, so
  an ended step is never missed.

**COLD RETARD** ends the bake: it removes the bake's running step timer,
sets the folds back to none, says "into the fridge: the bake is done",
pushes nothing, and puts the cursor on FLOUR for the next bake. The flour
and water stay.

**A forgotten COLD RETARD** (my call, after the builder check): a bake with
no step timer running ends by itself 12 hours after its last step's timer
ended, as COLD RETARD would end it, so the next bake opens on FLOUR and its
first fold is COIL FOLD 1. Nothing in a bake goes 12 hours between steps.

## The sums

- water = flour × water % / 100; sourdough = flour × 20 / 100; salt =
  flour × 2 / 100.
- Each rounded to the nearest whole gram (my call: kitchen scales weigh in
  grams). 333 g at 75 % is 250 g water, 67 g sourdough, 7 g salt.
- Starting values: 500 g and 75 % (my call).

## Saved

- **`~/.config/gina/sourdough`,** in the settings' `key = value` form:
  `flour`, `water`, and `folds` (the folds counted in the bake under way),
  plus the step the cursor should come back to and when the bake's last
  step timer ended (for the 12 hours). Written whenever one changes. A missing or broken file gives the starting values.
- **The running step timers** are saved with the other timers in
  `~/.config/gina/timers`, as today.
- **Recents:** the bake's steps don't go into TIMER's recents (my call; the
  steps have their own screen, and five folds would push out OVEN and the
  pizza).

## Everything else stays as TIMER has it

The top bar, the done screen ("COIL FOLD 2 is done · 1 h, started 14:05"),
the pushes (quiet on start, a done push at the end), the Sonos alarm, no
screen-off while a timer runs, the screensaver's line, the countdown page.
A pour on the Gina still brings up the brew screen. The help and the README
gain BAKING, SOURDOUGH, its keys, `/flour` and `/water`.

## Left to the builder

- Names in the code (the existing "mode" is the Barista/Wife screen, and
  "activity" is WHAT'S ON?'s).
- Exactly how the amounts line and the list look, within the sketch.
- How a running step is told from an ordinary timer of the same name (by
  title is fine: `PREFERMENT`, `FIRST STRETCH`, `COIL FOLD <n>`).
