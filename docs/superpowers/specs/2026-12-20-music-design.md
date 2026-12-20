# Music from the console: design

2026-12-20. A short design for a small change.

## Why

While baking, Martin is already at the kitchen screen with dough on their
hands. They want to put on music from there, on the same Sonos speakers the
timers use, without fetching the phone. What gets played is made in advance:
"start some premade things".

## Goals

- `/music` lists the Sonos favorites, numbered.
- `/music 2` or `/music fantasy` plays one: by its number, or the first
  favorite whose name holds the words, any case.
- It plays on the speakers the `sonos` setting names, grouped so they play
  together. `all` means every speaker.
- `/music stop` stops it. `/music louder` and `/music quieter` change the
  volume by a step. `/music next` skips to the next track.
- MUSIC is a menu item after BAKING on WHAT'S ON?, as Martin asked ("This
  gives us another menu item after baking, music"). It opens the favorites
  as a list, the same as `/music` alone.

## Non-goals

- Browsing the YouTube Music library from the Pi. Sonos holds that login,
  and a favorite carries what is needed to play it.
- Making favorites. That is done once per playlist in the Sonos app.
- A "now playing" line, presets kept on the Pi, or music from the phone
  page.
- YouTube Music itself. Martin expects to want it later ("We'll prolly have
  to integrate with youtube music at some point"), so it goes on the
  roadmap.

## Anti-goals

- The console waiting on the network. Like the chime, the music commands
  run beside it and answer when they are done.
- Music stopping an alarm. A timer's clip still plays over the music,
  turned down, as it does today.
- Any sound while this is built and tested. The tests use a fake speaker.
  The first real play happens when Martin says so.

## Constraints

- Python 3.7, standard library only: the Pi's (Raspbian Buster).
- The speakers' local websocket (port 1443), the one `sonos_chime.py`
  already uses. A command for a group goes to the speaker that leads it.
  Another speaker answers `groupCoordinatorChanged` with the leader's
  address.
- The repo is public: no speaker names beyond the docs' Kitchen and Living
  Room, and no addresses or ids from the real household.
- Kitchen code stays out of the coffee code.

## Approaches

1. **Sonos favorites, by command (picked).** `/music` with a number, a
   name, or stop, louder, quieter or next. The smallest build, and favorites
   are made in the app Martin already has.
2. **Presets kept on the Pi.** Each names a favorite, rooms and a volume.
   More control, but each preset is more setup than saving a favorite.
3. **A music screen with single keys.** Fewer keystrokes with doughy
   hands. It can be added on top of 1 later.

Martin asked for my pick ("Go with your feeling"): 1. Their menu item
then takes the best of 3: the list is a screen of its own, worked with
the arrows.

## The design

- **`tools/sonos_music.py`**, beside the chime script. It uses that
  script's search for speakers and its websocket.
  - Its form: `sonos_music.py --speakers "Kitchen, Living Room" list |
    play <number or words> | stop | louder | quieter | next`.
  - It prints one line, or the numbered list. It exits 0 when it did what
    was asked and 1 when it couldn't, with the reason as that line.
  - `--selftest` checks it against a fake speaker.
- **Play** groups the named speakers, then loads the favorite on the
  group with play on.
- **Louder and quieter** change the group's volume by 5 and say the new
  level.
- **MUSIC on WHAT'S ON?** (my calls on how it works, after Martin's menu
  item):
  - Below BAKING: `MUSIC`, "your Sonos favorites".
  - It opens WHAT ARE WE PLAYING?, a list like WHICH SCALE?: the
    favorites' names in big letters, then STOP.
  - Up and Down choose. Space, Enter or a tap plays the chosen one, or
    stops the music on STOP. Left and Right make it quieter and louder.
    Esc goes back to WHAT'S ON?.
  - Each time it opens, it asks the speakers for the favorites. It says
    it is looking until they answer. With none saved, it says how to save
    one in the Sonos app. If the speakers can't be reached, it says why.
  - Like TIMER and BAKING, the console comes back to it after a restart.
- **The console's `/music [what]`** runs the script without waiting.
  - `/music` alone opens the MUSIC list.
  - The rest answer on the message line when the script ends, as an error
    when it failed.
  - With no `sonos` setting, it says to name the speakers first.
- **Help** gets a `/music` line and still fits the kitchen screen.
- **The README** describes it, and how to save a favorite.

## Later

The outside temperature and the weather in the top bar, which Martin asked
for while this was being planned, have a design of their own.

## Left to the builder

The words of each line, and how the console collects the script's output.
A pipe or a file both work, as long as the screen never waits. Also which
other spellings to accept (`pause`, `up`, `down`, `skip`), and the step if
5 turns out too small.
