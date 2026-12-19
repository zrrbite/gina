# Baking Mode Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** A BAKING mode in gina-console: WHAT'S ON? gets BAKING, which opens SOURDOUGH, where the flour (g) and water (%) give the water, sourdough and salt, and four steps start ordinary timers.

**Architecture:** The sums, the steps and the bake's state (folds, where the cursor returns, the 12-hour expiry, its file) are a pure module in `console/kitchen`, next to the timers, given the time on every call. The screens are two more rolling lists in `console/app/screen.cpp`. `console/app/main.cpp` wires them to `kitchen::Timers`, the same set TIMER uses.

**Tech Stack:** C++17, CMake, the repo's own `check.hpp` test macros, `--demo --press` runs for end-to-end checks.

**Spec:** `docs/superpowers/specs/2026-12-19-baking-mode-design.md`

## Global Constraints

- Everything is a share of the flour typed: sourdough 20 %, salt 2 %; the sourdough's own flour and water are not counted.
- Whole grams, rounded to nearest (`std::lround`).
- Flour 100–5000 g, arrows by 50 g; water 50–120 %, arrows by 1 %; starting values 500 g and 75 %.
- Steps: PREFERMENT 20 min, FIRST STRETCH 30 min, COIL FOLD 60 min (numbered `COIL FOLD <n>`), COLD RETARD (no timer).
- One step at a time: the bake has at most one running timer; starting any step replaces it.
- The bake's steps never go into TIMER's recents.
- A forgotten bake ends 12 h after its last step started, ended or was removed, with none of its timers running.
- Copy, verbatim: `WHAT ARE WE BAKING?`, `SOURDOUGH`, `by baker's percentages`, `recipes and their steps`, `the folds are done`, `into the fridge: the bake is done`, `three timers are running: stop one first`.
- The middle dot is `\xC2\xB7` (` · `), as elsewhere in the code.
- Comments in the repo's voice: plain sentences, why over what; names `_param`, `member_`.
- Build and test: `cmake -S . -B build && cmake --build build -j8 && ctest --test-dir build -j8` from `~/Development/gina-baking`. Commits go through the clang-format hook: on a refusal run `git clang-format --staged; git add -u` and commit again.

## Review Focus

1. **A step's done screen put away by an arrow or a tap**, not only a key: all three put-away paths open SOURDOUGH. Check B20 (an arrow); the tap path shares the helper.
2. **A restart mid-bake** (a deploy): the fold count, the cursor and the running fold come back, and the next fold is numbered on from them. Check B14.
3. **Three ordinary timers running** and Enter on a step: nothing starts and no fold is counted. Check B11; with one of the three the bake's, the start replaces it. Check B12.
4. **One Enter pressed twice** on COIL FOLD counts one fold, not two. Check B10.
5. **A step that ended while the console was off** still moves the cursor on and opens SOURDOUGH when put away, and a recent end doesn't count as forgotten. Check B13.

---

### Task 1: The sums, the steps and the bake, in `kitchen`

**Files:**
- Create: `console/kitchen/include/kitchen/sourdough.hpp`, `console/kitchen/src/sourdough.cpp`
- Create: `console/kitchen/tests/test_sourdough.cpp`
- Modify: `console/CMakeLists.txt:44-50` (add `kitchen/src/sourdough.cpp` to `kitchen_core`, `sourdough` to the `foreach(suite ...)` list)

**Interfaces:**
- Consumes: `kitchen::Timer` from `kitchen/timers.hpp`.
- Produces (namespace `kitchen`):
  ```cpp
  constexpr int SOURDOUGH_PCT = 20, SALT_PCT = 2;
  constexpr int FLOUR_MIN_G = 100, FLOUR_MAX_G = 5000, FLOUR_STEP_G = 50;
  constexpr int WATER_MIN_PCT = 50, WATER_MAX_PCT = 120;
  constexpr double BAKE_FORGOTTEN_S = 12 * 3600.0;

  struct Amounts { int waterG = 0; int sourdoughG = 0; int saltG = 0; };
  Amounts amounts(int _flourG, int _waterPct);
  std::string amountsLine(int _flourG, int _waterPct); // "500 g flour · 375 g water · 100 g sourdough · 10 g salt"
  int adjustFlour(int _g, int _dir);   // to the next multiple of 50 that way, clamped
  int adjustWater(int _pct, int _dir); // ±1, clamped
  std::optional<int> parseAmount(const std::string &_text, const std::string &_unit, int _min, int _max);

  enum class BakeStep { Preferment, FirstStretch, CoilFold, ColdRetard };
  constexpr int BAKE_STEPS = 4;
  std::string stepName(BakeStep _s);  // "PREFERMENT", "FIRST STRETCH", "COIL FOLD", "COLD RETARD"
  int stepMinutes(BakeStep _s);       // 20, 30, 60, 0
  BakeStep stepAfter(BakeStep _s);    // Preferment→FirstStretch→CoilFold→CoilFold; ColdRetard→ColdRetard
  std::optional<BakeStep> bakeStepOf(const std::string &_title);
  std::optional<std::size_t> bakeTimer(const std::vector<Timer> &_timers);

  struct Bake {
      int flourG = 500;
      int waterPct = 75;
      int folds = 0;                // coil folds counted in the bake under way
      std::optional<BakeStep> next; // the cursor's step; none: no bake under way
      double lastAt = 0.0;          // Unix s: the last step started, ended or removed
  };
  std::string startStep(Bake &_b, BakeStep _step, double _now); // the timer's title
  void stepEnded(Bake &_b, BakeStep _step, double _at);
  void stepRemoved(Bake &_b, BakeStep _step, double _now);
  void endBake(Bake &_b);
  bool expireBake(Bake &_b, bool _running, double _now);
  std::string formatBake(const Bake &_b);
  Bake parseBake(const std::string &_text);
  ```

- [ ] **Step 1: Write the failing tests** in `test_sourdough.cpp`, in the style of `test_timers.cpp` (`#include "check.hpp"`, `static void test...()`, a `main` calling each and returning the check result as the other suites do):

```cpp
static void testTheAmountsAreSharesOfTheFlour()
{
    const kitchen::Amounts a = kitchen::amounts(500, 75);
    CHECK(a.waterG == 375 && a.sourdoughG == 100 && a.saltG == 10);
    CHECK(kitchen::amountsLine(500, 75) ==
          "500 g flour \xC2\xB7 375 g water \xC2\xB7 100 g sourdough \xC2\xB7 10 g salt");
}

static void testTheAmountsRoundToWholeGrams()
{
    const kitchen::Amounts a = kitchen::amounts(333, 75);
    CHECK(a.waterG == 250 && a.sourdoughG == 67 && a.saltG == 7);
    const kitchen::Amounts b = kitchen::amounts(550, 75); // 412.5
    CHECK(b.waterG == 413 && b.sourdoughG == 110 && b.saltG == 11);
}

static void testTheArrowsStepAndStop()
{
    CHECK(kitchen::adjustFlour(500, +1) == 550);
    CHECK(kitchen::adjustFlour(333, +1) == 350);
    CHECK(kitchen::adjustFlour(333, -1) == 300);
    CHECK(kitchen::adjustFlour(100, -1) == 100);
    CHECK(kitchen::adjustFlour(5000, +1) == 5000);
    CHECK(kitchen::adjustWater(75, -1) == 74);
    CHECK(kitchen::adjustWater(120, +1) == 120);
    CHECK(kitchen::adjustWater(50, -1) == 50);
}

static void testATypedAmountIsAWholeNumberInRange()
{
    CHECK(kitchen::parseAmount("650", "g", 100, 5000) == 650);
    CHECK(kitchen::parseAmount("650g", "g", 100, 5000) == 650);
    CHECK(kitchen::parseAmount("78%", "%", 50, 120) == 78);
    CHECK(!kitchen::parseAmount("99", "g", 100, 5000));
    CHECK(!kitchen::parseAmount("6.5", "g", 100, 5000));
    CHECK(!kitchen::parseAmount("abc", "g", 100, 5000));
    CHECK(!kitchen::parseAmount("", "g", 100, 5000));
    CHECK(!kitchen::parseAmount("g", "g", 100, 5000));
    CHECK(!kitchen::parseAmount("99999999999", "g", 100, 5000)); // no overflow
}

static void testTheStepsAndTheirTimes()
{
    using kitchen::BakeStep;
    CHECK(kitchen::stepName(BakeStep::Preferment) == "PREFERMENT" &&
          kitchen::stepMinutes(BakeStep::Preferment) == 20);
    CHECK(kitchen::stepName(BakeStep::FirstStretch) == "FIRST STRETCH" &&
          kitchen::stepMinutes(BakeStep::FirstStretch) == 30);
    CHECK(kitchen::stepName(BakeStep::CoilFold) == "COIL FOLD" &&
          kitchen::stepMinutes(BakeStep::CoilFold) == 60);
    CHECK(kitchen::stepName(BakeStep::ColdRetard) == "COLD RETARD" &&
          kitchen::stepMinutes(BakeStep::ColdRetard) == 0);
    CHECK(kitchen::stepAfter(BakeStep::Preferment) == BakeStep::FirstStretch);
    CHECK(kitchen::stepAfter(BakeStep::FirstStretch) == BakeStep::CoilFold);
    CHECK(kitchen::stepAfter(BakeStep::CoilFold) == BakeStep::CoilFold);
}

static void testATimersTitleSaysItsStep()
{
    using kitchen::BakeStep;
    CHECK(kitchen::bakeStepOf("PREFERMENT") == BakeStep::Preferment);
    CHECK(kitchen::bakeStepOf("FIRST STRETCH") == BakeStep::FirstStretch);
    CHECK(kitchen::bakeStepOf("COIL FOLD 3") == BakeStep::CoilFold);
    CHECK(!kitchen::bakeStepOf("COIL FOLD"));
    CHECK(!kitchen::bakeStepOf("COIL FOLD X"));
    CHECK(!kitchen::bakeStepOf("COLD RETARD")); // it never has a timer
    CHECK(!kitchen::bakeStepOf("OVEN"));
    CHECK(kitchen::bakeTimer({{"OVEN", 600, 10.0}, {"COIL FOLD 2", 3600, 20.0}}) == 1u);
    CHECK(!kitchen::bakeTimer({{"OVEN", 600, 10.0}}));
}

static void testTheFoldsAreNumbered()
{
    using kitchen::BakeStep;
    kitchen::Bake b;
    CHECK(kitchen::startStep(b, BakeStep::CoilFold, 100.0) == "COIL FOLD 1");
    CHECK(kitchen::startStep(b, BakeStep::CoilFold, 200.0) == "COIL FOLD 2"); // early
    CHECK(b.folds == 2);
    kitchen::stepRemoved(b, BakeStep::CoilFold, 300.0);
    CHECK(b.folds == 1 && b.lastAt == 300.0);
    CHECK(kitchen::startStep(b, BakeStep::CoilFold, 400.0) == "COIL FOLD 2");
    CHECK(kitchen::startStep(b, BakeStep::Preferment, 500.0) == "PREFERMENT");
    CHECK(b.folds == 2 && b.next == BakeStep::Preferment && b.lastAt == 500.0);
}

static void testAnEndedStepPointsAtTheNext()
{
    using kitchen::BakeStep;
    kitchen::Bake b;
    CHECK(!b.next);
    kitchen::startStep(b, BakeStep::Preferment, 0.0);
    CHECK(b.next == BakeStep::Preferment);
    kitchen::stepEnded(b, BakeStep::Preferment, 1200.0);
    CHECK(b.next == BakeStep::FirstStretch && b.lastAt == 1200.0);
    kitchen::stepEnded(b, BakeStep::CoilFold, 9000.0);
    CHECK(b.next == BakeStep::CoilFold);
}

static void testColdRetardEndsTheBakeButKeepsTheRecipe()
{
    kitchen::Bake b;
    b.flourG = 650;
    b.waterPct = 78;
    kitchen::startStep(b, kitchen::BakeStep::CoilFold, 10.0);
    kitchen::endBake(b);
    CHECK(b.folds == 0 && !b.next && b.lastAt == 0.0);
    CHECK(b.flourG == 650 && b.waterPct == 78);
}

static void testAForgottenBakeEndsAfterTwelveHours()
{
    kitchen::Bake b;
    kitchen::startStep(b, kitchen::BakeStep::CoilFold, 0.0);
    kitchen::stepEnded(b, kitchen::BakeStep::CoilFold, 3600.0);
    CHECK(!kitchen::expireBake(b, false, 3600.0 + 12 * 3600.0 - 1.0));
    CHECK(!kitchen::expireBake(b, true, 3600.0 + 13 * 3600.0)); // one of its timers runs
    CHECK(kitchen::expireBake(b, false, 3600.0 + 12 * 3600.0));
    CHECK(b.folds == 0 && !b.next);
    CHECK(!kitchen::expireBake(b, false, 1e9)); // none under way
}

static void testTheBakeFileRoundTrips()
{
    CHECK(kitchen::formatBake(kitchen::Bake{}) ==
          "flour = 500\nwater = 75\nfolds = 0\nnext = none\nlast = 0\n");
    kitchen::Bake b;
    b.flourG = 650;
    b.waterPct = 78;
    b.folds = 3;
    b.next = kitchen::BakeStep::FirstStretch;
    b.lastAt = 1797708736.0;
    const kitchen::Bake c = kitchen::parseBake(kitchen::formatBake(b));
    CHECK(c.flourG == 650 && c.waterPct == 78 && c.folds == 3 &&
          c.next == kitchen::BakeStep::FirstStretch && c.lastAt == 1797708736.0);
    const kitchen::Bake d = kitchen::parseBake("flour = 99999\nwater = x\nfolds = -2\nnext = bulk\n");
    CHECK(d.flourG == 500 && d.waterPct == 75 && d.folds == 0 && !d.next);
    CHECK(kitchen::parseBake("").flourG == 500);
}
```

- [ ] **Step 2: Run them to see them fail**

Run: `cmake -S . -B build && cmake --build build -j8 --target kitchen-test-sourdough`
Expected: the build fails: `kitchen/sourdough.hpp` not found.

- [ ] **Step 3: Implement `sourdough.hpp` and `sourdough.cpp`** with the Interfaces above. A header comment in the voice of `timers.hpp` (a bake's recipe and steps; nothing reads a clock). The file's `next` values are `preferment`, `first stretch`, `coil fold`, `none`; `last` is whole seconds. `parseBake` reads `key = value` lines, ignores unknown keys, and keeps a default for any value that is missing or out of range (folds ≥ 0). `startStep` sets `next = _step` and `lastAt = _now`, and counts a fold only for `CoilFold`; it is never given `ColdRetard`. `stepRemoved` counts one fold fewer for `CoilFold` (not below 0) and sets `lastAt`. `expireBake` is true when `next` is set, `!_running` and `_now - lastAt >= BAKE_FORGOTTEN_S`, and then calls `endBake`. `parseAmount` takes digits, then optionally `_unit`, nothing else, at most 6 digits.

- [ ] **Step 4: Run the suite**

Run: `cmake --build build -j8 && ctest --test-dir build -j8`
Expected: every suite passes, `kitchen_sourdough` among them (34 suites).

- [ ] **Step 5: Commit**

```bash
git add console/CMakeLists.txt console/kitchen
git commit -m "Baking: a sourdough recipe's sums and steps, in the kitchen library"
```

---

### Task 2: The screens: BAKING on WHAT'S ON?, its list, SOURDOUGH

**Files:**
- Modify: `console/app/screen.hpp` (View, near the timer fields at :182-200)
- Modify: `console/app/screen.cpp`: `rollingList` (:893), `activityBody` (:1095), a new `bakingBody` and `sourdoughBody` after `timerBody`, the help keys (:1230-1243), `onAList` and `standAt` (:3547-3570), the footer (:4386), the title bar (:4155-4175), the body dispatch (:4497)
- Test: `console/app/tests/test_screen.cpp`

**Interfaces:**
- Consumes: Task 1's `kitchen::Bake`, `amounts`, `amountsLine`, `stepName`, `stepMinutes`, `bakeTimer`, `bakeStepOf`, `BakeStep`, `BAKE_STEPS`; `kitchen::formatLeft`, `formatLength`.
- Produces, in `View`:
  ```cpp
  // Baking (docs: the baking mode): no scale, BAKING in the top bar.
  bool bakingList = false;  // WHAT ARE WE BAKING?: SOURDOUGH
  bool sourdough = false;   // the recipe and its steps
  int doughIndex = 0;       // 0 FLOUR, 1 WATER, then 2 + kitchen::BakeStep
  double doughScroll = -1.0;
  kitchen::Bake bake;
  std::string kitchenTitle = "TIMER"; // the top bar's word when timerMode: TIMER or BAKING
  ```
  `timerMode` keeps its meaning (no scale in the top bar) and is set for the baking screens too. The index convention `doughIndex = 2 + static_cast<int>(step)` is shared with Task 3.

- [ ] **Step 1: Write the failing tests.** A fixture beside `timerList()`:

```cpp
// SOURDOUGH: the recipe, its amounts and its steps.
static View sourdough()
{
    View v = quiet();
    v.timerMode = true;
    v.kitchenTitle = "BAKING";
    v.sourdough = true;
    return v;
}
```

Tests (add each to `main`):

```cpp
static void testWhatsOnHasBaking()
{
    View v = activities();
    v.activityIndex = 2;
    const auto rows = gina::render(v);
    CHECK(contains(rows, "recipes and their steps"));
    CHECK(contains(rows, "timers and a stopwatch"));
}

static void testTheBakingListHasSourdough()
{
    View v = quiet();
    v.timerMode = true;
    v.kitchenTitle = "BAKING";
    v.bakingList = true;
    const auto rows = gina::render(v);
    CHECK(contains(rows, "WHAT ARE WE BAKING?"));
    CHECK(contains(rows, "by baker's percentages"));
    CHECK(rows.front().find("BAKING") != std::string::npos);
    CHECK(rows.back().find("open") != std::string::npos);
}

static void testSourdoughShowsTheAmountsAndTheSteps()
{
    View v = sourdough();
    v.bake.folds = 2;
    v.doughIndex = 1; // WATER
    const auto rows = gina::render(v);
    CHECK(contains(rows, "SOURDOUGH"));
    CHECK(contains(rows, "500 g flour \xC2\xB7 375 g water \xC2\xB7 100 g sourdough \xC2\xB7 10 g salt"));
    CHECK(contains(rows, "water \xC2\xB7 375 g"));
    CHECK(contains(rows, "flour"));
    CHECK(rows.back().find("Left Right") != std::string::npos);
    CHECK(rows.back().find("type") != std::string::npos);
    v.doughIndex = 4; // COIL FOLD
    const auto steps = gina::render(v);
    CHECK(contains(steps, "1 h \xC2\xB7 2 done"));
    CHECK(contains(steps, "the folds are done"));
    CHECK(steps.back().find("Left Right") == std::string::npos);
    CHECK(steps.back().find("start") != std::string::npos);
}

static void testARunningStepShowsItsCountdown()
{
    View v = sourdough();
    v.wallNow = 1000.0;
    v.timers = {{"COIL FOLD 2", 3600, 1000.0 + 2472.0}};
    v.doughIndex = 4;
    const auto rows = gina::render(v);
    CHECK(contains(rows, "COIL FOLD 2 \xC2\xB7 1 h"));
    CHECK(rows.front().find("COIL FOLD 2 41:12") != std::string::npos); // the top bar
    CHECK(rows.back().find("Backspace") != std::string::npos);
}

static void testHelpNamesTheDough()
{
    View v = quiet();
    v.overlay = Overlay::Help;
    const auto rows = gina::render(v);
    CHECK(contains(rows, "/flour"));
    CHECK(contains(rows, "/ntfy test")); // the last lines still fit
}
```

(If the help overlay's fixture differs, use the one `testHelpHasSpaceAndNoQToQuit` uses.)

- [ ] **Step 2: Run them to see them fail**

Run: `cmake --build build -j8 --target gina-test-screen`
Expected: compile errors: `View` has no `sourdough`, `bakingList`, `bake`, `kitchenTitle`.

- [ ] **Step 3: Implement.**
  - `View`: the fields above; include `kitchen/sourdough.hpp`.
  - `rollingList`: a last parameter `const std::string &_subline = ""`, drawn centred on row 1 in `TEXT`; when set, the entries keep off rows 0–2 (today rows 0–1).
  - `activityBody`: a third item `{"BAKING", "recipes and their steps"}`.
  - `bakingBody(const View &, int, int)`: one item `{"SOURDOUGH", "by baker's percentages"}`, index 0, headline `WHAT ARE WE BAKING?`.
  - `sourdoughBody(const View &, int, int)`: items in order FLOUR (`"<flourG> g"` over `flour`), WATER (`"<waterPct> %"` over `water · <waterG> g`), then the four steps: big the step's name, under it `formatLength(stepMinutes)` (COIL FOLD adds ` · <folds> done` when folds > 0; COLD RETARD's label is `the folds are done`). The bake's running timer (`bakeTimer(_v.timers)`) replaces its step's item with `formatLeft(endsAt - wallNow)` over `<title> · <formatLength(lengthS / 60)>`, as `timerBody` does. `rollingList(..., _v.doughIndex, _v.doughScroll, "SOURDOUGH", false, 2, true, amountsLine(...))`.
  - Body dispatch: `bakingList` and `sourdough` before `choosingMode`.
  - Title bar: `"   " + _v.kitchenTitle` where `"   TIMER"` is.
  - `onAList` and `standAt`: the two new lists (standAt sets `doughIndex`/`doughScroll`; the BAKING list has nothing to set).
  - Footer: on the BAKING list as on WHAT'S ON? (`Up Down` choose, `Space` open). On SOURDOUGH: `Up Down` choose; on FLOUR or WATER `Left Right` change and `Space` type it; on a step with no timer `Space` start; on the running step `Space Backspace` with ` start again or remove`; on COLD RETARD `Space` ` into the fridge`; then `Esc back` as on TIMERS.
  - Help: the `Left Right` line becomes `NEW TIMER's time, SOURDOUGH's flour and water; at Christmas, before a brew: catch the presents`; a new line `key("/flour 500", "SOURDOUGH's flour in grams; /water 75, its water in percent")` after the `/timer` line. If the help no longer fits 100×30, merge lines as the settings screen did, never drop one.

- [ ] **Step 4: Run the suite**

Run: `cmake --build build -j8 && ctest --test-dir build -j8`
Expected: all suites pass.

- [ ] **Step 5: Commit**

```bash
git add console/app/screen.hpp console/app/screen.cpp console/app/tests/test_screen.cpp
git commit -m "Baking: BAKING on WHAT'S ON?, its list and the SOURDOUGH screen"
```

---

### Task 3: The console: into SOURDOUGH, and the recipe set

**Files:**
- Modify: `console/core/include/gina/command.hpp`, `console/core/src/command.cpp:46`, `console/core/tests/test_command.cpp`
- Modify: `console/app/main.cpp`
- Create: `/private/tmp/claude-501/s/943487332177/scratchpad/baking/checks.sh` (end-to-end checks; scratch, like the timer's)

**Interfaces:**
- Consumes: Task 1's `Bake`, `parseBake`, `formatBake`, `adjustFlour`, `adjustWater`, `parseAmount`, `amountsLine`, the range constants; Task 2's View fields and the `doughIndex` convention.
- Produces, in the console class: `bakingList_`, `sourdough_`, `doughIndex_`, `doughScroll_`, `bake_` (`kitchen::Bake`), `bakePath_` (`<dir>/sourdough`), `openBaking()`, `openSourdough()`, `saveBake()`; `Cmd::Flour`, `Cmd::Water`.

- [ ] **Step 1: Write the failing command test** in `test_command.cpp`:

```cpp
static void testTheDoughCommands()
{
    const auto f = parseCommand("/flour 650");
    CHECK(f.cmd == Cmd::Flour && f.args.size() == 1 && f.args[0] == "650");
    const auto w = parseCommand("/water 78");
    CHECK(w.cmd == Cmd::Water && w.args.size() == 1 && w.args[0] == "78");
}
```

- [ ] **Step 2: Run it to see it fail**

Run: `cmake --build build -j8 --target gina-test-command`
Expected: compile error: no `Cmd::Flour`.

- [ ] **Step 3: Add `Flour, // /flour <grams>: SOURDOUGH's flour` and `Water, // /water <percent>: its water` to `Cmd`, and the words `flour` and `water` to the table.** Run the suite: all pass.

- [ ] **Step 4: Write the end-to-end checks B1–B6** in `checks.sh`, with the timer's `checks.sh` header (`ok`, `fresh`), `B=/Users/martinkjeldsen/Development/gina-baking/build/console/gina-console`, `T=.../scratchpad/baking/run`, and `run()` adding `--chime-command /usr/bin/true`. `S` below is `printf 'sourdough\n' > "$T/activity"`. Each greps the printed last frame `f` or a file in `$T`:

| # | Setup | Presses | Expect |
|---|---|---|---|
| B1 | fresh | `0.2=esc 0.3=down 0.35=down 0.5=enter 0.7=enter` | `f` has `SOURDOUGH` and `500 g flour · 375 g water · 100 g sourdough · 10 g salt`; `$T/activity` is `sourdough` |
| B2 | S | `0.4=right` | `f` has `550 g flour · 413 g water · 110 g sourdough · 11 g salt`; `$T/sourdough` has `flour = 550` |
| B3 | S | `0.4=down 0.5=left` | `f` has `370 g water`; `$T/sourdough` has `water = 74` |
| B4 | S | `0.4=/water 80` | `f` has `400 g water`; then `0.4=/flour 99` on a fresh S: `f` has `the flour is 100 to 5000 g` and `375 g water` |
| B5 | S | `0.4=esc` | `f` has `WHAT ARE WE BAKING?`; with `0.4=esc 0.6=esc`: `WHAT'S ON?` |
| B6 | `printf 'baking\n'` to activity | none | `f` has `WHAT ARE WE BAKING?` |

Run: `sh .../baking/checks.sh`
Expected: B1–B6 FAIL (no BAKING yet).

- [ ] **Step 5: Implement in `main.cpp`:**
  - State: the members above; `bake_` read from `bakePath_` at startup beside the timers (`parseBake`), written by `saveBake()` (`writeText(bakePath_, formatBake(bake_))`).
  - WHAT'S ON?: three items. Up/Left move one back, Down/Right one on, within 0–2 (today `back ? 0 : 1`). `timerGate` on index 2 calls `openBaking()`.
  - `openBaking()`: the BAKING list open, every other list closed (as `openTimers` does), `saveActivity("baking")`. Enter or Space on it calls `openSourdough()`; Up/Down do nothing.
  - `openSourdough()`: SOURDOUGH open, the others closed, `saveActivity("sourdough")`. The cursor: on the bake's running step (`bakeTimer`); else on `*bake_.next`; else FLOUR (index 0). Task 4 adds the expiry here.
  - Esc: SOURDOUGH to `openBaking()`; the BAKING list to `openActivities(2)`.
  - Startup: the activity file's `sourdough` opens SOURDOUGH, `baking` the BAKING list, as `timer` opens TIMERS.
  - Every place that closes `timerList_` with the other lists (`chooseSize`, `openActivities`, `openTimers`, the brew taking over at :848) also clears `bakingList_` and `sourdough_`.
  - The frame loop: `doughScroll_` rolls like `timerScroll_`; the snow's at-rest test and its "no list open" test count the two new lists.
  - `mayPlay()`: false on either baking screen.
  - Arrows on SOURDOUGH: Up/Down move `doughIndex_` within 0 to `1 + BAKE_STEPS` (with `listMoved`); Left/Right on FLOUR or WATER `adjustFlour`/`adjustWater` with `saveBake()`; elsewhere nothing.
  - Enter or Space on FLOUR or WATER: `commandActive_ = true; command_ = "/flour "` (or `"/water "`).
  - `Cmd::Flour` / `Cmd::Water`: `parseAmount(args[0], "g"|"%", min, max)`; if it's a number: set it, `saveBake()`, say the amounts line (`say(amountsLine(...), false, true)`); else say `the flour is 100 to 5000 g` / `the water is 50 to 120 %` as an error, and change nothing. No argument counts as not a number.
  - `view()`: `timerMode` for the timer list and both baking screens, `kitchenTitle` `BAKING` on the baking screens, and the new View fields.

- [ ] **Step 6: Run the suite and the checks**

Run: `cmake --build build -j8 && ctest --test-dir build -j8 && sh /private/tmp/claude-501/s/943487332177/scratchpad/baking/checks.sh`
Expected: all suites pass; `B1`–`B6` ok.

- [ ] **Step 7: Commit**

```bash
git add console/core console/app/main.cpp
git commit -m "Baking: BAKING and SOURDOUGH on the console, the flour and water set and kept"
```

---

### Task 4: The console: the steps, on the timers

**Files:**
- Modify: `console/app/main.cpp`
- Modify: `README.md` (the key table's Esc, ← → and `/` rows; a **Baking.** paragraph after **The timer.**, before **An alarm on the speakers.**)
- Modify: `.../scratchpad/baking/checks.sh` (B7–B20)

**Interfaces:**
- Consumes: Task 1's `startStep`, `stepEnded`, `stepRemoved`, `endBake`, `expireBake`, `bakeTimer`, `bakeStepOf`, `stepAfter`, `stepMinutes`; Task 3's members and `openSourdough()`.
- Produces: `bool startTimer(std::string _title, int _minutes, double _now, bool _recent = true)`; `void putAwayDone()`; `void stepGate(kitchen::BakeStep _step, double _now)`.

- [ ] **Step 1: Write the checks B7–B20** (`N=$(date +%s)`; a timers line is `<length_s> <ends_at> <title>`; a sourdough file as `formatBake` writes it):

| # | Setup | Presses | Expect |
|---|---|---|---|
| B7 | S | `0.4=down 0.45=down 0.6=enter` | `$T/timers` has ` PREFERMENT$`; `f`'s first line has `PREFERMENT 19:5` or `20:00`; `$T/recent-timers` has no `PREFERMENT` |
| B8 | S | three downs, `0.7=enter` | ` FIRST STRETCH$` in timers, no PREFERMENT (skipped) |
| B9 | S; timers `1200 $((N+600)) PREFERMENT`; sourdough `next = preferment`, `last = $N` | `0.4=down 0.45=down 0.6=enter` | timers has ` COIL FOLD 1$` and no PREFERMENT; sourdough `folds = 1` |
| B10 | S; sourdough `next = coil fold`, `last = $N` | `0.4=enter 0.6=enter` | sourdough `folds = 1`; timers has exactly one line with `COIL FOLD` |
| B11 | S; timers A, B, C (1800 s, ending N+600/1200/1800) | `0.4=down 0.45=down 0.6=enter` | `f` has `three timers are running`; sourdough `next = none`; no PREFERMENT |
| B12 | S; timers OVEN, PIZZA, `3600 $((N+1800)) COIL FOLD 1`; sourdough `folds = 1`, `next = coil fold` | `0.4=enter` | timers has ` COIL FOLD 2$`, three lines |
| B13 | activity coffee; timers `1200 $((N-60)) PREFERMENT`; sourdough `next = preferment`, `last = $((N-1260))` | `0.6=space` | first `f` (no presses) has `WHILE THE CONSOLE WAS OFF`; with the press: `f` has `SOURDOUGH`; sourdough `next = first stretch` |
| B14 | S; sourdough `folds = 3`, `next = coil fold`, `last = $((N-600))`; timers `3600 $((N+3000)) COIL FOLD 3` | none; then `0.4=enter` | `f` has `COIL FOLD 3 · 1 h`; after the press, timers has ` COIL FOLD 4$` |
| B15 | as B14 | `0.4=$(printf '\177')` | timers has no `COIL FOLD`; sourdough `folds = 2`; `f` has `COIL FOLD 3 removed` |
| B16 | as B14 | `0.4=down 0.6=enter` | timers has no `COIL FOLD`; sourdough `folds = 0`, `next = none`; `f` has `into the fridge: the bake is done` |
| B17 | S; sourdough `folds = 5`, `next = coil fold`, `last = $((N-13*3600))` | none | sourdough `folds = 0`, `next = none` |
| B18 | activity timer; timers `3600 $((N+1800)) COIL FOLD 2` | none | `f` has `TIMERS` and `COIL FOLD 2 · 1 h` |
| B19 | activity timer; timers `60 $((N-5)) OVEN` | `0.6=space` | `f` has `TIMERS`, not `SOURDOUGH` |
| B20 | as B13 | `0.6=right` | `f` has `SOURDOUGH` |

Run: `sh .../baking/checks.sh`
Expected: B1–B6 ok; B7–B20 FAIL (except B18, which passes already: a check that the bake's timers blend in).

- [ ] **Step 2: Implement in `main.cpp`:**
  - `startTimer` gains `bool _recent = true`; with false, `addRecent` and `saveRecents` are skipped.
  - `stepGate(step, _now)`, for Enter or Space on a step (index ≥ 2), behind the 0.8 s guard (`_now - actedAt_ < DOUBLE_PRESS_S` returns, as `timerGate`):
    - COLD RETARD: if `bakeTimer` finds one, `timers_.stop` it and `saveTimers()`; `endBake(bake_)`; `saveBake()`; `doughIndex_ = 0`; `actedAt_ = _now`; `say("into the fridge: the bake is done", false, true)`; trace it. No push.
    - Any other step: with no bake timer running and `Timers::MAX` running, `say("three timers are running: stop one first", true, true)` and return. Else stop the bake's running timer if any (quietly, traced as replaced), `startTimer(startStep(bake_, step, unixNow()), stepMinutes(step), _now, false)`, `saveBake()`, `actedAt_ = _now`. The cursor stays.
  - Before any step starts and in `openSourdough()`: `if (expireBake(bake_, bakeTimer(timers_.all()).has_value(), unixNow())) saveBake();`.
  - Backspace on SOURDOUGH, on the step whose timer is the bake's running one: `removeRunning(i, _now)` and `stepRemoved(bake_, step, unixNow())`, `saveBake()`, behind the same guard as `removeTimerItem`.
  - `checkTimers`: for each ended timer whose `bakeStepOf` is a step, `stepEnded(bake_, step, t.endsAt)` and `saveBake()`; with SOURDOUGH open, `doughIndex_ = 2 + stepAfter(step)`.
  - `putAwayDone()`: takes the front of `done_`; if its `bakeStepOf` is a step, `openSourdough()`. It replaces the three `done_.pop_front()` calls (the arrows :663, the keys :755, a tap :875).
  - README: the **Baking.** paragraph says what the spec's screens say, in the README's voice: WHAT'S ON? → BAKING → SOURDOUGH; the flour and water and how to set them (arrows, Enter, `/flour`, `/water`); the amounts as shares of the flour; the four steps and their times; one step at a time, any can be skipped; the folds numbered; an alarm put away opens SOURDOUGH on the next step; COLD RETARD; the 12 hours; kept in `~/.config/gina/sourdough`; the bake's timers among TIMERS', not in its recents. The **The timer.** paragraph's sentence on "a baking mode, with recipes, still to come" points to BAKING instead.

- [ ] **Step 3: Run the suite and the checks**

Run: `cmake --build build -j8 && ctest --test-dir build -j8 && sh /private/tmp/claude-501/s/943487332177/scratchpad/baking/checks.sh`
Expected: all suites pass; `20 ok, 0 failed`.

- [ ] **Step 4: Commit**

```bash
git add console/app/main.cpp README.md
git commit -m "Baking: SOURDOUGH's steps start timers, one at a time, and an alarm leads to the next"
```
