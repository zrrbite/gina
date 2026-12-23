# The shine, the recipe's column, and PIZZA's shares

> 2026-12-23: the column down the left side is gone, and so are the bigger
> digits. Martin, with it on the Pi: "I don't like the recipe on the left-hand
> side. Bring back the old one, the top, with a bit larger font", and then, of
> the three-row digits across the top: "The font is too large. Bring back the
> original font size, like it was." The amounts are the line of plain text
> under the headline again (`README.md`, Baking). The rest of this stands.

Design, 2026-12-22, from a conversation with Martin after PIZZA went on the
kitchen's Pi. Where something is my call rather than Martin's, it says so.
Martin handed over the choosing ("Do all the stuff from the todo list that
you think are useful"), so the calls are stated here and built.

## What Martin asked for

- "the text of the menu items could shine like in belatro", and, asked
  whether I knew what was meant: "The belatro rolling shine effect".
- "We might move the resulting recipes (sour dough, pizza) to the left side
  of the screen in a vertical manner instead to make it easier to read. A
  bit larger font too".
- "Do all the stuff from the todo list that you think are useful": the
  calls and leftovers PIZZA's report listed.

## The shine

**What was wrong.** The lists already had the brew screen's sheen on the
chosen entry: a white stripe every three seconds. On the Pi it never
showed. The console draws in 256 colours, tmux turns them into the Linux
console's 16, and there the letters (252) and the stripe (231) are the same
bright white. Measured, not guessed: every colour number was printed
through the Pi's own tmux 2.8 with `TERM=linux` (a separate tmux server,
nothing on the kitchen's screen) and what it sent was read back.

> 2026-12-23: the colours are gone. Martin, with them on the Pi: "the moving
> sheen seems to be blueish? Maybe it would be better if it was a shade
> color, like grey". The stripe is now light grey, dark grey, light grey
> (248, 242, 242, 248: the Pi's two greys, measured the same way). Its
> lean, width and pace are as below.

**What it was for a day (my call on the look).** On a list the stripe is four
colours side by side, as light is on foil: yellow, pink, cyan and blue.
The numbers are pale tints where there are 256 colours (229, 219, 159, 153)
and come out as the Pi's four bright ones. It leans at 45 degrees, is wider
on bigger letters, and keeps the pace it had (1.2 s to cross, every 3 s).

- The letters stay white. Colouring the letters and keeping a white stripe
  was the other way to make it show; it would have changed every list for
  good, and colour means something elsewhere (the weight's band).
- A dim entry (a recent timer) is grey, so the white stripe shows on it and
  stays. The brew's digits are untouched.

## The recipe's column

Each ingredient gets a place of its own down the left side: its grams in
textkit's digits, three rows tall, and `g flour` under them. The list moves
into the rest of the screen with its headline over it.

- **It never costs the list its size (my call).** The column is 18 columns
  wide. SOURDOUGH's widest step, FIRST STRETCH, is 75, and the list keeps 4
  for its margins: both fit from 97 columns, so the kitchen's 100 has 3 to
  spare. Where the list would have to go a size down, or where
  the ingredients don't all fit (five of them need 20 rows under the
  headline), the recipe stays on its one line under the headline, as before.
- Bigger than three rows was not possible beside SOURDOUGH's steps. The big
  font's smallest size is six columns a digit.
- The amounts come from one list per recipe (`kitchen::Part`), which the
  line is written from too, so the column and the line cannot disagree.
- **At Christmas the snow settles on the list, never on the amounts (my
  call).** The rule that finds a top to lie on looked at whole rows of the
  screen, so with the column up it put the snow on the amounts and left
  the list bare; the review found it. It now looks at the list's part
  only: the amounts are there to be read. The rest of the scene is as it
  was and draws only where the screen is blank, so the star over the
  stable stands right beside the first amounts.

## PIZZA: the shares are lines of their own

The shares were fixed numbers, some of them mine. Now each is a line under
RISING, changed with ← → like the others:

| Line | Shows | Range | Step | Starts at |
|---|---|---|---|---|
| SOURDOUGH | `20 %` | 5 to 50 % | 1 % | 20 % (30 % in the HYBRID) |
| DRY YEAST | `0.30 %` | 0.05 to 1.00 % | 0.01 % below 0.10 %, 0.05 % from there | 0.30 % (0.20 % in the HYBRID) |
| SALT | `3.0 %` | 1.5 to 4.0 % | 0.1 % | 3.0 % |

- Only what the rising uses is on the list: six lines with SOURDOUGH or DRY
  YEAST, seven with the HYBRID.
- **Each rising remembers its own shares**: the HYBRID's sourdough is not
  SOURDOUGH's. The salt is one number.
- The small yeast steps are for the long rise: sourdough-science's 48-hour
  recipe uses 0.06 %.
- Dry yeast under a gram is shown to the hundredth (`0.39 g`), a gram and
  over to the tenth, so the smallest dough never reads `0.0 g`.
- **No line can make part of a recipe come to nothing (my call).** That is
  why the salt stops at 1.5 %: at 1 %, one 100 g ball at its wettest would
  read `0 g salt`. The least there can be is 2 g of sourdough, 0.02 g of
  dry yeast and 1 g of salt.
- The recipe's line is never wider than 78 columns, whatever is set: the
  widest is 20 balls of 500 g at 50 %, the hybrid.
- The file gains `salt`, `sourdough`, `dry yeast`, `hybrid sourdough` and
  `hybrid dry yeast`, in percent (`3.0`, `20`, `0.30`). A file from before
  reads as it did, with the shares where they start. The program from
  before reads the new file and ignores the lines it doesn't know; it
  leaves them out when it next writes the file, so going back loses the
  shares set and nothing else.

## PIZZA: three smaller calls of mine

- **WATER says what the dough comes to.** The water is a share of the flour
  weighed, as on SOURDOUGH. With sourdough in it the dough is wetter than
  that, and the line now says so: `water · 355 g · 65 % counting the
  sourdough`. It counts the sourdough as half flour, half water.
- **The numbers are always big.** The list took its size from the widest
  entry, so everything was a size smaller with SOURDOUGH or DRY YEAST than
  with HYBRID. Now the numbers set the size, and the rising's name is drawn
  a size down when that is what fits. The column still costs nothing: where
  the name would have to go a size down to make room for it (HYBRID, on 82
  to 93 columns), the recipe stays on its line.
- **A recipe holds its screen for 20 minutes after the last key**, on PIZZA
  and on SOURDOUGH (a tap counts as a key, and so does weight moving on
  the scale while it is still connected). The kitchen's screensaver comes after two quiet
  minutes and the screen goes off after five, which is before the flour is
  weighed. It is held the way a running timer holds it: no screensaver, not
  off, the scale let go at the screensaver's time. After 20 minutes the
  usual rule is back, so on the kitchen's settings the screen then goes
  off and the console is on coffee when it is woken, as it always was
  after five. The 20 minutes are a constant (`RECIPE_HOLD_S`), not a
  setting: one more line on the settings page for a number nobody may
  ever change. The list of recipes holds nothing.

## Two fixes on the way

- A tap with the help, the settings, the profiles or "which scale?" open
  did coffee's next step underneath (it could lock a dose unseen). It is
  now Space there.
- A read before the start of a string in the Christmas scene (undefined
  behaviour, nothing wrong on the screen). Fixed, and a `sanitize` build
  preset runs the suite under the sanitizers.

## Smaller things done with them

- PIZZA's tests are tighter where its review found them loose: the file's
  limits are tried at both ends and a step past them, and the widest
  recipe the 80-column screen has to show is the one tested (20 balls of
  500 g at 50 %, 78 columns; the tests had taken the wettest for it).
- The two recipes have names in the code (`BAKING_SOURDOUGH`,
  `BAKING_PIZZA`) where they were 0 and 1.
- A recipe's ingredients are one list (`kitchen::Part`) that both the line
  and the column are written from; `trimmed` and the dot between the parts
  are no longer copied between the two recipes.

## Left as it was

- `/flour` and `/water` are still refused on PIZZA.
- Changing a value still needs the keyboard.
- Below 78 columns the one-line recipe is still cut at the edge.
- The scripted runs of the console are still not part of the test suite.
- The help still says "BAKING's amounts" for the arrows, not PIZZA by name.
- One screen value in place of the main program's ten true/false flags,
  before a third recipe.
