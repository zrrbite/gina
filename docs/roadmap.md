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
- **Modes beyond coffee** (Martin, 2026-12-19). gina began as the Gina's
  console; it grows modes. Coffee stays as it is: sizes, profiles, any
  Bluetooth scale it knows. A plain scale mode, for anything. And
  sourdough: recipes in baker's percentages, everything as a share of the
  flour (Martin's examples: 20 % levain, 2 % salt, the water by what's
  being made and what the flour holds, 80 % and up for focaccia), some
  set recipes to start from, scaled to the flour weighed and weighed in
  step by step. A timer runs the steps (autolyse, the stretch and folds,
  bulk, shaping, the proof) and says when the next one is due, with an
  alert that reaches a phone or a watch, say through a push service like
  ntfy or through Home Assistant. Martin gets a Bookoo Themis Ultra for Christmas 2026: 2 kg at 0.1 g,
  a platform of about 127 × 112 mm, IP67, 72 hours on a charge (retailers'
  figures). For dough that means weighing into a light bowl: a glass one
  takes a kilo of the two. One loaf of about 1 kg fits; two don't. A wide
  bowl hides its display, which doesn't matter when the console is the
  display. The console needs a Bookoo row first, plus a keep-alive
  ([scales.md](scales.md): it sleeps within 30 minutes without one, takes
  one connection, and the Ultra sends packet types that other apps misread
  as weight). The formulas exist in the `sourdough-science` repo,
  `docs/22-practical-ratios-and-formulas.md`, though some of its numbers
  don't add up yet. After our own scale and the MacBook app.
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
