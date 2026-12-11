# A size is that much water: Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** A free brew's size is a fixed amount of water (250, 375, 500 g), and a fourth choice, RATIO, makes the water follow the coffee at 7.5 g to 125 g.

**Architecture:** The sizes and their water move from `console/app/main.cpp` (untested) into the tested `console/core` recipe module, replacing `waterFor`. The console asks the core for the size at an index and for its water given the dose; the size screen draws RATIO as a word.

**Tech Stack:** C++17, CMake/ctest, the repo's `check.hpp` CHECK/NEAR macros.

**Spec:** `docs/superpowers/specs/2026-12-11-size-is-water-design.md`

> **Overridden while building:** the Wife exception below (`sizeCount()`, "the guide offers only the three amounts") was dropped: the guide is off (Martin: "I thought we ditched barista/wife mode for now?"), so RATIO shows for everyone, as the spec now says. And the size above RATIO on screen is 500 g's (30-32 g), not 250 g's.

## Global Constraints

- Ratio fixed at 7.5 g coffee to 125 g water, water to whole grams.
- Sizes: the `water` setting ×1, ×1.5, ×2, coffee range scaled the same; RATIO fourth.
- RATIO with no dose weighed: the `water` setting (250 g). RATIO's coffee range: the first size's.
- The Wife's guide offers only the three amounts of water.
- clang-format clean (the pre-commit hook checks it).

## Review Focus

- A dose above the range on a fixed size (20 g on 250 g): target stays 250 g. Pinned in Task 1.
- RATIO with no dose (zeroed with the coffee in): 250 g, not 0. Pinned in Task 1.
- The Wife's list after the Barista chose RATIO: the index resets to 0 at each new choice (`chooseSize`), so she never lands on a fourth entry. Checked by reading `chooseSize` in Task 2.
- Time goals on RATIO follow its water (`sized()` divides the target by the setting). Unchanged code; noted.

---

### Task 1: The sizes in the core

**Files:**
- Modify: `console/core/include/gina/recipe.hpp`, `console/core/src/recipe.cpp`
- Test: `console/core/tests/test_recipe.cpp` (rewritten)

**Interfaces:**
- Produces: `struct BrewSize { double waterG; double doseMinG; double doseMaxG; bool byRatio; };`, `constexpr int BREW_SIZES = 4;`, `constexpr int WATER_SIZES = 3;`, `BrewSize brewSize(int _index, double _waterG, double _doseMinG, double _doseMaxG);` (index clamped to 0..3), `double brewWater(const BrewSize &_size, std::optional<double> _doseG);`. `waterFor` is removed.

- [ ] **Step 1: Write the failing tests**: `testASizeIsThatMuchWater` (brewSize 0/1/2 of 250,15,16 give 250/375/500 g, 15–16/22.5–24/30–32 g; `brewWater` of size 0 with 15, 18, 20 g and none is 250), `testTheRatioFollowsTheCoffee` (size 3 is byRatio with 15–16 g; water 125 for 7.5 g, 250 for 15, 267 for 16, 333 for 20; 250 with no dose).
- [ ] **Step 2: Build; expect compile failure** (`brewSize` undeclared).
- [ ] **Step 3: Implement** in recipe.hpp/.cpp; header comment says why (an updose or a wet filter doesn't move the water).
- [ ] **Step 4: `ctest --preset debug -R core_recipe`**: passes.
- [ ] **Step 5: Commit** with Task 2 (the console must stop calling `waterFor` in the same commit to build).

### Task 2: The console and its size screen

**Files:**
- Modify: `console/app/main.cpp` (`SIZES`, `sizeFactorOf`, `sizeFactor`, `freeWater`, `applySettings`, the size list in the view, the arrows' clamp), `console/app/screen.hpp` (`View::Size` gets `bool byRatio = false;`), `console/app/screen.cpp` (`sizeBody`), `console/app/tests/test_screen.cpp`, `README.md`

**Interfaces:**
- Consumes: Task 1's `brewSize`, `brewWater`, `BREW_SIZES`, `WATER_SIZES`.

- [ ] **Step 1: Failing screen test** `testRatioIsTheFourthSize`: `choosing()` plus a fourth size `{250, 15, 16, "", true}` at `sizeIndex = 3`; the render contains the big word RATIO (`containsBig(rows, "RATIO", …)` or the huge rows of "RATIO") and "7.5 g to 125 g"; and the 250 entry's "15-16 g" shows above it.
- [ ] **Step 2: Run; expect the RATIO check to fail.**
- [ ] **Step 3: Implement**: `sizeBody` draws a byRatio size as {"RATIO", "7.5 g to 125 g"}; main.cpp: `sizeCount()` = `wife_ ? WATER_SIZES : BREW_SIZES` for the clamp and the view's list; `size()` = `brewSize(sizeIndex_, settings_.waterG, settings_.doseMinG, settings_.doseMaxG)`; `freeWater()` = `brewWater(size(), session_.dose())`; prep cards and `applySettings` take the range from `size()`. Blurb for RATIO isn't shown (Wife never sees it).
- [ ] **Step 4: Full suite `ctest --preset debug`**: 31/31.
- [ ] **Step 5: README**: the size paragraph says a size is that much water (why: updose), RATIO's rule, its stand-in 250 g.
- [ ] **Step 6: Commit** Tasks 1 and 2 together.

### Task 3: On the Pi

- [ ] Copy `/tmp/gina-trace.log` from the Pi first (a restart clears it).
- [ ] Combine on the Mac: `sleigh-art` + the uncommitted blizzard diff + `main..size-is-water`; full suite passes.
- [ ] `rsync -rlp --checksum` (excluding build, .git, .cache, compile_commands.json, captures) to `pi@raspberrypi.local:gina/`; dry-run first: only the expected files.
- [ ] On the Pi: `cmake --build ~/gina/build -j4`, `ctest` 31/31, `sudo systemctl restart gina-console` when no brew is running (trace's last phase not 2).
