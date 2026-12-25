# The board to solder yourself

Gramma's other possible board: two ready-made boards and a few large parts on
a simple two-layer board, instead of the assembled one in [../kicad/](../kicad/).

**Status, 2026-12-25: drawn, never ordered, built or measured.** KiCad finds no
errors, and every pin matches a list typed by hand (`python3 kicad/check.py`).
Which board to build is decided after the breadboard's hot-brew test.

![From above](board-top.png)

60 × 40 mm, with the same four screw holes as the assembled board.
[Circuit](circuit.png), [back](board-bottom.png), [parts](parts.csv).

## Before ordering

**Measure the real amplifier board.** No shop gives its hole spacing. From the
seller's photos its two rows are 15.24 mm apart, so the holes here are slots
that forgive about 0.3 mm either way. Put it on a 1:1 paper print of this board
first, and check the names of its pins against the print.

## What is on it

| | |
|---|---|
| U1 | XIAO nRF52840: radio, USB-C, charger (100 mA at most) |
| U2 | CJMCU-1232: the ADS1232 amplifier |
| Q1, R5, R6, C8 | switch the amplifier and load cell off while asleep |
| Q2, F1 | block a battery that is the wrong way round (unless USB is charging), and limit a short circuit |
| R1, R2 | plain links. If the load cell's midpoint is outside 1.5 to 1.75 V, one becomes a resistor |
| R3, R4, C1 to C3 | keep radio noise out of the load cell's signal |
| SW1 | side button: zero, and wake |
| J5 | 3V3, GND, SCL, SDA, D3, D6: for a motion sensor later, to wake on a knock |

The signal pins are the breadboard prototype's: D7 speed, D8 clock, D9 data,
D10 power-down, D0 temperature. New: D1 button, D2 amplifier switch.

## Soldering

19 small parts, all on the front, none smaller than 2 × 1.25 mm; then the
headers, battery plug, button and two boards. In this order:

1. The small parts. Q1 and Q2 are the same part; F1 has no right way round.
2. **U1, flat on the board,** USB over the back edge. Solder its edge pads.
   Then turn the board over and fill the slot marked "Solder BAT+ here".
   It reaches the BAT+ pad under the XIAO.
3. **Check with a meter** that BAT+ and ground aren't joined: the XIAO's BAT−
   pad is about half a millimetre from that joint.
4. U2 on its pin headers, chip side up, "3.3V" and "+5V" towards the back edge.
5. The battery plug and button, then the load cell's wires: red E+, green S+,
   white S−, black E−, bare shield SH. J4's two wires can go either way.

First power: USB only, no battery. Meter the battery's plug before its first
use: pin 1, marked +, must be plus.

## The program

The prototype's program runs unchanged **if JP1 is bridged with solder**: it
doesn't know about the switch. For the finished scale, leave JP1 open. Then:

- D2 low is on; high or not driven is off. Wait for the supply and the
  amplifier to settle after switching on.
- Before switching off, drive D7, D8 and D10 low, or the amplifier is fed
  through its pins.
- D1 is low while the button is pressed. Use the chip's own pull-up.
- Stop at about 3.5 V on the battery, as on the assembled board.

## What the case would need

The case isn't changed. This board would need:

- the USB opening 12 mm further along and about 1 mm higher (measure it);
- a hole and a small plunger for the button, on the right side;
- the room above the board checked: the amplifier stands on pins.

## Not settled

- The amplifier board's exact size, above.
- Radio range. There is no copper under the antenna, but the case's metal
  sheet is below it, as with the assembled board.
- The battery has two wires here, so charging doesn't stop when it gets hot.
  Use a pack with its own protection.
- Tracks were placed by a program (Freerouting) and looked over, not tuned.

## Sources

[Seeed's board files](https://github.com/Seeed-Studio/OPL_Kicad_Library) for the
XIAO's pads and antenna; the [seller's photos](https://www.aliexpress.com/item/1005009281543273.html)
for the amplifier board; the [ADS1232 datasheet](https://www.ti.com/lit/ds/symlink/ads1232.pdf).
