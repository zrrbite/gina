# Layout, bring-up and bench tests

## The board

**Proposed outline, not approved yet:** 60 × 40 mm, in
[kicad/scale.kicad_pcb](kicad/scale.kicad_pcb). USB-C at the back edge, antenna
at the right edge with a 3.8 mm strip free of copper, load cell wires on the
left, battery plug at the front. Four 2.7 mm holes for M2.5 screws, 43.5 × 33 mm
apart. It grew from the first guess of 30 × 50 mm to fit the screws and plugs.

![The outline, and where it sits in the scale](kicad/outline.png)

KiCad's check still reports four gaps of 0.19 mm between the USB socket's own
pads and its locating holes, against KiCad's default of 0.25 mm. Check AISLER's
limit before ordering.

4 layers: signals, solid ground, power, signals. Radio at one
end, load cell at the other.

```
┌────────────────────────────────────────────────┐
│ antenna │ nRF52840 │  nPM1300   │ TPS7A20 │ ADS1232 │ LOAD
│  edge,  │  module  │  + coils   │         │ + RC    │ CELL
│no copper│          │            │         │ filter  │ (4 wires)
└──────────────────── USB-C ── battery ──────────┘
```

**Radio**
- The antenna goes at the board's edge, hanging over it if the module's guide
  allows, with **no copper under it on any layer**. Take the exact area from
  Raytac's design guide.
- **Keep it away from metal.** A steel platform or an aluminium load cell over
  the antenna can ruin the range. For a comparable module, Ezurio advises
  staying 20 mm clear at the very least, 30–40 mm if possible. Put the
  antenna end under plastic, and test the range **inside the closed case**.

**Load cell side**
- One unbroken ground plane; don't split it. Separate by distance.
- Run signal + and − as a close pair, short, with nothing switching near
  them. Take REFP and REFN from the cell's connector.
- Keep the coils at least 15 mm from the ADS1232 and its traces.
- Solder the cell's wires, or use a gold-plated connector. Fix them down: a
  moving wire looks like weight.
- **Clean off the flux.** With water around, coat the analog area, but not the
  antenna, USB or button.

**Mechanics**
- Fix the cell at one end, the platform at the other, with a gap all round.
  Nothing else may touch the platform, **including the USB cable**.
- The platform has to suit a mixing bowl and a dripper: about 18 × 18 cm, flat
  and easy to wipe free of flour.
- Add a stop under the free end, so a hard push can't bend the cell.
- Put the USB port away from where water drips.

## First power-up

Stop at the first step that fails.

1. **Look** for solder bridges and the right way round on every chip.
2. **Measure** from each supply to ground: no shorts.
3. **USB, no battery,** through a supply limited to 100 mA. Check VSYS, then
   3.3 V.
4. **Debug probe:** the nRF52840 answers. Load a blink program.
5. **I2C:** the nPM1300 and LIS2DW12 answer.
6. **Switch on 3V3A.** Expect 3.3 V, and 1.65 V on both signal wires.
7. **ADS1232:** about 80 readings a second. Press the platform: the number
   moves.
8. **Bluetooth:** the weight shows in Nordic's nRF Connect app.
9. **Battery last.** Check the polarity with a meter first; there is no
   standard for LiPo connectors. Watch the first full charge.

## Bench tests

| Test | How | Aim |
|---|---|---|
| Noise | 300 g, one minute | within ±0.1 g |
| Drift, cold | 1 kg, 30 minutes | under 0.5 g |
| Drift, hot | 400 g of 90 °C water, 10 minutes | under 1 g |
| Creep | 1.5 kg put on and left, 5 minutes | under 0.5 g |
| Corners | 500 g in the middle, then each corner | within 0.3 g |
| Linearity | 100, 200, 500, 1000, 2000, 5000 g | within 0.2 g or 0.05 % |
| Radio noise | the noise test, connected and not | no difference |
| Charging noise | the noise test, charging and not | no difference |
| Wake | set down a cup gently, 20 times | wakes 20 times |
| False wakes | overnight beside a running dishwasher | fewer than 5 |
| Sleep current | power profiler on the battery | under 15 µA |
| Range | in the closed case, across the kitchen | no gaps |

**Access tests**

| Try | Expect |
|---|---|
| Unpaired phone subscribes to the weight | works |
| Unpaired phone writes a tare | refused, the weight doesn't move |
| Pairing outside the window | refused |
| Pairing within 60 s of plugging in | works, and still paired after a restart |
| A fifth device | refused |
| Unsigned firmware from a paired phone | refused |
| Internal button held 5 s, let go | nobody is paired any more |
| Internal button held 10 s | restarts, still paired |
| gina-console on the Pi, unpaired | shows the weight |

## Before giving one away

A pre-approved radio module helps, but doesn't approve the finished product.
Selling scales in the EU means CE marking, including the radio rules, and
battery and electronic-waste duties. Scales used for trade have their own
rules. For a few at home none of this has been looked into further.
