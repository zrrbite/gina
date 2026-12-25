# Gina BLE protocol

What the Goat Story Gina Smart says over Bluetooth Low Energy, as far as we
have worked it out. Goat Story publishes no documentation; everything here
comes from probing one device (`GINA1379`) from a Mac, plus the one earlier
hobby project listed under [Prior art](#prior-art).

Each claim is labelled:

- **confirmed**: observed directly, or defined by the Bluetooth standard
- **inferred**: fits every measurement so far, but rests on one test
- **guess**: a hypothesis, not yet tested

The experiments behind these claims are in [notebook.md](notebook.md); the raw
data is in [`captures/`](../captures).

## Advertising

| What | Value | |
|---|---|---|
| Local name | `GINA` + 4 digits (ours: `GINA1379`) | confirmed |
| Advertised service | `91341521-bac2-42d9-bbb3-942f7a10976c` | confirmed |
| Manufacturer / service data | none | confirmed |
| Advertising rate when idle | slow: a 10 s scan missed it, a 30 s scan found it | confirmed |

No pairing or bonding is needed: reads and notifications work on a plain
connection. **The Gina takes one connection at a time.** On 2026-11-28 a
second console on the Pi couldn't connect while another held the link.
**confirmed** macOS negotiated an ATT MTU of 23 (the minimum), which is enough
for every value seen so far.

## GATT table

| Handle | UUID | Properties | Value at rest | Meaning | |
|---|---|---|---|---|---|
| 12 | `180F` Battery Service | | | | confirmed |
| 13 | `2A19` Battery Level | read, notify | `64` (100) | battery, % | confirmed |
| 16 | `91341521-…` | | | Gina service | confirmed |
| 17 | `91341522-…` | notify | `40 69 00 00` (26944) | raw weight, counts | confirmed |
| 20 | `91341523-…` | read, write | `e0 54 00 00` (21728) | calibration, counts per kg | inferred |
| 22 | `91341524-…` | read, write | `00` | unknown | |
| 24 | `91341525-…` | read, notify | `00` | unknown | |

`…` stands for the shared suffix `-bac2-42d9-bbb3-942f7a10976c`. Every
notifying characteristic has a Client Characteristic Configuration descriptor
(`2902`) one handle after its value. There is no Device Information Service
(`180A`), so the firmware version is not readable this way.

All multi-byte values are little-endian.

## Battery Level (`2A19`)

Standard Bluetooth battery characteristic: one byte, percent. It notifies on
change (it dropped from 100 to 97 during the first hands-on test). **confirmed**

- A read straight after connecting answers 100 whatever the real level is;
  the level itself arrives as a notification about a minute later. On
  2026-11-30 the console's trace had `battery 100 % (read)` at 5.6 s and
  `battery 74 % (notified)` at 64.5 s. **confirmed**: by 2026-12-25 the traces
  had 100 in 79 of 89 such reads, and the first notified level 42 to 59 s
  later in 53 of 56 connections, 111 to 119 s in the other three. The
  console keeps a notified level over a read, and shows a read only when
  nothing has contradicted it for three minutes.
- **The last quarter goes fast.** One discharge is on record, 9 to 11
  December 2026: 43 to 27 % took 21.5 hours, and the next reading, 11 hours
  after that, was 0. She still weighed then, for at least five minutes. How
  long she was connected in those hours isn't known. So her red starts at
  30 %, and a level from an earlier connection is shown as an old one.

## Weight (`91341522`)

- **Notify only**, about 10 times a second (every 90–110 ms), whether or not
  the weight changes. **confirmed**
- **uint32, little-endian, raw load-cell counts.** It is not zeroed: with
  nothing added the Gina read about 26944. Taring happens in the app.
  **confirmed**
- **About 21.7 counts per gram.** Putting a 209 g object on raised the reading
  by about 4530 counts. **confirmed** (one reference weight)
- **Noise at rest:** ±3 counts, about ±0.15 g. **confirmed**
- **Settling:** a 209 g object placed by hand settled in about 0.8 s.
  **confirmed**
- **Glitches and gaps:** now and then a single sample is far off and the next
  one is back to normal: 37767, 37760, 35658, 29574, 3997 and 2994 have all
  been seen at rest. Separately, notifications sometimes pause for 0.5 s.
  **confirmed**
- **They recur on a roughly 27 s cycle.** In a 5-minute capture, gaps or
  spikes landed at 33.5, 60.9, 114.8, 141.5, 195.5, 249.2 and 276.1 s. Each
  falls about one or two 27 s periods after the one before. Some periods
  produce nothing. More one-off spikes show up in the first few seconds after
  connecting. **confirmed**
- **guess:** some periodic firmware task, such as a battery measurement,
  briefly disturbs the load-cell reading.
- **Most glitches last one sample, but not all.** At 249.4 s the capture has
  two bogus samples in a row (35658, 35658), right after a 0.5 s gap. A
  3-sample median lets that through as a 400 g jump. **confirmed**
- A client must drop bursts of up to two samples that jump and then revert,
  and tolerate a 0.5 s gap. A 5-sample median does both, at 200 ms of lag.
  Over the whole 5-minute capture it lets no glitch through.
  `console/core` uses it.

## Calibration (`91341523`)

uint32, little-endian, read/write. Ours holds **21728**.

**inferred:** this is the scale's calibration factor in **counts per
kilogram**. 21728 / 1000 = 21.728 counts per gram, and the 209 g test measured
4530 / 209 = 21.67. The reference scale only reads to 1 g, so the two agree to
within its precision. Using it, the test object weighs
4530 × 1000 / 21728 = 208.5 g.

The official app has a function to calibrate the scale against a known
weight. **guess:** that function is what writes `…1523`, presumably with
Δcounts × 1000 / known grams for the reference weight.

**Do not write to it** until a capture shows what the official app writes. A
wrong value makes every reading wrong. Our unit's original value is
`e0 54 00 00` (21728), recorded here so it can be restored.

## Unknown (`91341524`)

One byte, read/write, `00`. It did not change during any test (polled every
2 s). Not written to yet.

## Unknown (`91341525`)

One byte, read/notify, `00`. It sent no notification and did not change when
weight was added or removed. The Gina has no button (it is on whenever it has
power), so it is not a button event.

## What the official app does with it

From using the official iOS app (not yet confirmed by a capture):

- **SET:** you put the coffee in and the app shows the dose. You pick a
  ratio, and it gives you the amount of water.
- **BREW:** the app runs a brew timer and shows how far the poured water is
  towards the target.
- **Calibrate:** you put a known weight on the scale, and the app adjusts the
  calibration.

Everything except calibration is arithmetic on the weight stream, plus a
timer. **guess:** the weight stream is the only data that matters in
practice, and starting a brew sends nothing to the device.

## Converting to grams

```
grams = (raw − zero) × 1000 / calibration
```

- `raw`: the latest weight notification (`91341522`), after glitch filtering
- `zero`: a raw reading taken when you tare (the device has no tare that we
  have found)
- `calibration`: the value read from `91341523` once after connecting

## Open questions

- Does the official app write anything during SET or BREW, or only during
  calibration? A capture of each flow would settle it.
- What exactly does calibration write to `…1523`?
- What do `91341524` and `91341525` do, if anything? The official app may
  not use them at all.
- Do the glitch samples mean anything?
- Does the Gina drop the connection when idle? (She doesn't advertise while
  connected, and accepts only one connection.) Not in two and three quarter
  hours: on 2026-12-23 a link nobody read stayed up that long, the Gina
  sending weight all the while ([notebook](notebook.md)).
- What does the raw zero represent? 26944 counts is about 1240 g at the
  inferred calibration, which could be the weight of the parts resting on the
  load cell, or just an ADC offset.

## Prior art

- [djgrant/coffee-app](https://github.com/djgrant/coffee-app) (2022): a small
  Web Bluetooth page that subscribes to `91341522` and tares in software. It
  found the service and weight UUIDs. It divides counts by 10, treating them
  as 0.1 g, which does not match our unit (about 21.7 counts per gram). Their
  calibration may differ, or that was an assumption.
