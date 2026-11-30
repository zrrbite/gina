# Other Bluetooth scales

The console reads the Gina. These are the scales that could stand in for
her, should it ever get a second source. Looked up on 2026-11-30 from the
pages linked below; nothing here was bought or tested. Check a model's
current firmware and price before ordering.

What the console needs from a scale is small: a weight about ten times a
second over Bluetooth LE, and a protocol that is either published or
already worked out by someone. A display on the scale is not needed, since
the console is the display.

## What the console reads today

The console picks its scale from a list of the compatible ones in range
(`c`, then `d`). A model is on that list when it has a row in
`console/core/src/scales.cpp`: how to recognise it, which characteristic
carries its weight, and how the bytes are read. The links know nothing else
about a scale. Any scale's battery is read from the standard Battery Service
when it has one.

| Row | Recognised by | Weight | Tried on a real one |
|---|---|---|---|
| Goat Story Gina | her service, or a name starting `GINA` | load-cell counts, with her own factor | Yes: every brew so far |
| Decent Scale | a name starting `Decent Scale` | tenths of a gram, in `FFF4`'s packets | No: written from the maker's page |
| Bluetooth weight scale | the Weight Scale service, `181D` | Weight Measurement, `2A9D` | No: written from the specification |

What to expect of the two untried rows:

- **Decent Scale.** It sends nothing until it is written to, so the console
  writes one command when it connects: display on, in grams, no heartbeat
  (`03 0A 01 01 00 00 09`). The answer carries the battery, which the
  maker says always reads 100 %. The console never tares the scale; it
  zeroes in software, as with the Gina. Whether a Half Decent Scale
  advertises the same name is not on the maker's pages.
- **Bluetooth weight scale.** The standard service was made for bathroom
  scales: 5 g steps, and most send one reading once the weight has
  settled, not a stream. A scale like that will connect and show a weight,
  but it is too coarse and too slow to brew by. No coffee scale found so
  far uses this service; the row is there for the one that does.

A new model with its own packets needs a row and a decoder, with a test
from its documented examples (`console/core/tests/test_scales.cpp`).

## With no display

| Scale | Protocol | Notes |
|---|---|---|
| **Acaia Umbra** | Not published. Acaia has a sign-up form for developers; one forum user reports getting existing Acaia code to work by changing a few UUIDs and decode functions. | The only shipping display-less coffee scale found. The phone, or another Acaia scale, is its readout. Whether the open Acaia libraries (`aioacaia`) cover it is unconfirmed. |
| **Build one** | Ours to define. | A load cell, an HX711 amplifier and an ESP32 or nRF52 board. `almost-decent-scale` is an ESP32 project that speaks the Decent Scale's protocol, so a home-made scale can be a known device to existing apps too. |

The Gina herself is on Beanconqueror's list of smart scales it does not
support, next to the Fellow Tally, the Timemore Nano, the Pour X, the Manta
Brew and the Ikape + X. Those are poor candidates for the same reason she
was: nobody has published how they talk.

## With a display, and a known protocol

| Scale | Protocol | Notes |
|---|---|---|
| **Decent Scale, Half Decent Scale** | Published by the maker. Weight notifies on characteristic `FFF4` about ten times a second; firmware 1.2 and newer adds a timestamp (a 10-byte message instead of 7). | The easiest second source: nothing to reverse engineer. The Half Decent Scale takes the same commands and adds more. Python: `pydecentscale`. |
| **Acaia Pearl, Pearl S, Lunar, Pyxis** | Closed; worked out by the community. | Supported by Beanconqueror and by Home Assistant's built-in Acaia integration (`aioacaia`). |
| **Felicita Arc, Parallel** | Closed; worked out by the community. | Supported by Beanconqueror. |
| **Bookoo Themis Mini** | Closed; worked out by the community (`pybookoo`). | One Bluetooth connection at a time, like the Gina. |
| **Eureka Precisa (Bluetooth version)** | Closed; worked out by the community. | Supported by Beanconqueror. |
| **DiFluid Microbalance Ti, Varia AKU Mini** | Closed; worked out by the community. | Added to Beanconqueror in later releases; the Varia may need newer firmware. |

## Sources

- Beanconqueror, compatible devices:
  <https://beanconqueror.gitbook.io/beanconqueror/devices/compatible-devices>
- Decent Scale, the open Bluetooth API: <https://decentespresso.com/decentscale_api>
- Half Decent Scale, programmer's guide:
  <https://decentespresso.com/docs/programmers_guide_to_the_half_decent_scale>
- `pydecentscale`: <https://pypi.python.org/project/pydecentscale/>
- `almost-decent-scale`: <https://github.com/tadelv/almost-decent-scale>
- Acaia Umbra: <https://acaia.co/products/umbra>
- Acaia on third-party support for the Umbra (Home-Barista):
  <https://www.home-barista.com/marketplace/announcing-new-acaia-umbra-lunar-t99342.html>
- Home Assistant's Acaia integration: <https://www.home-assistant.io/integrations/acaia>
- `pybookoo`: <https://pypi.org/project/pybookoo/>
- Bookoo Themis Mini review:
  <https://www.thewaytocoffee.com/bookoo-themis-mini-espresso-scale-review/>
