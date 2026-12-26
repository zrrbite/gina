# A log of the timers, for the proofing graph: design

2026-12-26. A short design for a small change.

## Why

The iPhone app has a graph of the proofing box, and Martin wants the timers'
"timestamps marked on the graph", the Pi's timers too: to look back at a bake
and see how warm the dough was during each fold. The Pi tells the phone of the
timers that run, and of an ended one nothing is left but its name and length.

## The design

- **`kitchen::TimerLog`** compares the timers each time they are saved with
  the ones before. One that is gone is over: it is kept with when it started
  and when it rang, or was removed or replaced. One removed within a minute
  was a slip, and isn't kept. Muting isn't an end.
- **`~/.config/gina/timer-log`**, `<started_at> <ended_at> <step>` a line, for
  two days. Written only when a timer is over. One that ends while the console
  is off is kept at the time it rang.
- **`/timers.json`** has them as `log`. An older app doesn't look at it, and a
  newer app does without it.

## Non-goals

- A bake log, or a screen for this on the Pi.
- The stopwatch, and the messages spoken for a timer.
