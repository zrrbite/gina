# Gramma: our own scale, on our own board

Gramma is a design for a kitchen scale with **no interface**: no display, no
visible buttons, no lights. A platform, a USB-C port, and Bluetooth.

- **Anyone** in range can read the weight and the battery, the way the Gina
  works. Nothing they send changes the scale.
- **A paired device** can also control it (tare, calibrate, settings, new
  firmware) and get the data behind the weight.

**Status, 2026-12-25: the circuit is drawn** ([picture](kicad/circuit.png))
**and the board is laid out,** draft 4. KiCad finds no errors in it, and a
review by a second Claude is worked in. Nothing is ordered, built or measured.

![The board in 3D, 60 × 40 mm](kicad/board-3d.png) Values that came from a datasheet say so; the rest are
starting points or my estimates.

| File | What it covers |
|---|---|
| [kicad/](kicad/) | the circuit, for KiCad 10; `python3 kicad/check.py` checks it |
| [case/](case/) | the case: a first 3D model, checked for collisions |
| [electronics.md](electronics.md) | the chips, the circuit, pins, parts list, power |
| [access.md](access.md) | what is open, what needs pairing, how to pair with no buttons |
| [layout-and-bring-up.md](layout-and-bring-up.md) | placing the parts, the first power-up, bench tests |
| [test-parts.md](test-parts.md) | what to buy for the first test, with prices |
| [options.md](options.md) | the chips compared, why these won, sources |

A proof of concept of a Bluetooth scale is being built in its own repo,
[zrrbite/gramma](https://github.com/zrrbite/gramma) (private for now).

## What it's for

Coffee, bread, everyday weighing, and timers, on **one scale**:

| Use | What it needs | How it's met |
|---|---|---|
| Coffee | steady to 0.1 g, quick to follow a pour | a quiet amplifier; ten weights a second |
| Bread | a bowl plus dough, up to 5 kg | a 5 kg load cell rated 2 mV/V |
| Everyday weighing | zero it for each ingredient | every app can keep its own zero, unpaired |
| Timers | nothing from the scale | they run and ring in the app or on the Pi, as they do today; each weight carries its own time, so an app can time a pour |

## The design in one picture

```mermaid
flowchart LR
  cell[Load cell<br/>4 wires] --> adc[ADS1232<br/>24-bit amplifier]
  adc --> mcu[nRF52833 module<br/>Bluetooth + USB]
  accel[LIS2DW12<br/>wakes on a knock] --> mcu
  usb[USB-C] --> pmic[nPM1300<br/>charger, power]
  usb -->|data| mcu
  batt[LiPo] <--> pmic
  pmic -->|3.3 V| mcu
  pmic -->|VSYS| ldo[Quiet 3.3 V<br/>switched] --> adc
  ldo --> cell
  mcu -.->|anyone: weight, battery| open[Any phone, Pi or laptop]
  mcu <-.->|paired: control, raw data| owner[Your phone]
```

## The choices that matter

| Question | Choice | Why |
|---|---|---|
| Amplifier | **ADS1232**, not the NAU7802 | about a third of the noise at 80 samples a second: on the 5 kg cell, about ±0.04 g against ±0.13 g |
| Load cell | **5 kg, 2 mV/V**, low creep | takes a bowl of dough and still leaves room for 0.1 g |
| Radio | **nRF52833 module** (Raytac MDBT50Q-512K) | has USB and is sold as an approved radio. It is the nRF52840 with half the memory, about €2 cheaper, and the nRF52840 version fits the same pads. The newer nRF54L15 saves little here: the load cell uses most of the power |
| Pairing | **a 60-second window when USB is plugged in** | needs no button. A fixed code on a label is unsafe (see [access.md](access.md)) |
| Waking up | **a knock**, or putting something on it | an accelerometer that listens on about 1 µA |
| Analog supply | **3.3 V**, never 3.0 V | at full gain both amplifiers need the cell's midpoint 1.5 V from each rail, so 3.0 V leaves no margin |

## How it relates to the first design

An earlier design (2026-12-14, on the `own-scale` branch, not on `main`) is a
hand-wired scale: a Seeed XIAO nRF52840 and a NAU7802 breakout inside a gutted
coffee scale. It ruled out a board of our own and pairing. This folder is the
next step, and differs in three ways:

1. **A real circuit board** in place of breakouts.
2. **Pairing.** There, any connected app may tare and calibrate. Here, control
   needs pairing.
3. **ADS1232** in place of the NAU7802, so it needs a different driver.

The weight message, its UUID and the weighing logic carry over unchanged. The
radio chip is a close relative with half the memory, so firmware written for the
XIAO moves over with a new pin map, if it fits.

## Suggested order

1. **Prove the amplifier on breakouts.** A XIAO nRF52840, an ADS1232 breakout
   and the load cell you mean to use. Run the noise and drift tests in
   [layout-and-bring-up.md](layout-and-bring-up.md).
2. **Prove the access rules** on the same XIAO: open reading, pairing window,
   refused control.
3. **Draw the board** in KiCad: the outline first, since the case depends on
   it, then the parts and tracks. Have it reviewed by someone who didn't draw it.
4. **Order two, assembled.** The maker is AISLER in Germany: it takes the KiCad
   file and assembles from one board up. First boards often need a small fix.
5. **Bring it up**, then print the case around it.

Steps 1 and 2 cost little and test the two things most likely to be wrong.
The drawing can go on meanwhile, but **nothing is ordered before step 1 passes.**

## Decided

2026-12-24:

- **5 kg**, bowl included. A 10 kg cell would fit the same board but double the
  noise to about ±0.08 g, close to the limit for coffee.
- **Reading is open** to anyone. An owner can still switch it to paired-only.
- **Battery**, charged over USB-C.
- **Timers stay in software**, in the apps and on the Pi.

2026-12-25:

- **The name is Gramma**, for now. It's printed on the board, and it's the name
  to advertise over Bluetooth. Files and folders still say `scale`.
- **Holes for adding things later** ([J6](electronics.md#expansion-j6)): power,
  I2C and five radio pins. The factory leaves them empty.
