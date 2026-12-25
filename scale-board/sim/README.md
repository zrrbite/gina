# Gramma, simulated

The scale before it exists: weight on the load cell, through the amplifier and
the firmware, over Bluetooth, to what the KitchenPi and the phone show.

| Run | What it does |
|---|---|
| `experiments.sh` | prints the tables behind the results below, in under a minute |
| `run_console.sh out 150` | the real gina-console, whole, against a pretend Gramma: finding her table, subscribing, a brew. Add `--block 100:0.6`, `--loss 0.5`, `--timeout 4` or `--asleep-until 9` |
| `build_page.sh` | the same simulation for a browser, with both screens redrawn |
| `firmware_fit/` | a trial firmware for the radio, to see how much room it takes. Built, never run |

**What is the real code:** the KitchenPi's Bluetooth client (in
`run_console.sh`), its reading, filtering, brewing and drawing, and the phone's
CBrew. **What isn't:** the phone's Swift, whose `GinaLink` only knows the Gina,
and the radio itself. Gramma's side is a model (`gramma.hpp`), and says there
which numbers are from a datasheet and which are guesses.

## Results, 2026-12-25

- **She needs a row in `scales.cpp`,** added here with a test. Without it the
  KitchenPi connects, finds no weight it knows, lets go and tries again, every
  3 seconds. The service UUID `47d40001` is assumed; access.md starts at 2.
- **0.1 g:** noise leaves ±0.03 g at rest. Creep under 300 g is 0.05 g in 10
  minutes. Warmth is up to 0.1 g for each degree at the cell.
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

## Will the design work? (`confidence.cpp`, 2026-12-25)

For draft 4 of the board, and the case with the glass top.

**Well supported**

- **A thousand Grammas,** each part as far off as its datasheet allows,
  calibrated with 500 g: 997 end a 250 g brew within 0.1 g.
- In at least two of the other three, the KitchenPi took the first drops of
  water for coffee: `Session::relock()` can fire on a pour's first reading, and
  the coffee is then 0.3 g too high. That is a KitchenPi matter, not a scale one.
- **One brew warms the cell about 0.1 °C.** The heat needs minutes to come through.
- **The firmware fits the nRF52833** twice, for updates over the air. Of each
  216 KB half it takes 87 %, or 91 % with a log over USB. The log needs
  `CONFIG_LTO` and the two lines beside it; without them it is 24 KB too big.
  Measured with Zephyr 4.3.0 and the flash layout of Nordic's nRF52833 DK.

**Likely, on a condition**

- **A second brew 5 minutes after the first:** 986 of 1000 with the temperature
  correction, 758 without. Put the thermistor on the middle of the cell. By the
  cable's end it leaves about three times the error.
- **0.1 g reaches to about 1 kg** after calibrating with 500 g. At 2 kg it can be
  0.5 g off. Calibrate at more weights to go further.
- **Battery:** 37 to 48 days at five uses a day, about 3 days if something never
  lets go of her.
- **The stop screws** stay clear at 5 kg if the cell bends less than about
  0.59 mm. HBM gives "under 0.5 mm" for a nearly identical cell (PW6C).

**Only the bench can tell**

- **Uneven warmth in the cell,** which one thermistor can't see. 0.1 g is lost if a
  watt through the cell shifts it by more than about 0.13 g. Test: two brews with hot
  water, 5 minutes apart, not only the 10 minutes in the bring-up list.
- **The midpoint:** 1.5 to 1.75 V unless more than about 70 % of the cell's extra
  59 Ω is on one side. Measure it before closing R14 and R15.
- **How far the cell bends** at 5 kg, before setting the stops.

The contacts between the parts (tried from half to double) and the correction's
20 % error are guesses.

## Not in it

Range, metal by the antenna, loads off the centre, moisture, and how fast an
iPhone finds her again. The bench tests in
[layout-and-bring-up.md](../layout-and-bring-up.md) are still the judge.
