# Gramma, simulated

The scale before it exists: weight on the load cell, through the amplifier and
the firmware, over Bluetooth, to what the KitchenPi and the phone show.

| Run | What it does |
|---|---|
| `experiments.sh` | prints the tables behind the results below, in a second |
| `run_console.sh out 150` | the real gina-console, whole, against a pretend Gramma: finding her table, subscribing, a brew. Add `--block 100:0.6`, `--loss 0.5`, `--timeout 4` or `--asleep-until 9` |
| `build_page.sh` | the same simulation for a browser, with the KitchenPi's own screen |

**What is the real code:** the KitchenPi's Bluetooth client (in
`run_console.sh`), its reading, filtering, brewing and drawing, and the phone's
CBrew. **What isn't:** the phone's Swift, whose `GinaLink` only knows the Gina,
and the radio itself. Gramma's side is a model (`gramma.hpp`), and says there
which numbers are from a datasheet and which are guesses.

## Results, 2026-12-25

- **She needs a row in `scales.cpp`,** added here with a test. Without it the
  KitchenPi connects, finds no weight it knows, lets go and tries again, every
  3 seconds. The service UUID `47d40001` is assumed; access.md starts at 2.
- **0.1 g:** noise leaves ±0.03 g at rest. Warmth is the risk: the datasheet's
  worst case is 1 g for 10 degrees at the cell, 0.1 g a degree. Creep under
  300 g is 0.05 g in 10 minutes.
- **Ask for a supervision timeout of 4 s** (`CONFIG_BT_PERIPHERAL_PREF_TIMEOUT=400`).
  Linux starts at 0.42 s and Zephyr asks for the same, so a 0.6 s block during a
  pour cost the real console 3.7 s without weight; with 4 s, 0.65 s. Apple's
  rules want 2 to 6 s, so an iPhone may refuse Zephyr's default.
- **Behind a pour:** about 0.4 s, 2 g at 5 g a second. Half is `Deglitch`,
  which is there for the Gina's glitches.
- **Waking:** gina-console tries an address as random for 8 s, then as public
  for 8 s, then waits 2. Gramma's is random, so a scale that wakes just after
  the first part waits up to 10 s. Measured once: 9.3 s. The advertisement says which kind it is.
- **Keep her address fixed** (no `CONFIG_BT_PRIVACY`): the KitchenPi knows a
  scale by its address, and can't follow one that changes.
- **Both at once** works, and a tare by a paired phone doesn't touch the
  KitchenPi, which reads the gross weight.

## Not in it

Range, metal by the antenna, loads off the centre, moisture, and how fast an
iPhone finds her again. The bench tests in
[layout-and-bring-up.md](../layout-and-bring-up.md) are still the judge.
