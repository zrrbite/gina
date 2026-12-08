# Battery monitor on the `b` screen: design

Draft, 2026-12-08; built the same day on branch `battery-monitor` (plan:
[../plans/2026-12-08-battery-monitor.md](../plans/2026-12-08-battery-monitor.md)).
Not yet tried on the Pi with AirPods: whether a passive scan hears them, and
the scale's readings per second while listening, are still to check.

Holding `b` today shows the connected scale's battery and
nothing else. This makes it, in the owner's words, "a monitor for when
people's devices need charging": the scale's battery, and the battery of any
AirPods heard nearby.

## Intent

It started as a question: could the console read the battery of devices
nearby, such as a neighbour's robot mower, AirPods, phones, watches or the
kids' iPads? Mostly it can't (below), so the owner narrowed it to AirPods
(anyone's) and the scale. The screen is for a glance at the coffee machine:
whose earbuds are running low, and how the scale is doing.

## What can be read, and what can't

Found on 2026-12-08, from the Mac, with `tools/scan.py` and a listener in the
session's scratchpad.

- **The console can't pair.** The Pi's link is a raw L2CAP socket with no
  bluetoothd ([scales.md](../../scales.md)). Anything that needs pairing is out.
- **Phones, iPads and watches**, Apple's or anyone's: their broadcasts don't
  carry a battery level, as far as public reverse-engineering of Apple's
  messages goes. Out.
- **A Husqvarna Automower**: its battery is reachable only over a paired
  connection with its PIN (the AutoMower-BLE library). Out.
- **AirPods** put their battery in Apple's "proximity pairing" broadcast,
  unpaired, in steps of 10 %. Checked against the owner's AirPods Pro 3:
  with the lid open, the broadcast said both pods 100 % and charging, and the
  case 40 % and not charging. The owner's iPhone said pods 100 % charging in
  the case, and the case "about 50 %". They send it **only around the lid
  opening**: full messages for about 35 s. With the lid shut they send only a
  short message every few seconds, which carries no battery.
- **The connected scale**: already known. The Gina's comes from 0x2A19, read
  on connecting and then notified (`gina/battery.hpp`). The Decent's comes in
  its packets.

## Decided by the owner

- **Scope:** AirPods, anyone's, and the scale the console is connected to.
  Nothing else for now ("we'll just do airpods then, and other BLE devices
  like gina").
- **It only listens.** It never connects to a device to ask for its battery.
  A device usually takes one connection at a time, so connecting to a
  visitor's watch could cut it off from their phone.
- **It keeps nothing.** The list is what was heard in the last few minutes,
  in memory only, never saved or sent anywhere.
- **It lives on the `b` screen:** the scale at the top, what's been heard
  below.
- **It listens in the background**, not only while `b` is held, because
  AirPods only speak for half a minute after the lid opens.
- **AirPods show by model only.** The Pi never learns whose they are. Two
  identical pairs may show as one row or as two.
- **The Gina reconnects as fast as she does today.** Listening must not slow
  her down.

The owner agreed to this mockup (80 columns):

```
                              BATTERIES

   Gina            ████████████████████████░░░░░░   82 %

   AirPods Pro 3   left 100 %   right 100 %   case 40 %   charging   just now
   AirPods 4       left  60 %   right  70 %                          4 min ago
```

## Non-goals

- Phones, iPads, watches, the mower; anything that needs pairing or a
  connection.
- Earbuds using Google Fast Pair, and sensors using BTHome. Both broadcast a
  battery level and could come later; they are not in this change.
- Owners' names, history, graphs, alerts.

## Anti-goals

These would make it a failure even if it worked:

- Disturbing anyone's device: connecting to it, writing to it.
- The Gina reconnecting more slowly, or her link dropping, because of the
  listening.
- Anything heard ending up on disk or on the network. That includes the
  trace log (`/tmp/gina-trace.log`).
- The screen implying it knows whose AirPods they are.

## What exists today

- **`console/app/adv.hpp`**: `parseReports()` gives each advertising report's
  address, name, services and signal strength. It doesn't keep
  manufacturer-specific data (AD type 0xFF). `setScanParameters()` sets up an
  **active** scan, and `setScanEnable()` doesn't filter duplicates.
- **The Linux link** (`ble_source_linux.cpp`) has a scanner thread. It scans
  only while `setScanning(true)`, which means the "which scale?" list is up.
  `scanAllowed()` is `running && active && scanning && (held || parked)`.
  While scanning, the connecting worker parks and makes no new link.
  `setActive(false)`, when the console sleeps, lets go of the Gina.
- **The Mac link** (`ble_source_mac.mm`) scans with no service filter and with
  duplicates allowed, also only while the list is up.
- **`main.cpp`**: `followScale()` turns scanning on while the Devices overlay
  is up and the console is awake. `b` is a `HeldKey`; `screen.cpp`'s
  `batteryScreen(View)` draws the scale's figure big, with a bar coloured by
  `batteryState()`: Low below 20, Medium below 50, otherwise Good.
- **The demo source** makes up two scales while scanning.

## Design

### Decoding the AirPods broadcast

This goes in `console/core`, as pure functions with tests, like
`gina/scales.hpp`. Apple doesn't document the layout. This is the
reverse-engineered one the open-source AirPods apps use (OpenPods among
them), checked against the owner's AirPods as described above.

The source is manufacturer-specific data with company ID 0x004C (Apple). The
bytes below come after the company ID:

| Byte | Meaning |
|---|---|
| 0 | 0x07: proximity pairing. Anything else: not this message. |
| 1 | Length of what follows. Only **0x19** (25) carries battery. The 0x11 (17) message, sent with the lid shut, doesn't: ignore it. |
| 3–4 | Model, as written: 0x27 0x20 is the owner's AirPods Pro 3. |
| 5 | Status. Bit 5 (0x20) clear means left and right are swapped in bytes 6 and 7. |
| 6 | Pods' levels: two nibbles, each ×10 %. 0xF means unknown, or the pod isn't there. Unswapped: low nibble left, high nibble right. Swapped: the other way round. |
| 7 | High nibble: charging flags. Unswapped: bit 0 left, bit 1 right. Swapped: the other way round. Bit 2: the case. Low nibble: the case's level, ×10 %, 0xF unknown. |

A nibble of 11 to 14 isn't a level: treat it as unknown.

Captured on 2026-12-08, for the tests:

- Pods 100 % / 100 %, both charging; case 40 %, not charging:
  `07 19 01 27 20 75 aa b4 39 00 08 58 e4 e4 31 6c 3d 8e ba 40 17 62 11 25 5e 04 6d`
- First message after the lid opened: status 0x04 (swapped) and flags 0x9,
  so one pod charging:
  `07 19 01 27 20 04 aa 94 11 00 00 10 e4 e4 31 53 7c 69 00 00 00 00 10 5e 40 5c 56`
- Lid shut, carries no battery, must decode to nothing:
  `07 11 06 29 20 08 31 e4 e4 5b 02 00 00 01 00 77 03 01 00`

**Not checked:** the swap with uneven levels (both pods were at 100 %), Beats,
other AirPods models, and bit 3 of the flags (set while the lid was open).

**Model names:** only 0x2720 → "AirPods Pro 3" was seen. Other names come
from public lists; an unknown model shows as "AirPods".

**Licence:** the repo has no licence, and OpenPods is GPL. Write the decoder
from this table; don't copy code.

### One row per pair

On the Mac, the listener saw two alternating status bytes (0x15 and 0x75)
during one opening, at different signal strengths. That may be each pod
broadcasting on its own. On the Pi, addresses also rotate. The requirement:
opening one pair's case gives **one row**, updated in place for as long as it
broadcasts. Two identical pairs merging into one row is acceptable.

### Listening in the background

- The scanner listens whenever it doesn't get in the way of the Gina:
  - while her link is up (allowed today);
  - while the console sleeps (the link is let go, so the radio is free). *My
    call, not the owner's: it's when the radio is most free, and the Pi runs
    on mains. If the owner says awake only, drop it;*
  - between connection attempts while she's away, without slowing her
    reconnect.
- Background listening should be a **passive** scan, which sends nothing.
  The builder checks on the Pi that AirPods' battery arrives in the
  advertisement itself rather than only in a scan response. If it only comes
  in the scan response, use an active scan.
- The "which scale?" list scans as today, and battery broadcasts heard then
  count too.
- The Mac link does the same, so the feature can be tried on the Mac first,
  as the rest of the console was.

### The screen

- `b` held: the scale's row at the top, as in the mockup: its name, a bar,
  and the percentage in the existing colours. When it hasn't said yet: "The
  scale hasn't said yet."
- Below it, one row per pair heard in the last **10 minutes**, newest first:
  - the model;
  - left, right and case, each coloured by `batteryState()`, and a dash or a
    blank for an unknown level;
  - "charging" if any part is charging;
  - how long ago: "just now" or "4 min ago".

  A pair goes from the list once it's been 10 minutes without a sound from it.
- With nothing heard, a dim line says so and how to get a reading: open an
  AirPods case nearby.
- The help line for `b` says what the screen now shows.
- The demo source makes up a pair or two, so the screen can be seen without
  hardware.

### Testing

- The decoder: the three captured messages above, plus the swap, an unknown
  nibble and an invalid nibble.
- `parseReports()`: keeps manufacturer-specific data.
- Rows: merging and expiry, as pure functions with time passed in.
- The screen: like the other screens in `test_screen.cpp`.
- On the Pi: open a case near it and compare with an iPhone's battery widget.
  Check that the Gina still reconnects as fast with listening on.

## Left to the builder

- The shape of what the links report: a new `Event` kind or something else.
- What identifies a row, within the "one pair, one row" requirement.
- How listening takes turns with connecting while the Gina is away.
- The exact layout within the mockup on the 80×24 grid, including whether the
  big figure stays when nothing has been heard.
- The model-name table.
