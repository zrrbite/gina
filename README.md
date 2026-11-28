# gina

Reverse engineering the Bluetooth Low Energy protocol of the
[Goat Story Gina Smart](https://goat-story.com/products/gina-coffee-maker)
coffee maker, so it can be driven by an app other than the official one.

## Status

Early, but probably most of the way there. Reading weight works and the
units are worked out. The official app's features (dose, ratio, water target,
brew timer) look like app-side logic on top of the weight stream, so a new app
may need nothing more. Two of the four custom characteristics are still
unexplained.

| | |
|---|---|
| Weight stream, ~10 Hz | understood |
| Grams from raw counts | understood (calibration factor read from the device) |
| Battery level | understood (standard characteristic) |
| Tare, ratio, brew timer | done in the app; no device commands found |
| Calibration against a known weight | probably a write to `…1523`; not yet captured |
| `…1524`, `…1525` | unknown, possibly unused |

- [docs/protocol.md](docs/protocol.md): the protocol as far as it is known,
  with a confidence label on every claim
- [docs/notebook.md](docs/notebook.md): dated record of each experiment
- [docs/app-notes.md](docs/app-notes.md): running notes on the app: what it's
  for, tare, calibration done in the app
- [docs/brew-profiles.md](docs/brew-profiles.md): draft brew profiles for the
  app (pour-over, immersion and hybrids using the Gina's valve) and their format
- [captures/](captures): raw data the notebook refers to

## Tools

Python scripts using [bleak](https://github.com/hbldh/bleak), tested on macOS.
They only read and subscribe; none of them writes to the device.

```sh
python3 -m venv .venv
.venv/bin/pip install -r tools/requirements.txt

.venv/bin/python tools/scan.py                 # find the Gina (30 s scan)
.venv/bin/python tools/dump_gatt.py            # print the GATT table, listen 15 s
.venv/bin/python tools/log_session.py --duration 300 --out captures/<name>.csv
```

On macOS the terminal app needs Bluetooth permission the first time.

## Prior art

[djgrant/coffee-app](https://github.com/djgrant/coffee-app) found the service
and the weight characteristic first.
