# scale-board: our own scale, on our own board

A design for a kitchen scale with **no interface**: no display, no visible
buttons, no lights. A platform, a USB-C port, and Bluetooth.

- **Anyone** in range can read the weight and the battery, the way the Gina
  works. Nothing they send changes the scale.
- **A paired device** can also control it (tare, calibrate, settings, new
  firmware) and get the data behind the weight.

**Status, 2026-12-24: a paper design.** Nothing is drawn in KiCad, ordered,
built or measured. Values that came from a datasheet say so; the rest are
starting points or my estimates.

| File | What it covers |
|---|---|
| [electronics.md](electronics.md) | the chips, the circuit, pins, parts list, power |
| [access.md](access.md) | what is open, what needs pairing, how to pair with no buttons |
| [layout-and-bring-up.md](layout-and-bring-up.md) | placing the parts, the first power-up, bench tests |
| [options.md](options.md) | the chips compared, why these won, sources |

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
  adc --> mcu[nRF52840 module<br/>Bluetooth + USB]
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
| Radio | **nRF52840 module** (Raytac MDBT50Q-1MV2) | has USB, already approved as a radio, and it's the chip the firmware plan targets. The newer nRF54L15 saves little here: the load cell uses most of the power |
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

The weight message, its UUID and the weighing logic carry over unchanged. So
does the radio chip, so firmware written for the XIAO moves over with a new
pin map.

## Suggested order

1. **Prove the amplifier on breakouts.** A XIAO nRF52840, an ADS1232 breakout
   and the load cell you mean to use. Run the noise and drift tests in
   [layout-and-bring-up.md](layout-and-bring-up.md).
2. **Prove the access rules** on the same XIAO: open reading, pairing window,
   refused control.
3. **Draw the board** in KiCad, and have five assembled.
4. **Bring it up**, then put it in a case.

Steps 1 and 2 cost little and test the two things most likely to be wrong.

## To decide

1. **Is 5 kg enough for bread?** It includes the bowl. A 10 kg cell fits the
   same board, but doubles the noise to about ±0.08 g, close to the limit for
   coffee. This design assumes **5 kg**.
2. **Should reading always be open?** It is by default, as asked. An owner can
   switch it to paired-only.
3. **A name** for it to advertise. `SCALE` stands in.
4. **Battery, or USB only?** USB only drops the battery and the nPM1300, and
   makes a cheaper, simpler board. This design assumes a **battery**.
