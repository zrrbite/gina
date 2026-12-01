# App notes

Running notes on the app this protocol work is for, gathered while the
design is still being talked through. They become a proper design document
once the open points below are settled.

## What it is for

The official Gina app works, but its UI gets in the way. This app should do
the same job with less friction. The device side looks small: weight, the
calibration factor and battery ([protocol.md](protocol.md)). So almost all
of the work is the app itself.

What gets in the way so far:

- **The ratio.** The official SET screen asks for a ratio and works out the
  water on every brew. The owner's recipe never changes (15–16 g of coffee to
  250 g of water), so there should be nothing to choose.

## Two devices

Decided:

- **An office display: an STM32 with Bluetooth and a screen** that shows the
  brew (weight, timer, colour) next to the Gina.
- **The iPhone app, alongside it,** does setup and profiles.

They share the protocol, the profile format and the calibration math. They
are separate builds, so they are separate projects.

**Order: the display first,** with the recipe and a profile or two built into
the firmware, so it is useful without the phone. Then the phone app, and
syncing profiles and calibration from the phone to the display.

**Before the board: a terminal app.** While the display's board waits, a
full-screen terminal app does the display's job: weight, timer, colour,
tare and profiles. It runs on the Mac first, then on a Raspberry Pi 4 (which
has Bluetooth built in) with changes for Linux. It is **C++17 with CMake**,
in the style of the owner's bullet roasting console. The brewing logic is
plain C++ with no OS dependencies, so it can move into the STM32 firmware
later.

## Platform

- **Phone:** a native iPhone app in Swift, using Core Bluetooth. Web Bluetooth
  was never an option, since Safari doesn't support it. The owner's
  `bullet-ios` app (Swift, BLE) is the nearest prior work.
- **Display:** an STM32 with BLE (WB or WBA family) and a TouchGFX screen.
  The board is the owner's call.

Open: whether each lives in this repo or its own, as `bullet-ios` does.

## Brew profiles

Step-by-step recipes that use the Gina's valve: pour-over, full immersion and
hybrids of the two. They use fixed grams, with the dose checked against
15–16 g. See [brew-profiles.md](brew-profiles.md).

## Tare

A **Tare** button sets the app's zero to the current reading. The Gina has
no tare of its own; it always sends raw counts, so tare is a number the app
keeps.

My calls, to revisit:

- **Tare waits for a steady reading**: about half a second within ±1 g,
  after the glitch filter. That way a hand still on the Gina doesn't get
  baked into the zero.
- **During a brew, Tare is hidden.** A tare mid-brew would reset the water
  count the profile is following. Before a brew, after a brew and outside
  profiles it is always there.

## Calibration

**Built in gina-console as `/check <grams>` and `/calibrate <grams>`**
(2026-11-28). Those are simpler than the plan below: the known weight is
typed in each time rather than kept as named reference objects, and the log
is `checks.csv`. The phone app can still do the fuller version. Since
2026-12-01 there is a screen for it too (`k` in the settings): known weight
over the reading, and the difference.

Done entirely in the app. **Nothing is written to the Gina.**

- **The default factor is the Gina's own,** read from `…1523` on connect
  (21728 counts/kg on ours), so the app works with no setup.
- **Reference objects.** You enter each object once, with a name and its
  known weight ("mug, 209 g"). Several are allowed, and different weights are
  better.
- **Check scale.** You put a reference object on, and the app shows measured
  against known, in grams and %. Every check is logged: date, object, known,
  measured, the factor in use, and the empty reading. The log shows whether
  the scale drifts.
- **Recalibrate.** If a check is off by more than a threshold (my call:
  0.5 %, about 1 g at 250 g), the app offers a new factor from the logged
  checks. With one object that is Δcounts × 1000 / known grams. With several
  it is a straight-line fit through all of them, which also shows whether
  the scale reads true across its range or only near one weight. Its own
  button resets to the Gina's factor.
- **All calibration data stays on the phone,** per device: the reference
  objects, the check log and any adjusted factor.
- **The empty reading is logged at every tare** as well, so zero drift shows
  up for free. Tare cancels zero drift on every brew, so this is only a
  health signal. A sudden jump would suggest something has changed
  mechanically.

There are two kinds of drift. *Zero drift* (the empty reading creeps) is
harmless because of tare. *Span drift* (counts per gram changes) makes
every reading proportionally wrong, and only a known weight catches it.

**Why not write the factor to the Gina?** The device very likely accepts it,
since `…1523` is writable, and the official app's calibration probably does
exactly that. But writing it would only make the official app agree with
ours. The format hasn't been captured yet, and a wrong value breaks the
official app's readings. If it's ever wanted, the capture shows how.

**The reference weight:** heavier is better, close to the 250–400 g range a
brew uses. It should be weighed on a scale finer than 1 g if possible: at 1 g
resolution a 209 g reference can only confirm calibration to about ±0.25 %.
The one check so far, 209 g read as 208.5 g, is within that.

## Open

- **The BREW screen:** what to show while pouring, and how large.
- **Tare during a brew:** is hiding it right, or is there a case for it?
