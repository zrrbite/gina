# Merry Christmas in the sky Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** At Christmas, MERRY CHRISTMAS in red and green snow-capped letters on the screensaver's sky, and "Merry Christmas" in the banner's garland.

**Architecture:** `saverScreen` paints the words into the sky's rows after it keeps the screen's own rows (`still`), so the `Scene` drawn over them takes them for sky, not for the screen's own; `addSky` keeps its stars out of their box. `addGarland` puts the words in its middle.

**Tech Stack:** C++17, CMake, the repo's own `CHECK` tests.

**Spec:** `docs/superpowers/specs/2026-12-21-merry-christmas-design.md`

## Global Constraints

- Only glyphs the Pi's console font has: ASCII and the block elements (full, upper half, lower half).
- Colours the Pi's console has: `RED` 196, `GREEN` 46, `SNOW` 231.
- Shown when `season == Christmas` and not `newYear`.
- No row ever wider than the screen, at any size (`checkSize`).

## Review Focus

- Christmas Eve's burst: the star still flares to its full reach (17 cells either side) with the words in the sky.
- Screens too narrow or too low for the words: no words, nothing broken, the scene as before.
- A timer on the screensaver (its line on row 2): the words still start on row 4, under it.
- Santa crossing at the words' height: drawn in front of them, no wormholes for them.
- The banner with timers or the weather in it: the words only with garland either side, the widths exact.

---

### Task 1: The design and the plan

**Files:** Create `docs/superpowers/specs/2026-12-21-merry-christmas-design.md`, `docs/superpowers/plans/2026-12-21-merry-christmas.md`.

- [ ] **Step 1: Commit**

```bash
git add docs/superpowers && git commit -m "Merry Christmas in the sky: the design and the plan"
```

### Task 2: The words on the screensaver's sky

**Files:** Modify `console/app/screen.cpp` (`starReach`, `Box`, `addGreeting`, `addSky`'s keep-out, `saverScreen`), `console/app/tests/test_screen.cpp`.

**Interfaces:**
- Produces: `bool greets(const View &)` (Christmas, not New Year) and `int greetingColour(int letter)` (`RED` for even letters of a word, `GREEN` for odd), used by Task 3.

- [ ] **Step 1: Write the failing tests.** A test helper `bigAt(grid, text, scale)`: the place where `hugeNumber(text, scale)`'s lit cells best match the grid, and the share that match.
  - `testTheSkySaysMerryChristmas`: `christmasNight(21)`: MERRY and CHRISTMAS at scale 1, each ≥ 90 % matched; CHRISTMAS `hugeRows(1) + 1` rows under MERRY, their middles within a column; CHRISTMAS's left more than `star col + 17 + 2`; MERRY's top row at 5; over ≥ 80 % of each word's top-lit columns, a `▄` on the row above. In `ANSI256`, MERRY's rows hold `\x1b[38;5;196m` and `\x1b[38;5;46m`, and its snow row `\x1b[38;5;231m▄`.
  - `testTheGreetingLeavesTheStarItsFlare`: `christmasNight(24)`, `saverT = 80.75` (the flare at its height, Santa away): 17 `-` right of the star's middle; MERRY ≥ 90 %.
  - `testNoGreetingFromNewYear`: `christmasNight(28)`, `newYear = true`: MERRY < 50 %.
  - `testNoGreetingWithoutRoom`: `christmasNight(21)` at 80 × 30, and at 100 × 18: MERRY < 50 %; `checkSize` at both.
  - `testABigGreetingOnABigScreen`: `christmasNight(21)` at 200 × 50: CHRISTMAS at scale 2 ≥ 90 %.
  - `testAGreetingUnderTheTimers`: `christmasNight(21)` with `saverTimers = "FOLD 1 12:00"`: MERRY's top row still 5.
  - `testTheSnowFallsBehindTheGreeting`: `christmasNight(21)`, every 0.7 s from 15.5 s to 44 s (Santa away): CHRISTMAS 100 % matched.

- [ ] **Step 2: Run them to see them fail**

Run: `cmake --build build -j8 && ctest --test-dir build -R app_screen --output-on-failure`
Expected: the new tests fail (no words); nothing else.

- [ ] **Step 3: Implement.** `starReach()`: the most of `side` and `slant` over `flared(starRays(STAR_DAYS), u)`, `u` across `FLARE_S`. `addGreeting(scene, v, cols, rows) -> Box`: scale 2, else 1, the first at which CHRISTMAS fits between `cols / 6 + starReach() + CLEAR + 1` and `cols - 2`, and the words' last row is at most `rows - 7`; each letter drawn on its own (`hugeNumber(letter, scale)`) in its colour; the snow row over each. In `saverScreen`, after `still` and before the `Scene`, when there is room and `greets(v)`; `addSky(world, t, box)` skips stars in the box, a cell round it included; `Scene::snowBehind(box)`: no flake on a cell in the box that isn't blank.

- [ ] **Step 4: Run them to see them pass**

Run: `cmake --build build -j8 && ctest --test-dir build -j8`
Expected: all suites pass.

- [ ] **Step 5: Commit**

```bash
git add console && git commit -m "Screensaver: Merry Christmas on the sky"
```

### Task 3: The words in the garland, and the README

**Files:** Modify `console/app/screen.cpp` (`addGarland`), `console/app/tests/test_screen.cpp`, `README.md`.

**Interfaces:**
- Consumes: `greets`, `greetingColour` from Task 2.

- [ ] **Step 1: Write the failing test.** `testTheGarlandSaysMerryChristmas`: `quiet()`, Christmas: row 0 holds ` Merry Christmas `, with `~` before and after it, its width exactly `cols`; in `ANSI256`, `\x1b[38;5;196mM` and `\x1b[38;5;46me`; with `newYear`, no words but the garland; at 70 columns (a garland under 27 cells), no words, the garland still there.

- [ ] **Step 2: Run it to see it fail**

Run: `cmake --build build -j8 && ctest --test-dir build -R app_screen --output-on-failure`
Expected: the new test fails; nothing else.

- [ ] **Step 3: Implement** in `addGarland`: with `greets(v)` and `n >= 17 + 2 * SPACING`, the words over its middle `17` cells, each letter in `greetingColour`. README: a sentence where it tells of Christmas.

- [ ] **Step 4: Run it to see it pass**

Run: `cmake --build build -j8 && ctest --test-dir build -j8`
Expected: all suites pass.

- [ ] **Step 5: Commit**

```bash
git add console README.md && git commit -m "Garland: Merry Christmas in its middle"
```
