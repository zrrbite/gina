# Roadmap

Ideas for later, roughly in the order they came up. Nothing here is designed
yet; each gets its own design before it's built.

## The console (the Pi's brew display)

- **Choose the brew size first.** A first screen with two large options,
  250 g and 500 g, picked with the arrow keys. Then the brew screen: coffee
  first, and a profile can still be picked there, which decides the steps.
  500 g doubles the coffee too, to 30-32 g. Open: what it means for the
  profiles' targets.
- **Profiles as guides for someone who doesn't make coffee.** The free brew
  stays as it is. A profile walks you through one step at a time, with an
  animation showing what to do now: pour, wait, stir, close the valve.
  The test: Martin's wife makes a good cup from the screen alone.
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
