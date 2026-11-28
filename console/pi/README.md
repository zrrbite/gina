# The office Pi

How `gina-console` runs on the Raspberry Pi 4 with the 7" display. Background
and the reasons behind each choice are in
`docs/superpowers/specs/2026-11-28-touch-console-design.md`.

| File | What it does |
|---|---|
| `gina-console.service` | starts the console at boot on VT7, inside tmux, and restarts it |
| `tmux.conf` | no status bar, so the weight keeps every row |
| `90-gina-backlight.rules` | lets the console switch the backlight off when it sleeps |

## Install

The repo is expected at `~/gina` and built in `~/gina/build`, with a
bullet-ble checkout's `term/` and `text/` at `~/bullet-ble.git/` (see the
top-level README).

```sh
cmake -S ~/gina -B ~/gina/build -DCMAKE_BUILD_TYPE=Release && cmake --build ~/gina/build -j4

echo "GINA_ADDRESS=XX:XX:XX:XX:XX:XX" | sudo tee /etc/default/gina-console  # sudo hcitool lescan
sudo cp ~/gina/console/pi/gina-console.service /etc/systemd/system/
sudo systemctl daemon-reload
sudo systemctl enable --now gina-console

sudo cp ~/gina/console/pi/90-gina-backlight.rules /etc/udev/rules.d/
sudo udevadm control --reload-rules && sudo udevadm trigger --subsystem-match=backlight
```

## Day to day

- **Type commands** (`/set sleep-after 5`, `/check 209`): `ssh pi@<the Pi>`,
  then `tmux attach -t gina`. Detach with Ctrl-b d; the console keeps
  running. Use a terminal at least 100x30, or the Pi's screen shrinks while
  you are attached (tmux 2.8).
- **After an update**: rebuild, then `sudo systemctl restart gina-console`.
- **Settings and history** are in `~/.config/gina/`: `settings`,
  `brews.csv`.
