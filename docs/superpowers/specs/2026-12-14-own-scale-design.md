# Our own scale: headless, Bluetooth, for pour-over

Design, 2026-12-14. For Martin's approval; nothing is built yet.

## Intent

A coffee scale with no display that sends its weight over Bluetooth LE. The
owner's phone, tablet, laptop or a Pi like gina-console's is the display,
and the owner's own AI writes the app they want. So the protocol is the
product: one page, every byte with an example, nothing left to work out.

**Who:** a handful of people for now, each scale built by hand from
off-the-shelf parts.

**Why**, in Martin's words: to "make it cheaper" than buying an open scale
(Decent's Half Decent Scale, about €125), "plus the fun of making our own,
learning something". What to learn: "the firmware and the BLE side of it".
"Pour over only for now."

## What success looks like

1. **The page is enough.** An AI given only the protocol page (no repo, no
   code) writes a working live weight display on its first try: a Web
   Bluetooth page in Chrome, or a Python script.
2. **gina-console brews with it** on the Pi as it does with the Gina: a
   750 g brew, start to finish.
3. **Parts under €40 a scale** (my call: the electronics are €15–25, the
   rest is the donor scale and a battery).
4. **Steady:** 0.1 g, 10 weights a second. An untouched 300 g load moves no
   more than ±0.1 g over a minute, and drifts less than 1 g over the ten
   minutes of a 750 g brew with hot water on it (my numbers, to be measured;
   see Bench tests). The bench tests record how close it comes. If it
   misses, correcting for temperature is a later step with its own design,
   not this build (my call). Each bench reading also logs the NAU7802's own
   temperature, which needs no extra wiring, so that later step has data.
5. **Martin can say what every part of the firmware does.** It is written,
   not assembled from libraries that hide the Bluetooth.

## Goals

- Weight in grams, 10 a second, to 0.1 g, from 0 to 2 kg.
- The weight streams as soon as an app subscribes: no handshake, no
  keep-alive, no frame split across notifications.
- Tare and calibration from an app; tare from a button too.
- Up to three apps connected at once. The Gina takes one, and on
  2026-11-28 a second console was locked out.
- Battery level and firmware version, through Bluetooth's standard Battery
  and Device Information services.
- Weeks between charges in ordinary use, and about four days connected all
  day to a console on battery. At the console's bench it can simply live on
  USB (see Power).
- Tests that need no board: the weighing logic on the Mac, the Bluetooth in
  a simulator on Linux.

## Non-goals, for this version

- Espresso: a small platform under a machine, a faster response.
- A display, a timer, flow rate, brew logic. Apps do these.
- Speaking the Gina's or Decent's protocol. Ours is our own, and
  gina-console gets a row for it. A Decent-compatible service, so that
  existing apps read it too, could come later.
- Pairing, bonding, encryption.
- Updates over the air. A handful of scales are flashed over USB. (Zephyr's
  MCUboot with SMP over Bluetooth would be a good later lesson.)
- A circuit board of our own, a designed case, selling it, radio approval.
- **The MacBook app** Martin asked for on 2026-12-14 ("an alternative UI for
  a macbook pro … something nice, that the user could use if they are in
  the kitchen anyway") is the next project, with its own design, after this
  one. It is also the first real user of the protocol page.

## Anti-goals: failure even if it works

- A protocol an AI can't get right from the page alone.
- Weights that need arithmetic in every app, like the Gina's raw counts and
  separate calibration factor.
- Anything taken from another maker's identity: no Goat Story or Decent
  UUIDs or names.
- A scale that slows down or sleeps while someone is pouring.
- Firmware that works but that Martin can't explain.

## Constraints

- **gina-console's link on the Pi** (`docs/scales.md`, "What the console
  needs from a scale"): a bare ATT socket without bluetoothd, so no
  pairing. The MTU stays at 23, so a notification carries at most 20
  bytes. Its receive loop wakes every 200 ms. It allows one fixed write
  after subscribing (we need none). It zeroes in software and never tares.
  It doesn't drop a scale that goes quiet, so a slower idle rate is safe.
- **Development is on the Mac** (Apple Silicon). Zephyr builds and flashes
  from macOS, but its Bluetooth simulator (BabbleSim, the `nrf52_bsim`
  board) produces Linux x86 executables and is tested only on Linux x86.
  The first setup task tries it in an x86-64 Linux container on the Mac
  (Docker is installed). If it won't run there, the Bluetooth tests are run
  by hand on the board until a Linux x86 machine is set up for it: the NUC
  is x86-64 Arch, but its root partition is full and it isn't reachable
  over SSH yet (my call).
- **Zephyr has no driver for the NAU7802.** A community out-of-tree one
  exists. We write our own.
- **The XIAO nRF52840** has a BQ25101 charger on board. Seeed's warning:
  while charging, don't drive P0.14 high or turn off its ADC function (it is
  part of the battery-voltage reading).
- **Hot water.** The server and the water warm the platform and the load
  cell, and load cells creep under a steady load. Both are measured on the
  bench before the firmware tries to correct anything.

## Approaches

| | A. nRF52840 + Zephyr | B. ESP32-C3 + ESP-IDF |
|---|---|---|
| Board | Seeed XIAO nRF52840, €10–15, with a charger | ESP32-C3 SuperMini, €3–5 |
| What you learn | What most commercial Bluetooth devices run on. Zephyr is a real embedded OS with its own Bluetooth stack, and you declare the services yourself | Espressif's C toolchain on CMake, with the NimBLE stack; you still write the services |
| Battery | weeks on a small battery | days; wants USB |
| Tests without a board | the firmware builds as a Linux program, Bluetooth included | mostly needs the board |
| Learning curve | steeper, and more to learn | gentler, many examples |

Dropped: an ESP32 with Arduino and an existing open firmware
(almost-decent-scale, WeighMyBru). It is the quickest way to a working scale,
but its libraries hide the firmware and Bluetooth that Martin wants to learn.

**Martin chose A** ("go with A"). It costs about €10 more a scale.

## Hardware

My calls throughout.

| Part | Choice | Why | About |
|---|---|---|---|
| Board | Seeed XIAO nRF52840 (not the Sense), Zephyr board `xiao_ble` | small, USB-C, LiPo charger, UF2 bootloader (flash by copying a file) | €10–15 |
| Amplifier | NAU7802 breakout (Adafruit, or SparkFun's Qwiic), on I2C | 24 bits, 10–320 samples a second, programmable gain, its own regulator for the bridge. The HX711 is out: 10 or 80 samples a second, bit-banged, noisier at 80 | €6–15 |
| Load cell, platform, case, button | a cheap 0.1 g coffee scale of 2–3 kg, gutted: keep the platform, the cell, the case and the button, discard its board | the mechanical side isn't what Martin wants to learn, and a good platform is the hard part to make cheaply | €10–20 |
| Battery | LiPo, as big as the case takes, 500 mAh or more | | €5 |
| Light | the XIAO's RGB LED, seen through the case | | |
| Calibration weight | 500 g, one for all the scales | | €5 |

Optional, for learning: a debug probe (the Raspberry Pi Debug Probe, about
€12) on the XIAO's SWD pads, to step through the firmware. Flashing doesn't
need one.

Wiring: the NAU7802 on the XIAO's I2C (SDA D4, SCL D5), with its DRDY pin
on a GPIO, so each sample raises an interrupt. The load cell's four wires go
to the NAU7802's E+, E−, A+ and A−. The button goes to a GPIO with a
pull-up that can wake the chip from off. The battery goes on the XIAO's BAT
pads.

## Protocol

My calls. It is written up as its own page, `docs/scale-protocol.md`, meant
to be handed to an AI on its own. Here is what it says.

**Advertising:**

- The name is `SCALE-` followed by the last four hex digits of the device
  address. `SCALE` stands in until Martin names it.
- The scale service's UUID is in the advertisement, so apps can filter on
  it.
- It stays connectable while fewer than three apps are connected.

**UUIDs:** the base is `47d4xxxx-99aa-4f88-926c-dbf4d93e78b8`, freshly
generated.

| Service / characteristic | UUID | Properties |
|---|---|---|
| Scale service | `47d40001-…` | |
| Weight | `47d40002-…` | read, notify |
| Control | `47d40003-…` | write with response |
| Battery service, Battery Level | `180F`, `2A19` | read, notify; percent |
| Device Information: manufacturer, model, firmware revision | `180A`: `2A29`, `2A24`, `2A26` | read |

**Weight:** 13 bytes, little-endian.

| Bytes | Type | Meaning |
|---|---|---|
| 0–3 | int32 | net weight in milligrams: after the last tare, negative below zero; good to about 0.1 g |
| 4–7 | uint32 | milliseconds since the scale started, when it was measured (wraps after 49 days) |
| 8 | uint8 | flags: bit 0 settled (steady within ±0.2 g for the last second), bit 1 over the range, bit 2 not calibrated; bits 3–7 are zero |
| 9–12 | int32 | gross weight in milligrams: from the zero the scale takes when it is switched on. No tare moves it |

Example: `98 3a 00 00 e8 03 00 00 01 d8 47 03 00` is a net 15,000 mg
(15.0 g) and a gross 215,000 mg (215.0 g), measured at 1.000 s, settled:
15 g of coffee in a 200 g dripper that was tared.

A tare, from the button or from any app, moves the net weight for every
connected app. An app that keeps its own zero reads the gross weight, so a
tare it didn't ask for can't look like a cup being lifted (my call; the
reviewer's catch). gina-console is such an app.

**Rate:**

- While weighing: one notification every 100 ms.
- Once nothing has changed by more than 0.5 g for two minutes: one every
  500 ms. The weighing itself carries on at full rate; only the
  notifications slow down.
- Back to every 100 ms within 0.5 s of any change.

**Control:** the first byte is the command.

| Bytes | Command |
|---|---|
| `01` | Tare: the weight now on it becomes zero, for every connected app. |
| `02` + uint32 mg | Calibrate: the known weight now on it (after a tare with it empty) weighs this much. It is stored and survives power-off. |

An unknown command or a wrong length is refused with an ATT error. The page
lists the codes.

## Firmware

My calls.

- **Zephyr through the nRF Connect SDK**, Nordic's Zephyr distribution.
  Nordic's free DevAcademy courses ("nRF Connect SDK Fundamentals",
  "Bluetooth Low Energy Fundamentals") are written for it, and they are the
  learning path.
- **In C,** like Zephyr's own code, samples and courses, so what Martin
  reads matches what he writes. The weighing logic is plain C with no
  Zephyr headers, so it builds and is tested on the Mac.
- **In this repo:** the firmware in `scale/`, the protocol page in `docs/`,
  and gina-console's row in `console/core/src/scales.cpp`. All three change
  together.

The parts:

- `scale/drivers/nau7802/`: our Zephyr sensor driver, an out-of-tree module
  with the devicetree binding `nuvoton,nau7802`. It sets gain 128 and 80
  samples a second, calibrates the chip's own offset, and reads on DRDY.
- `scale/src/weigh.c` (pure logic): counts to milligrams (a zero offset and
  counts per gram), tare, calibration, and a filter from 80 samples a
  second down to 10 weights a second. The filter must not lag a pour by
  more than 200 ms. Also here: the settled flag, and when to go idle and
  come back.
- `scale/src/ble.c`: advertising, the three services, notifications to
  every subscribed connection, and the control writes.
- `scale/src/power.c`: the button, the LED, the battery voltage as a
  percentage, idle and off.
  - The button: a press tares (and wakes the scale when it is off); a
    3-second hold switches it off.
  - The LED: blue blinks while advertising, green flashes on connecting,
    red means under 15 %. The XIAO's own LED shows charging.
- Calibration is kept in flash (Zephyr settings on NVS).

**Power**, as estimates to measure:

- The load cell's bridge (about 1 kΩ) draws around 3 mA whenever it is
  powered, so it dominates.
- **Connected:** about 5 mA, weighing or idle, so 500 mAh lasts about four
  days connected all day. The bridge stays powered while any app is
  connected (my call). Switching it on only around each reading would cut
  idle current to under 1 mA, but it heats and cools the load cell, so the
  zero would drift for a while after waking: just when a brew begins. A
  steady weight wins over battery life, and at the console's bench the
  scale can live on USB.
- **Idle while connected:** the goal is under 1 mA, by powering the bridge
  only around each reading. That gives about three weeks connected to a
  console all day.
- **Off:** after 10 minutes with no connection, the chip switches off
  (microamps). The button wakes it.

## gina-console

- **A new row:** recognised by the scale service, weight on `47d40002`, no
  start write, battery from `180F`.
- **A new decoder:** the gross weight (bytes 9–12), as int32 milligrams,
  becomes tenths of a gram on top of `ZERO_COUNTS`, like the other
  weight-sending scales. It reads the gross weight because the console
  keeps its own zero, so a tare from the button mid-brew doesn't move its
  reading.
- **Tested** with the example frames from the protocol page.

## Tests

1. **On the Mac:** `weigh.c`'s tests in a plain CMake target, like gina's
   core. They cover counts to grams, tare, calibration, the filter's lag on
   a pour-shaped ramp (under 200 ms), the settled flag, idle and back, and
   that a tare moves the net weight and not the gross.
2. **In the simulator, on Linux x86:** the firmware on `nrf52_bsim` with a
   test app in the role of the phone, and a fake driver feeding counts. It
   checks connecting, subscribing, 10 notifications a second in the page's
   layout, three apps at once, tare and calibrate writes, and bad commands
   refused.
3. **gina-console:** the row decodes the page's examples.
4. **On the bench,** with the real scale: the list in `docs/scales.md`,
   "What the first real scale has to measure", plus:
   - noise with 300 g left for a minute;
   - drift with a server of 90 °C water for 10 minutes;
   - linearity against the 500 g weight and a few kitchen things;
   - battery hours weighing and idle.
5. **The AI test:** a fresh AI given only the page writes a working
   display.

## Who builds what

Martin chose the split ("go with 3"): Claude builds the parts that aren't
what he wants to learn, and he writes the two that are.

**Martin writes,** and Claude reviews:

- the NAU7802 driver (`scale/drivers/nau7802/`);
- the Bluetooth service (`scale/src/ble.c`).

**Claude builds:**

- the app's skeleton: it builds for `xiao_ble` and for `nrf52_bsim`, boots
  and logs over USB, so Martin's code has a home;
- `weigh.c` and its Mac tests;
- the simulator setup, with a fake driver and a test app in the role of the
  phone;
- `power.c` (my call: Martin didn't name it, and he can take it over);
- gina-console's row and decoder, with their tests;
- the protocol page;
- the wiring guide and a Mac logging script for the bench tests.

**Each of Martin's parts gets its tests before he starts it,** so every
exercise has a finish line (my call):

- for the driver, a test against Zephyr's I2C emulator, faking the NAU7802;
- for the Bluetooth service, the simulator tests from Tests, item 2.

**Martin does the hands-on work:** buying the parts, soldering, gutting the
donor scale and running the bench tests.

The plan puts Claude's board-free parts first, while Martin takes the
courses and the parts arrive. The shopping list is its first step.

## Learning path

My proposal. First the two DevAcademy courses above. Then build in this
order, so each step shows something working:

1. Blink the XIAO.
2. Weight over USB serial (the driver).
3. Weight as a Bluetooth notification, read with Nordic's nRF Connect app
   on a phone.
4. Tare and calibration.
5. Power.
6. The protocol page and the console row.
7. Into the donor scale.

## Left to the builder

- The filter, within the 200 ms bound, and the settled thresholds.
- Connection and advertising intervals.
- The ATT error codes.
- Pins beyond those named.
- Which donor scale: 2–3 kg, 0.1 g, with room inside for the XIAO, the
  NAU7802 and a battery.
- Whether to read the community NAU7802 driver as a reference.

## Open

- **The name,** for the advertisement and the page: Martin's to choose.
  `SCALE` stands in until then.
