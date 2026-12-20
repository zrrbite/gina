# Timer Messages Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** A timer can carry a message, spoken after a marimba in the Danish or English voice its words suggest; names keep æ, ø, å.

**Architecture:** `console/kitchen` gains `voice` (the guess, Danish spelling, sentences) and messages on timers and their files. The console picks the sentence and voice and passes `--say=` and `--voice=` to `tools/sonos_chime.py`, which picks `speak` or `speak-da` and plays the marimba before it.

**Tech Stack:** C++17, Python 3.7 standard library, POSIX sh.

**Spec:** `docs/superpowers/specs/2026-12-20-timer-messages-design.md`

## Global Constraints

- Nothing plays on a speaker while building or checking: fakes, `--write`. (Daytime listens only when Martin asks.)
- The voice never costs the alarm (as before): any voice failure leaves the sound alone.
- Sentences: English `"<Title> is done."`, Danish `"<Title> er færdig."`; test sentences `"This is the kitchen timer."` and `"Dette er køkkentimeren."`. A message is spoken as written (Danish spelling applied when Danish).
- Message: after the first title word ending in `:`; letters (æøåÆØÅ and other UTF-8 letters), digits, spaces, `.,!?'-`; at most `MESSAGE_MAX = 100` code points.
- Title: as today plus æ, ø, å (upper-cased Æ, Ø, Å); at most 16 letters, counted as code points.
- Default voice setting `voice`: `da` | `en`, default `da`.
- Files: `<length_s> <ends_at> <title>[: <message>]`, recents `<minutes> <title>[: <message>]`; files without a message read as before.
- Danish voice files (sha256): `da_DK-talesyntese-medium.onnx` `b9271efd25f7b8494bbd28d48dd675c8c119daa284f3ee488008935f515f1241`, `.onnx.json` checked by fetching (record its sha256 in Task 1), from `https://huggingface.co/rhasspy/piper-voices/resolve/main/da/da_DK/talesyntese/medium/`.

## Review Focus

1. A message that guesses wrong because of a shared word ("i", "is", "for"): sentences of three or more words come out right. Tests with mixed sentences.
2. Old files (no message) and old recents read the same; a title with a colon can't be made. Tests.
3. A long message: Piper within 8 s. Cap at 100; time the longest on the Pi with `--write`.
4. Æ, Ø, Å: width and truncation count letters, the big font draws them, the top bar doesn't misalign. Tests in `test_huge` and `test_timers`.
5. `--voice da` with no `speak-da` installed: the sound alone, as for a missing voice. Self-test.

---

### Task 1: The marimba and the Danish voice in the speaker script and installer

**Files:** Modify `tools/sonos_chime.py`, `tools/install_piper.sh`.

**Interfaces:** Produces `SPEAK_DA = ~/.local/share/piper/speak-da`; `marimba_wav() -> bytes`; `--sound marimba|alarm|chime` (default marimba); `--voice da|en` (default en) choosing `SPEAK`/`SPEAK_DA` unless `--speak` is given.

- [ ] Self-test first (fails): the marimba is mono 16-bit at `RATE`, 1.5–3.5 s, peak under 0.8 full scale; `chime(..., sound="marimba", say=..., speak=fake, write=out)` joins the voice after it; `voice="da"` with a missing `speak-da` writes the marimba alone and returns 0.
- [ ] Implement from the prototype Martin heard (notes C5 E5 G5, 0.16 s apart, twice with 0.55 s between, partials 1/4.0/9.2 at 1.0/0.25/0.06 decaying 0.35/0.08/0.04 s, peak 0.6). `--sound` help and the docstring say so.
- [ ] Installer: fetch and check the Danish voice into `voice-da/`, write `speak-da` (as `speak`, the Danish model).
- [ ] Commit: "Sonos: a marimba instead of the beeps, and a Danish voice".

### Task 2: The voice, in `console/kitchen`

**Files:** Create `console/kitchen/include/kitchen/voice.hpp`, `src/voice.cpp`, `tests/test_voice.cpp`; add to `console/CMakeLists.txt` (sources, suite list).

**Interfaces:** Produces `enum class Voice { Danish, English }`; `std::optional<Voice> parseVoice(const std::string &)` ("da"/"en", any case); `std::string voiceCode(Voice)` ("da"/"en"); `std::string voiceName(Voice)` ("Danish voice"/"English voice"); `Voice guessVoice(const std::string &_text, Voice _default)`; `std::string danishSpelling(const std::string &)`; `std::string doneSentence(const std::string &_title, Voice)` (replaces the one in timers); `std::string spokenMessage(const std::string &_message, Voice)`; `std::string testSentence(Voice)`.

- [ ] Tests (fail to compile first):
  - `guessVoice("Nu skal I gå i skole", English) == Danish`; `("Nu skal I gaa i skole", English) == Danish`; `("Time to go to school", Danish) == English`; `("Husk madpakken til i morgen", English) == Danish`; `("Take the pizza out", Danish) == English`; `("pizza", Danish) == Danish`, `("pizza", English) == English`; `("Is it done", Danish) == English`; `("Det er tid til at lave mad", English) == Danish`.
  - `danishSpelling("Nu skal I gaa i skole") == "Nu skal I gå i skole"`; `("Koekken er faerdig") == "Køkken er færdig"`; `("AARHUS") == "ÅRHUS"`; `("Aarhus") == "Århus"`.
  - `doneSentence("COIL FOLD 3", English) == "Coil fold 3 is done."`; `doneSentence("PIZZA", Danish) == "Pizza er færdig."`; `doneSentence("KØD", Danish) == "Kød er færdig."`; `doneSentence("KOEKKEN", Danish) == "Køkken er færdig."`; `doneSentence("", English) == "A timer is done."`; `doneSentence("", Danish) == "En timer er færdig."`.
  - `spokenMessage("Nu skal I gaa i skole", Danish) == "Nu skal I gå i skole"`; English unchanged.
  - `testSentence(Danish) == "Dette er køkkentimeren."`.
- [ ] Implement; remove `doneSentence` from timers (its test moves here).
- [ ] Commit: "Kitchen: which voice a message is in, and the sentences in both".

### Task 3: Messages on timers, and æ, ø, å in names

**Files:** Modify `console/kitchen/include/kitchen/timers.hpp`, `src/timers.cpp`, `tests/test_timers.cpp`, `include/kitchen/ntfy.hpp`, `src/ntfy.cpp`, `tests/test_ntfy.cpp`.

**Interfaces:** Produces `std::string message` in `Timer`, `TimerDone`, `RecentTimer`, `TimerRequest`; `TimerStart Timers::start(const std::string &_step, int _lengthS, double _now, std::size_t *_at = nullptr, const std::string &_message = "")`; `std::string timerMessage(const std::string &)`; `constexpr std::size_t MESSAGE_MAX = 100`.

- [ ] Tests (fail first):
  - `timerRequest({"20","skole:","Nu","skal","I","gå","i","skole"})` → minutes 20, title "skole", message "Nu skal I gå i skole"; with no colon, message empty; `{"5","te:"}` → message empty.
  - `timerTitle("kød") == "KØD"`; `timerTitle("æblekage med fløde")` is 16 letters (`"ÆBLEKAGE MED FLØ"`); `timerTitle("a:b") == "AB"`.
  - `timerMessage` keeps `"Nu skal I gå i skole!"`, drops control characters and `:`, collapses spaces, cuts at 100 code points (on a letter boundary).
  - Files: a timer with a message round-trips through `formatTimers`/`parseTimers` as `"1200 5000 SKOLE: Nu skal I gå i skole"`; an old line without one reads with an empty message; recents the same; `addRecent` with the same title and a new message keeps the new one, once.
  - `due()` carries the message; the console's `TimerDone` gets it (Task 5 fills it).
  - ntfy: `ntfyDone` with a message has it as the body's first line.
- [ ] Implement: titles count and cut by code point; upper-case æ, ø, å by their UTF-8 bytes.
- [ ] Commit: "Timers: a message of their own, and æ, ø, å in names".

### Task 4: Æ, Ø, Å in the big font

**Files:** Modify `console/app/huge.cpp`, `console/app/tests/test_huge.cpp`.

- [ ] Tests (fail first): `hugeWidth("ÆØÅ", 1) == hugeWidth("AOA", 1)`; `hugeNumber("Ø", 1)` differs from `hugeNumber(" ", 1)` and from `hugeNumber("O", 1)`; `hugeWidth("KØD", 2) == hugeWidth("KOD", 2)`.
- [ ] Implement: glyphs keyed by their UTF-8 text, the string walked by code point; 5×7 Æ, Ø, Å drawn in the font's style.
- [ ] Commit: "Big font: Æ, Ø and Å".

### Task 5: The console

**Files:** Modify `console/core/include/gina/settings.hpp`, `console/core/src/settings.cpp`, `console/core/tests/test_settings.cpp`, `console/app/main.cpp`, `console/app/screen.cpp` (help), `README.md`, `tools/timer_page.py`. The voice's choice and the sentence are `kitchen::alarmVoice` and `alarmSentence` (`kitchen/voice`, unit-tested in `test_voice`); the console end to end with a fake chime in checks M1–M7, a scratch script outside the repo.

**Interfaces:** Consumes Tasks 2–4. Produces `std::string voice = "da"` in `Settings` (`/set voice da|en`).

- [ ] Tests and checks first (fail): settings parse/format `voice`; checks with a fake chime that writes its arguments:
  - M1 `/timer 1 skole: Nu skal I gaa i skole`, run out → `--say=Nu skal I gå i skole`, `--voice=da`; the start line says `Danish voice`;
  - M2 `/timer 1 pizza` with the default → `--say=Pizza er færdig.`, `--voice=da`; with `voice = en` → `--say=Pizza is done.`, `--voice=en`;
  - M3 a COIL FOLD 2 timer ended while off → `--say=Coil fold 2 is done.`, `--voice=en`;
  - M4 `/sonos test` → `--say=Dette er køkkentimeren.`, `--voice=da`;
  - M5 a recent with a message started from TIMERS brings its message;
  - M6 `/timer 1 te: Time to go to school` → `--voice=en`;
  - M7 `/timer 1 hej dk: Hello girls` → `--voice=da` (the marker over the guess), and the start line says it;
  - timer_page self-test: a line with a message gives `step` and `message`.
- [ ] Implement: `/timer` passes the message and the marker's voice to `startTimer`; the voice is the marker's, else English for a bake step, else the message's guess, else the default; `chime(say, voice)` adds `"--voice=" + code`; `pushDone` picks the sentence (bake step: English; a message: `guessVoice` and `spokenMessage`; else `doneSentence` in the default); the start line adds ` · Danish voice` when `sonos` is set; the done screen shows the message under the title if there's room; help names `/timer 20 skole: Nu skal I gå i skole` and `/set voice`; README.
- [ ] The timer checks (31) and voice checks (4) still pass, updated for `--voice=` and the Danish default.
- [ ] Commit: "Timer: messages spoken in their own language, Danish by default".
