# The case

**Status, 2026-12-25: a first idea with real measurements.** No 3D model yet,
and nothing is printed, cut or ordered.

![The case from the side and from above](case.png)

18 × 18 cm and 42 mm high with its feet. `python3 layout.py` checks that
nothing collides and redraws the picture (as `case.svg`).

## The parts

| Part | Made of | Notes |
|---|---|---|
| Platform | printed, 3 mm | its edge hangs outside the base, so drips fall outside. A magnet over each stop screw |
| Upper plate | aluminium, 4 mm, 130 × 140 mm | a corner is cut out above the board, for Bluetooth |
| Spacer | aluminium, 3 mm, 30 × 24 mm | keeps the upper plate off the fixed end of the load cell |
| Load cell | Sauter CP 5-3P1 | cable at the fixed end, at the back |
| Lower plate | aluminium, 4 mm, 42 × 50 mm | lifts the cell off the floor so it can bend |
| Base | printed | four posts under the stop screws; USB-C at the back |
| Screws | 4 × M6 countersunk, 4 × steel M4 with lock nuts | plus small ones for the board and lower plate |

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
  corner, the magnets must hold about 24 N. A small plate at the cell's end
  would need about 155 N.
- **The stop screws are set by hand,** about 0.5 mm above their posts. The
  datasheet doesn't say how far the cell bends, so measure that first.
- **No metal above the board.** For the same reason the platform is plastic.

## Not settled

- The battery is drawn as 54 × 36 × 9 mm. Measure the real one.
- Whether four small magnets hold 24 N on screw heads. If not, use clips.
- Whether a 3 mm printed platform is stiff enough outside the plate.
- Printed plastic is hard to keep clean of flour and oil. A thin glass or
  ceramic top could go on it.
- Flour and water at the gap around the edge.
