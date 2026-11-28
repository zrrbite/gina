# Brew profiles

Draft. A brew profile is a recipe the app walks you through, step by step,
using the scale and a timer. This document defines what a profile is made of
and gives a starter set. Profiles will become data files once the app's
platform is chosen. Until then this document is the definition.

## Why the Gina needs them

The Gina's valve at the bottom of the brew chamber changes what kind of brewer
it is. It is fully manual and turns smoothly from fully open to fully closed
(0–100 % closed), so it sets a flow rate, not just on or off:

- **valve open:** water runs straight through: pour-over (percolation)
- **valve part-way closed:** slower percolation, for more contact time
  in a pour-over, or a slow drip for cold drip
- **valve closed:** water stays with the coffee: full immersion
- **closed, then open, or the other way round:** a hybrid of the two, in one
  brew

The official app's BREW screen knows a timer and a water target, but not the
valve. Hybrids are where most of the Gina's range lies, and they need the app
to say *when* to close or open the valve.

## What the app can and can't sense

- **Weight: yes.** About 10 readings a second, with about ±0.15 g of noise
  ([protocol.md](protocol.md)).
- **Valve: no.** It isn't reported over Bluetooth. The app can only *tell* you
  to close or open it and wait for a tap.
- **Drawdown: probably not.** If the load cell weighs the whole stack (brew
  chamber, coffee, water and the carafe it drains into), water moving from
  chamber to carafe leaves the reading unchanged. So the app can't tell when
  drawdown has finished, and that step ends on a tap. This needs one test:
  close the valve, pour, open it, and watch the weight.

## One recipe

The owner brews with a fixed recipe and never changes it: **15–16 g of
coffee to 250 g of water**. The official app's SET screen asks for a ratio
and works out the water every time, which is the part that gets in the way.
So in these profiles:

- **The numbers are fixed grams.** Nothing is chosen before a brew.
- **The dose is a check, not an input.** The app shows the weighed coffee
  with a tick when it is within 15–16 g. The water stays 250 g whether the
  dose is 15.0 or 15.9 g.
- **Nothing scales.** There is no ratio to set. If a double batch is ever
  wanted, it can come back as an explicit ×2.

## Before the steps

1. Put the empty Gina together (filter in) and tare.
2. Add the coffee. The app shows the dose and the tick.
3. Once the dose is in range and the reading is steady, the app takes it as
   the dose and counts water from there. No second tare.

## Profile format

A profile has:

| Field | Meaning |
|---|---|
| `name` | shown in the list |
| `method` | `pour-over`, `immersion`, `hybrid` or `cold-drip`, for filtering |
| `dose_g` | the accepted coffee range, e.g. `[15, 16]` |
| `water_g` | total water, e.g. `250` |
| `temp_c` | water temperature, shown only |
| `grind` | free text, shown only |
| `steps` | the sequence below |

Each **step** has an action, an optional amount or time, and the way it ends:

| Action | Parameters | Ends | Example |
|---|---|---|---|
| `valve` | `closed_pct`: 0 (fully open) to 100 (fully closed) | tap | "Close the valve", "Set the valve to about 70 % closed" |
| `pour` | `to`: cumulative water in grams | when the scale reaches it | "Pour to 150 g" |
| `wait` | `until`: brew clock time | timer | "Steep until 2:30" |
| `stir` | none | tap | "Stir three times" |
| `drawdown` | none | tap | "Wait for it to drain, then tap" |
| `note` | text | tap | anything else to show |

**Drawdown** is the last phase of a brew: after the final pour, or after the
valve opens on an immersion, the water left in the chamber drains through the
coffee and filter into the carafe. It ends when the dripping stops. Its length
is a common grind check: a slow drawdown usually means too fine.

These rules are my calls, to revisit with the app:

- **Pour targets are cumulative grams of water,** counted from the dose, as
  recipes are usually written ("pour to 150 g"). The last pour of a profile
  equals its `water_g`.
- **Each profile carries its own numbers.** All of the starter set use the
  one recipe. The cost is that changing the recipe means editing every
  profile. For a recipe that never changes, that's the right trade.
- **Times are brew-clock times,** not step durations ("until 2:30" rather than
  "for 90 s"), again as recipes are written.
- **The brew clock starts at the first pour,** when the water weight first
  rises, not when you press start. That leaves your hands free for the
  kettle.
- **A pour step may carry a `by` time,** shown as guidance ("pour to 150 g by
  1:15") but never enforced.
- **A pour step completes within 2 g of the target,** after the glitch
  filter, so a reading a hair under the target doesn't stall the step.
- **The valve position counts % closed,** 0 to 100, since that's how the
  valve turns. The app shows 0 as "open" and 100 as "closed", and anything in
  between as a percentage.

## Starter set

All use the one recipe: 15–16 g coffee, 250 g water, 94 °C. The step timings
are common defaults, to tune to taste.

### Pour-over

Valve open throughout. Medium-fine.

| # | Step | Ends |
|---|---|---|
| 1 | Open the valve | tap |
| 2 | Pour to 30 g: bloom | weight |
| 3 | Wait until 0:40 | timer |
| 4 | Pour to 150 g by 1:15 | weight |
| 5 | Pour to 250 g by 2:00 | weight |
| 6 | Drawdown, done around 3:00–3:30 | tap |

### Full immersion

Valve closed while it steeps. Medium.

| # | Step | Ends |
|---|---|---|
| 1 | Close the valve | tap |
| 2 | Pour to 250 g | weight |
| 3 | Stir | tap |
| 4 | Wait until 3:30 | timer |
| 5 | Open the valve | tap |
| 6 | Drawdown | tap |

### Hybrid: immersion first

Steep half the water, then finish as a pour-over. Medium-fine.

| # | Step | Ends |
|---|---|---|
| 1 | Close the valve | tap |
| 2 | Pour to 125 g | weight |
| 3 | Stir | tap |
| 4 | Wait until 1:30 | timer |
| 5 | Open the valve | tap |
| 6 | Pour to 250 g by 2:30, slowly | weight |
| 7 | Drawdown | tap |

### Hybrid: pour-over first, immersion finish

Percolate the first part for clarity, then close and steep the rest for body.
Medium.

| # | Step | Ends |
|---|---|---|
| 1 | Open the valve | tap |
| 2 | Pour to 30 g: bloom | weight |
| 3 | Wait until 0:30 | timer |
| 4 | Pour to 100 g by 0:50 | weight |
| 5 | Close the valve | tap |
| 6 | Pour to 250 g | weight |
| 7 | Wait until 2:30 | timer |
| 8 | Open the valve | tap |
| 9 | Drawdown | tap |

### Cold drip (sketch)

The Gina is sold as a cold-drip brewer too, with the valve nearly closed for a
slow drip of iced water over several hours. Needs filling in: how the Gina is
set up for it, what valve position gives a sensible drip rate (likely
somewhere above 90 % closed, found by trial), and whether the one recipe holds
for cold drip. If the scale weighs the whole stack, the app can't follow the
drip by weight, so this profile would be a long timer with a reminder or two.

## Example as data

How *Hybrid: pour-over first* might look as a file. The format isn't final.

```json
{
  "name": "Hybrid: pour-over first",
  "method": "hybrid",
  "dose_g": [15, 16],
  "water_g": 250,
  "temp_c": 94,
  "grind": "medium",
  "steps": [
    { "action": "valve", "closed_pct": 0 },
    { "action": "pour", "to": 30, "label": "Bloom" },
    { "action": "wait", "until": "0:30" },
    { "action": "pour", "to": 100, "by": "0:50" },
    { "action": "valve", "closed_pct": 100 },
    { "action": "pour", "to": 250 },
    { "action": "wait", "until": "2:30" },
    { "action": "valve", "closed_pct": 0 },
    { "action": "drawdown" }
  ]
}
```

## Open questions

- Does the scale weigh the whole stack, so drawdown doesn't show? One test
  with `tools/log_session.py` settles it.
- Does the valve have markings, or is a part-way setting judged by eye? If
  by eye, "70 % closed" is a rough guide, and a profile might describe it
  by drip rate instead ("about one drop a second").
- Does 250 g fit in the brew chamber with the valve closed? The immersion
  profiles assume it does.
- Should profiles be editable in the app, shareable as files, or both?
