# Touch console for the office Pi: design

Draft, 2026-11-28. This turns `gina-console` (see the README) into the office
brew display: a Raspberry Pi 4 with the original 7" Touch Display, on a table
next to the Gina, which colleagues use by touch alone.

## Intent

The owner wants a brew display at the office that anyone can walk up to and
use. The STM32 display is still the long-term idea, but its board isn't chosen.
An idle Pi 4 and a 7" touchscreen are to hand. The terminal console already
works on the Mac against the real Gina.

The owner chose to **keep it a terminal UI** ("I'd rather keep it geeky"):
block digits, a band of colour and the Gina mascot, not a graphics toolkit.
TouchGFX was ruled out (not official on the Pi) and LVGL was offered and
declined in favour of this.

## Who uses it

- **Colleagues** only brew: tare, follow the steps, stop, pick a profile. They
  must never need a keyboard or a command.
- **The owner** also sets it up: settings, calibration and so on, through the
  existing slash commands, over SSH or a keyboard plugged into the Pi.

## Decided by the owner

- The office display is `gina-console`, in a terminal, on the Pi.
- Colleagues just brew. Settings stay with the owner as `/set` commands.
- Every brewing action works by touch: no typing for colleagues.
- The display turns off after a few minutes unused and wakes on touch.
- Hardware: Raspberry Pi 4 (built-in Bluetooth) and the **original**
  Raspberry Pi 7" Touch Display: 800×480, 10-point capacitive, DSI.
- Prove it on the Mac first, then deal with Linux.
- A free brew (no profile) ends when someone stops it. There's no
  auto-stop: drawdown probably doesn't show on the scale.

## What exists today

`console/core` holds the brewing logic, plain C++17 with tests: session, dose
lock, auto-start, profile runner, settings, commands. `console/app` holds the
macOS app: Core Bluetooth source, demo and replay sources, the screens, and
the key and command handling in `main.cpp`. It is built on `termio` and
`textkit`, which come from the owner's private `bullet-ble` repo. Keys today:
Enter does the next thing, plus `t`, `p`, `s`, `?`, `q` and slash commands.

## Design

### Touch input

Every input becomes the same internal event, **"pressed at cell (col, row)"**.
A press inside a button's cells is that button. Releases and drags are
ignored. There are two sources of presses:

- **On the Pi: the touchscreen, read directly.** The Pi has no desktop (see
  "Found on the Pi"), so no terminal emulator turns touch into clicks. The
  console reads `/dev/input/event4` (`raspberrypi-ts`) itself. User `pi` is
  in the `input` group, so this needs no root. It maps the touch's absolute
  coordinates (the device's `ABS_MT_POSITION_X/Y` or `ABS_X/Y` ranges) onto
  the 80×24 grid and takes a press on touch-down. Linux-only. `lcd_rotate=2`
  is set, which turns the panel 180°. Whether the touch coordinates turn
  with it has to be checked: tap the corners.
- **On the Mac (and any terminal emulator): mouse clicks.** The console turns
  on xterm mouse reporting (SGR mode: `ESC[?1000h ESC[?1006h`). It turns it
  off again on exit, including the crash and signal paths `termio` restores.
  It parses `ESC[<b;x;yM` presses. This is how touch gets tested before the
  Pi. It also covers a Pi with a desktop later.

### Buttons

A bar along the bottom of the screen:

```
 ┌──────────────┐ ┌──────────────┐ ┌──────────────┐ ┌──────────────┐
 │     TARE     │ │  LOCK DOSE   │ │   PROFILE    │ │     STOP     │
 └──────────────┘ └──────────────┘ └──────────────┘ └──────────────┘
```

- **Four buttons:** TARE, NEXT, PROFILE, STOP.
- **NEXT names what it will do,** the same thing Enter does today: LOCK DOSE,
  OPEN VALVE, CLOSE VALVE, STIRRED, DRAINED, START. It is blank and inert
  when there is nothing to do (for example while a pour is filling).
- **Disabled buttons are drawn dim and ignore taps:** TARE while the clock
  runs (as `/tare` already refuses), STOP unless the clock runs, PROFILE
  while the clock runs.
- **Finger-sized** (builder sets the exact sizes): at least 3 rows tall, and
  the four share the full width. At 800×480 with an 80×24 cell grid, a cell
  is about 10×20 px, roughly 2×4 mm, so a 3-row, 18-column button is about
  11×35 mm.
- **A tap gives feedback:** the button is drawn inverted for about 150 ms.
- The keys stay as they are on a keyboard. The button bar replaces the key
  hint line when the console runs with touch enabled (`--touch`, or a
  setting; the builder chooses). On the Mac the hint line stays unless asked.

### The profile picker

PROFILE opens the existing profile list. Each entry is a tap target at least
2 rows tall with a blank row between (builder adjusts to fit 24 rows), plus a
BACK button in the bar. Tapping an entry picks it and closes the list.
Settings and help stay keyboard and command only.

**A picked profile is for the current brew only** (my call, from the
review). Today `pickProfile()` saves the pick as the `profile` setting, which
would let one colleague's tap become everyone's default. Instead:

- **Picking:** a tap or `/profile` picks the current profile, and that is all
  it does.
- **Changing the default:** only `/set profile` changes the saved default, the
  owner's.
- **Back to the default:** the current profile returns to the default when the
  display goes to sleep, so the next person starts from the owner's choice.
  This applies on the Mac too.

### Layout at 800×480

The Pi runs at about **80×24 cells** on its text console: Terminus 10×20
(`console-setup`, `FONTFACE=Terminus FONTSIZE=10x20`) gives exactly 80×24 on
800×480. Today's layout puts Gina beside the numbers only at 96
columns or more, so at 80 columns the brewing screen has no mascot. The rows
must fit: title, the big weight and clock, the band, the facts line, the
prompt, a few profile steps, the message line and a 3-row button bar.

The builder's call, within these limits:

- **The weight, the clock and the colour band** must be readable at arm's
  length, about 0.5–1 m. Taller digits than today's 3-row ones are welcome if
  the rows allow.
- **The steps list** may shrink to the current step plus one each side.
- **Gina appears on the idle screen:** before a brew, after one, and on
  waking. She may give way while the clock runs. She's the geeky charm, so
  keep her somewhere.

### Sleep and wake

- **New setting, `sleep-after`:** minutes, default 5, 0 for never. Settable
  with `/set` like the others.
- **Idle means:** no tap, key or command, and no change in the filtered net
  weight of 2 g or more, for `sleep-after` minutes. **Never while the clock
  runs.**
- **Asleep:** the backlight is off. On Linux, through
  `/sys/class/backlight/<dev>/bl_power` (or `brightness`), with a
  `backlight` setting of `auto` (the single entry under
  `/sys/class/backlight`), `none`, or a path. On the original display this is
  probably `10-0045` under KMS, or `rpi_backlight` on the older firmware
  driver. Without a backlight (the Mac, `none`), "asleep" draws a blank
  screen. The console keeps running and keeps the Gina connected.
- **Wakes on:** a tap, a key, or a net weight change of 2 g or more, so
  someone putting a cup on lights it up.
- **The waking tap is swallowed:** it never presses a button. Taps for about
  300 ms after waking are swallowed too, so a double tap doesn't hit what's
  under the finger.
- **Waking leaves a finished brew as it was.** If the last brew is done, the
  prompt says to tap TARE to start. Never tare automatically on wake:
  whatever is on the scale might not be empty.

### Brews nobody finishes

Decided by the owner, as proposed in the review:

- **A brew that sits 10 minutes with no weight change and no input counts as
  abandoned.** The clock stops, the brew ends, and the display can then
  sleep as usual. This covers a running clock and a locked dose still
  waiting for water.
- **Why the locked dose matters:** otherwise the next person's cup would
  count as water and start the clock.
- **On wake** the prompt says tap TARE to start.
- **Why 10 minutes is safe:** a real brew never goes that long without the
  weight changing. Immersion steeps and drawdowns take minutes. Cold drip
  would be the exception, and it isn't a built-in profile; exempt it when it
  becomes one.
- **The rule lives in the core:** the session gains an "abandoned" end, and
  it gets tests.

### The owner's commands on the Pi

The kiosk runs the console **inside tmux** (my call, from the review: the
owner already works in tmux, and it needs no new app code). The owner SSHes
in, runs `tmux attach -t gina`, and types slash commands into the same
console the screen shows.

The tmux side needs some settings, for the builder to verify in the Pi
spike:

- **Keep the grid fixed:** a fixed window size (e.g. `window-size manual`
  at the kiosk's 80×24), so an attached SSH client can't change the grid.
- **Pass taps through:** tmux `mouse off`, so the console's own mouse
  reporting gets the taps through tmux.
- **Count it as activity:** a command typed while attached counts as
  activity for the idle timer, like a tap.

The alternatives were a command socket with a client, or editing the
settings file and reloading. Either one is the fallback if taps don't pass
through tmux reliably.

### Running on the Pi

1. **Linux build.** `termio` doesn't build on Linux: its namespace collides
   with glibc's `struct termio` (owner's todo item in `bullet-ble`). Renaming
   it there is the owner's decision and must happen first. The CMake for
   `gina-console` gains a Linux branch: no Core Bluetooth, no Info.plist.
2. **Bluetooth on Linux.** A BlueZ source behind the existing `Source`
   interface, with the same behaviour as `ble_source_mac.mm`: scan for the
   Gina service, connect, read `…1523` and the battery, subscribe to `…1522`,
   reconnect on loss. Read-only, as today. The library is the builder's call
   (BlueZ over D-Bus). Check the licence before taking a third-party BLE
   library: the repo is public and the device sits in an office.
3. **Kiosk.** The Pi boots straight into the console, inside tmux, full
   screen, at the chosen font, and restarts it if it exits or crashes (for
   example a systemd service, as `bullet-ble/systemd/` does). Any desktop screen blanking is
   off, so it doesn't fight the console's own sleep.
4. **Permissions:** the console's user can write the backlight (a udev rule
   giving the `video` group write access) and use BlueZ (the `bluetooth`
   group), without running as root.

## Goals

- A colleague who has never seen it can brew with touch alone: tare, coffee,
  pour along the steps, stop.
- It sits on a table all day: dark when nobody is there, awake on approach
  (touch or a cup on the Gina).
- Still one codebase: the Mac console keeps working with the keyboard, and
  touch can be tested on the Mac with the mouse.

## Non-goals

- Editing settings, calibration or profiles by touch.
- An on-screen keyboard.
- Gestures (swipe, long press); a tap is enough.
- Choosing between several Ginas: the first in range wins, as today.
- The phone app and the STM32 display.

## Anti-goals: failures even if it technically works

- A colleague needing a keyboard or a command for anything in a brew.
- A waking tap pressing TARE or STOP.
- The display going dark during a brew.
- A touch changing a setting.
- Breaking the Mac console's keyboard use.
- Writing to the Gina. The console stays read-only.

## Constraints

- C++17, on `termio` and `textkit` from the private `bullet-ble`. The public
  repo can't build the console without it (the owner's decision, open).
- The core stays free of OS dependencies. Touch, backlight and BlueZ belong in
  `console/app`.
- New behaviour comes with tests where it is pure: mouse sequence parsing,
  hit testing, idle and wake rules, the NEXT label. Screens keep their
  exact-size tests at 80×24.
- **The Gina probably takes one connection at a time** (untested). While the
  Pi holds it, the owner's Mac console and the official app can't connect.

## Found on the Pi (2026-11-28)

Logged in as `pi` over SSH (key installed with `ssh-copy-id`).

- **Hardware:** Raspberry Pi 4 Model B Rev 1.5. It's on the wired network
  behind the upstream router, and the Mac reaches it from Wi-Fi through the
  Wi-Fi router. Hostname `raspberrypi`.
- **OS:** Raspbian 10 **Buster**, kernel 5.10.103-v7l+, **32-bit** (armv7l).
- **Toolchain:** GCC 8.3.0 and CMake 3.16.3. That means `cmake_minimum_required`
  must come down from 3.20, presets (version 6 needs CMake 3.25) aren't
  available there, and `std::filesystem` needs `-lstdc++fs` on GCC 8. tmux
  and git are installed.
- **No desktop runs.** No X server and no terminal emulator are installed,
  although the default target is `graphical.target`. tty1 has a getty. The
  console is the kernel's text console, hence the direct touch reading
  above.
- **Display:** `tvservice` reports LCD 800×480 @ 60 Hz. `lcd_rotate=2` is set
  in `/boot/config.txt`.
- **Backlight:** `/sys/class/backlight/rpi_backlight`, with `bl_power` (0 on,
  1 off) and `brightness` 0–255. Both are root-owned `rw-r--r--`, so the udev
  rule is needed. **The screen was dark because `bl_power` was 1.** It was
  set to 0 with sudo on 2026-11-28, and the screen came on.
- **Touch:** `raspberrypi-ts` (the firmware touch driver) at
  `/dev/input/event4`. User `pi` is in `input` and `video`.
- **Bluetooth:** BlueZ 5.50, service active, adapter `hci0` up (BCM4345C0).
  `pi` isn't in the `bluetooth` group, so bluetoothd's D-Bus API refuses it,
  and the D-Bus development headers aren't installed. The kernel's Bluetooth
  headers are (`/usr/include/bluetooth`). **So the Linux link speaks GATT
  over an L2CAP socket**, with no D-Bus and no root (`ble_source_linux.cpp`,
  2026-11-28). Scanning needs root, so the Gina's address comes from
  `--address`. It was found once with `sudo hcitool lescan`, where GINA1379
  shows up. The address type isn't known without root either, so the link
  tries random, then public. **It worked first time:** it connected, read the
  device name, battery and calibration factor, and the weight streams.

## Open: to check on the Pi

- **Colours and glyphs on the text console.** `textkit` paints ANSI-256
  colours. The Linux console has a 16-colour palette and approximates
  256-colour codes, so yellow, green and red should survive, but check. The
  console font holds at most 512 glyphs, so check that the block and box
  characters and the tick render in Terminus. Fall back to plain ASCII where
  not.
- **Touch orientation** under `lcd_rotate=2`: tap the four corners.
- **tmux on the text console:** does it pass the console's output through
  unchanged, and does the touch reader (which bypasses the terminal) still
  work with the console inside tmux? It should, since evdev is read directly.
- ~~Whether the Gina accepts a second connection.~~ She doesn't: one at a
  time (seen on the Pi, 2026-11-28).

## Update: a keyboard stands in for touch (2026-11-28)

The office Pi's touch panel is faulty. Its FT5x06 controller answers on the
display's I2C bus and takes settings, but never updates its touch registers,
so neither the firmware's driver nor the kernel's `edt-ft5406` gets a touch.
Until the panel is replaced, a USB keyboard on the Pi does the job. It types
into the console through VT7 and tmux, so it needed no new input code:

- **Space: brew.** It locks the coffee on the scale as the dose. If the scale
  was zeroed with the coffee already on it, Space zeroes it again and the brew
  goes on with no dose (blank in `brews.csv`). Mid-brew it does nothing.
- **Enter does what a tap does**, and `t` tares, `c` opens the config, Esc
  goes back.
- **No `q`:** on a shared keyboard, a stray one would end a brew. `/quit`
  still works.
- **Space forgotten:** a pour starts the brew by itself (with auto-start on).
  It counts as a pour when the weight climbs more than 20 g past the level it
  last sat still at, taking at least 1 s from 2 g to 20 g; a cup set down
  lands all at once. The clock is backdated to the first 2 g, and a level of
  coffee before the pour becomes the dose.

A key wakes the screen the way a tap does, so the Pi runs the default sleep
and disconnect settings again.

## Order of work

1. **Mac:** mouse input, the button bar, tappable profile picker, the 80×24
   layout (tested with `--size 80x24` and clicks).
2. **Mac:** sleep and wake, with the blank screen standing in for the
   backlight; the `sleep-after` setting.
3. **Linux:** the `termio` rename (once the owner decides), the Linux CMake
   branch, the BlueZ source, the sysfs backlight.
4. **Pi:** autologin on tty1 into tmux running the console, the Terminus
   10×20 font, the evdev touch reader, backlight permissions.

## Update: a quiet screen by default (2026-11-29)

Martin found the brew screen too wordy for colleagues: they want the
numbers, not instructions or "right on time!". The brew screen now has two
modes.

- **Quiet, the default:** the title bar as before; the weight in big digits;
  the band with only its number ("220 g to go", "on target", "3 g over"; the
  coffee's 15-16 g while dosing); the clock in big digits with the dose under
  it; a profile's current step, when there is a profile; and a footer with
  the one key for what comes next (`Space brew`, `Enter stop`, `Enter done`,
  `Enter start`) and `h help`. Fireworks as before. No messages, except the
  answer to a typed `/command`.
- **Verbose, `v`:** the screen as it was, with the prompt, the facts beside
  the clock, the steps around the current one and every message. The
  screensaver and the screen going off switch back to quiet.
- **Colours:** coffee is 101, which the Pi's tmux turns into the Linux
  console's brown; water keeps yellow, green and red against the target.
  Yellow moved from 220 to 226: through tmux 2.8 to the 8-colour console, 220
  came out bright red, the same as over. The clock turns green when a brew
  ends inside `finish-goal`.
- `h` (and `?`) opens the help, which lists every key and command, `v`
  included.
- **The band is a gauge** (same day): solid for what's left to go over a
  dark dotted track, for the coffee (to the range's lower end) and then the
  water; the whole band green on target and red over.
- **A sheen and a swirl while the clock runs** (same day, Martin's
  Balatro idea): a white stripe crosses the big digits every 3 s, and a
  spiral of dim dots in the Pi's dark blue and magenta turns behind the
  numbers, faster with the pour rate. The digits' insides, the band, the
  title and the footer are left clear. Quiet screen only.
- **The size comes first** (same day): before every brew, a screen with two
  big numbers, the `water` setting and twice it, each with its coffee range
  under it. The arrows choose (left and up the first, right and down the
  second), Space, Enter or a tap confirms; the chosen one is bright with a
  bar under it, and the screen has the sheen and the swirl. It is up at the
  start, after the screensaver or the screen going off, and when Space,
  Enter or a tap follows a finished brew (confirming then also tares). A
  brew that starts by itself (the pour) drops it and keeps the last size.
  The size scales a free brew's water target and coffee range; a profile
  keeps its own amounts, and the pour goal and finish window don't scale
  yet.
- **Three sizes in a rolling list** (same day, replacing the two side by
  side): the water setting times 1, 1.5 and 2 (250, 375, 500 g), the coffee
  range scaled the same (15-16, 22.5-24, 30-32 g). A vertical list: the
  chosen size in the middle in big digits, its neighbours one size smaller
  and dim above and below, each with its coffee range beside it. Up and
  left move up the list, down and right move down it, and the list rolls
  to the chosen one over about a fifth of a second.

## Update: Barista or Wife (2026-11-29)

Martin wants his wife, who doesn't make coffee, to brew from the screen
alone, and everything in that mode easy to take in and a little
ridiculous. Every brew now starts by asking who is brewing.

- **The first screen:** "WHO'S MAKING THE COFFEE?" over a rolling list of
  two names in big letters, BARISTA ("just the numbers") and WIFE ("step by
  step, no thinking required"). It starts on Barista each time. Barista is
  everything as it was.
- **Wife, the size screen:** the same rolling list with a headline ("HOW
  MUCH COFFEE?"), a big g after each number, and under it what the size
  amounts to and the beans it takes ("one big mug, 15-16 g of beans").
- **Wife, the cards:** five, one per screen, with the step's number in big
  digits, "STEP n OF 5" and one instruction, a sentence a line: boil the
  water, weigh the beans, grind them, put the filter in, rinse it and
  empty the cup. Space turns to the next, Esc to the one before. After the
  last the scale is zeroed, since the rinse water has been on it.
- **Wife, the brew screen:** the quiet screen plus one sentence under the
  band: add the coffee; press Space and pour; pour gently to a fifth of the
  water; wait until 0:45; pour on to the target; stop, and Enter when it
  has stopped dripping; enjoy. The wording is `guide.cpp`, draft: Martin's
  own routine replaces it.
- **Esc** goes one screen back everywhere before the clock runs. The
  screensaver, the screen going off and a finished brew start again from
  the first screen.
