# Battery monitor Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Holding `b` shows the connected scale's battery and the battery of any AirPods heard nearby in the last 10 minutes.

**Architecture:** The links listen to advertisements in the background, and pass on Apple manufacturer data that decodes as a proximity-pairing message, as a new `Event::Kind::Heard`. `console/core` decodes it (`gina/nearby.hpp`) and keeps one row per model for 10 minutes. `batteryScreen()` lists the rows under the scale's battery.

**Tech Stack:** C++17 (GCC 8 on the Pi, clang on the Mac), CMake, the repo's `CHECK` tests, a raw HCI socket on Linux, Core Bluetooth on macOS.

**Spec:** `docs/superpowers/specs/2026-12-08-battery-monitor-design.md`

## Global Constraints

- It only listens: no connection to, and no write to, anything but the chosen scale.
- Nothing heard goes to disk or the network. No `trace()` line, and no capture line, for a `Heard` event.
- The Gina reconnects no slower than today, and her weight stream doesn't thin out while listening.
- Rows expire 10 minutes (600 s) after a model was last heard.
- One row per model. Two identical pairs share a row (owner: acceptable).
- An unknown 0x20xx model shows as "AirPods".
- Write the decoder from the spec's table. Don't copy code from OpenPods (GPL) or other projects.
- `clang-format` before each commit. Linear history. Commit messages end with the session's attribution lines.

## Review Focus

- **A message with the lid shut** (`07 11 …`) must not make or update a row. Test in Task 1.
- **Single-battery models** (AirPods Max, most Beats) carry their level in the low nibble, with the other nibbles 0. Decoding them as two pods would show a pod at 0 %. Test in Task 1.
- **The swap bit with uneven levels.** Status bit 5 set means the low nibble is left. The owner's capture had 100/100, so a made-up uneven message has to pin it. Test in Task 1.
- **A narrow screen** (the existing `checkSize` sizes, down to 20×1) with rows heard must stay exactly the terminal's size. Test in Task 4.
- **Listening must stop before a connection attempt starts** on Linux, or the kernel's connect can fail behind a running scan. Checked by the Pi run in Task 7: reconnect time and readings per second on the `i` screen.

---

### Task 1: Decode the AirPods broadcast (core)

**Files:**
- Create: `console/core/include/gina/nearby.hpp`, `console/core/src/nearby.cpp`, `console/core/tests/test_nearby.cpp`
- Modify: `console/CMakeLists.txt` (add `core/src/nearby.cpp` to `gina_core`, and `nearby` to the core test suites)

**Interfaces:**
- Produces:
  - `struct Pods { uint16_t model = 0; bool single = false; int left = -1, right = -1, box = -1; bool leftCharging = false, rightCharging = false, boxCharging = false; };` Levels are percent, with -1 for unknown. A single-battery model's level is in `left`.
  - `std::optional<Pods> decodePods(const uint8_t *_data, std::size_t _n);` `_data` is Apple's manufacturer data **after** the company ID.
  - `std::string podsName(uint16_t _model);`

- [ ] **Step 1: Write the failing tests** in `test_nearby.cpp`:
  - `testTheOwnersAirPodsInTheirCase`: decode `07 19 01 27 20 75 aa b4 39 00 08 58 e4 e4 31 6c 3d 8e ba 40 17 62 11 25 5e 04 6d`. Expect model 0x2027, left 100, right 100, box 40, both pods charging, case not charging, `single` false.
  - `testTheFirstMessageAfterTheLidOpened`: decode `07 19 01 27 20 04 aa 94 11 00 00 10 e4 e4 31 53 7c 69 00 00 00 00 10 5e 40 5c 56`. Status bit 5 is clear (swapped) and the flags nibble is 0x9, so right is charging and left isn't.
  - `testTheLidShutSaysNothing`: decoding `07 11 06 29 20 08 31 e4 e4 5b 02 00 00 01 00 77 03 01 00` gives nothing.
  - `testTheSwapBitSaysWhichNibbleIsLeft`: the owner's message with byte 6 = 0x37. With status 0x75 (bit 5 set) that is left 70, right 30; with status 0x55 (bit 5 clear) it is left 30, right 70.
  - `testAnUnknownLevelIsMinusOne`: nibbles 0xF and 0xB give -1.
  - `testASingleBatteryModel`: model bytes `0a 20` (AirPods Max), byte 6 = 0x08 and byte 7 = 0x10. Expect `single`, left 80, charging, right -1, box -1.
  - `testNotProximityPairing`: give nothing for:
    - a first byte other than 0x07;
    - byte 2 other than 0x01;
    - a model outside 0x20xx;
    - fewer than 27 bytes.
  - `testModelNames`:
    - 0x2027 → "AirPods Pro 3";
    - 0x2014 and 0x2024 → "AirPods Pro 2";
    - 0x200A → "AirPods Max";
    - 0x2099 → "AirPods".

- [ ] **Step 2: Build and watch the tests fail.** Run `cmake --build build && ctest --test-dir build -R core_nearby`. Expected: a compile failure (no `nearby.hpp`).

- [ ] **Step 3: Implement** `decodePods` and `podsName` from the spec's byte table:
  - Accept only `d[0] == 0x07`, `d[1] == 0x19`, `d[2] == 0x01`, `n >= 27`, and model `(d[3] | d[4] << 8) & 0xFF00 == 0x2000`.
  - Nibble 0–10 is ×10 %. Anything else is -1.
  - **Single-battery models**: 0x200A, 0x201F, 0x202D, 0x2003, 0x2005, 0x2006, 0x2009, 0x200C, 0x200D, 0x2010, 0x2017, 0x2025. The level is the low nibble, or the high nibble when the low one is 0 and the high one is 1–10. Charging is flag bit 0, or bit 1 for the high nibble.
  - **Names**:

    | Model | Name |
    |---|---|
    | 0x2002 | AirPods |
    | 0x200F | AirPods 2 |
    | 0x2013 | AirPods 3 |
    | 0x2019 | AirPods 4 |
    | 0x201B | AirPods 4 ANC |
    | 0x200E | AirPods Pro |
    | 0x2014, 0x2024 | AirPods Pro 2 |
    | 0x2027 | AirPods Pro 3 |
    | 0x200A, 0x201F, 0x202D | AirPods Max |
    | 0x2003 | Powerbeats 3 |
    | 0x2005 | BeatsX |
    | 0x2006 | Beats Solo 3 |
    | 0x2009 | Beats Studio 3 |
    | 0x200C | Beats Solo Pro |
    | 0x200D | Powerbeats 4 |
    | 0x2010 | Beats Flex |
    | 0x2012 | Beats Fit Pro |
    | 0x2017 | Beats Studio Pro |
    | 0x2025 | Beats Solo 4 |
    | anything else | AirPods |

- [ ] **Step 4: Run the tests** and watch them pass (`ctest -R core_nearby`), then run the whole suite.
- [ ] **Step 5: Commit**: "Read AirPods' battery from their proximity broadcast".

### Task 2: Keep what was heard for 10 minutes (core)

**Files:** Modify `gina/nearby.hpp`, `nearby.cpp` and `test_nearby.cpp`.

**Interfaces:**
- Produces:
  - `constexpr double NEARBY_FOR_S = 600.0;`
  - `struct HeardPods { Pods pods; double t = 0.0; };`
  - `class Nearby { public: void heard(const Pods &_p, double _t); std::vector<HeardPods> recent(double _now) const; };`
  - `recent()` returns newest first, only those with `_now - t < NEARBY_FOR_S`.

- [ ] **Step 1: Tests**:
  - `testOnePairIsOneRow`: the same model heard 5 times, with alternating swap bits, gives one row with the latest levels and `t`.
  - `testTwoModelsAreTwoRowsNewestFirst`.
  - `testARowGoesAfterTenMinutes`: still there at `t + 599`, gone at `t + 600`.
- [ ] **Step 2: Watch them fail.** **Step 3: Implement.** Key the rows on the model, and drop expired rows in `heard()`.
- [ ] **Step 4: Watch them pass.** **Step 5: Commit**: "Keep the AirPods heard in the last ten minutes".

### Task 3: Advertisements keep their manufacturer data, and a passive scan

**Files:** Modify `console/app/adv.hpp`, `adv.cpp` and `tests/test_adv.cpp`.

**Interfaces:**
- Produces:
  - `Report::manufacturer`, a `std::vector<uint8_t>` holding AD type 0xFF's value: the company ID little-endian, then the data. It's empty when there's none.
  - `std::vector<uint8_t> setScanParameters(bool _active = true);`
    - Active: as today.
    - Passive: scan type 0x00, interval 0x01E0 (300 ms), window 0x0030 (30 ms), about 10 % of the radio's time. That keeps the Gina's 10 Hz stream intact.

- [ ] **Step 1: Tests**:
  - `testManufacturerDataIsKept`: a report with flags plus `1b ff 4c 00 07 19 …` gives `manufacturer` = `4c 00 07 19 …`.
  - `testAPassiveScanListensLess`: the expected bytes `01 0B 20 07 00 E0 01 30 00 00 00`; `setScanParameters()` with no argument is unchanged.
- [ ] **Steps 2–4:** watch the tests fail, implement, watch them pass. **Step 5: Commit**: "Advertisements keep their manufacturer data; a passive scan to listen with".

### Task 4: The `b` screen lists what's been heard

**Files:**
- Modify `console/app/screen.hpp` (View) and `console/app/screen.cpp`: `batteryScreen()`, and the help line for `b`.
- Modify `console/app/tests/test_screen.cpp`.

**Interfaces:**
- Consumes: `gina::HeardPods`, `gina::podsName` (Tasks 1–2).
- Produces:
  - `View::heard`: `std::vector<gina::HeardPods>`, newest first.
  - `View::heardNow`: a `double`, the time the ages are measured from.

- [ ] **Step 1: Tests**:
  - `testTheBatteryScreenListsTheAirPodsHeard`. At 80×24 with `battery = 82` and `scaleName = "GINA1379"`, and two rows:
    - AirPods Pro 3: 100/100/40, pods charging, heard 5 s ago;
    - AirPods 4: 60/70/-1, heard 250 s ago.

    The rows contain:
    - "BATTERIES";
    - "GINA1379" and "82 %";
    - "AirPods Pro 3", "left 100 %", "right 100 %", "case 40 %", "charging", "just now";
    - "AirPods 4", "left  60 %", "right  70 %", "4 min ago";
    - no "case" on the AirPods 4 row.
  - `testASingleBatteryRow`: AirPods Max at 80 % shows "AirPods Max" and "80 %", with no "left".
  - `testNothingHeardSaysHowToHearSome`: no rows. The screen is as today (the existing bar test still passes) plus the line "No AirPods heard in the last 10 minutes: open a case nearby."
  - `checkSize` with rows heard, at every size the existing test loops over.
- [ ] **Step 2: Watch them fail.**
- [ ] **Step 3: Implement.** With rows heard, follow the spec's mockup:
  - title "BATTERIES";
  - the scale row: its name padded to 16, a bar, the percent in `batteryColour`;
  - a blank row;
  - one row per pair: name padded to 16, then `left %3d %`, `right %3d %` and `case %3d %` each in `batteryColour`;
  - an unknown part is blank;
  - "charging" if any part is;
  - the age: "just now" under 60 s, else "N min ago".

  `Row::finish(cols)` cuts what doesn't fit. Without rows: today's screen plus the dim hint. Change the `b` help line to "hold: batteries: the scale's, and AirPods nearby".
- [ ] **Step 4: Watch them pass.** **Step 5: Commit**: "The battery screen lists the AirPods heard nearby".

### Task 5: Heard events reach the screen; the demo makes some up

**Files:**
- Modify `console/app/source.hpp`, `main.cpp` and `demo_source.cpp`.

**Interfaces:**
- Produces:
  - `Event::Kind::Heard` with `Event::bytes`, a `std::vector<uint8_t>`: Apple's manufacturer data after the company ID.
  - `virtual void Source::setListening(bool _listening)`, a no-op by default.
- Consumes: `decodePods`, `Nearby` (Tasks 1–2), `View::heard` and `View::heardNow` (Task 4).

- [ ] **Step 1:** `main.cpp`:
  - `case Event::Kind::Heard:` decodes the bytes and feeds `nearby_.heard(*p, e.t)`.
  - It writes no `trace()`. The capture writer's `default: continue` already skips it.
  - Fill `v.heard = nearby_.recent(_now)` and `v.heardNow = _now`.
  - `followScale()` calls `source_.setListening(!sleep_.asleep())` when that changes.
- [ ] **Step 2:** The demo pushes the owner's captured message 2 s in, and a made-up AirPods 4 (`19 20`, byte 6 0x76, byte 7 0x0F) 3 s in, as `Heard` events.
- [ ] **Step 3:** Build, run `gina-console --demo` on the Mac, hold `b`: both rows show. Run all tests.
- [ ] **Step 4: Commit**: "Heard broadcasts reach the battery screen; the demo hears two pairs".

### Task 6: The Mac link listens

**Files:** Modify `console/app/ble_source_mac.mm`.

- [ ] **Step 1:**
  - `setListening` keeps a scan with no service filter and duplicates allowed while listening is on, alongside a connection. `connect:` no longer ends it while listening.
  - In `didDiscoverPeripheral`, take `CBAdvertisementDataManufacturerDataKey`. If it starts `4c 00` and `decodePods` accepts the rest, push a `Heard` event with the rest.
  - Found events stay only for while the scale list is up.
- [ ] **Step 2:** Build, run against the real Gina on the Mac, open the AirPods case, hold `b`: the row shows. The Gina still connects.
- [ ] **Step 3: Commit**: "On the Mac the console listens for AirPods".

### Task 7: The Linux link listens, taking turns with connecting

**Files:** Modify `console/app/ble_source_linux.cpp`.

- [ ] **Step 1:**
  - Add `listening_`, `connecting_` and `scanOn_` (atomics).
  - `scanAllowed()` = `running_ && (devicesScan || listenScan)`, where:
    - `devicesScan` is today's condition;
    - `listenScan` = `listening_ && (!connecting_ || held_)`.
  - Scan parameters: active while the list is up, passive otherwise. Restart the scan when that changes.
  - The worker sets `connecting_` before `session()` and waits, up to 1 s, for `scanOn_` to drop. It clears `connecting_` when `session()` returns.
  - Reports whose manufacturer data starts `4c 00` and that `decodePods` accepts become `Heard` events.
- [ ] **Step 2:** On the Pi:
  - sync, then build and test: `cd ~/gina/build && cmake .. && nice -n 10 make -j4 && ctest`;
  - restart only when the screen is dark;
  - open the AirPods case near the Pi and hold `b`;
  - on `i`, the readings per second stay at about 10 while the Gina is connected;
  - let the Gina sleep and wake her: she reconnects as fast as before.

  If the AirPods never show, try an active scan for listening and say so.
- [ ] **Step 3: Commit**: "On the Pi the console listens for AirPods between connecting to the scale".

### Task 8: Listening while the console sleeps (separate, easy to drop)

**Files:** Modify `console/app/main.cpp`, and `ble_source_linux.cpp` if `!active_` stops listening.

- [ ] **Step 1:**
  - `followScale()` calls `setListening(true)` whatever the sleep.
  - On Linux, the scanner listens while inactive; the link is let go then.
  - On the Mac, scanning continues while inactive.
- [ ] **Step 2:** On the Pi:
  - let the console sleep;
  - open the AirPods case;
  - wake it and hold `b`: the row is there.
- [ ] **Step 3: Commit**: "Listen for AirPods while the console sleeps too (the radio is free then)".

### Task 9: Docs

- [ ] The README's keys list and anything describing `b`: what the screen shows now.
- [ ] In the spec, mark it as built and note anything found on the Pi.
- [ ] **Commit**: "Docs: the battery screen hears AirPods".
