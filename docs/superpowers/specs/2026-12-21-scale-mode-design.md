# SCALE: the weight, and nothing else

2026-12-21. Martin asked: "We need a new mode called "scale" that just
shows the current weight of whatever device is the input", and then "go
ahead and push it to the pi when you're done". No questions were asked, so
everything marked *(call)* below is Claude's, for Martin to correct.

## Intent

A kitchen scale on the console. Put a bowl on, zero it, and weigh flour,
water or beans, readable from across the kitchen. "Whatever device is the
input" means the scale the console is connected to: the Gina, or any other
it already knows (the Decent Scale, a scale with Bluetooth's standard weight
service). Under `--demo` and `--replay` it is their stream.

## Goals

- SCALE on WHAT'S ON?, after MUSIC *(call: last, as the newest)*, with
  "just the weight" under it.
- Its screen: the weight in grams in the big font, and the scale in use
  named in the top bar with its battery.
- Zeroing: Space, Enter or a tap, as well as `t` and `/tare` *(call: a
  tap is the button a kitchen scale has)*.

## Non-goals

- No recipe, no target, no history, no timer of its own, and no sound.
- No new scale models: SCALE reads what the console already reads.

## Anti-goals

- Weighing must never become a coffee brew. Water poured into a bowl must
  not start the clock or bring up the brew screen. A dose's worth of
  something (15–16 g) must not lock as a dose.

## How it works

- **The brew session gets a weighing state** while SCALE is up. Readings
  then only move the weight: no dose locks, no pour starts the clock, and
  a brew not yet started (a locked dose, a finished brew) is let go, and
  the console's share of it too: the profile's steps and the pour's time.
  Coffee's next step is refused while it weighs, so a tap that lands under
  the help locks nothing. The
  zero is kept, and tare still zeroes. When SCALE closes, by whatever way,
  brewing resumes: what is on the scale then is the level a pour would rise
  from. A brew started by hand (`/start`) ends the weighing, and the brew
  screen comes up, as it does over the timer *(call)*.
- **The screen** *(calls)*:
  - a small SCALE heading over the weight in the big font, in tenths of a
    gram as the brew screen shows them;
  - sized for `8888.8`, so the number doesn't change size as it grows, with
    the decimal point staying put and "g" beside it;
  - before the first reading, `-`;
  - not connected, the link's status where the weight would be, and `d` to
    choose a scale.
  The top bar shows the scale (its mark, name and battery), the timers and
  the weather, but not the weight a second time. The footer: Space tare,
  Esc back.
- **Esc** goes back to WHAT'S ON?, marker on SCALE.
- **Like the other modes**: the console starts in SCALE if that is where it
  was last (`activity` says `scale`); the screensaver comes back to it; the
  screen going off returns to coffee, as from TIMER; a timer that ends shows
  over it.

## Approaches

1. **A weighing state in the session** (chosen). The console keeps one
   zero, so the title row's weight, calibration and `/check` agree with
   SCALE, and the rule lives in the core, where it is tested.
2. **SCALE keeps its own zero, and the session isn't fed while it is up.**
   That is a second zero to keep in step, and the session sees a jump when
   SCALE closes.
3. **Auto-start off and an impossible dose range while SCALE is up.** This
   leans on settings meant for something else, and a dose locked before
   SCALE opened would stay locked.

## Left to the builder

The exact rows and spacing, names in the code, and the help screen's
wording.
