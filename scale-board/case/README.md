# The case

**Status, 2026-12-25: a first 3D model.** Nothing is printed, cut or ordered.

![The parts, pulled apart](exploded.png)

18.4 × 18.4 cm and 43 mm high with its feet.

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
| Platform | printed, 4 mm | its edge covers the gap to the base, so drips stay out. A rim underneath fits round the upper plate |
| Upper plate | aluminium, 4 mm, 130 × 140 mm | a corner is cut out above the board, for Bluetooth |
| Spacer | aluminium, 3 mm, 30 × 24 mm | keeps the upper plate off the fixed end of the load cell |
| Load cell | Sauter CP 5-3P1 | cable at the fixed end, at the back |
| Lower plate | aluminium, 4 mm, 42 × 50 mm | lifts the cell off the floor so it can bend |
| Base | printed | four posts under the stop screws; USB-C at the back |
| Magnets | 4 pairs, 10 × 3 mm | glued into the platform and the upper plate |
| Screws | 4 × M6 × 16 countersunk; 4 × M4 set screws with lock nuts (the stops); 4 × M4 × 6 countersunk; 4 × M2.5 | the last two hold the lower plate and the board |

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
- **The stop screws are set by hand,** about 0.5 mm above their posts. The
  datasheet doesn't say how far the cell bends, so measure that first.
- **No metal above the board.** For the same reason the platform is plastic.

## Not settled

- The battery is drawn as 54 × 36 × 9 mm. Measure the real one.
- Whether the magnets hold 25 N. If not, use clips.
- Whether a 4 mm printed platform is stiff enough outside the plate.
- Printed plastic is hard to keep clean of flour and oil. A thin glass or
  ceramic top could go on it.
- What holds the battery down, and the cables. The base has only a low fence.
- The countersinks and threads in the plates aren't in the `.dxf` files.
