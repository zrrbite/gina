# SCALE Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** SCALE on WHAT'S ON?: the weight from the scale in use, big, zeroed by a
tap, and never mistaken for a coffee brew.

**Architecture:** The brew session (`console/core`) gets a weighing state in
which readings move the weight and nothing else. The screen (`console/app/screen.cpp`)
gets a SCALE body, built from the big font and the top bar the brew screen and
the calibration screen already use. `console/app/main.cpp` opens it from WHAT'S ON?
and keeps the session weighing exactly while it is up.

**Tech Stack:** C++17 (GCC 8 on the Pi), CMake, the repo's own `check.hpp` tests.

**Spec:** `docs/superpowers/specs/2026-12-21-scale-mode-design.md`

## Global Constraints

- Builds with GCC 8.3 on 32-bit Raspbian Buster as well as on the Mac; no new libraries.
- `git clang-format --staged` before every commit; never `--no-verify`.
- Public repo: tests and docs name only GINA1379, Odense and the like; no real
  addresses or the Pi's name.
- No sound, and nothing played or rung: SCALE makes none.
- Words on screen: `SCALE`, `just the weight` (under it on WHAT'S ON?), footer `Space tare` and `Esc back`.
- The weight is in tenths of a gram (`gramsText`), sized for `8888.8`.
- Whole suite: `cmake --build build -j8 && ctest --test-dir build -j8`. Expected: 37/37 pass.

## Review Focus

1. **Every way out of SCALE ends the weighing**: Esc, the screen going off,
   `/music`, `/flour` and `/water`, `/start`, the "which scale?" list. A
   weighing state left on would silently stop coffee brews starting by
   themselves. *Task 3 checks it in its run-through: leave SCALE while the
   demo pours, and the brew starts.*
2. **A dose locked, or a brew finished, before SCALE opens** is let go, and
   the weight is shown from the same zero. *Task 1:
   `testWeighLetsGoOfALockedDose`.*
3. **No scale, or one gone**, while SCALE is up: the screen says so, and a
   stale weight is not shown as live. *Task 2: `testTheScaleWithoutAScale`.*
4. **Negative weights and more than a kilogram** are shown whole, at the size
   of everything else, with the decimal point in the same place. *Task 2:
   `testTheScaleKeepsItsSizeAndPoint`.*
5. **80x24 and smaller**: the weight and the footer still fit, in plain text if
   need be. *Task 2: `testTheScaleOnSmallScreens`.*

---

### Task 1: The session can just weigh

**Files:**
- Modify: `console/core/include/gina/session.hpp`, `console/core/src/session.cpp`
- Test: `console/core/tests/test_session.cpp`

**Interfaces:**
- Produces:
  - `bool Session::weigh();`: from now on, just weigh. It lets go of a
    locked dose and of a finished brew; the phase is `WaitingForDose`, or
    `WaitingForZero` before any reading. It keeps the zero. It returns
    false, and changes nothing, while `Brewing`.
  - `void Session::stopWeighing(double _now);`: brewing again. What is on
    the scale at `_now` is the level a pour would rise from.
  - `bool Session::weighing() const;`
  - `start()` ends the weighing. `update()` while weighing only records the
    reading, and the first reading is still the zero. `tare()` keeps
    weighing on.

- [ ] **Step 1: Write the failing tests.** Use the file's `raw`, `hold` and
  `dosed` helpers, and add a `rise(s, fromG, toG, t0, gPerS)` helper that
  feeds a steady climb every 0.1 s.
  - `testWeighingLocksNoDose`: zero at 0 g, `CHECK(s.weigh())`, hold 15.4 g
    from 1.0 to 5.0 s. Then: phase `WaitingForDose`, `!s.dose()`, and net
    within 0.05 of 15.4.
  - `testWeighingStartsNoBrew`: zero, `weigh()`, rise from 0 to 300 g at
    10 g/s, then hold 300 g for 3 s. Then: phase is never `Brewing` (check
    after every reading), `!s.startedByPour()`, and net within 0.1 of 300.
  - `testWeighLetsGoOfALockedDose`: `dosed()` is `Ready`, then
    `CHECK(s.weigh())`. Then: `WaitingForDose`, `!s.dose()`, and net still
    within 0.05 of 15.4.
  - `testWeighIsRefusedInABrew`: `dosed()`, then water to 40 g, which
    auto-starts. Then: `CHECK(!s.weigh())`, phase `Brewing`, and
    `!s.weighing()`.
  - `testTareZeroesWhileWeighing`: `weigh()`, hold 250 g, `tare()`, hold
    250 g for 1 s more. Then: net within 0.05 of 0, and `s.weighing()`.
  - `testTheFirstReadingIsTheZeroWhileWeighing`: a new session, and
    `CHECK(s.weigh())`. One reading of 100 g makes net 0 and the phase
    `WaitingForDose`.
  - `testAfterWeighingAPourStartsTheBrew`:
    1. `weigh()`, hold 300 g for 3 s, then `stopWeighing(t)`, and
       `!s.weighing()`;
    2. hold 300 g for 3 s more: not `Brewing`;
    3. rise from 300 to 360 g at 10 g/s: `Brewing` and `s.startedByPour()`.
  - `testStartingByHandEndsTheWeighing`: `weigh()`, then `start(2.0)`.
    Then: `Brewing` and `!s.weighing()`.
  Register each in `main()`.
- [ ] **Step 2: Run it.** `cmake --build build -j8 --target gina-test-session`.
  Expected: a compile error, because `Session` has no `weigh`.
- [ ] **Step 3: Implement the interface above** with a `bool weighing_`.
  `update()` returns after recording the reading (and the zero, when in
  `WaitingForZero`). `stopWeighing` resets `pourWatch_` at
  `(_now, net(), lastRaw_)` when there is a reading.
- [ ] **Step 4: Run it.** `./build/console/gina-test-session`. Expected: all
  pass. Then the whole suite: 37/37.
- [ ] **Step 5: Commit.** "Session: a weighing state, for SCALE".

### Task 2: SCALE's screen

**Files:**
- Modify: `console/app/screen.hpp` (View), `console/app/screen.cpp`
- Test: `console/app/tests/test_screen.cpp`

**Interfaces:**
- Consumes: nothing from Task 1.
- Produces: `bool View::scale = false; // SCALE: the weight, nothing else`.
  `View::activityIndex` 4 is SCALE.

- [ ] **Step 1: Write the failing tests.** Use a `scaleView()` helper:
  `quiet()` with `scale = true`, `net = 123.4`, `GINA1379` connected, at
  100x30.
  - `testWhatsOnHasScale`: `activities()` with `activityIndex = 4` contains
    `just the weight` and `your Sonos favorites and playlists`.
  - `testTheScaleShowsTheWeight`:
    - `containsBig(rows, "123.4", 2)`, and `SCALE` is in the body;
    - the top row contains `GINA1379` but not `123.4 g`;
    - the bottom row contains `tare` and `back`;
    - `checkSize(v)`.
  - `testTheScaleKeepsItsSizeAndPoint`:
    - at 100x30, `5.0`, `1234.5` and `-12.3` are each `containsBig(…, 2)`;
    - for `5.0` and `1234.5`, the last inked column of the big rows is the
      same.
  - `testTheScaleWithoutAScale`: `connected = false`,
    `link = "looking for GINA1379"`, and `net` still 123.4. The body
    contains `looking for GINA1379` and `d`; `!containsBig(rows, "123.4", 2)`.
  - `testTheScaleBeforeAReading`: `hasReading = false` gives
    `containsBig(rows, "-", 2)`, and `123.4` shows nowhere.
  - `testTheScaleOnSmallScreens`:
    - at 80x24, `checkSize(v)`, the bottom row contains `tare`, and some
      scale of `123.4` is in the big font;
    - at 40x10, `checkSize(v)` and `contains(rows, "123.4 g")`.
- [ ] **Step 2: Run it.** `cmake --build build -j8 --target gina-test-screen && ./build/console/gina-test-screen`.
  Expected: a compile error (no `View::scale`), then, once the field
  exists, those CHECKs fail.
- [ ] **Step 3: Implement.**
  - Add `{"SCALE", "just the weight"}` to `activityBody`.
  - `scaleBody(v, cols, rows)`:
    - the heading `SCALE` (TITLE);
    - the weight in the big font at
      `min(4, hugeScaleFor(max("8888.8", value), cols - 8, rows - 4))`,
      right-aligned in a block that wide (as `addWeight` does), with ` g`
      beside its last row (as `addBig` does);
    - plain text when no big scale fits;
    - not connected: the link's status, or `no scale`, and `d chooses one`.
  - Show it in `bodyFor` under `_v.scale`, before the coffee screens.
  - `weightInTitle` is false on SCALE.
  - The footer when `_v.scale` and no overlay: ` Space tare   Esc back`.
- [ ] **Step 4: Run it.** `./build/console/gina-test-screen` passes, then the whole suite: 37/37.
- [ ] **Step 5: Commit.** "Screen: SCALE, the weight and nothing else".

### Task 3: SCALE on the console

**Files:**
- Modify: `console/app/main.cpp`, `README.md`

**Interfaces:**
- Consumes: `Session::weigh/stopWeighing/weighing` (Task 1), `View::scale` (Task 2).

- [ ] **Step 1: Wire it in `main.cpp`.**
  - A `bool scale_` flag. `openScale()` clears the other screens' flags and
    saves the activity `scale`.
  - Every other `open*()`, `openActivities` and `chooseSize` clear `scale_`.
  - WHAT'S ON? clamps at 4, and Enter on 4 opens SCALE.
  - Esc on SCALE: `openActivities(4)`.
  - Enter, Space or a tap on SCALE: `tare()` (from `timerGate`). The
    message on SCALE is `Tared.`
  - Startup reads `scale`, and the "which scale?" list opens over it when
    no scale is chosen.
  - `startSaver` keeps SCALE.
  - The Brewing block in `poll` clears `scale_`.
  - The session weighs exactly while SCALE is up: once a frame and after
    every key, `weigh()` or `stopWeighing(now)` brings `session_.weighing()`
    into line with `scale_`.
  - In the View: `v.scale = scale_`, with `timerMode` false.
- [ ] **Step 2: Build and run the whole suite.** Expected: 37/37.
- [ ] **Step 3: Run it through** with `--demo`, a scratch `--settings`,
  `--trace` and `--exit-after`, printing the last frame. The demo puts the
  coffee on at 4 s and pours from 12 s.
  - Esc, ↓ ×4, Enter by 2 s, and a frame at 40 s. Expected: the SCALE
    screen with the weight in the big font, no brew screen, and no
    "brew started" in the trace.
  - The same, then Space at 30 s. Expected: the weight is about 0.0 just
    after, and the trace says it tared.
  - SCALE by 2 s, Esc at 30 s, and a frame at 60 s. Expected: the pour
    still going in starts the brew (the brew screen), which proves the
    weighing ended.
  - A second start with the same settings. Expected: it opens on SCALE.
- [ ] **Step 4: README.**
  - The WHAT'S ON? lists in the keys table (↑ ↓, Esc) gain the scale.
  - Space's row gains "On SCALE: tare".
  - A **Scale.** paragraph after **Music.** says what the screen shows,
    the zeroing, that nothing there becomes a brew, and that it is
    whatever scale the console is connected to.
- [ ] **Step 5: Commit.** "SCALE: the weight, on WHAT'S ON?".
