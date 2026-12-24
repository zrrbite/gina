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
  `brews.csv`, and the timers (`timers`, `recent-timers`).
- **The timers on a phone** (`http://raspberrypi.local:8080`): a service of
  its own, installed once with
  `sudo cp ~/gina/console/pi/gina-timers.service /etc/systemd/system/ &&
  sudo systemctl enable --now gina-timers`. After an update:
  `sudo systemctl restart gina-timers`.
  The iPhone app finds it once the network is told of it:
  `sudo cp ~/gina/console/pi/gina-timers.avahi.service
  /etc/avahi/services/gina-timers.service`. The app may start, stop and mute
  timers, by leaving requests in `~/.config/gina/inbox` for the console to
  pick up. There is no password: anyone on the home Wi-Fi with a program of
  their own can do the same, within the limits of three timers and no spoken
  messages. Web pages can't.

## Choosing a scale

`c` (settings), then `d`, lists the compatible scales in range; the arrows
and Space pick one, and it is the scale from then on (`scale` and
`scale-name` in `~/.config/gina/settings`). With no scale picked and none in
`/etc/default/gina-console`, that list is the first screen.

Listing them means scanning, and telling the Bluetooth controller to scan
needs the `CAP_NET_RAW` capability. The unit grants it, and only it
(`AmbientCapabilities=CAP_NET_RAW`); tmux passes it on to the console.
Without it the screen says the console isn't allowed to scan, and
everything else works: a scale already picked, or the one in
`/etc/default/gina-console`, still connects.

A unit installed before 2026-11-30 doesn't have the line. To add it:

```sh
sudo cp ~/gina/console/pi/gina-console.service /etc/systemd/system/
sudo systemctl daemon-reload && sudo systemctl restart gina-console
```

Checked on this Pi on 2026-11-30 with a second console started by hand as
`pi` holding only that capability: it found the Gina in 4 s, connected when
she was picked, and a start after that connected without the capability.
A sleeping scale isn't listed until it wakes. From further away it can take
a while: the Mac, across the flat, heard the Gina about every 20 s.

## Without bluetoothd

The Pi runs with the Bluetooth service masked (`sudo systemctl mask --now
bluetooth`; disabling isn't enough, `bthelper@hci0` starts it at boot), and
the unit does the two things bluetoothd did for it: it switches the radio
on, and its Low Energy mode (`btmgmt le on`), without which every connect
is refused. It also declares a conflict with `bluetooth.service`. With the
service masked `bthelper` doesn't run; it only matters on boards whose
radio has no address of its own, which this Pi 4's has.

Why: the console talks to the kernel directly and never uses bluetoothd, but
bluetoothd listens for incoming links. When the console gives up on a connect
attempt (after 8 s) at the moment the Gina answers, the link still completes,
bluetoothd adopts it as if it were incoming, and keeps it forever. The Gina
takes one connection, so every later attempt fails with "Device or resource
busy" until that ghost link is dropped (`sudo hcitool ledc <handle>`, the
handle from `hcitool con`). Measured on the Pi: with bluetoothd running, 3 of
6 abandoned attempts left a ghost; with it stopped, 0 of 18, and normal
connects still worked.

The cost: nothing else on the Pi can use Bluetooth through the system
service (pairing a keyboard or a speaker, say) while it is off.

The kernel can keep a link by itself too. On 2026-12-23, with bluetoothd
masked, the console let go in the middle of an attempt just after the Gina
had answered, and the link stayed up with no program holding it: her light
on and her weight still coming, ten times a second, for hours
(`docs/notebook.md`). So the console checks: 3 s after letting go, and every
5 s for half a minute, it looks at the kernel's links, and ends one to the
scale that is still there. The trace then says `ended a link to the scale
that the kernel had kept`. Ending it takes `CAP_NET_RAW`, which the unit
grants for scanning; a console without it says so on its status line, and
`sudo hcitool ledc <handle>` does it by hand.

