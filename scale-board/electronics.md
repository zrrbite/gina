# Electronics

The drawing in [kicad/](kicad/) is the authority on what connects to what; this
explains it.

![The circuit, draft 4](kicad/circuit.png)

Part values marked **(datasheet)** were read from the maker's documents; see
[options.md](options.md#sources). Others are starting points to check when the
schematic is drawn.

## The parts

| Part | Job | Key facts |
|---|---|---|
| **Raytac MDBT50Q-512K** | Bluetooth, USB, runs everything | nRF52833 module with chip antenna, 10.5 × 15.5 mm, 512 KB flash and 128 KB RAM (datasheet). The nRF52840 version, MDBT50Q-1MV2, fits the same pads |
| **TI ADS1232** | reads the load cell | 24 bits, gain 128, 10 or 80 samples a second, TSSOP-24; about 1.4 mA running (datasheet) |
| **Load cell** | the weight | one single-point bar, four wires, about 1 kΩ, **5 kg, 2 mV/V**. A 1 mV/V cell has half the signal and twice the noise in grams. Check its creep too (below) |
| **TI TPS7A20, 3.3 V** | quiet supply for the cell and ADS1232 | 7 µV noise, 6.5 µA, an enable pin so the bridge can be switched off (maker's page) |
| **Nordic nPM1300** | charger, main 3.3 V, battery gauge, storage mode | charges at 32–800 mA, USB-C detection, 370 nA in ship mode (maker's page). Zephyr has drivers for it |
| **ST LIS2DW12** | wakes the scale | 1 µA at 12.5 Hz in its lowest mode (datasheet). Zephyr has a driver |
| **LiPo, 1000 mAh, protected** | | with a 10 kΩ thermistor if possible, so charging stops when hot |

## Why 0.1 g is hard

The 5 kg cell, rated 2 mV/V and powered at 3.3 V, gives 6.6 mV at full load.
So **0.1 g is 132 nanovolts**. Datasheet noise at gain 128 and 80 samples a
second, averaged by 8 to get ten weights a second:

| Load cell | NAU7802 (150 nV) | ADS1232 (48 nV) |
|---|---|---|
| 3 kg, 1 mV/V | ±0.16 g | ±0.05 g |
| 3 kg, 2 mV/V | ±0.08 g | ±0.03 g |
| **5 kg, 2 mV/V** (chosen) | ±0.13 g | **±0.04 g** |
| 5 kg, 1 mV/V | ±0.27 g | ±0.09 g |
| 10 kg, 2 mV/V | ±0.27 g | ±0.09 g |

These are calculations, as ±3.3 times the rms noise, and assume the noise
averages down perfectly. A real board will be somewhat worse. For scale, the
Gina holds about ±0.15 g at rest ([protocol.md](../docs/protocol.md)).

**Drift is a separate problem.** Heat from a hot server and slow creep under
load can both exceed the noise. No amplifier fixes that; it is measured on the
bench. A bigger cell makes it worse: a common hobby cell (TAL220) allows creep
of 0.05 % of full scale in 3 minutes, which is up to **2.5 g** on a 5 kg cell.
That hardly matters for bread but would for a pour. Look for 0.02 % or better,
and test it before choosing the cell.

## Circuit, block by block

### Load cell and ADS1232

| ADS1232 pin | Connects to |
|---|---|
| AVDD (18), DVDD (1) | 3V3A, with 0.1 µF each and 10 µF nearby |
| REFP (16), REFN (15) | the cell's excitation + and −, **at the connector**, after R14 and R15 (links, soldered by hand) |
| AINP1 (11), AINN1 (12) | signal + and −, through 100 Ω each, 0.1 µF between them, 10 nF from each to ground (starting values) |
| AINP2 (14), AINN2 (13) | unused: ground, as in TI's figure 8-1 |
| CAP (9, 10) | 0.1 µF between them (datasheet); C0G or film |
| GAIN0 (19), GAIN1 (20) | high: gain 128 |
| A0 (8), TEMP (7) | low: channel 1, no temperature reading |
| CLKIN (3) | low: internal clock |
| SPEED (21), PDWN (22), SCLK (23), DRDY/DOUT (24) | the nRF52833; 27 Ω in the last three (TI uses 47; 27 is already on the board) |
| AGND (17), DGND (2, 5, 6) | the one ground plane |

- **The reference is the excitation.** If the supply moves by 1 %, the signal
  and the reference move together and the weight doesn't change.
- **3.3 V, not 3.0 V.** At gain 64 and 128 the inputs must stay 1.5 V from
  each rail (datasheet, and the same for the NAU7802). The bridge sits at half
  the supply: 1.65 V at 3.3 V, 0.15 V inside the limit. At 3.0 V there is
  nothing left.
- **Measure the real cell's midpoint before ordering boards.** Its 409 Ω may be
  a 350 Ω bridge with 59 Ω in series. If that is all on one side, the midpoint
  is about 1.41 or 1.89 V: outside the limit. Power the cell at 3.3 V; S+ and S−
  must both be 1.5–1.75 V from E−. If so, bridge R14 (beside hole E+) and R15
  (beside hole S−) with solder or a bit of wire. If not, that is
  where a resistor goes to correct it. **The factory leaves both open, and the
  scale can't weigh until they are closed.**
- **When 3V3A is off, drive SPEED, PDWN and SCLK low,** or the chip is powered
  through its pins.
- **At power-up, pulse PDWN** as the datasheet's power-up section says.
- After a change of input or rate, throw away 4 readings: 50 ms at 80 a second.

### Power

```
USB-C ── nPM1300 ──┬── BUCK2 3.3 V ── nRF52833, LIS2DW12
          │        └── VSYS ── TPS7A20 (EN from nRF52833) ── 3V3A: ADS1232, load cell
         LiPo
```

- **Stop at 3.5 V on the battery.** Both 3.3 V supplies need some headroom. A
  LiPo has little left below 3.5 V at a load this light.
- **BUCK2, not BUCK1.** The resistor on VSET2 can ask for 3.3 V at power-up;
  VSET1 stops at 2.7 V (specification v1.1, tables 18 and 19).
- **Q1 blocks a battery wired the wrong way round,** unless USB is charging at
  that moment. LiPo plugs have no standard order, so meter every pack anyway. It
  must have its own protection circuit: the nPM1300 has no low-battery cut-off.
- USB-C's CC pins go to the nPM1300, which detects the charger. D+ and D−
  go to the nRF52833 through an ESD part.
- The nRF52833 also needs USB's 5 V on its VBUS pin to use USB. Take it from
  the nPM1300's VBUSOUT.
- Follow Nordic's reference circuit for the nPM1300's coils and capacitors.
- **Ship mode** is for storage. Plugging in USB, or the internal button, ends
  it.

### Waking

The LIS2DW12's INT1 wakes the nRF52833 from its deepest sleep. Use the chip's
**wake-up** detection, not its tap detection: ST recommends 400 Hz or more for
taps, which costs 90 µA. Wake-up works on single samples at 12.5 Hz for 1 µA.
At ±2 g its threshold moves in 31 mg steps. Whether a cup set down gently
crosses that, and whether a dishwasher next to it does too, is a bench test.

### Inside the case only

- One small button on the board, reached with a pin. It goes to the nPM1300,
  which tells the nRF52833. **Held 5 s and let go:** forget all paired devices.
  **Held 10 s:** the nPM1300 restarts everything by itself, and nothing is
  forgotten. It also leaves ship mode.
- Pads for a bring-up LED (D1, R4), left empty.
- A debug connector (Tag-Connect or a 10-pin header) and test pads for every
  supply.

### Expansion (J6)

Ten holes, 2 × 5, 2.54 mm apart, for ordinary pin headers. The factory leaves
them empty; solder pins in when they're needed. As printed on the board:

| | 1 | 2 | 3 | 4 | 5 |
|---|---|---|---|---|---|
| **Back row** | VSYS | P0.05 | P0.07 | P1.08 | P0.12 |
| **Front row** (by the radio) | SCL (square) | SDA | 3V3 | GND | P0.29 |

- **3V3** is always on, asleep too, so whatever sits there drains the battery.
  The nPM1300 can give 200 mA in all, and the radio shares it.
- **VSYS** is the battery or USB: about 3.5 to 5.5 V. It would destroy the radio
  if it touched another pin. The amplifier's supply comes from it, so check the
  noise with anything heavy on it.
- **SDA and SCL** are the board's own I2C bus, pull-ups included. 0x19 (LIS2DW12)
  and 0x6B (nPM1300) are taken. An add-on that hangs the bus also stops the
  charger and the wake-up from answering.
- **P0.05, P0.07, P1.08 and P0.12** do anything: SPI, a serial port, a light, a
  button. P0.05 can also read a voltage.
- **P0.29** is beside the antenna: only voltages, or signals under 10 kHz
  (Raytac's datasheet).
- **3.3 V signals only.** Nothing here guards against static or a wrong wire.
- **No quiet supply here.** 3V3A and the load cell's lines stay out, for the
  0.1 g. Repeat the noise test with any add-on running.

## Pins on the nRF52833

Checked against Raytac's pin list: the fast signals avoid the pins marked for
low-frequency use.

| Signal | Pin | Signal | Pin |
|---|---|---|---|
| ADS1232 SCLK | P0.13 | I2C SDA (nPM1300, LIS2DW12) | P0.26 |
| ADS1232 DRDY/DOUT | P0.15 | I2C SCL | P0.27 |
| ADS1232 PDWN | P0.17 | nPM1300 interrupt | P0.22 |
| ADS1232 SPEED | P0.24 | LIS2DW12 INT1 | P0.11 |
| 3V3A enable | P0.20 | internal button | through the nPM1300 |
| internal LED (not fitted) | P0.06 | thermistor by the load cell | P0.02 (analog) |
| expansion, any use | P0.05, P0.07, P1.08, P0.12 | expansion, slow or analog | P0.29 |

P0.18 is reset. The thermistor sits against the load cell, so drift can be
matched to the cell's temperature later.

## What the firmware must do

The circuit relies on these.

- **Charging** is off after every reset. Set the voltage, current and
  thermistor type, then switch it on, after each start and each nPM1300 reset.
- **Low battery:** go into ship mode at about 3.5 V, and check while asleep
  too. Otherwise a flat battery restarts the board over and over, and the
  weights go wrong before that.
- **Before switching 3V3A off,** drive SCLK, SPEED and PDWN low.
- **No 32 kHz crystal is fitted.** Use the internal oscillator. A new module's
  test program expects the crystal, so it may look dead until programmed.
- **nPM1300's GPIO0** is an input after reset. Make it the interrupt output.

## Fewer parts

43 parts of 22 types are fitted. Each type is a reel for the factory to load,
so values are shared where the makers allow it.

- **Merged:** the radio's USB capacitor is 10 µF, as Raytac draws it; the
  amplifier's line resistors are 27 Ω; its pull-down is 10 kΩ, which costs
  0.3 mA, only while weighing.
- **Dropped:** a second capacitor at the radio, which Raytac doesn't have.
- **Left empty** (2026-12-25, marked "do not populate" in KiCad): D1 and R4, the
  light inside; R14 and R15, the links to the load cell, closed by hand once its
  midpoint is measured.
- **Could go next:** U7, static protection for the USB-C handshake.
- **A cheaper radio:** the nRF52833 version saves about €2 each. Raytac's
  datasheets give both the same pads, and the same signal on every pad used
  here. It has half the flash and RAM, so **check that the firmware fits twice**,
  as wireless updates need. If not, order the MDBT50Q-1MV2; the board is the same.
- **Stays:** the two 1206 capacitors. TI asks for the C0G type there.

## Power use (estimates)

| State | Draws | 1000 mAh lasts |
|---|---|---|
| Connected, weighing | about 6 mA: bridge 3.3, ADS1232 1.4, Bluetooth and processor about 1 | about 6 days |
| Asleep, listening for a knock | about 5–10 µA | years on paper; the battery's own ageing ends it first |
| Ship mode | under 1 µA | |

**These assume a 1 kΩ cell.** The low-creep one picked for the test is 409 Ω:
about 11 mA connected, so about 4 days ([test-parts.md](test-parts.md)).

**The load cell uses more than half of it.** That is why a newer, thriftier
radio chip barely helps, and a 2 kΩ cell would.

Sleep after 10 minutes with nobody connected and nothing changing. Not
advertising while asleep means an app can't find it until someone touches it.

## Rough cost

My guesses for five boards, assembled, before shipping and VAT; not quotes.

| | About, each |
|---|---|
| Radio module | €8 |
| ADS1232 | €6 |
| nPM1300, TPS7A20, LIS2DW12 | €6 |
| Connectors, small parts | €4 |
| Board and assembly | €15–25 |
| Load cell, battery | €12 |
| **In total** | **€50–60** |

That is more than the hand-wired version's €40. A board pays off in size and
repeatability, not price, at this quantity.
