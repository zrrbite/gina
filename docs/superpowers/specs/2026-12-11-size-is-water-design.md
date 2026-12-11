# A size is that much water

Status: approved 2026-12-11 ("yes, build it and put it on the pi"), with a
fourth choice, the ratio, added by Martin.

## Why

Martin puts 16 g of coffee into a rinsed filter before choosing the size.
The wet filter holds about 4 g of water, so the scale weighs 20 g, and the
console's ratio rule (the water follows the weighed coffee, 16.67 to 1)
asks for 333 g where he chose 250 g. His words: "i only want 250g", and
"Having the fixed 250g etc allows me to updose coffee weight if i want to
without adjusting water".

## The change

- A free brew's water target is the size chosen: the `water` setting
  (250 g), half as much again (375 g) or twice it (500 g). The weighed
  coffee no longer moves it. Picking 250 g means pouring 250 g.
- The coffee is weighed and locked as today: it is where the water starts
  counting, it gets its tick when it is in the size's range (15–16 g), and
  it is logged as weighed.
- The time goals follow the size, as they follow the water today.
- **A fourth choice, RATIO**, after 500 g (Martin: "a fourth option ... that
  decides water based on the ratio. 7.5g coffee to 125g water"): the water
  follows the coffee weighed, 125 g for every 7.5 g, to whole grams (16 g
  asks for 267 g, 20 g for 333 g).

## Not changing

- Profiles: they bring their own water.
- The size screen: each size still shows the coffee it takes.
- How the water is counted (from the coffee that sat still before the pour).

## Approaches considered

1. **The water is the size** (chosen). Simplest, and what Martin asked
   for: "Lets do the simple one".
2. Keep the ratio and add a one-key override for a brew. More to learn,
   and the ratio was what went wrong.
3. A coffee picker: type the coffee, the target by the ratio. 16 g would
   still ask for 267 g, not 250 g.

The brew by ratio Martin first put off for later ("we could (later) make a
'free' brewing version that is by ratio") came in the same day as the fourth
choice. It is called RATIO, since "free brew" already names a brew without a
profile.

## Builder's calls

- The ratio adjustment (`waterFor`, `console/core/src/recipe.cpp`) goes.
  The sizes' water moves into `console/core` with a test, so the rule has
  one; today `console/app/main.cpp` works it out where nothing tests it.
- README: the paragraph on the size and the ratio is rewritten.
- RATIO's ratio is fixed at 7.5 g to 125 g, as Martin gave it, not worked
  out from the `water` and `dose-min` settings (which give the same 16.67
  to 1 by default but would change it if the sizes were changed).
- RATIO before the coffee is weighed (or with none weighed: `t` with the
  coffee in, then Space) shows the `water` setting, 250 g.
- RATIO's coffee guidance (the band's "to go", the 15–16 g tick, the dose
  that locks by itself) is the first size's; any other dose locks by hand
  or when the water starts, as today.
- The size screen shows it as RATIO in big letters, "7.5 g to 125 g" under
  it, for everyone: the Barista/Wife guide is off (Martin: "I thought we
  ditched barista/wife mode for now?"), so it gets no exception.
