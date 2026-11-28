# Brew profiles

Draft. A brew profile is a recipe the app walks you through, step by step,
using the scale and a timer. This document defines what a profile is made of
and gives a starter set. Profiles will become data files once the app's
platform is chosen. Until then this document is the definition.

## Why the Gina needs them

The Gina's valve at the bottom of the brew chamber changes what kind of brewer
it is:

- **valve open:** water runs straight through: pour-over (percolation)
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

## Profile format

A profile has:

| Field | Meaning |
|---|---|
| `name` | shown in the list |
| `method` | `pour-over`, `immersion`, `hybrid` or `cold-drip`, for filtering |
| `dose_g` | default coffee dose; SET can override it |
| `ratio` | water per gram of coffee, e.g. `16` for 1:16 |
| `temp_c` | water temperature, shown only |
| `grind` | free text, shown only |
| `steps` | the sequence below |

Each **step** has an action, an optional amount or time, and the way it ends:

| Action | Parameters | Ends | Example |
|---|---|---|---|
| `valve` | `open` or `closed` | tap | "Close the valve" |
| `pour` | `to`: cumulative water, as `%` of total water or `×dose` | when the scale reaches it | "Pour to 96 g" |
| `wait` | `until`: brew clock time | timer | "Steep until 2:30" |
| `stir` | none | tap | "Stir three times" |
| `drawdown` | none | tap | "Wait for it to drain, then tap" |
| `note` | text | tap | anything else to show |

These rules are my calls, to revisit with the app:

- **Amounts are relative,** either `%` of total water or a multiple of the
  dose (`2×dose` for a bloom), so a profile scales when SET changes the dose.
  The app converts them to grams on screen.
- **Pour targets are cumulative,** counting all water since tare, as recipes
  are usually written ("pour to 150 g").
- **Times are brew-clock times,** not step durations ("until 2:30" rather than
  "for 90 s"), again as recipes are written.
- **The brew clock starts at the first pour,** when the weight first rises
  after tare, not when you press start. That leaves your hands free for the
  kettle.
- **A pour step may carry a `by` time,** shown as guidance ("pour to 144 g by
  1:15") but never enforced.
- **A pour step completes within 2 g of the target,** after the glitch
  filter, so a reading a hair under the target doesn't stall the step.

## Starter set

Starting points, not house recipes: the numbers are common defaults, to be
tuned to taste. Grams are shown for the default dose.

### Pour-over

Valve open throughout. 15 g coffee, 1:16 (240 g water), medium-fine, 94 °C.

| # | Step | Ends |
|---|---|---|
| 1 | Open the valve | tap |
| 2 | Pour to 2×dose (30 g): bloom | weight |
| 3 | Wait until 0:40 | timer |
| 4 | Pour to 60% (144 g) by 1:15 | weight |
| 5 | Pour to 100% (240 g) by 2:00 | weight |
| 6 | Drawdown, done around 3:00–3:30 | tap |

### Full immersion

Valve closed while it steeps. 15 g coffee, 1:16 (240 g water), medium, 94 °C.

| # | Step | Ends |
|---|---|---|
| 1 | Close the valve | tap |
| 2 | Pour to 100% (240 g) | weight |
| 3 | Stir | tap |
| 4 | Wait until 3:30 | timer |
| 5 | Open the valve | tap |
| 6 | Drawdown | tap |

### Hybrid: immersion first

Steep part of the water, then finish as a pour-over. 15 g coffee, 1:15 (225 g
water), medium-fine, 94 °C.

| # | Step | Ends |
|---|---|---|
| 1 | Close the valve | tap |
| 2 | Pour to 50% (113 g) | weight |
| 3 | Stir | tap |
| 4 | Wait until 1:30 | timer |
| 5 | Open the valve | tap |
| 6 | Pour to 100% (225 g) by 2:30, slowly | weight |
| 7 | Drawdown | tap |

### Hybrid: pour-over first, immersion finish

Percolate the first part for clarity, then close and steep the rest for body.
15 g coffee, 1:16 (240 g water), medium, 94 °C.

| # | Step | Ends |
|---|---|---|
| 1 | Open the valve | tap |
| 2 | Pour to 2×dose (30 g): bloom | weight |
| 3 | Wait until 0:30 | timer |
| 4 | Pour to 40% (96 g) by 0:50 | weight |
| 5 | Close the valve | tap |
| 6 | Pour to 100% (240 g) | weight |
| 7 | Wait until 2:30 | timer |
| 8 | Open the valve | tap |
| 9 | Drawdown | tap |

### Cold drip (sketch)

The Gina is sold as a cold-drip brewer too, with the valve partly open for a
slow drip of iced water over several hours. Needs filling in: how the Gina is
set up for it, and what valve position gives a sensible drip rate. If the scale
weighs the whole stack, the app can't follow the drip by weight, so this
profile would be a long timer with a reminder or two.

## Example as data

How *Hybrid: pour-over first* might look as a file. The format isn't final.

```json
{
  "name": "Hybrid: pour-over first",
  "method": "hybrid",
  "dose_g": 15,
  "ratio": 16,
  "temp_c": 94,
  "grind": "medium",
  "steps": [
    { "action": "valve", "state": "open" },
    { "action": "pour", "to": "2xdose", "label": "Bloom" },
    { "action": "wait", "until": "0:30" },
    { "action": "pour", "to": "40%", "by": "0:50" },
    { "action": "valve", "state": "closed" },
    { "action": "pour", "to": "100%" },
    { "action": "wait", "until": "2:30" },
    { "action": "valve", "state": "open" },
    { "action": "drawdown" }
  ]
}
```

## Open questions

- Does the scale weigh the whole stack, so drawdown doesn't show? One test
  with `tools/log_session.py` settles it.
- Is the valve open/closed only, or can it be set part-way? A part-way setting
  matters for cold drip, and maybe for slowing a pour-over.
- How much water does the brew chamber hold? Profiles shouldn't ask for more
  than fits with the valve closed.
- Should profiles be editable in the app, shareable as files, or both?
