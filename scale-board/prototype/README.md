# The breadboard prototype's program

Runs on a Seeed XIAO nRF52840 wired to an ADS1232 board and the load cell. It
sends ten weights a second over USB, for `record.py`, and over Bluetooth, for
the KitchenPi and a phone. It answers one question: does 0.1 g hold?

**Status, 2026-12-25: never run on the real parts.** Tested as described below.

| Wire | XIAO | | Wire | XIAO |
|---|---|---|---|---|
| ADS1232 PDWN | D10 | | ADS1232 SPEED | D7 |
| ADS1232 DOUT | D9 | | 10k to 3V3, sensor to GND | D0 |
| ADS1232 SCLK | D8 | | | |

GAIN0 and GAIN1 go to 3.3 V; A0, TEMP and CLKIN to ground.

## Using it

1. Press the XIAO's reset button twice, quickly. It shows up as a USB drive.
2. Drag `gramma-prototype.uf2` onto it. The drive disappears by itself, and the
   Mac may complain about that. It's fine.
3. `python3 record.py`. Needs nothing installed.
4. Leave the plate empty for a few seconds and type `zero`. Put 500 g on, wait
   3 seconds and type `cal 500`. Both are kept when the power goes.

Anything else you type becomes a note in the recording, like `hot jar on`.

**Lights:** green, it weighs. Red, something is wrong, and `record.py` says
what. Blue as well, something is connected over Bluetooth.

## What it leaves out

- **Correcting for warmth.** The test is there to see what warmth does. The
  temperature is in every line, so a correction can be tried on the recording.
- **Pairing, and control over Bluetooth.** Anyone can read; only USB can zero
  or calibrate.
- **Battery, sleep and waking.** It runs on USB.

The Bluetooth message is the one in [access.md](../access.md). The KitchenPi
needs the "gramma" row in `scales.cpp`, which isn't on `main` yet.

## Building and testing

With Zephyr 4.3.2 and `ZEPHYR_BASE` set:

    west build -b xiao_ble scale-board/prototype    # makes build/zephyr/zephyr.uf2
    scale-board/prototype/test/run.sh               # Linux, about a minute

- `test_weighing.cpp`: zero, calibration, and the message read back by the
  KitchenPi's own decoder.
- `test_together.py`: the whole program on a computer, with `record.py`
  listening and a pretend amplifier that is also unplugged, stuck and wired
  backwards.
- By hand, once: the XIAO's own file started on a simulated nRF52840 (Renode)
  and sent its ten weights a second to a simulated Bluetooth listener. The
  amplifier and temperature readings were made up there, and USB wasn't tested.
