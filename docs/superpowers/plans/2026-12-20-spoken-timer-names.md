# Spoken Timer Names Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** After the alarm's beeps, a Piper voice on the speakers says which timer ended ("Coil fold 3 is done.").

**Architecture:** `tools/sonos_chime.py` makes the voice with a `speak` command (installed by `tools/install_piper.sh`) while it looks for the speakers, and appends it to the alarm WAV it already serves. The console passes the sentence, made by a tested function in `console/kitchen`.

**Tech Stack:** Python 3.7 standard library, POSIX sh, C++17.

**Spec:** `docs/superpowers/specs/2026-12-20-spoken-timer-names-design.md`

## Global Constraints

- Nothing is played on a speaker while building or checking: tests use fakes, `--write` on the Pi.
- The voice never costs the alarm: missing, failing, or over `VOICE_TIMEOUT_S = 8.0` s, and the beeps play alone, with a line on standard error; the exit status is the speakers' as today.
- Sentences: `"<Title> is done."` with only the first letter capital; `/sonos test` says `"This is the kitchen timer."`.
- Pinned files (sha256):
  - `piper_linux_armv7l.tar.gz` `c6946fcd57c705ed1d4666ea880f80ba0bbbd14de62ecbdd13460baf3bac8e37`, from `https://github.com/rhasspy/piper/releases/download/2023.11.14-2/`
  - `libc6_2.31-13+deb11u11_armhf.deb` `2b8a57429fd1999ae15c144a09a37a2c37a02ec1c5a5e07eded65455934e3b08`, from `http://deb.debian.org/debian/pool/main/g/glibc/`
  - `libstdc++6_10.2.1-6_armhf.deb` `879258df2ac36d9733df014c5a5443944e1a5c4ba9a7eebe5dd28547b4ebb541` and `libgcc-s1_10.2.1-6_armhf.deb` `4cfff89c7f492090c5988298f9f9419d3464d294c43883800a2ed55676581d26`, from `http://deb.debian.org/debian/pool/main/g/gcc-10/`
  - `en_US-lessac-medium.onnx` `5efe09e69902187827af646e1a6e9d269dee769f9877d17b16b1b46eeaaf019f` and `.onnx.json` `efe19c417bed055f2d69908248c6ba650fa135bc868b0e6abb3da181dab690a0`, from `https://huggingface.co/rhasspy/piper-voices/resolve/main/en/en_US/lessac/medium/`
- The public repo names no house details (no host names, addresses or speaker names beyond the examples already there).

## Review Focus

1. A `speak` that hangs: the alarm still goes out within about 8 s more than today. Self-test with a fake that sleeps.
2. A voice at another sample rate (a "low" Piper voice is 16 kHz): joined without changing the alarm's pitch. Self-test.
3. A title of several words: passed as one argument, never through a shell. Check V2.
4. `--write` must not touch the network: no speaker is found or asked. Self-test runs it with no network use.
5. On the Mac, with no `speak`, chiming behaves exactly as before. Self-test.

---

### Task 1: The voice in `sonos_chime.py`, and its installer

**Files:** Modify `tools/sonos_chime.py`; create `tools/install_piper.sh`.

**Interfaces:**
- Produces, in `sonos_chime.py`: `VOICE_TIMEOUT_S = 8.0`; `SPEAK = os.path.expanduser("~/.local/share/piper/speak")`; `voice_wav(text, speak=SPEAK, timeout_s=VOICE_TIMEOUT_S) -> (bytes | None, str)` (the WAV, or None and why); `joined(alarm, voice) -> bytes` (the alarm, `PAUSE_S = 0.4` of silence, the voice at the alarm's rate); `chime(wanted, host=None, sound="alarm", say=None, speak=SPEAK, write=None) -> int`; flags `--say`, `--speak`, `--write`.
- `speak` contract: text on standard input, writes a WAV to its one argument, exit 0.

- [ ] **Step 1: Self-test additions (they fail: no `voice_wav`, `joined`).** In `selftest()`, with a temp directory and small fake `speak` scripts written there (`#!/usr/bin/env python3`, making a WAV with `wave`):
  - a fake that writes 0.5 s at 22050 Hz: `voice_wav("Oven is done.", fake)` gives bytes and `""`; `joined(alarm_wav(), it)` is mono 16-bit at `RATE`, its length the alarm's + `PAUSE_S` + 0.5 s (±1 frame), and its first `len(alarm)` frames equal the alarm's;
  - a fake at 16000 Hz, 0.5 s: joined length still alarm + pause + 0.5 s at `RATE` (resampled, not sped up);
  - a missing command: `(None, why)` with `why` naming it; a fake that exits 1: `(None, why)`; a fake that sleeps 5 s with `timeout_s=0.5`: `(None, why)` within 2 s;
  - `chime("all", say="Oven is done.", speak=fake, write=path)` returns 0, writes the joined clip, and makes no socket: run it with `socket.socket` replaced by one that raises;
  - `chime(..., write=path)` with a missing `speak` writes the alarm alone and returns 0.
  Run: `python3 tools/sonos_chime.py --selftest` → fails (`NameError`).
- [ ] **Step 2: Implement** `voice_wav` (subprocess with the text on stdin, a temp file for the WAV, `timeout_s`), `joined` (16-bit mono; nearest-sample resampling to `RATE`; a voice that isn't 16-bit mono is skipped with a reason), and in `chime`: start the voice in a thread first; `write` builds the clip and writes it before any network use; otherwise join after `find_hosts`. The docstring and `--help` say what `--say`, `--speak`, `--write` do.
  Run: `python3 tools/sonos_chime.py --selftest` → `ok`.
- [ ] **Step 3: `tools/install_piper.sh`**, `set -eu`, as the spec's How says; `uname -m` other than `armv7l` exits 1 with a line saying only the Pi's 32-bit system is set up. Check: `sh -n tools/install_piper.sh`; on the Mac it exits 1 with that line.
- [ ] **Step 4: Commit** `tools/sonos_chime.py tools/install_piper.sh`: "Sonos: a voice after the alarm says which timer it is (Piper)".

### Task 2: The console says which timer

**Files:** Modify `console/kitchen/include/kitchen/timers.hpp`, `console/kitchen/src/timers.cpp`, `console/kitchen/tests/test_timers.cpp`, `console/app/main.cpp` (`chime`, `pushDone`, `Cmd::Sonos`), `README.md` (the speakers paragraph). Check script `/private/tmp/claude-501/s/943487332177/scratchpad/voice/checks.sh`.

**Interfaces:**
- Produces: `std::string kitchen::doneSentence(const std::string &_title)` in `timers.hpp`; `bool chime(const std::string &_say)` in the console.

- [ ] **Step 1: The test** `testTheSpeakersSayWhichTimer` in `test_timers.cpp`: `doneSentence("COIL FOLD 3") == "Coil fold 3 is done."`, `doneSentence("OVEN") == "Oven is done."`, `doneSentence("") == "A timer is done."`. Run `cmake --build build -j8 --target kitchen-test-timers` → fails to compile.
- [ ] **Step 2:** implement `doneSentence`; the suite passes.
- [ ] **Step 3: Checks** with a fake chime command that writes its arguments, one a line, to a file:
  - V1: a `COIL FOLD 3` timer ended while off, `sonos = Kitchen` → the file has `--say` then `Coil fold 3 is done.`;
  - V2: a two-word title, `/timer 1 pizza two`, waited out with `--exit-after` → one argument `Pizza two is done.` (titles are already cleaned to letters, digits, - and spaces, and the command is run without a shell);
  - V3: `/sonos test` → `This is the kitchen timer.`.
  They fail before Step 4.
- [ ] **Step 4:** `chime(const std::string &_say)` appends `"--say", _say`; `pushDone` passes `doneSentence(step)`; `/sonos test` passes the test sentence. README: the speakers paragraph says a voice follows the beeps, installed with `tools/install_piper.sh`, and the beeps alone without it. Suite and V1–V3 pass; the timer's 31 checks still pass.
- [ ] **Step 5: Commit**: "Timer: the speakers say which timer ended".
