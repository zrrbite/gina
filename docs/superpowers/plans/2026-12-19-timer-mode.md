# Timer mode Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** A TIMER mode in gina-console: a mode list, a rolling list of bake steps, up to three countdowns, a done screen, an ntfy push, and no screen-off while a timer runs.

**Architecture:** The timer logic is a pure core module (`gina/timers.hpp`), and the ntfy message builder is another (`gina/ntfy.hpp`). Every core call is given the time. The screens are new bodies on `rollingList` in `screen.cpp`, fed by new `View` fields. `main.cpp` holds the state, the keys, the timers file and the `curl` process. Ordered so a usable timer exists after Task 4. Martin is baking today.

**Tech Stack:** C++17, CMake, the repo's own `CHECK`/`NEAR` test harness, `posix_spawnp` for `curl`.

**Spec:** `docs/superpowers/specs/2026-12-19-timer-mode-design.md`

## Global Constraints

- **Steps and starting times:** AUTOLYSE 45 min, FOLD 30 min, BULK 3 h, BENCH REST 20 min, PROOF 1 h, COLD RETARD 12 h, LEVAIN 5 h.
- **At most three timers,** one per step.
- **Arrows set the time** in 5-minute steps up to an hour and 15-minute steps above, from 5 minutes to 24 hours.
- **The top bar:** "FOLD 12:30 · BULK 2:41:00", soonest first. M:SS under an hour, H:MM:SS above. What doesn't fit is dropped from the end.
- **Headlines:** "WHAT'S ON?" (items COFFEE "the brew", TIMER "the steps of a bake"), and "WHICH STEP?".
- **ntfy:** POST to `https://ntfy.sh/<topic>`, with title `FOLD done` and body `30 min, started 14:05`. It's sent by `curl` without waiting. A failure goes to the trace.
- **The setting:** `ntfy`, a topic, empty or `none` for off. Set it with `/set ntfy <topic>`. Test it with `/ntfy test`.
- **The timers file:** `timers`, next to the settings file. One line per timer: length in seconds, end as Unix seconds, step name.
- **The mode used last** is kept in `activity`, next to the settings file.
- **No screen-off** while a timer runs or a done screen hasn't been put away. The screensaver still comes on.
- **A timer's wake** never reconnects the scale.
- **The timer mode** shows TIMER in the top bar, with no weight, scale battery or link. The Devices list never opens by itself there.
- **The coffee screens** are unchanged, except for Esc from their first screen (up to the mode list) and the countdowns in the top bar.
- **Code names:** the new top list is the *activity* list (`activity…`). "mode" already means Barista/Wife.

## Review Focus

1. **A deploy restarts the console while Martin's timers run.** They come back with the same end times. Pinned by `testTimersSurviveTheFile`, and by Task 4's restart check.
2. **A timer ends while the saver is on, or the screen is dark.** The done screen comes up, the scale stays let go, and the next key puts it away. Pinned by Task 4 check 5 and the core idle test.
3. **A pour on the Gina while the timer list is open.** The brew screen comes up as today, and afterwards the console is back in COFFEE. Reviewer: read `poll()`'s Brewing branch.
4. **The `ntfy` topic is free text from `/set`.** It's checked against `[A-Za-z0-9_-]{1,64}` and passed to `curl` as one argv item, never through a shell. Pinned by `testATopicIsLettersAndDigits`.
5. **Narrow terminals** (40×12, 20×5) with timers in the top bar and on the done screen. Every frame is still exactly the terminal's size. Pinned in Task 3's `checkSize` additions.

---

### Task 1: The timers, in core

**Files:**
- Create: `console/core/include/gina/timers.hpp`, `console/core/src/timers.cpp`, `console/core/tests/test_timers.cpp`
- Modify: `console/CMakeLists.txt` (add `core/src/timers.cpp` to `gina_core`, and `timers` to the suite list)

**Interfaces:**
- Produces, all in `namespace gina`:
  - `struct TimerStep { std::string name; int minutes; };`
  - `const std::vector<TimerStep> &timerSteps();`
  - `struct Timer { std::string step; int lengthS = 0; double endsAt = 0; };` (Unix seconds)
  - `struct TimerDone { std::string step; int lengthS = 0; double endedAt = 0; bool late = false; };`
  - `enum class TimerStart { Started, Running, Full };`
  - `class Timers`, with:
    - `static constexpr std::size_t MAX = 3;`
    - `TimerStart start(const std::string &_step, int _lengthS, double _now);`
    - `bool stop(const std::string &_step);`
    - `const Timer *find(const std::string &_step) const;`
    - `std::vector<Timer> due(double _now);` removes and returns the ended timers, soonest first;
    - `const std::vector<Timer> &all() const;` soonest first;
    - `bool any() const;`
    - `void set(std::vector<Timer> _t);` sorts, and keeps the first MAX, one per step;
  - `std::string formatLeft(double _s);` rounds seconds up;
  - `std::string formatLength(int _minutes);`
  - `int adjustMinutes(int _minutes, int _dir);`
  - `std::string timerBar(const std::vector<Timer> &_t, double _now, int _width);` measures width in code points;
  - `std::string formatTimers(const std::vector<Timer> &_t);`
  - `std::vector<Timer> parseTimers(const std::string &_text);`

- [ ] **Step 1: Write `test_timers.cpp`.** Its `main` ends `return ginatest::summary("timers");`. The tests:
  - `testTheStepsOfABake`: 7 steps, in the table's order and with its minutes.
  - `testAStartedTimerCountsDown`: `start("FOLD",1800,1000)` gives `Started`, `find("FOLD")->endsAt == 2800`, and `formatLeft(2800-1750) == "17:30"`.
  - `testOneTimerPerStep`: a second FOLD start gives `Running`, and `all().size()==1`.
  - `testThreeAtMost`: a fourth step gives `Full`.
  - `testStoppingFreesTheStep`: `stop("FOLD")` is true, then `start` gives `Started`. `stop("PROOF")` with none running is false.
  - `testDueComesOutSoonestFirst`: BULK 10800, FOLD 1800 and AUTOLYSE 2700, all started at 0.
    - `due(1799)` is empty.
    - `due(2800)` gives FOLD, then AUTOLYSE.
    - `all()` is then just BULK.
  - `testTheBarIsSoonestFirst`: BULK ending at 9660 and FOLD at 750, at now 0.
    - Width 80 gives `"FOLD 12:30 · BULK 2:41:00"`.
    - Width 12 gives `"FOLD 12:30"`.
    - Width 5 gives `""`.
  - `testTimeLeftRoundsUp`: `formatLeft` gives:
    - 0.2 → `"0:01"`; 0 → `"0:00"`; −5 → `"0:00"`;
    - 3599 → `"59:59"`; 3599.5 → `"1:00:00"`; 9660 → `"2:41:00"`.
  - `testLengthsReadNaturally`: 45 → `"45 min"`, 180 → `"3 h"`, 90 → `"1 h 30 min"`, 720 → `"12 h"`.
  - `testTheArrowsStepTheTime`: `adjustMinutes` gives:
    - (30,+1) → 35, (60,+1) → 75, (75,−1) → 60, (60,−1) → 55;
    - (5,−1) → 5, (1440,+1) → 1440, (1430,+1) → 1440.
  - `testTimersSurviveTheFile`: `parseTimers(formatTimers(x))` equals x for FOLD (1800, 2800) and BENCH REST (1200, 4000.0), a name with a space.
  - `testABadLineIsSkipped`: `"# gina timers\nx y\n0 50 FOLD\n1800 2800 FOLD\n"` gives one timer.

- [ ] **Step 2: Run it and watch it fail.** Run `cmake --build build -j8 2>&1 | tail -3`. Expected: a compile error (no `gina/timers.hpp`).
- [ ] **Step 3: Implement `timers.cpp`.**
  - `adjustMinutes` steps by 15 going up from 60 or more and going down from above 60, and by 5 otherwise. It clamps to 5..1440 (24 h).
  - `formatTimers` writes a `# gina timers: length_s ends_at step` header, then `<lengthS> <llround(endsAt)> <step>`.
  - `parseTimers` reads two numbers and the rest of the line as the name. It skips `#` lines, a length of 0 or less, and an empty name.
- [ ] **Step 4: Run the tests and watch them pass.** Run `cmake --build build -j8 && ./build/console/gina-test-timers`. Expected: `timers: N checks, 0 failures`.
- [ ] **Step 5: Commit.** Message: `Timers in core: the steps of a bake, three at a time, and their file`.

### Task 2: Sleep, ntfy and the setting, in core

**Files:**
- Modify:
  - `console/core/include/gina/idle.hpp` and `src/idle.cpp`: `idleStage` gains `bool _keepOn = false`;
  - `console/core/include/gina/settings.hpp` and `src/settings.cpp`: `std::string ntfy;`, the key `ntfy`;
  - `console/core/include/gina/command.hpp` and `src/command.cpp`: `Cmd::Ntfy`, `{"ntfy", Cmd::Ntfy}`;
  - `console/app/screen.cpp`: `settingsLines` `ABOUT[]`, a line for `ntfy`.
- Create: `console/core/include/gina/ntfy.hpp`, `src/ntfy.cpp`, `tests/test_ntfy.cpp` (and add them to the CMake lists)
- Test: `test_idle.cpp`, `test_settings.cpp`, `test_command.cpp`, `test_ntfy.cpp`

**Interfaces:**
- Consumes: `TimerDone` (Task 1).
- Produces:
  - `IdleStage idleStage(Phase, double _quietS, double _saverAfterS, double _sleepAfterS, bool _keepOn = false);` With `_keepOn`, it never returns `Off`.
  - `struct NtfyPush { std::string url, title, body; };`
  - `bool ntfyTopicOk(const std::string &);`
  - `NtfyPush ntfyDone(const std::string &_server, const std::string &_topic, const TimerDone &_d, const std::string &_started);`
  - `NtfyPush ntfyTest(const std::string &_server, const std::string &_topic);`
  - `Settings::ntfy`.
  - `Cmd::Ntfy`.

- [ ] **Step 1: Write the failing tests.**
  - `test_idle.cpp`, `testATimerKeepsTheScreenOn`:
    - `idleStage(Phase::WaitingForDose, 10000, 120, 300, true) == Saver`;
    - the same with saver 0 gives `On`;
    - without `_keepOn` it gives `Off`.
  - `test_ntfy.cpp`:
    - `testADoneTimerIsOnePush`: `ntfyDone("https://ntfy.sh","gina-abc",{"FOLD",1800,0,false},"14:05")` gives url `https://ntfy.sh/gina-abc`, title `FOLD done` and body `30 min, started 14:05`.
    - `testALateOneSaysSo`: the body ends `, ended while the console was off`.
    - `testATestPush`: `ntfyTest` gives title `gina` and body `a test from the kitchen`.
    - `testATopicIsLettersAndDigits`:
      - `gina-x_9` is ok; `""`, `a b`, `a/b`, `a#b`, `$(x)` and 65 letters are not;
      - a trailing `/` on the server isn't doubled.
  - `test_settings.cpp`:
    - `testEveryKeyIsInTheFile`'s count goes from 19 to 20;
    - `testTheNtfyTopicIsASetting`: `setSetting(s,"ntfy","gina-abc",e)` sets it; `"none"` clears it; `"a b"` is refused with an error; `settingValue` of an empty topic is `"none"`.
  - `test_command.cpp`: `/ntfy test` parses to `Cmd::Ntfy` with args `{"test"}`.
- [ ] **Step 2: Run them and watch them fail.** Run `cmake --build build -j8 2>&1 | grep -m3 error`. Expected: compile errors for `ntfy.hpp`, `Cmd::Ntfy`, `Settings::ntfy` and the 5-argument `idleStage`.
- [ ] **Step 3: Implement.** In `setOne`, the `ntfy` branch accepts `none` (which clears it) or a topic that passes `ntfyTopicOk`. Otherwise the error is `a topic is letters, digits, - and _, up to 64`. The ABOUT line reads `ntfy: your ntfy.sh topic, for a push when a timer ends; pick one nobody would guess, and subscribe to it in the ntfy app`.
- [ ] **Step 4: Run the whole suite and watch it pass.** Run `cmake --build build -j8 && ctest --test-dir build -j8 2>&1 | tail -3`. Expected: 100% passed. `testEverySettingIsDescribed` passes with the new ABOUT line, and the settings screen still fits at 100×30.
- [ ] **Step 5: Commit.** Message: `Core for the timer: no screen-off while one runs, an ntfy push, the ntfy setting`.

### Task 3: The screens

**Files:**
- Modify:
  - `console/app/screen.hpp`: new `View` fields;
  - `console/app/screen.cpp`:
    - `activityBody`, `timerBody` and `doneBody`, through `bodyFor`;
    - `titleRow`;
    - `footerRow`;
    - `saverScreen`;
    - the help text.
- Test: `console/app/tests/test_screen.cpp`

**Interfaces:**
- Consumes: `Timer`, `TimerDone`, `timerBar`, `formatLeft`, `formatLength` (Task 1).
- Produces these `View` fields:
  - `bool choosingActivity; int activityIndex; double activityScroll = -1.0;`
  - `bool timerMode;`
  - `bool timerList; int stepIndex; double stepScroll = -1.0;`
  - `struct StepRow { std::string name; int minutes = 0; double leftS = -1.0; }; std::vector<StepRow> steps;`
  - `std::vector<gina::Timer> timers; double wallNow = 0;`
  - `bool showDone; gina::TimerDone done; std::string doneStarted;`
  - `std::string saverTimers;`

- [ ] **Step 1: Write the failing tests.** Add a `timerList()` helper (`quiet()`, plus `timerMode`, `timerList`, and `steps` from `timerSteps()`) and an `activities()` helper. Then:
  - `testTheActivityListComesFirst`: with `firstScreen`, it contains "WHAT'S ON?", "the brew" and "the steps of a bake", and the footer has "Esc sleep".
  - `testTheTimerListShowsEachStep`, with `stepIndex = 1`:
    - it contains "WHICH STEP?", "30 min" and "45 min";
    - the footer has "time", "start" and "Esc back".
  - `testARunningStepSaysHowLongIsLeft`: `steps[1].leftS = 750` gives "30 min · 12:30 left", and the footer has "stop".
  - `testTheTimerModeHasNoScale`: `connected`, `hasReading` and `timerMode` together give a `rows[0]` with "TIMER" and no "GINA".
  - `testTheTopBarCountsDown`:
    - on `choosing()`, with FOLD ending at 750, BULK at 9660 and `wallNow = 0`, `rows[0]` contains "FOLD 12:30 · BULK 2:41:00";
    - at 60 columns it still contains "FOLD 12:30".
  - `testADoneTimerFillsTheScreen`:
    - `showDone` with `{"FOLD",1800,0,false}` and "14:05" gives `inkedRows(...) >= 5`, "is done" and "30 min, started 14:05";
    - with `late`, it says "ended while the console was off".
  - `testTheSaverShowsTheCountdowns`: `saver` with `saverTimers = "FOLD 12:30"` contains it, both in and out of Christmas.
  - In `testEveryScreenIsExactlyTheTerminalsSize`: `checkSize` on `activities()`, on `timerList()`, and on a done view with timers in the top bar.
- [ ] **Step 2: Run them and watch them fail.** Run `cmake --build build -j8 2>&1 | grep -m3 error`. Expected: unknown `View` fields.
- [ ] **Step 3: Implement.**
  - **`bodyFor`:** `showDone` comes first, then `choosingActivity`, then `timerList`, then the rest as now.
  - **The timer list:** each label is `formatLength(minutes)`, plus `" · " + formatLeft(leftS) + " left"` when the step is running.
  - **`titleRow`:**
    - with `timerMode`, it says "TIMER" in place of the scale name or GINA, and leaves out ■/·, the battery, the weight and the link;
    - the countdown text, `timerBar(timers, wallNow, room)`, goes after the weight/link part and before the garland, with the existing fit test.
  - **The footer:**
    - activity list: "choose", "Space open", Esc per `firstScreen`;
    - timer list: "choose", "←→ time", "Space start" or "Space stop", "Esc back";
    - done screen: "any key: done".
  - **The saver:** `saverTimers` goes on its own row under the info row. At Christmas it's `scene[2]`, before `still` is taken.
- [ ] **Step 4: Run the whole suite and watch it pass.** Same command as Task 2. Expected: 100% passed.
- [ ] **Step 5: Commit.** Message: `Screens for the timer: the activity list, the steps, the countdowns, the done screen`.

### Task 4: Wiring it up in the console

**Files:**
- Modify: `console/app/main.cpp`

**Interfaces:**
- Consumes: everything above.
- Produces:
  - the `--ntfy-server URL` option (default `https://ntfy.sh`), for tests;
  - the `timers` and `activity` files.

- [ ] **Step 1: Write the check script first, and watch it fail.** Write `/private/tmp/.../timer-checks.sh`, which runs `build/console/gina-console --demo --settings $D/settings --exit-after 0.8 --size 100x30` with presses. Each check greps the printed frame:
  1. `--press 0.3=esc` from the sizes: "WHAT'S ON?".
  2. Esc, down, enter: "WHICH STEP?".
  3. Esc, down, enter, down, enter: `$D/timers` has a line ending ` FOLD`, and the top bar shows "FOLD 29:5" or "FOLD 30:00".
  4. A `timers` file with `1800 1000 FOLD` (long past): the frame has "is done" and "ended while the console was off", and `$D/timers` no longer lists FOLD.
  5. The same, with `ntfy gina-check` in the settings, `--ntfy-server http://127.0.0.1:8099`, and `nc -l 127.0.0.1 8099 > $D/req &`: `$D/req` has "POST /gina-check" and "Title: FOLD done".
  6. An `activity` file holding `timer`: the first frame is "WHICH STEP?", and nothing mentions Devices.

  Run it. Expected: all six fail.
- [ ] **Step 2: Implement.** The state and the rules:
  - **The state:**
    - `activity_` (Coffee or Timer);
    - `choosingActivity_`;
    - `timerList_`, `stepIndex_` and `stepScroll_`, rolling like `sizeScroll_` in `poll()`;
    - `stepMinutes_`, from `timerSteps()`;
    - `timers_`;
    - `std::deque<TimerDone> done_`;
    - `timersPath_` and `activityPath_`, beside `historyPath_`.
  - **Startup:** read `activity` and `timers`. Every timer from `due(wallNow())` becomes a `late` done. In TIMER, open the timer list and skip `openDevices()`.
  - **Esc:**
    - COFFEE's first screen → the activity list;
    - the activity list → the screensaver if `timers_.any()` or `done_` is waiting, else `goToSleep()`;
    - the timer list → the activity list.
  - **Enter or Space:**
    - on the activity list, it opens COFFEE (`chooseSize()`, then `openDevices()` if `needsScale()`) or TIMER, and writes `activity`;
    - on the timer list, it starts or stops the chosen step and writes `timers`. `Full` says "three timers are running: stop one first".
  - **Arrows:**
    - up and down move `stepIndex_`, with `picked()` and the snow bookkeeping as on the sizes;
    - left and right call `adjustMinutes` on a step that isn't running;
    - `mayPlay()` is false on the timer list.
  - **Every `poll()`:** `due(wallNow())` pushes onto `done_`, sends the ntfy push, rewrites `timers`, and wakes for a timer: the backlight, `sleep_.wake` and `activity_.input`, but not `setLink(true)`.
  - **`admit()`:** picks the link back up if it was let go while the screen was lit.
  - **The done screen:**
    - it shows while `done_` isn't empty and the phase isn't Ready or Brewing;
    - any key or tap pops one and does nothing else.
  - **`follow()`:** pass `_keepOn = timers_.any() || !done_.empty()`. The saver's start calls `chooseSize()` only in COFFEE.
  - **`goToSleep()`:** sets `activity_ = Coffee` and writes `activity`.
  - **Brewing in `poll()`:** sets `activity_ = Coffee` and clears `choosingActivity_` and `timerList_`.
  - **`curl`:**
    - `posix_spawnp` with `{"curl","-s","-m","10","-H","Title: "+title,"-d",body,url}`, and stdout and stderr to `/dev/null`;
    - reap it with `waitpid(pid, WNOHANG)` in `poll()`, and trace a non-zero exit;
    - with no topic, send nothing.
  - **`/ntfy test`:** sends `ntfyTest`, or says "set a topic first: /set ntfy <topic>".
  - **Filling `View`:** `view()` fills the Task 3 fields. `steps[i].leftS` comes from `timers_.find`. `saverTimers` is `timerBar(...,60)`, followed by "FOLD done 04:12" for each waiting done.
- [ ] **Step 3: Run the check script, and then the suite, and watch them pass.** Expected: six "ok" and 100% passed.
- [ ] **Step 4: Commit.** Message: `The timer mode in the console: steps, countdowns, a push, and no sleep while one runs`.
- [ ] **Step 5: Deploy to the Pi** the usual way (trace first, rsync, build, ctest, restart only in phase 1 with no brew). Martin can use it from here.

### Task 5: The seasons on the new lists

**Files:**
- Modify: `console/app/screen.cpp` (`onSizes` becomes `onAList`, `addRockets`'s gate, the shaken-snow re-render, `messageRow`'s catching hint) and `main.cpp` (`mayPlay` on the activity list)
- Test: `test_screen.cpp`

- [ ] **Step 1: Write the failing tests.** Copy these three existing tests, with the view swapped:
  - `testSnowSettlesOnTheTimerList`, from `testSnowSettlesOnTheSizesWhileTheyStandStill`, with `timerList()` (and `stepIndex` in place of `sizeIndex`);
  - `testAMoveOnTheActivityListSetsOffRockets`, from `testAMoveSetsOffRocketsAtNewYear`, with `activities()`;
  - `testCatchThePresentsOnTheActivityList`, from `testCatchThePresentsAtChristmas`'s hint check.

  Also add `activities()` and `timerList()` to `testChristmasNeverCoversAWord`'s views.
- [ ] **Step 2: Run them and watch them fail.** Expected: the three new tests fail; the rest pass.
- [ ] **Step 3: Implement.** Generalise `onSizes` to `onAList` (the sizes, the activity list or the timer list; no overlay, no game). Add `standAt(View&, int)`, which sets the open list's index and sets its scroll to −1, for the shaken-snow re-render.
- [ ] **Step 4: Run the suite and watch it pass.** Expected: 100% passed.
- [ ] **Step 5: Commit, then deploy.** Message: `Christmas and New Year on the timer's lists too`.

### Task 6: The docs

**Files:**
- Modify:
  - `README.md`: a "Timer mode" section with the keys, the steps, ntfy setup (install the ntfy app, subscribe to your topic, `/set ntfy <topic>`, `/ntfy test`) and the timers file;
  - `docs/roadmap.md`: the timer is done; the recipe schedules are still to come.

- [ ] **Step 1: Write them.** Check every key and default against the code.
- [ ] **Step 2: Commit.** Message: `README: the timer mode, and how to get its push on a phone`.
