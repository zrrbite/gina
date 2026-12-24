# Muted timers

2026-12-23. Martin: "We need to build into the timer module that you can
make timers that are muted, e.g. do not play a sound, but only notify via
ntfy".

## What it is

A timer can be muted. When a muted timer ends, the Sonos speakers are not
asked to ring or speak; the push to the phone goes out as for any timer
(high priority, so the phone rings), and the screen shows TIME'S UP as it
does for any timer. Nothing else about it differs: it counts down on the
list and in the top bar, is kept in the timers file over a restart, and
goes among the recent ones.

Not in this: a way to mute a timer that is already running, a muted step
of a bake (SOURDOUGH's steps start their timers with Enter, with no line
to type in), and a mute for everything at once (quiet hours).

> 2026-12-24: the key is in after all. Martin, with the word on the Pi:
> "instread of having to type mute, lets have a mode where you can press m
> when you start a new timer, which would indicate visaully that you're
> creating a muted/unmuted timer, and the resulting text comamnd would then
> reflect that", and "if you change your mind, you can then press m to
> mute/unmute ongoing timers". So `m` on the timer list: on NEW TIMER it
> says whether the next one is muted, shown on the entry, and Enter opens
> `/timer 25 mute `; on a running timer it flips that one, which also
> reaches a bake's step; on a recent one it changes how it will start (my
> addition, so that `m` means the same on every timer in the list). After a
> timer has started the next new one rings again: a timer that is silent
> by surprise is the worse mistake. The word still works. Of what was left
> out below, only the mute for everything at once remains.

> 2026-12-24, later: the word under the title is a mark beside it. Martin:
> "instead of a text below when we mute, lets come up with a graphical way
> to change the title of the timer we're muting". On the list a muted
> timer has a speaker with a red cross to the right of its big title, two
> glyphs of the big font; the title stays where it is, so `m` doesn't make
> it jump. One that isn't chosen is plain text, and gets the cross alone
> after its time (the Pi's console font has the multiplication sign, and
> no bell, note or speaker). Where there is no room beside the big title
> (NEW TIMER on a screen under 74 columns) the word is back under it.
> Tried and left: a
> bell struck through (a smudge at this size) and a red line through the
> title (it turns a 0 into an 8). The screen when a timer ends, the phone
> page and the push keep the word.

## Approaches

1. **A word in the timer's line** (chosen): `mute`, first or last in the
   title, as `dk` and `en` already are. It needs no new key or screen, it
   works from `/timer` anywhere and from NEW TIMER (whose Enter opens the
   same line), and a recent timer carries it.
2. **A key on the timer list** that mutes the chosen running timer. It
   would also reach a bake's step, but it is a second way in, and a key
   that silences an alarm is one to press by accident. Left out until it
   is asked for.
3. **A setting** that mutes every timer. That is quiet hours, a different
   wish: Martin asked for timers that are muted, one by one.

## Calls made

- The word is `mute` or `muted`, any case, at either end of the title,
  with the voice's word or without, in either order. In the middle of a
  title ("the mute swan") or in the message it is a word like any other.
- In the files it is ` [mute]` after the name, before ` [dk]`:
  `1200 5000 SKOLE [mute] [dk]: Nu skal I`. Read back in either order.
- It says "muted" wherever the timer is named with its length: the list
  and the recent ones (as a mark since 2026-12-24, above), the screen when
  it ends (where silence would otherwise look like a fault), the phone
  page, and the quiet push at its start
  ("30 min, done at 14:35, muted: only this phone is told").
- With no ntfy topic set a muted timer has no one to tell. It still
  starts, and the start line says so as a problem: "muted, and no phone
  is set: /set ntfy <topic>".
- The same title and minutes muted and not are one recent timer: the
  latest wins, as with a voice or a message.

## Where

`console/kitchen` (`timers.hpp`, `timers.cpp`, `ntfy.cpp`) holds the flag,
the word, the files and the push; `console/app/main.cpp` passes it along
and does not ask the speakers; `console/app/screen.cpp` labels it;
`tools/timer_page.py` reads the mark and shows it.
