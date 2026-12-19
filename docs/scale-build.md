# Building the scale

What to buy, how to wire it, and how to test it on the bench. The why is
in the [design](superpowers/specs/2026-12-14-own-scale-design.md); what the
scale says over Bluetooth is in [scale-protocol.md](scale-protocol.md).

## What to buy

Prices are rough, for one scale, from 2026 listings.

| Part | What to look for | About | Why |
|---|---|---|---|
| Seeed XIAO nRF52840 | the plain one, not the Sense (the Sense adds a microphone and a motion sensor we don't use) | €10–15 | Bluetooth, USB-C, a LiPo charger on board, flashed by copying a file |
| NAU7802 breakout | Adafruit's (product 4538, the cheaper) or SparkFun's Qwiic Scale (SEN-15242). It needs its DRDY (or INT) pin brought out | €6–15 | the 24-bit amplifier between the load cell and the XIAO |
| Donor scale | a 0.1 g coffee or jewellery scale, 2–3 kg; see the checks below | €10–20 | its platform, load cell, case and button |
| LiPo battery | one cell, 3.7 V, 500 mAh or more, as big as the case takes, with a JST-PH or bare leads | €5 | weeks between charges in ordinary use |
| Wire and heat-shrink | thin silicone wire (28–30 AWG), a few colours | €2 | |
| Calibration weight | 500 g, class M1 or better; one for all the scales | €5 | the calibration and the linearity test |

**Under €40:** the XIAO at €12, Adafruit's NAU7802 at €7, a €12 donor, a
€5 LiPo and €2 of wire come to €38. The calibration weight is shared, so
it isn't counted.

Optional, for learning: a Raspberry Pi Debug Probe (about €12) on the
XIAO's SWD pads underneath, to step through the firmware in a debugger.
Flashing doesn't need one.

### Checking a donor scale before buying it

- **2–3 kg at 0.1 g.** A 750 g brew with a dripper and a server is about
  1.5 kg.
- **One load cell with four wires.** The cheapest scales sometimes use
  three-wire half-bridge cells in the corners, like a bathroom scale. Skip
  those.
- **Room inside** for the XIAO (21 × 17.5 mm), the NAU7802 breakout (about
  25 × 18 mm) and the battery (a 500 mAh LiPo is about 30 × 20 × 6 mm).
  Battery boxes for two AAA cells are usually that big.
- **A button you can reuse,** and a case that opens with screws, not glue.

## Wiring

| From | To | Notes |
|---|---|---|
| XIAO 3V3 | NAU7802 VIN | the NAU7802's own regulator makes the bridge's voltage from it |
| XIAO GND | NAU7802 GND | |
| XIAO D4 (P0.04) | NAU7802 SDA | I2C |
| XIAO D5 (P0.05) | NAU7802 SCL | I2C |
| XIAO D2 (P0.28) | NAU7802 DRDY (INT on SparkFun's) | goes high when a sample is ready |
| XIAO D1 (P0.03) | the button, other side to GND | the firmware turns on the pull-up; it also wakes the scale from off |
| Load cell red | NAU7802 E+ | excitation + |
| Load cell black | NAU7802 E− | excitation − |
| Load cell green | NAU7802 A+ | signal + (channel A) |
| Load cell white | NAU7802 A− | signal − |
| LiPo + / − | the XIAO's BAT+ / BAT− pads, underneath | charged over the XIAO's USB-C |

The colours are the common ones, not a rule. Check them with a
multimeter before soldering. Across E+ and E− there is about 1 kΩ, and the
same across A+ and A−. Between a wire of one pair and a wire of the other
there is roughly three quarters of that.

The light is the XIAO's own RGB LED, already on the board. Leave a hole or
a thin spot in the case over it.

```
                    load cell
             red  black  green  white
              │     │      │      │
        ┌─────┴─────┴──────┴──────┴────┐
        │  E+    E−     A+     A−      │
        │           NAU7802            │
        │  VIN   GND    SDA  SCL  DRDY │
        └───┬─────┬──────┬────┬────┬───┘
            │     │      │    │    │
        ┌───┴─────┴──────┴────┴────┴───┐
        │  3V3   GND     D4   D5   D2  │
        │       XIAO nRF52840          │──── USB-C: power, charging, flashing
        │  D1         BAT+  BAT−       │
        └───┬──────────┬─────┬─────────┘
            │          │     │
         button       LiPo + −
            │
           GND
```

**Seeed's warning:** while the battery charges, never drive P0.14 high and
never turn off its ADC function. P0.14 switches the divider the firmware
reads the battery through. The firmware only ever drives it low. Don't
reuse it for anything else.

## Flashing

1. Build: `west build -b xiao_ble scale -d build-scale` (see
   [`scale/README.md`](../scale/README.md)).
2. Double-tap the XIAO's reset button. It shows up on the Mac as a USB
   drive. Write the drive's name down here the first time.
3. Copy `build-scale/zephyr/zephyr.uf2` onto it. The XIAO restarts into
   the new firmware by itself.

The firmware logs over the same USB cable: `screen /dev/tty.usbmodem*
115200` on the Mac (quit with Ctrl-A, then K). Every 10 s it logs the net,
the gross and the NAU7802's own temperature.

## On the bench

Each test logs with [`tools/scale_log.py`](../tools/scale_log.py) on the Mac
(`pip install -r tools/requirements.txt` first). The CSVs go in
`captures/`. The targets are the design's; record what comes out, even when
it misses.

1. **Calibrate.** Empty, then the 500 g weight:
   `python3 tools/scale_log.py --tare`, then put the weight on and
   `python3 tools/scale_log.py --calibrate 500`.
2. **Rate and gaps.** Five minutes idle, then through a pour:
   `python3 tools/scale_log.py --duration 300 --out captures/scale-rate.csv`.
   Expect 10 a second, then 2 a second once it has been still for two
   minutes, and 10 a second again as soon as something changes.
3. **Noise.** 300 g left alone for a minute:
   `python3 tools/scale_log.py --duration 60 --out captures/scale-noise.csv`.
   Target: within ±0.1 g.
4. **Hot-water drift.** A server with about 400 g of 90 °C water, left for
   ten minutes:
   `python3 tools/scale_log.py --duration 600 --out captures/scale-drift.csv`.
   Target: under 1 g of drift. Keep the serial log running too, for the
   chip's temperature.
5. **Linearity.** The 500 g weight, then a few kitchen things weighed on a
   kitchen scale you trust, each logged for 10 s with `--duration 10`.
6. **Sign around zero.** Tare with a cup on it, lift the cup: the net goes
   negative and the gross back to about zero.
7. **Several apps.** The logger and Nordic's nRF Connect app on a phone at
   the same time. Both get weights, and a third connection is still
   possible.
8. **gina-console.** A 750 g brew on the Pi, start to finish.
9. **Battery.** From full, connected to the logger, until it stops:
   `python3 tools/scale_log.py --duration 400000 --out captures/scale-battery.csv`
   (a little over four and a half days). The design expects about four
   days at about 5 mA. If that is too long to leave it, stop after ten
   hours: the battery column's drop over those hours says the rest.

`docs/scales.md`, "What the first real scale has to measure", has the
other checks worth doing once: time to the first weight, and wake and
reconnect after it has switched itself off.
