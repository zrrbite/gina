# The case

**Status, 2026-12-25: a first 3D model, stress tested on the computer only.**
Nothing is printed, cut or ordered.

![The parts, pulled apart](exploded.png)

18.4 × 18.4 cm and 55 mm high with its feet and glass.

- **To turn it around:** open `case.scad` in [OpenSCAD](https://openscad.org).
- **To change a size:** edit `layout.py`, then run `python3 build.py`. It checks
  that nothing collides, with the platform pushed down and to the sides, and
  writes the files to print (`.stl`) and to cut (`.dxf`) in `out/`. It needs
  KiCad too, for the real shape of the board.

![With the platform off](open.png)
![From behind](back.png)
![From the side and from above](case.png)

## The parts

| Part | Made of | Notes |
|---|---|---|
| Glass top | tempered glass, 4 mm, 184 × 184 mm, corner radius 9 mm, polished edges | loose, lifts off for washing, so food never touches the print |
| Silicone mat | food-grade silicone, 1 mm, 184 × 184 mm | loose. Stops the glass from sliding |
| Platform | printed solid (100% infill), 6 mm | its edge covers the gap to the base, so drips stay out. A rim underneath fits round the upper plate |
| Upper plate | aluminium, 4 mm, 130 × 140 mm | a corner is cut out above the board, for Bluetooth. The corners are rounded 8 mm, so they don't crack the platform |
| Spacer | aluminium, 3 mm, 30 × 24 mm | keeps the upper plate off the fixed end of the load cell |
| Load cell | Sauter CP 5-3P1 | cable at the fixed end, at the back |
| Lower plate | aluminium, 4 mm, 42 × 50 mm | lifts the cell off the floor so it can bend |
| Base | printed solid (100% infill) | four posts under the stop screws; USB-C at the back |
| Bottom sheet | aluminium, 4 mm, 176 × 176 mm, corner radius 5 mm | under the base, held by the lower plate's screws. Stops the floor from twisting |
| Feet | 4 rubber feet, 12 mm | stuck to the bottom sheet |
| Magnets | 4 pairs, 10 × 3 mm | glued into the platform and the upper plate |
| Screws | 4 × M6 × 16 countersunk; 4 × M4 × 10 set screws with lock nuts (the stops); 4 × M4 × 10 countersunk; 4 × M2.5 | the last two hold the board, and the bottom sheet, base and lower plate together |

## The load cell, from its maker

[Sauter's manual](https://cdn.hoffmann-group.com/derivatives/4200663/originalpdf/bd_cp_5-3p1-de-hsh81c3df93791341aadce57e43c23b3371.pdf)
(German, 10/2023):

- 130 × 30 × 22 mm. Four M6 threads right through: 15 mm apart, 12 mm from
  each end. Tighten to 6 Nm.
- Safe to 7.5 kg, breaks at 15 kg. Sauter says to always fit overload stops.
- Wires: red E+, black E−, green S+, white S−. The shield isn't connected to
  the cell.
- **Don't shorten the 40 cm cable:** that changes the reading. The spare
  length is coiled in the empty side.

## Why it is built this way

- **Only the cell carries the platform.** Everything that moves has at least
  2 mm of air to everything that doesn't, except at the stop screws.
- **The wide upper plate stops the platform tipping.** With 5 kg on the worst
  corner, the magnets must hold about 25 N. A small plate at the cell's end
  would need about 157 N.
- **The stop screws are set by hand, with the glass on:** 1.4 mm above the
  back-left post, 1.2 mm above the others. That assumes the cell bends 0.5 mm
  at 5 kg. The datasheet doesn't say, so measure it first.
- **The metal sheet stiffens the base.** Without it, the 3 mm floor twists
  and the stop screws touch at about 0.3 kg, so the weight is wrong.
- **No metal above the board.** For the same reason the platform is plastic.

## Stress test

Estimates from a computer model, for PETG with 0.2 mm layers, 4 walls and solid
infill, printed lying flat. The goal is at least 2 times the strength needed.
[The 3D model with the stresses in colour](https://claude.ai/artifact/AFWBi7NhhdWjcL3uDiLPYY)

| Load | Strength margin |
|---|---|
| 5 kg spread out | 23 |
| 5 kg on the platform's back-right corner | 2.4, a rough figure |
| 5 kg on the other corners | 4.1 or more |
| 20 kg lean in the middle, case only | 11 |
| USB plug pushed sideways, 50 N | 3.7 |
| USB plug pushed upwards, 50 N | 2.2 |

- At 5 kg the platform stays clear of the case, by 0.19 mm at the tightest stop.
- **A 20 kg lean puts about 10.6 kg on the load cell.** It is safe to 7.5 kg.
- Not tested: the screws, the glue, a drop, and repeated loads.

## Not settled

- The battery is drawn as 54 × 36 × 9 mm. Measure the real one.
- Whether the magnets hold 25 N. If not, use clips.
- How far the load cell bends at 5 kg. The stop screws depend on it.
- Whether the metal sheet under the board weakens Bluetooth. Try it first.
- Whether the platform's back-right corner holds. Print the platform first and
  press on that corner.
- What holds the battery down, and the cables. The base has only a low fence.
- The countersinks and threads in the plates aren't in the `.dxf` files.
