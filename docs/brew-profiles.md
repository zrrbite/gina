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
| `valve` | `closed_pct`: 0 (fully open) to 100 (fully closed) | tap | "Close the valve", "Set the valve to about 70 % closed" |
| `pour` | `to`: cumulative water, as `%` of total water or `×dose` | when the scale reaches it | "Pour to 96 g" |
| `wait` | `until`: brew clock time | timer | "Steep until 2:30" |
| `stir` | none | tap | "Stir three times" |
| `drawdown` | none | tap | "Wait for it to drain, then tap" |

**Drawdown** is the last phase of a brew: after the final pour, or after the
valve opens on an immersion, the water left in the chamber drains through the
coffee and filter into the carafe. It ends when the dripping stops. Its length
is a common grind check: a slow drawdown usually means too fine.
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
- **The valve position counts % closed,** 0 to 100, since that's how the
  valve turns. The app shows 0 as "open" and 100 as "closed", and anything in
  between as a percentage.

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

The Gina is sold as a cold-drip brewer too, with the valve nearly closed for a
slow drip of iced water over several hours. Needs filling in: how the Gina is
set up for it, and what valve position gives a sensible drip rate (likely
somewhere above 90 % closed, found by trial). If the scale weighs the whole
stack, the app can't follow the drip by weight, so this profile would be a
long timer with a reminder or two.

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
    { "action": "valve", "closed_pct": 0 },
    { "action": "pour", "to": "2xdose", "label": "Bloom" },
    { "action": "wait", "until": "0:30" },
    { "action": "pour", "to": "40%", "by": "0:50" },
    { "action": "valve", "closed_pct": 100 },
    { "action": "pour", "to": "100%" },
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
- How much water does the brew chamber hold? Profiles shouldn't ask for more
  than fits with the valve closed.
- Should profiles be editable in the app, shareable as files, or both?
