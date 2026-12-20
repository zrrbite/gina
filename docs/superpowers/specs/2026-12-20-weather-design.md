# The weather in the top bar: design

2026-12-20. A short design for a small change.

## Why

Martin asked, while music was being planned: "We might also add, to the
menu bar, what the temperature is outside at my location", "and weather
type". The kitchen screen is already where they look while baking, and it
should answer "what's it like outside?" without the phone.

## Goals

- The top bar shows the temperature outside and the kind of weather in
  words, for example `5° · overcast`.
- The place is set once, with `/set weather <town>`, and kept in the
  settings file on the Pi.
- It stays current: asked again every 15 minutes, and gone when the last
  reading is more than an hour old.

## Non-goals

- A forecast (later today, tomorrow), the wind, or the rain to come.
- The weather on the clock screensaver.
- Symbols for the weather. Symbols are emoji on the Pi's terminal, which
  draws them two columns wide or not at all.

## Anti-goals

- The place in the public repo. Docs and tests use other towns.
- The weather pushing anything else off the top bar. A timer, the weight
  and the link's status keep their place first.
- The console waiting on the network.

## Constraints

- Python 3.7, standard library only: the Pi's (Raspbian Buster).
- Open-Meteo: free, no key, and DMI's model over Denmark. The Pi reaches it
  in about 0.2 s (checked 2026-12-20).
- The screen counts columns with `textkit::displayWidth`; `°` and `·` are
  one column each.

## Approaches

1. **Open-Meteo, from a small script (picked).** No key, nothing to sign up
   for, the weather codes are WMO's, and the place search is the same
   service's.
2. **DMI's own open data.** A key to sign up for, and observations from
   stations, not the town.
3. **yr.no (MET Norway).** No key, but it asks each client to identify
   itself with contact details, which this repo shouldn't carry.

Martin gave the place in answer to the plan for 1; it is in the Pi's
settings only. The how is mine ("Go with your feeling", for music).

## The design

- **`tools/weather.py <town or lat,lon>`**, beside the Sonos scripts.
  - A town is found with Open-Meteo's place search, the first match.
  - Coordinates are rounded to two decimals, about a kilometre, before the
    forecast is asked.
  - It prints `<°C>\t<WMO code>\t<1 day, 0 night>`, then the place it
    found, and exits 0. Otherwise it prints one line saying why and exits 1.
  - Each request gives up after 10 s. `--selftest` checks it against a
    fake service.
- **`kitchen/weather`**: reading the script's line, the words for each
  code, and the text the top bar shows. A whole-degree temperature, never
  `-0°`. "sunny" or "clear" by day or night.
- **`kitchen::WeatherSchedule`**: when to ask, on the console's own clock
  (seconds since it started, which no clock change moves).
  - It asks at start, then every 15 minutes, one ask at a time.
  - After a failed ask, it tries again in 5 minutes.
  - A reading is shown for an hour after it came.
- **The setting `weather`**: `none`, or the town as Open-Meteo knows it, or
  `lat,lon`. Up to 64 bytes, nothing that ends a line. Setting it forgets
  the old reading and asks at once. The first answer after `/set` says on
  the message line where the weather is for, so a town of the same name
  elsewhere shows, or what went wrong.
- **The top bar**: the weather at the right end. In coffee it goes after
  the profile, the brews and the streak, as one more `  ·  ` part. On the
  kitchen screens it is the whole right side. It shows only when it costs
  nothing else on the row: built with and without it, and kept only if
  the left keeps all it had.
- **The README** says how to set it. The roadmap's line becomes what's
  left: a forecast and the screensaver.

## Left to the builder

The words for each code, and where in the console the asking lives.
