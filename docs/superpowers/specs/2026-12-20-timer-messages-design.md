# Timer messages, in Danish or English

Design, 2026-12-20. Martin approved it as proposed ("The second one is fine,
and then go ahead with your plan").

## Intent

An alarm says "Pizza is done." in an American voice. Martin's household
speaks Danish, and some alarms are reminders, not food: "Nu skal I gå i
skole". So a timer can carry a message of its own, and each alarm is spoken
in the language it's written in: "each time we send something to the
speakers". The beeps before the voice were "like an alarm clock"; a softer
sound takes their place.

## What Martin decided

- A timer can have a free message, spoken instead of "… is done.".
- The voice is guessed from the message, Danish or English. He'll write
  sentences, not single words ("lets try to guess").
- The second of three sounds he heard on the Kitchen speaker, the marimba
  (three rising notes, twice), replaces the beeps.
- Æ, ø and å in names, though the kitchen keyboard can't type them ("keep
  your idea").
- A marker that says the voice outright, after he heard the old console
  read Danish in English: "Maybe just add a dk/en thing to the timer
  text". The last word before the colon, or of the name: `/timer 20 skole
  dk: Nu skal I gå i skole`, `/timer 25 pizza en`. It decides; the guess is
  for a timer without one. Not the message's first word: "en" is Danish
  too ("en pizza"). Then the first word as well, and `da` as well as `dk`:
  "Can we make a one off message that doesnt follow the default? like
  /timer 10 da foccacia".

## Goals

- `/timer 20 skole: Nu skal I gå i skole`: SKOLE on the screen for 20
  minutes, then the marimba and "Nu skal I gå i skole" in the Danish voice.
  Without a colon, as today, in the default voice.
- The guess: æ, ø or å is Danish; else the more of each language's small
  common words wins ("er", "og", "skal", "nu" against "is", "the", "to",
  "you"); a tie is the default. Words both share ("i", "in", "for", "time")
  count for neither.
- Danish typed on an English keyboard: "aa", "ae" and "oe" count as Danish
  words' letters, and the Danish voice is given "å", "æ" and "ø" for them.
  Piper's Danish voice reads "gaa" as "g-a-a" (checked: `ɡˈaa` against
  `ɡˈɒ`).
- A default voice, `/set voice en` or `da`, English unless set: for names
  without a message ("Pizza is done.") and `/sonos test` ("This is the
  kitchen timer."). It was Danish at first; after "foccacia" was said in
  Danish, Martin: "default alarm message is english".
- SOURDOUGH's steps keep the English voice, their names being English
  ("Coil fold 3 is done.").
- Starting a timer says which voice it will get: "SKOLE started: 20 min ·
  Danish voice", when speakers are set.
- The message is kept with the timer (its file, the recents), so a recent
  SKOLE brings its message; the phone's push and countdown page show it.
- Æ, ø, å kept in names, drawn in the big font, counted as one letter each.
- The installer adds the Danish voice, checksum-pinned.

## Non-goals

- Other languages; choosing the voice per speaker.
- Typing æ, ø, å on the kitchen keyboard (a remote from the Mac comes
  later and can).

## Approaches

- **Picked: the console decides the language and the sentence; the speaker
  script is told which voice.** The console already makes the sentence and
  shows what it starts, so it's where the guess can be shown and tested.
- The script guessing: it would have to be told the message anyway, and
  the screen couldn't say the voice.
- A language chosen by hand per timer: Martin chose the guess.

## How

- `console/kitchen`: a new `voice` part (the guess, the Danish spelling,
  the sentences), and timers that carry a message: in `Timer`,
  `TimerDone`, `RecentTimer`, and their files as `<title>: <message>` (a
  title never holds a colon). A message keeps letters, æøå among them,
  digits, spaces and `.,!?'-`, at most 100 letters, so Piper makes it
  within its 8 s.
- `tools/sonos_chime.py`: `--voice da|en` picks `speak` or `speak-da`;
  `--sound marimba`, the default; `alarm` and `chime` stay.
- `tools/install_piper.sh`: the Danish voice and `speak-da`.
- `console/app/huge.cpp`: letters looked up whole, not byte by byte; Æ, Ø
  and Å drawn.
- `tools/timer_page.py`: reads `<title>: <message>`.

## Left to the builder

The word lists; the marimba's exact notes, from the prototype Martin heard;
where the message shows on the done screen and the phone page.
