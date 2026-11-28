# gina

Reverse engineering the Bluetooth Low Energy protocol of the
[Goat Story Gina Smart](https://goat-story.com/products/gina-coffee-maker)
coffee maker, so it can be driven by an app other than the official one.

## Status

Early. Reading weight works and the units are worked out. Two of the Gina's
four custom characteristics are still unexplained, as is how the official app
starts a brew.

| | |
|---|---|
| Weight stream, ~10 Hz | understood |
| Grams from raw counts | understood (calibration factor read from the device) |
| Battery level | understood (standard characteristic) |
| Tare | done in the app; no device command found |
| Start brew, `…1524`, `…1525` | unknown, next to investigate |

- [docs/protocol.md](docs/protocol.md): the protocol as far as it is known,
  with a confidence label on every claim
- [docs/notebook.md](docs/notebook.md): dated record of each experiment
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
