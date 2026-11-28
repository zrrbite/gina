# Lab notebook

Dated record of every experiment: what was done, what was seen, what it
showed. Newest first. Conclusions are collected in [protocol.md](protocol.md);
raw data is in [`captures/`](../captures).

## 2026-11-28: first contact

### Prior art

Web and GitHub searches turned up no protocol documentation from Goat Story and
no discussion on forums or Home Assistant. One hobby project,
[djgrant/coffee-app](https://github.com/djgrant/coffee-app) (2022), reads
weight over Web Bluetooth. It gave us the device name prefix `GINA`, the
service `91341521-bac2-42d9-bbb3-942f7a10976c` and the weight characteristic
`91341522-…`. [dodopok/gina-coffee-scale](https://github.com/dodopok/gina-coffee-scale)
is an empty repo.

### Scan

`tools/scan.py` from a MacBook a few metres away. A 10 s scan missed the Gina;
a 30 s scan found `GINA1379` at −75 dBm, advertising the Gina service UUID and
nothing else. The Gina's blue light was flashing slowly.

### GATT dump

`tools/dump_gatt.py` → [`captures/2026-11-28-gatt-dump.txt`](../captures/2026-11-28-gatt-dump.txt).

The device has two services: the standard Battery Service and the Gina
service, which holds four characteristics, `…1522` through `…1525`. Each
readable characteristic was read once, then all three notifying ones were
subscribed to for 15 s. Only weight (`…1522`) notified, about every 100 ms,
holding at 26943–26946 counts with two one-sample outliers (`0x9387`,
`0x7386`), each followed by about 0.5 s of silence.

### Hands-on test with a known weight

`tools/log_session.py --duration 300` → [`captures/2026-11-28-handson.csv`](../captures/2026-11-28-handson.csv).
Recording started 14:01:04.

| Time | What was done | What `…1522` did |
|---|---|---|
| 14:01:07 | nothing on the Gina but its usual parts | 26944 |
| 14:01:10 | — | one-sample glitch: 37760 |
| 14:02:03 | placed a 209 g object (weighed on another scale, 1 g resolution) | rose to 31472–31476 in about 0.8 s |
| 14:02:05 | — | battery notified 100 → 97 |
| 14:02:24, 14:02:42 | object nudged, then removed | wobbled, back to 26944–26949 |
| 14:02:58 | — | one-sample glitch: 3997 |
| 14:03:09–14:03:16 | touched the base, looking for a button | dipped as low as 25219 (about −80 g) for several seconds |

`…1523`, `…1524` and `…1525` were polled every 2 s and never changed;
`…1525` sent no notifications. 2995 weight samples in 301 s: 9.95 Hz.

Every disturbance not caused by a hand on the Gina, whether a 0.5 s pause in
notifications or a one-sample spike, sits on a roughly 27 s grid:

| t (s) | Δ from previous (s) | What |
|---|---|---|
| 33.5 | | 0.5 s gap |
| 60.9 | 27.4 | 0.5 s gap |
| 114.8 | 53.9 (2 × 27) | spike to 3997 |
| 141.5 | 26.7 | small spike to 27015 |
| 195.5 | 53.9 (2 × 27) | 0.5 s gap |
| 249.2 | 53.8 (2 × 27) | 0.5 s gap, spike to 35658 just before |
| 276.1 | 26.8 | spike to 37767, 0.5 s gap, spike to 2994 |

The slots at about 88, 168 and 222 s were clean. The spike at 6.1 s, shortly
after connecting, is off the grid, like the two seen in the first dump.

What it showed:

- 209 g moved the reading by 4530 counts: **21.67 counts per gram**.
- `…1523` holds 21728, and 21728 / 1000 = 21.728. That `…1523` is a
  calibration factor in counts per kilogram fits within the reference scale's
  1 g precision (208.5 g computed against 209 g measured).
- The Gina has **no button**; it is on whenever it has power. So `…1525` is not
  a button event. The official app has a **start brew** action, which could
  be a command; `…1524` is the obvious candidate. Untested.
- The flow valve is not sensed.
- Pressing or leaning on the base pushes the reading *below* the empty value,
  so a client can't assume weight only goes up during a brew.

### The official app's features

Going through the official iOS app afterwards: **SET** weighs the coffee
dose and works out the water from a chosen ratio; **BREW** runs a timer and
shows the poured water against the target; a **calibrate** function takes a
known weight. All of it except calibration is app-side arithmetic on the
weight stream. That makes calibration the likely writer of `…1523`, and
suggests starting a brew sends nothing.

### Next

Capture the official iOS app's traffic with Apple's Bluetooth logging profile
and PacketLogger, once per flow: SET, BREW, and calibration with a known
weight. It should confirm that SET and BREW write nothing, show what
calibration writes to `…1523`, and show whether `…1524` and `…1525` are used
at all.
