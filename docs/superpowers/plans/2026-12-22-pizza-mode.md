# Pizza Mode Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** PIZZA on BAKING: a dough ball calculator beside SOURDOUGH, the recipe on one line at the top, set with the arrows.

**Architecture:** The sums, the arrows' steps and the file are a new `kitchen/pizza` module, tested without a screen. The screen is one more body on the rolling list SOURDOUGH uses, and WHAT ARE WE BAKING? gets a second item with a cursor. The console gets a `pizza_` flag handled wherever `sourdough_` is.

**Tech Stack:** C++17 (GCC 8 on the Pi, AppleClang on the Mac), CMake, the repo's own `CHECK` tests (`console/core/tests/check.hpp`).

**Spec:** `docs/superpowers/specs/2026-12-22-pizza-mode-design.md`

## Global Constraints

- The repo is public: no host names, addresses, ids or towns in code, tests, docs or commit messages.
- C++17 only, nothing GCC 8 lacks. `-Wall -Wextra` clean.
- Shares, in hundredths of a percent of the flour weighed: sourdough 2000 (SOURDOUGH), 3000 (HYBRID); dry yeast 30 (DRY YEAST), 20 (HYBRID); salt 300.
- Ranges: balls 1 to 20 by 1; weight 100 to 500 g by 5 g; water 50 to 100 % by 1.
- Starting values: 4 balls, 265 g, 62 %, SOURDOUGH.
- Enter, Space and a tap change nothing on PIZZA.
- SOURDOUGH's behaviour, file and tests stay as they are.
- Commit flow: `git add`, `git clang-format --staged -q`, `git add -u`, commit. Never `--no-verify`.
- Test command for the whole tree: `cmake --build build -j8 && ctest --test-dir build -j8` (37 suites before this plan, 38 after Task 1).

## Review Focus

1. A pizza file with values out of range or not numbers (`balls = 0`, `weight = 7`, `rising = poolish`): each reads as its starting value, the rest are kept. Test in Task 1.
2. The smallest and the largest dough (1 × 100 g; 20 × 500 g at 100 %, HYBRID): the dry yeast still shows a tenth of a gram, and the recipe line fits 80 columns. Test in Task 1.
3. Left and right on PIZZA at Christmas after a finished brew: the line changes, the catching game doesn't start. Scripted run in Task 3.
4. Enter, Space and a tap on PIZZA: nothing changes, and coffee's gate is not reached (no tare, no size chosen, no brew). Scripted run in Task 3.
5. A bake step's done screen put away while PIZZA is up: SOURDOUGH opens and PIZZA is gone (one screen, not two flags). Scripted run in Task 3.

---

### Task 1: `kitchen/pizza`: the sums, the arrows and the file

**Files:**
- Create: `console/kitchen/include/kitchen/pizza.hpp`, `console/kitchen/src/pizza.cpp`
- Test: `console/kitchen/tests/test_pizza.cpp`
- Modify: `console/CMakeLists.txt` (add `kitchen/src/pizza.cpp` to `kitchen_core`, `pizza` to the kitchen suites)

**Interfaces:**
- Consumes: `kitchen::parseAmount` (`kitchen/sourdough.hpp`).
- Produces, in `namespace kitchen`:

```cpp
enum class Rising { Sourdough, DryYeast, Hybrid };
constexpr int PIZZA_BALLS_MIN = 1, PIZZA_BALLS_MAX = 20;
constexpr int PIZZA_BALL_MIN_G = 100, PIZZA_BALL_MAX_G = 500, PIZZA_BALL_STEP_G = 5;
constexpr int PIZZA_WATER_MIN_PCT = 50, PIZZA_WATER_MAX_PCT = 100;
constexpr int PIZZA_LINES = 4; // BALLS, WEIGHT, WATER, RISING, in the screen's order
struct Pizza { int balls = 4; int ballG = 265; int waterPct = 62; Rising rising = Rising::Sourdough; };
struct PizzaAmounts { int flourG = 0; int waterG = 0; int sourdoughG = 0; int yeastDg = 0; int saltG = 0; };
int doughG(const Pizza &_p);                     // balls x weight
PizzaAmounts pizzaAmounts(const Pizza &_p);      // yeastDg: tenths of a gram
std::string pizzaLine(const Pizza &_p);          // the recipe; what the rising doesn't use is left out
std::string risingName(Rising _r);               // "SOURDOUGH", "DRY YEAST", "HYBRID"
std::string risingAdds(const Pizza &_p);         // "163 g sourdough · 1.1 g dry yeast"
void adjustPizza(Pizza &_p, int _line, int _dir); // one arrow press on line 0..3
std::string formatPizza(const Pizza &_p);
Pizza parsePizza(const std::string &_text);
```

- [ ] **Step 1: Write the failing tests** in `test_pizza.cpp` (the `·` is `" \xC2\xB7 "`):

```cpp
// testTheRecipeIsSharesOfTheFlour
kitchen::Pizza p; // 4 x 265 g, 62 %, SOURDOUGH
CHECK(kitchen::doughG(p) == 1060);
CHECK(kitchen::pizzaLine(p) == "573 g flour · 355 g water · 115 g sourdough · 17 g salt");
p.rising = kitchen::Rising::DryYeast;
CHECK(kitchen::pizzaLine(p) == "641 g flour · 398 g water · 1.9 g dry yeast · 19 g salt");
p.rising = kitchen::Rising::Hybrid;
CHECK(kitchen::pizzaLine(p) == "543 g flour · 337 g water · 163 g sourdough · 1.1 g dry yeast · 16 g salt");
// testTheHybridIsTheNotesRecipe: 4 x 268 g, 62 %, HYBRID
// flourG 549, waterG 340, sourdoughG 165, yeastDg 11, saltG 16
// testTheSmallestAndTheLargestDough
// {1, 100, 62, DryYeast}: "60 g flour · 38 g water · 0.2 g dry yeast · 2 g salt"
// {20, 500, 100, Hybrid}: "4288 g flour · 4288 g water · 1286 g sourdough · 8.6 g dry yeast · 129 g salt",
//   and its width in characters (dots counted once) is under 80
// testWhatTheRisingAdds: "115 g sourdough", "1.9 g dry yeast", "163 g sourdough · 1.1 g dry yeast"; the three names
// testTheArrowsStepAndStop: balls 4->5, 20 stays, 1 stays; weight 265->270, 265->260, 268->270, 268->265,
//   100 and 500 stay; water 62->63, 50 and 100 stay; rising goes round both ways; line 4 and dir 0 change nothing
// testThePizzaFileRoundTrips: formatPizza(Pizza{}) == "balls = 4\nweight = 265\nwater = 62\nrising = sourdough\n";
//   {12, 180, 70, Hybrid} and DryYeast ("rising = dry yeast") come back the same
// testABrokenFileReadsAsTheStartingValues: "balls = 0\nweight = 7\nwater = x\nrising = poolish\n" and "" give Pizza{};
//   "balls = 6\nweight = 9999\n" keeps balls 6 and reads weight as 265
```

- [ ] **Step 2: Run it:** `cmake --build build -j8 2>&1 | tail -5`. Expected: FAIL to build, `kitchen/pizza.hpp` not found.
- [ ] **Step 3: Implement.** Every amount is `lround(dough * share / total)` with `total = 10000 + waterPct * 100 + sourdough + yeast + salt` in hundredths of a percent, so each is one division of whole numbers; the yeast is `lround(dough * 10.0 * yeast / total)`. The file's words for the rising: `sourdough`, `dry yeast`, `hybrid`.
- [ ] **Step 4: Run:** `cmake --build build -j8 && ./build/console/kitchen-test-pizza`. Expected: 0 failures.
- [ ] **Step 5: Commit** `Kitchen: a pizza dough, worked out from its balls`.

### Task 2: the screens: WHAT ARE WE BAKING? with two items, and PIZZA

**Files:**
- Modify: `console/app/screen.hpp` (the View), `console/app/screen.cpp` (`bakingBody`, a new `pizzaBody`, `onAList`, `standAt`, the footer, `bodyFor`, the help's Left Right line)
- Test: `console/app/tests/test_screen.cpp`

**Interfaces:**
- Consumes: Task 1's `Pizza`, `pizzaAmounts`, `pizzaLine`, `risingName`, `risingAdds`, `doughG`.
- Produces, in `View`: `int bakingIndex = 0; double bakingScroll = -1.0; bool pizza = false; int pizzaIndex = 0; double pizzaScroll = -1.0; kitchen::Pizza pizzaDough;`

- [ ] **Step 1: Write the failing tests:**
  - `testTheBakingListHasPizza`: `bakingList`, `bakingIndex = 1`: the rows contain `by the dough ball` and `by baker's percentages`; the footer has `open`.
  - `testPizzaShowsTheRecipeAndItsLines`: `pizza`, `pizzaDough = {4, 265, 62, Hybrid}`, `pizzaIndex = 1`: the rows contain `PIZZA`, the HYBRID line of Task 1, `each · 1060 g of dough`, `water · 337 g`, `balls`, `163 g sourdough · 1.1 g dry yeast`; the top bar has `BAKING`; the footer has `Left Right` and `change`, and neither `type` nor `start` nor `Space`.
  - `testOneBallIsABall`: `balls = 1`: a row's text is `ball`, none has `balls`.
  - `testHelpNamesPizza`: the help has `PIZZA` and still `/quit`.
  - `checkSize` on the PIZZA view at 100x30 and 80x24.
- [ ] **Step 2: Run:** `cmake --build build -j8 2>&1 | tail -5`. Expected: FAIL to build (`View` has no `pizza`).
- [ ] **Step 3: Implement.** `pizzaBody` is `rollingList` with headline `PIZZA`, gap 2, bright labels, the subline `pizzaLine`. `bakingBody` takes the View's index and scroll.
- [ ] **Step 4: Run:** `cmake --build build -j8 && ./build/console/gina-test-screen | tail -3`. Expected: 0 failures.
- [ ] **Step 5: Commit** `Screen: PIZZA, the recipe and the lines that set it`.

### Task 3: the console: PIZZA opens, changes, saves and comes back

**Files:**
- Modify: `console/app/main.cpp`, `README.md`

**Interfaces:**
- Consumes: Tasks 1 and 2.
- Produces: `openPizza()`, `pizzaArrow(textkit::ArrowKey, double)`, `savePizza()`, `openBaking(int _index)`; the file `<settings dir>/pizza`; the activity word `pizza`.

`main.cpp` has no unit tests: each step is checked with a scripted run (`gina-console --demo --speed 40 --settings <fresh dir>/settings --trace <file> --chime-command /usr/bin/true --music-command /usr/bin/true --weather-command /usr/bin/true --ntfy-server http://127.0.0.1:9 --press S=KEY ... --exit-after S`), run on the build before the change (RED) and after (GREEN).

- [ ] **Step 1: The runs, written first** (a script per run, in the scratchpad):
  - **opens and changes:** `activity` holds `baking`; `down`, `enter`, then `right` x3 (balls 7), `down`, `left` (260 g), `down`, `right` (63 %), `down`, `right` x2 (HYBRID). Expected: the file `pizza` is `balls = 7`, `weight = 260`, `water = 63`, `rising = hybrid`; `activity` is `pizza`; the last frame has `PIZZA` and the recipe for those.
  - **comes back:** a second run on the same directory with no presses opens on PIZZA with that recipe.
  - **Enter, Space and a tap:** on PIZZA, `enter`, `space` and a mouse press: the file and the frame are as before, and the trace has no tare and no phase change from them.
  - **Christmas after a brew (Review Focus 3):** `--date 2026-12-22`, a finished demo brew, then up to WHAT'S ON?, BAKING, PIZZA, `right` x3: balls 7.
  - **a bake step ends over PIZZA (Review Focus 5):** `timers` holds a `COIL FOLD 1` ending during the run; a key after it ends opens SOURDOUGH; Esc then goes to WHAT ARE WE BAKING? on SOURDOUGH.
  - **Esc:** from PIZZA to WHAT ARE WE BAKING? with PIZZA chosen (Enter opens PIZZA again), then to WHAT'S ON? on BAKING.
- [ ] **Step 2: Run them on the build before the change.** Expected: `down`, `enter` on the list opens SOURDOUGH; no `pizza` file.
- [ ] **Step 3: Implement.** `pizza_` is cleared wherever `sourdough_` is, and listed wherever `sourdough_` is listed (`mayPlay`, the screensaver's start, the snow's rest, `timerMode`). `timerGate` returns true on PIZZA without doing anything. The README's Baking paragraph and key table gain PIZZA.
- [ ] **Step 4: Run them again, and the whole suite.** Expected: as written in Step 1; 38/38.
- [ ] **Step 5: Commit** `PIZZA: the dough ball calculator, on WHAT ARE WE BAKING?`.

---

## As built

What changed while building, and after the review of the whole branch:

- **The help** says "NEW TIMER's time, BAKING's amounts", not PIZZA by
  name: with SOURDOUGH and PIZZA both named, the line was 109 columns on a
  100-column screen. The test is `testHelpCoversBakingsAmounts`, not
  `testHelpNamesPizza`.
- **The scripted runs** use the demo's clock at a quarter speed (and at its
  own speed for the one with coffee on the scale), not `--speed 40`: the
  demo's coffee locks its dose at about 8 s and its pour takes the screen
  at 12.7 s, so at 40 times the speed PIZZA is gone before the keys land.
  Only the run that needs a finished brew uses `--speed 40`.
- **WHAT ARE WE BAKING?** opens, from WHAT'S ON?, on the recipe that was up
  last (the spec said only where Esc lands; it now says this too).
- **`/flour` and `/water` typed on PIZZA** are refused with "the arrows set
  PIZZA; /water is SOURDOUGH's". Found by the review: they changed
  SOURDOUGH's recipe from a screen that shows a water of its own. The spec
  now says so under Non-goals.

