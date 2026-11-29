# Roadmap

Ideas for later, roughly in the order they came up. Nothing here is designed
yet; each gets its own design before it's built.

## The console (the Pi's brew display)

- **The brew size and the profiles.** The size screen is built (250, 375 or
  500 g with the arrows, the coffee growing with it), but it scales a free
  brew only. Open: what 500 g means for a profile's steps and targets, and
  for the pour goal (1:45) and the finish window (3:00-3:15), which are
  250 g numbers.
- **Profiles as guides for someone who doesn't make coffee.** The free brew
  stays as it is. A profile walks you through one step at a time, with an
  animation showing what to do now: pour, wait, stir, close the valve.
  The test: Martin's wife makes a good cup from the screen alone.
- **"Wife" mode: the whole routine, not just the brew.** A guide that starts
  before the scale does, with a specific instruction per step: measure the
  beans, the grind setting, put in the filter, rinse the filter with hot
  water, and on through the brew. (The rinse is a pour on the scale, so
  this mode has to know it isn't the brew.) Decided: it is chosen on a
  first screen, "Wife" or "Pro", a rolling list like the sizes that starts
  on Pro each time; then the size; then the guided steps, or for Pro the
  brew screen as it is. Esc goes back a screen. Open: the steps and their
  wording.
- **Setup: choose which Gina to connect to.** Today the address is a
  command-line option. A setup screen would list the Ginas in range.
- **A filter rinse isn't a brew.** A pour starts a brew by itself, so
  rinsing the filter on the scale starts one too.
- **A physical button** wired to the Pi's GPIO, or a replacement touch
  panel: the current panel's touch is faulty and a keyboard stands in.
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
