# Sonos playlists on MUSIC Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** MUSIC and `/music` list and play the Sonos playlists, after the favorites.

**Architecture:** `tools/sonos_music.py` asks the speakers for the favorites and then the playlists, numbers them as one list, and plays either kind with its own load command. The console shows the script's lines as before; only its words change.

**Tech Stack:** Python 3.7 standard library; C++17, CMake, the repo's own `CHECK` tests.

**Spec:** `docs/superpowers/specs/2026-12-21-sonos-playlists-design.md`

## Global Constraints

- Python 3.7, standard library only. The self-test touches no network and plays nothing.
- Kitchen code goes in `console/kitchen`, not the coffee code.
- Nothing is played on the real speakers to test this; the fake household is the test.
- Docs and tests use made-up names and addresses, never the household's.

## Review Focus

- An empty playlist (`trackCount` 0): nothing is sent to the speakers, not even the regrouping, and the reply says so; a missing count plays.
- Speakers that refuse `getPlaylists`: `list` and `play` of a favorite work as before, and a number past the favorites says how many there are.
- Only playlists, no favorites: numbered from 1, and `play 1` loads the playlist.
- The same words in a favorite's and a playlist's name: the favorite, first on the list, plays.
- A tab or a line break in a name: one line per item still, the console's parse intact.

---

### Task 1: The design and the plan

**Files:** Create `docs/superpowers/specs/2026-12-21-sonos-playlists-design.md`, `docs/superpowers/plans/2026-12-21-sonos-playlists.md`.

- [ ] **Step 1: Commit**

```bash
git add docs/superpowers && git commit -m "Sonos playlists on MUSIC: the design and the plan"
```

### Task 2: The script lists and plays the playlists

**Files:** Modify `tools/sonos_music.py` (the docstring, `favorite_for`, `play`, `run`'s `list`, `Fake`, `selftest`).

**Interfaces:**
- Produces: `list`'s lines, `<n>\t<name>\t<service>`, the favorites first, then the playlists with service `Sonos playlist`; `play <n>` and `play <words>` over that one list. Task 3 relies on the numbering only.

- [ ] **Step 1: Write the failing self-test cases.** `Fake` gains `playlists = [{"id": "P1", "name": "Christmas Baking", "type": "playlist", "trackCount": 24}, {"id": "P2", "name": "Empty One", "type": "playlist", "trackCount": 0}]`, answers `playlists:1 getPlaylists` with `{"version": "1", "playlists": [...]}` (or, with `no_playlists`, `ERROR_UNSUPPORTED_NAMESPACE`), and `loadPlaylist` on a group like `loadFavorite`. Cases:
  - `list` → the three favorites, then `4\tChristmas Baking\tSonos playlist`, `5\tEmpty One\tSonos playlist`.
  - `play 4` → `playing Christmas Baking on Kitchen and Living Room`; one `loadPlaylist`, body `{"playlistId": "P1", "playOnCompletion": True, "action": "REPLACE"}`; no `loadFavorite`. `play baking` → P1 too.
  - `play 5` → `(1, "Empty One has no songs yet\n")`, and no `setGroupMembers` or `loadPlaylist` asked. `trackCount` None → played.
  - `no_playlists`: `list` → the three favorites, exit 0; `play 2` → Jazz; `play 4` → `no favorite or playlist 4: there are 3`.
  - No favorites: `list` → `1\tChristmas Baking\tSonos playlist`, `2\tEmpty One\tSonos playlist`; `play 1` → P1. Neither: `list` → `(0, "")`; `play 1` → `no Sonos favorites or playlists yet: save one in the Sonos app`.
  - A playlist `Jazz Classics` with favorite `Jazz for Dinner`: `play jazz` → favorite 7.
  - A playlist named `"Bake\tand\nchill"` → listed as `Bake and chill`.
  - The leader moved during `play 4`: `loadPlaylist` asked of `10.0.0.1`, then `10.0.0.2`.
  - The old cases' words: `no favorite or playlist 9: there are 5`, `no favorite or playlist called polka`, `no favorite or playlist called -5 jazz`.

- [ ] **Step 2: Run it to see it fail**

Run: `python3 tools/sonos_music.py --selftest`
Expected: an `AssertionError` on the first `list` case (four and five missing).

- [ ] **Step 3: Implement.** `saved(home) -> list` of `{"kind", "id", "name", "service", "tracks"}`, the favorites then the playlists (`Refused` from `getPlaylists` → none); `favorite_for` → `choose(items, words)` with the new words; `play` refuses an item with `tracks == 0` before any regrouping, then sends `loadFavorite` or `loadPlaylist`; `list` prints `saved`'s items, tabs and line breaks (`\t`, `\r`, `\n`) in a name or a service turned to spaces.

- [ ] **Step 4: Run it to see it pass**

Run: `python3 tools/sonos_music.py --selftest`
Expected: `ok`

- [ ] **Step 5: Commit**

```bash
git add tools/sonos_music.py && git commit -m "Music: the Sonos playlists, after the favorites"
```

### Task 3: The console and the README say playlists

**Files:** Modify `console/app/screen.cpp` (`activityBody`, `musicBody`, the help's `/music` line), `console/app/tests/test_screen.cpp`, `console/kitchen/include/kitchen/music.hpp` (comments), `README.md` (**Music.**).

**Interfaces:**
- Consumes: Task 2's numbering; nothing new to parse.

- [ ] **Step 1: Write the failing tests.** In `test_screen.cpp`: `testWhatsOnHasMusic` checks `your Sonos favorites and playlists`; `testTheMusicListWhileLooking` checks `asking the speakers for the favorites and playlists`; `testNoFavoritesSaysHowToSaveOne` checks `No Sonos favorites or playlists yet` and `Save a favorite or make a playlist in the Sonos app`; `testAMusicProblemShows` checks the new empty line is absent; `testHelpHasMusic` checks `the Sonos favorites and playlists`.

- [ ] **Step 2: Run them to see them fail**

Run: `cmake --build build -j8 && ./build/console/test_screen`
Expected: failures in the five tests above, nothing else.

- [ ] **Step 3: Change the words** in `screen.cpp` to those the tests name; the comments in `music.hpp` and `screen.cpp` name playlists; the README's **Music.** says a playlist made in the Sonos app shows after the favorites, with no need to save it as one.

- [ ] **Step 4: Run them to see them pass**

Run: `cmake --build build -j8 && ctest --test-dir build -j8`
Expected: all suites pass.

- [ ] **Step 5: Commit**

```bash
git add console README.md && git commit -m "MUSIC: the words say playlists too"
```
