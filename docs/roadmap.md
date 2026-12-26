# Roadmap

Ideas for later, roughly in the order they came up. Nothing here is designed
yet; each gets its own design before it's built.

## The console (the Pi's brew display)

- **The brew size and the profiles.** The size screen is built (250, 375, 500
  or 750 g with the arrows, the coffee growing with it), but it scales a free
  brew only. The pour goal and the finish window now grow with the size, in
  proportion (a guess to check against real brews: a bigger bed may not
  drain in proportion). Open: what 500 g means for a profile's steps and
  targets.
- **Profiles as guides for someone who doesn't make coffee.** The free brew
  stays as it is. A profile walks you through one step at a time, with an
  animation showing what to do now: pour, wait, stir, close the valve.
  The test: Martin's wife makes a good cup from the screen alone.
- **"Wife" mode, next steps.** Switched off for now (`guide = off`, the
  default): Martin's wife doesn't want to make coffee. It is all still
  there behind `/set guide on`. A first version is built: a first screen
  (Barista or Wife), cards for the steps before the brew, and a sentence on
  the brew screen for each moment. Still to do: Martin's real routine in
  the wording (grinder setting, water temperature, bloom amount and time,
  the valve), an animation per step, weighing the beans on the Gina
  itself, and making it "slightly ridiculous" throughout.
- **A second scale on the bench.** The links read any model that has a row
  in `console/core/src/scales.cpp`, and there are rows for the Decent Scale
  and for Bluetooth's standard weight service, written from their
  documents. Neither has met a real scale; the first one that does will
  say what the documents left out. [scales.md](scales.md) ranks the
  candidates (buy a Half Decent Scale first), lists the four link changes
  most new rows need, and the Decent row's gaps.
- **A filter rinse isn't a brew.** A pour starts a brew by itself, so
  rinsing the filter on the scale starts one too.
- **A physical button** wired to the Pi's GPIO, or a replacement touch
  panel: the current panel's touch is faulty and a keyboard stands in.
- **A game controller.** An 8BitDo, or any gamepad, could run the console
  from the bench: the D-pad's up and down choose, A confirms (Space), B goes
  back (Esc), Y tares (`t`), Start opens the profiles (`p`) and Select the
  help (`h`). The `/` commands stay on the keyboard. The catch: gina-console
  has the Pi's Bluetooth to itself (it stops `bluetooth.service` to talk to
  the scale), so the controller can't pair with the Pi. It needs a USB
  cable, 8BitDo's USB wireless adapter, or a 2.4 GHz model's receiver. Then
  there are two ways in. A model with a keyboard mode (the Micro, the Zero 2)
  can send those keys with no code, if that mode works over the cable or
  the adapter. Or the console reads the gamepad itself from `/dev/input`
  (the `pi` user is already in `input`), which works with any model. The
  second is the pick. Nothing is bought yet.
- **The timer's next steps.** The timer mode is built (README, "The
  timer"; design in `docs/superpowers/specs/2026-12-19-timer-mode-design.md`):
  one step at a time, three at once, a push through ntfy, an alarm on the
  Sonos speakers that says which timer ended or a message typed with it, in
  Danish or English (`docs/superpowers/specs/2026-12-20-timer-messages-design.md`).
  Still to come: whole recipes that start the next step by themselves on a
  schedule (with the sourdough mode), a pause like the phone's, and maybe
  Home Assistant for the push instead of ntfy.
- **The kitchen from the Mac.** A terminal app on the Mac to start, see and
  stop the kitchen's timers (and maybe more) without walking to it, and to
  type the æ, ø and å the kitchen keyboard can't. Not designed yet: what it
  controls besides timers, how it reaches the Pi (the countdown page's
  server already reads the timers), and who else on the Wi-Fi may use it.
- **Music, further.** MUSIC plays the Sonos favorites
  (`docs/superpowers/specs/2026-12-20-music-design.md`). Still to come:
  YouTube Music itself, its library and playlists without saving each as
  a favorite first (Sonos holds the login, so it would take YouTube
  Music's own way in), and a "now playing" line.
- **The weather, further.** The top bar has the temperature and the kind
  of weather now (`docs/superpowers/specs/2026-12-20-weather-design.md`).
  Still to come, if wanted: what's ahead (rain later today, tomorrow's
  high), and the weather on the clock screensaver.
- **The proofing box, further.** Its temperature is in the top bar
  (`docs/superpowers/specs/2026-12-26-proofing-box-design.md`). Still to
  come, if wanted: on the screensaver too, where most of a proof is spent,
  and an alarm on the speakers when it goes cold: the phone gets a push now.
- `/check` and `/calibrate` exist; a drift log over time would use them.

## The protocol

- A PacketLogger capture of the official app's SET, BREW and calibrate
  flows, to confirm nothing is written for a brew and to see whether
  `…1524` and `…1525` are used. See [protocol.md](protocol.md).
- Whether drawdown shows on the scale, and whether the valve has markings.
  See [brew-profiles.md](brew-profiles.md).

## Beyond the console

- The iPhone app (native Swift), for setup and profiles.
  See [app-notes.md](app-notes.md).
- An STM32 device with a screen that does the display's job.
- Making `termio` and `textkit` public, so the console builds anywhere.
