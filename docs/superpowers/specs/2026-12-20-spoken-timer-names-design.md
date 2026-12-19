# Spoken timer names

Design, 2026-12-20. Martin approved it as proposed ("Go a head and build
it").

## Intent

When a timer ends, the speakers play the alarm clock's beeps. With several
timers running, the beeps don't say which one. Martin: "the sound should
say which timer it is". So after the beeps, a voice says it: "Coil fold 3
is done", "Oven is done".

## What Martin decided

- **A voice, not a different sound per timer:** only words can tell OVEN
  from PIZZA.
- **Piper,** a natural voice that runs on the Pi, over espeak-ng's robot
  ("go with piper").
- **Nothing plays while it's built** ("DO NOT PLAY SOUNDS, people are
  sleeping"). Every test is silent; the first real one waits for his word.

## Goals

- The beeps as today, then the timer's name and "is done", once. The name
  is said as a word, not spelled: `COIL FOLD 3` is said "Coil fold 3 is
  done." `/sonos test` says "This is the kitchen timer."
- The voice never costs the alarm: if Piper isn't there, fails, or takes
  longer than 8 seconds, the beeps play alone and the error output says why.
- No later than today: the voice is made while the speakers are looked for
  (both about 2 s on the Pi).
- A silent way to check it on the Pi: `--write FILE` makes the clip and
  saves it, and talks to no speaker.
- Piper installs from a script in the repo, every file checked against a
  checksum, so it can be done again after a reinstall.

## Non-goals

- Upgrading the Pi's OS. Piper's ready-made program wants a newer C library
  than the Pi's Debian 10 (2.29 against 2.28); it gets its own, Debian 11's,
  in its folder, and nothing else on the Pi uses them.
- A voice on the Mac (it plays the beeps alone, as today), other languages,
  choosing the voice from the console, saying it twice.

## Approaches

- **Picked: Piper on the Pi, run by `tools/sonos_chime.py`, the voice
  joined after the beeps into the one clip the speakers fetch.** The
  speakers already fetch our WAV; this makes it longer.
- Recordings made beforehand: can't say a title typed on NEW TIMER.
- Sonos has no speech of its own; Home Assistant's would be a second system.
- espeak-ng from the Pi's own sources: works without borrowed libraries,
  but Martin chose Piper's voice.

## How

- **`tools/install_piper.sh`:** into `~/.local/share/piper` (or
  `$PIPER_DIR`), on the Pi's 32-bit ARM only. It fetches, checks and unpacks:
  - Piper 2023.11.14-2 for armv7l, from Piper's GitHub releases;
  - Debian 11's `libc6` (2.31-13+deb11u11), `libstdc++6` and `libgcc-s1`
    (10.2.1-6), from deb.debian.org;
  - the voice `en_US-lessac-medium` and its `.json`, from Piper's voices on
    Hugging Face.
  A file already there with the right checksum isn't fetched again. It
  writes `speak`: text on standard input, a WAV to the path it's given,
  through the borrowed C library's loader.
- **`tools/sonos_chime.py`:** `--say TEXT`, `--speak CMD` (default
  `~/.local/share/piper/speak`), `--write FILE`. The voice is started in a
  thread before the speakers are looked for, given 8 s, then joined after
  the beeps with a short pause; a voice at another sample rate is resampled
  to the alarm's. Standard library only, Python 3.7, as now.
- **The console:** `chime` passes `--say` with the sentence: the timer's
  title with only its first letter capital, then " is done.". The sentence
  is made in `console/kitchen` and tested there.

## Left to the builder

The pause between the beeps and the voice; the wording of the error lines.
