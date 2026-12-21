# Sonos playlists on MUSIC: design

2026-12-21. A short design for a small change, on top of
`2026-12-20-music-design.md`.

## Why

MUSIC lists the Sonos favorites, and only one is saved. Martin asked whether
playlists they make in Sonos would show up too, and when told that a
playlist made in the Sonos app is a separate list that MUSIC doesn't read:
"yes, add the sonos playlists too".

## Goals

- MUSIC's list and `/music` show the Sonos playlists after the favorites,
  in the order the speakers give them, numbered on from the favorites.
- Choosing one, by its number or by words of its name, plays it as a
  favorite plays: on the `sonos` speakers, grouped, the queue replaced.
- What MUSIC and `/music` say names playlists too.

## Non-goals

- Making or changing playlists from the Pi.
- Telling favorites and playlists apart on the big list: the name is what
  is looked for.

## Approaches

The speakers' local websocket, which the alarm and MUSIC already use, has a
`playlists` namespace: `getPlaylists` lists the household's playlists (`id`
and `name` always, `trackCount` maybe) and `loadPlaylist` plays one on a
group, taking `action` and `playOnCompletion` as `loadFavorite` does
(docs.sonos.com, Playlists). Asked from the Pi on 2026-12-21, the speakers
answered `getPlaylists`, with none saved yet.

1. **One list: the favorites, then the playlists.** Chosen; it is what was
   offered and agreed to. The script's `list` prints both, numbered on, and
   `play` finds either. The console already shows `list`'s lines and plays
   by number, so only its words change.
2. A heading between the two on the screen. The big font's list has no
   headings, and nothing is lost without one.
3. Saving each playlist as a favorite in the Sonos app instead. That works
   today with no change, but it is the step this change does away with.

## Decided along the way (my calls)

- A playlist's service, in `list`'s third column, is `Sonos playlist`.
- A playlist the speakers say has no songs is listed but not played: "<name>
  has no songs yet". Loading it would replace the queue with nothing and
  stop what is playing, and the docs don't say what an empty one does. A
  playlist whose song count the speakers leave out is played.
- When the speakers refuse `getPlaylists`, the favorites still list and play.
- With neither: "no Sonos favorites or playlists yet: save one in the Sonos
  app".
- A name's tabs and line breaks become spaces in `list`'s lines, for
  favorites too, so a line is always one favorite or playlist.
