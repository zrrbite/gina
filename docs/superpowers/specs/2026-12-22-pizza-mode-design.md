# Pizza mode

Design, 2026-12-22, from a conversation with Martin. Where something is my
call rather than Martin's, it says so.

**Changed since, the same day**
([the shine, the recipe's column and PIZZA's shares](2026-12-22-shine-column-and-shares-design.md)):
the recipe is a column down the left side where there is room for it; the
shares of the sourdough, the dry yeast and the salt are lines to set, each
rising with its own; WATER's line says what the dough comes to with the
sourdough counted; the numbers set the list's size; and a recipe holds its
screen for 20 minutes. The rest of this note is as it was written, with a
pointer where it is no longer so.

## Intent

BAKING has one recipe, SOURDOUGH. A second, PIZZA, is a dough ball
calculator. Martin: "My dough balls need to weigh 265g and i need 4 of
them, my hydration should be x, therefore i need y g flour, z g water, this
much yeast (Liquid sour dougg or commercial instant dry yeast". And: "maybe
a hybrid mode that uses both sour dough and instant dry yeast like we've
discussed in our sour dough repo".

It goes the other way from SOURDOUGH: there the flour is typed and the rest
follows; here the dough is known (so many balls of such a weight) and the
flour follows too.

## What Martin decided

- **Where:** "a pizza mode under Baking, next to sour dough".
- **What goes in:** the number of balls, the weight of each, the hydration.
- **What comes out:** the flour, the water and the yeast, which is liquid
  sourdough, instant dry yeast, or both (the hybrid).
- **How it looks:** "I loved the sour dough calculator at the top btw, so
  something along those lines. You increase or decrease amount of dough
  balls, and the weight of each, and that gives you the final recipe, just
  like in the sour dough menu option".

## Goals

- PIZZA on WHAT ARE WE BAKING?, under SOURDOUGH.
- The PIZZA screen: the recipe on one line that stays at the top, as
  SOURDOUGH's does, and under it the things to set, changed with the
  arrows. (Since: a column down the left side, on both, where it fits.)
- The recipe survives a restart, a deploy's included, and the console
  starts on PIZZA when that was up last.

## Non-goals

- Steps and their timers. SOURDOUGH has them; PIZZA is the calculator. A
  timer for the dough is TIMER's, or `/timer` from any screen.
- Changing the shares (the sourdough, the dry yeast, the salt) on the
  screen. They are fixed, as SOURDOUGH's 20 % and 2 % are. (Since: PIZZA's
  are lines to set, and the numbers below are where they start.)
- Working the yeast out from a time and a temperature.
- Oil or sugar.
- Typed commands. The arrows reach every value. `/flour` and `/water` stay
  SOURDOUGH's, and typed on PIZZA they are refused with a line that names
  the arrows: PIZZA shows a water of its own, and a `/water` typed there
  would change the loaf unseen and leave the pizza as it was.
- Weighing the ingredients on the scale.

## Anti-goals

- **A recipe that changes by accident.** A tap on the touch screen (a
  floury hand) changes nothing on PIZZA.
- **Making SOURDOUGH worse.** Its screen, its file and a bake under way are
  untouched.
- **Two meanings of a percent on BAKING.** PIZZA's percents mean what
  SOURDOUGH's do.

## Approaches

- **Picked: PIZZA as SOURDOUGH's sibling.** The sums, the arrows' steps and
  the file in `console/kitchen` (`pizza.hpp`), tested without a screen; the
  screen on the rolling list SOURDOUGH uses; a flag of its own in the
  console. My call; Martin left the how.
- One "recipe" type for both: SOURDOUGH's bake (its steps, its folds, its
  file) would be rewritten for a second recipe that shares none of that.
- Typed amounts, as `/flour` and `/water`: three new commands for values
  the arrows already reach in a few presses.

## The sums

My calls, on Martin's SOURDOUGH rule and the recipes in the
sourdough-science repo (`docs/22-practical-ratios-and-formulas.md`).

- **Everything is a share of the flour weighed,** as on SOURDOUGH: the
  sourdough's own flour and water are not counted. Water 62 % is 62 g of
  water for every 100 g of flour, whatever the rising.
- The dough is balls × weight. With the shares as fractions,
  flour = dough / (1 + water + sourdough + dry yeast + salt), and each of
  the others is its share of that flour.
- **The shares:**

  | Rising | Sourdough | Dry yeast |
  |---|---|---|
  | SOURDOUGH | 20 % | none |
  | DRY YEAST | none | 0.3 % |
  | HYBRID | 30 % | 0.2 % |

  The salt is 3 % for all three.
  - SOURDOUGH's 20 % is the bread's.
  - HYBRID is the notes' moderate recipe for a home oven: 165 g of liquid
    levain and 1.1 g of instant dry yeast for 550 g of flour. The notes
    call that "15 %", counting only the levain's own flour; by weight, as
    this console counts sourdough, it is 30 %.
  - DRY YEAST's 0.3 % is the notes' highest dose (their hybrid with the
    least levain): a dough for a day or two in the fridge.
  - The salt is the notes' too: 16 g for 550 g, 18 g for 600 g.
- **Rounding:** the flour, water, sourdough and salt to the whole gram, the
  dry yeast to a tenth of a gram (it is a gram or two). Each is rounded
  from the unrounded flour, so the line can be a gram or two off the dough.
- **The check:** 4 balls of 268 g at 62 %, HYBRID, is the notes' recipe:
  549 g flour, 340 g water, 165 g sourdough, 1.1 g dry yeast, 16 g salt
  (the notes: 550, 340, 165, 1.1, 16).

## The screens

**WHAT ARE WE BAKING?** has two items: SOURDOUGH, "by baker's
percentages", and PIZZA, "by the dough ball". Up and down choose; Enter or
Space opens the one chosen. Esc on PIZZA comes back here with PIZZA chosen,
Esc on SOURDOUGH with SOURDOUGH chosen. From WHAT'S ON? it opens on the
recipe that was up last, however that one came up (the list, the screen the
console started on, a bake step's done screen) and however it was left.

**PIZZA:** headline "PIZZA"; under it the recipe, always in view:
`543 g flour · 337 g water · 163 g sourdough · 1.1 g dry yeast · 16 g salt`
(what the rising doesn't use is left out). Below, the rolling list
SOURDOUGH has:

| Line | Big | Under it | Left and right |
|---|---|---|---|
| BALLS | `4` | `balls` (`ball` for one) | one ball, 1 to 20 |
| WEIGHT | `265 g` | `each · 1060 g of dough` | 5 g, 100 to 500 g |
| WATER | `62 %` | `water · 337 g` | 1 %, 50 to 100 % |
| RISING | `SOURDOUGH`, `DRY YEAST` or `HYBRID` | what it adds: `163 g sourdough · 1.1 g dry yeast` | the next one, round and round |

```
 BAKING

                               PIZZA
   543 g flour · 337 g water · 163 g sourdough · 1.1 g dry yeast · 16 g salt

                               4  balls

                         2 6 5  g                (big, chosen)
                         each · 1060 g of dough

                               62 %  water · 337 g

 Up Down choose   Left Right change   Esc back
```

- **Up and down** choose a line. **Left and right** change it. A weight off
  the 5 g grid (a file edited by hand) goes to the next multiple of 5.
- **Enter, Space and a tap do nothing.**
- **Esc** goes up to WHAT ARE WE BAKING?.
- Opening PIZZA puts the cursor on BALLS.
- **Starting values:** 4 balls of 265 g (Martin's example), 62 % water (the
  notes' recipe), SOURDOUGH.

## Saved

- **`~/.config/gina/pizza`,** in the settings' `key = value` form: `balls`,
  `weight`, `water` and `rising` (`sourdough`, `dry yeast` or `hybrid`).
  Written whenever one changes. A value missing or out of range reads as
  its starting value.
- **`~/.config/gina/activity`** holds `pizza` while PIZZA is up, so the
  console starts there.

## Everything else stays as SOURDOUGH has it

The top bar says BAKING and shows the running timers. The screensaver, the
screen going off (back to COFFEE's first screen), a pour on the Gina
bringing up the brew screen, the season's snow on the list: as on
SOURDOUGH. At Christmas, left and right on PIZZA change the line and never
start the catching game. The help's line for left and right says
"BAKING's amounts", for both recipes; the README gains PIZZA.

## Left to the builder

- Names in the code.
- Exactly how the list looks, within the sketch.
