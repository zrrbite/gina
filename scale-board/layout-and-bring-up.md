# Layout, bring-up and bench tests

## The board

60 × 40 mm, in [kicad/scale.kicad_pcb](kicad/scale.kicad_pcb). USB-C at the back
edge, antenna at the right edge with a 3.8 mm strip free of copper, load cell
wires on the left, battery plug at the front. Four 2.7 mm holes for M2.5 screws,
43.5 × 33 mm apart. Ten empty holes for [expansion](electronics.md#expansion-j6)
at the back right, at the other end from the amplifier.

**The case has room for them:** 25 mm above the board there, and a pin header with
plugs on takes about 17 mm. Keep add-on boards and wires away from the antenna,
and trim the pins to 3 mm or less underneath.

![The outline, and where it sits in the scale](kicad/outline.png)

![The board from above](kicad/board-top.png)

![The back](kicad/board-bottom.png)

![The copper on top](kicad/copper-top.png)

KiCad has no 3D model of the battery plug, so the pictures show only its pads.

**Made for AISLER's 4-layer, 35 µm, ENIG board**
([rules](https://community.aisler.net/t/4-layer-35-m-enig-design-rules/3733)),
which are set in the KiCad project. Two of KiCad's footprints broke them:
- **USB-C socket:** `kicad/scale.pretty` has a copy with the shell slots 0.7 mm
  wide instead of 0.6, and the four outer pads 0.1 mm shorter.
- **nPM1300:** its cooling holes were 0.2 mm; AISLER's smallest is 0.25. The
  copy in `scale.pretty` has none; four 0.3 mm holes to ground are on the board,
  and the solder paste is kept clear of them.

**The rectangle on the back** is for a discount: AISLER replaces a 4:1 outline,
30–60 mm long with 3.3 mil lines, with their logo, and takes 25 % off
([how](https://community.aisler.net/t/adding-our-logo-to-your-pcb/5382),
[how much](https://community.aisler.net/t/looking-for-an-aisler-coupon-code-here-s-how-to-save-on-your-next-project/5495)).
Check that their viewer shows a "Processing Note" before paying.

**Power tracks:** at their narrowest, every one carries at least 1.7 times its
largest current with 10 °C of warming (IPC-2221, 35 µm).

**After every upload to AISLER,** exclude D1, R4, R14 and R15 in its parts list:
it ignores KiCad's "do not populate" mark.

**Ask AISLER before ordering**
- Can they fit parts at the very edge (USB-C, the radio)?
- Can they fill and cap the four holes under the nPM1300? Open ones can suck
  solder away from its ground pad.
- What do they do with the solder mask over the other holes? KiCad's file asks
  for covered ones, which their rules say they don't make.
- Are the three alignment dots right for their machine?

**Left as it is:** nothing guards the load cell's wires against static, so use a
grounded iron. USB's data lines run beside the amplifier's for a few
millimetres: test weighing with USB plugged in. A large metal washer at the
front right screw could touch the programming line.

4 layers: signals, solid ground, power, signals. Radio at one
end, load cell at the other.

```
┌────────────────────────────────────────────────┐
│ antenna │ nRF52833 │  nPM1300   │ TPS7A20 │ ADS1232 │ LOAD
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

**Mechanics** (worked out in [case/](case/README.md))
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
4. **Debug probe:** the nRF52833 answers. Load a program that switches P0.06 on
   and off, and measure it at R4's empty pads: there is no light on the board.
5. **I2C:** the nPM1300 and LIS2DW12 answer.
6. **Close R14 and R15** if the cell's midpoint was right
   ([electronics.md](electronics.md)), then **switch on 3V3A.** Expect 3.3 V, and
   1.65 V on both signal wires.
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
| Expansion noise | the noise test, with and without the add-on on J6 | no difference |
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
