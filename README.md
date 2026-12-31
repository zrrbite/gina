# gina

Reverse engineering the Bluetooth Low Energy protocol of the
[Goat Story Gina Smart](https://goat-story.com/products/gina-coffee-maker)
coffee maker, so it can be driven by an app other than the official one.

## Status

Early, but probably most of the way there. Reading weight works, the units
are worked out, and `gina-console` (below) shows a live brew from it. The
official app's features (dose, ratio, water target, brew timer) look like
app-side logic on top of the weight stream, so a new app may need nothing
more. Two of the four custom characteristics are still unexplained.

| | |
|---|---|
| Weight stream, ~10 Hz | understood |
| Grams from raw counts | understood (calibration factor read from the device) |
| Battery level | understood (standard characteristic) |
| Tare, ratio, brew timer | done in the app; no device commands found |
| Calibration against a known weight | probably a write to `…1523`; not yet captured |
| `…1524`, `…1525` | unknown, possibly unused |

- [docs/protocol.md](docs/protocol.md): the protocol as far as it is known,
  with a confidence label on every claim
- [docs/notebook.md](docs/notebook.md): dated record of each experiment
- [docs/app-notes.md](docs/app-notes.md): running notes on the app: what it's
  for, tare, calibration done in the app
- [docs/iphone.md](docs/iphone.md): making an iPhone app: accounts, getting it
  onto a phone, and what it can do in a power cut
- [docs/scales.md](docs/scales.md): other Bluetooth scales that could stand in
  for the Gina: how each one talks, how well it fits the console, and which
  to buy first
- [scale-board/](scale-board/README.md): a design for a kitchen scale of our own
  with no display or buttons: anyone can read it, a paired phone controls it
- [zrrbite/gramma](https://github.com/zrrbite/gramma): the repo where a proof of
  concept of a Bluetooth scale is being built (private for now)
- [docs/brew-profiles.md](docs/brew-profiles.md): draft brew profiles for the
  app (pour-over, immersion and hybrids using the Gina's valve) and their format
- [captures/](captures): raw data the notebook refers to

## gina-console

A full-screen terminal brew display, macOS for now: live weight from the
Gina, a brew timer, a band that goes yellow, green or red against the target,
and the brew profiles. It is C++17. The brewing logic (`console/core`) has no
OS dependencies, so it can move to an STM32 display later. The terminal side
(`console/app`) is built on termio and textkit from the bullet-ble repo, the
way that repo's roasting console is.

```sh
cmake --preset debug && cmake --build --preset debug && ctest --preset debug
cmake --preset sanitize && cmake --build --preset sanitize && ctest --preset sanitize  # the same, under the sanitizers

build/console/gina-console              # live: asks which scale, the first time
build/console/gina-console --demo       # a pour-over brew, no Gina needed
build/console/gina-console --replay captures/2026-11-28-handson.csv --speed 4
build/console/gina-console --log captures/<name>.csv   # record the raw stream too
build/console/gina-console --demo --date 2026-12-31T23:58  # New Year's Eve, now
```

ctest runs the Python tools' own `--selftest`s too, when there is a Python 3.7
or later. They use fakes: nothing plays and nobody is asked.

**On Linux** (the office Pi runs it) the build needs the kernel's Bluetooth
headers (`libbluetooth-dev`) and nothing else: the console speaks GATT over an
L2CAP socket, with no D-Bus and no root. Listing the scales in range needs one
capability, `CAP_NET_RAW` ([console/pi/README.md](console/pi/README.md),
"Choosing a scale"). Without it, name the scale by its address:

```sh
build/console/gina-console --address XX:XX:XX:XX:XX:XX --touch
```

**Which scale.** The first live start shows the compatible scales in range;
the arrows and Space pick one, and it is the scale from then on. Later,
`d` brings the list back to choose another; the scale in use stays connected
meanwhile and isn't on the list, and Esc keeps it. A sleeping scale shows up when
it wakes. The console knows three kinds: the Gina, the Decent Scale, and any
scale with Bluetooth's standard weight service. Only the Gina has been tried
on the real thing ([docs/scales.md](docs/scales.md)).

For the screen timeout to switch the backlight off rather than just blank
the screen, the console's user needs write access to it:
[`console/pi/90-gina-backlight.rules`](console/pi/90-gina-backlight.rules)
gives it to the `video` group (install steps in the file).

**Building it needs a bullet-ble checkout** next to this repo
(`../bullet-ble.git`, or `-DGINA_BULLET_DIR=<path>`). That repo is private for
now, so the console builds only where bullet-ble is. Without it,
`cmake --preset debug -DGINA_CONSOLE=OFF` builds and tests the core, the
kitchen and the Python tools, and GitHub does that on every push and pull
request ([`tests.yml`](.github/workflows/tests.yml)).

| Key | |
|---|---|
| Space | the next thing. Before a brew: the coffee is in. It locks as the dose, or, if it went on before the scale was zeroed, the scale zeroes again and the brew goes on without one. With `auto-start` off it then starts the clock. In a brew: a profile step is done, or a free brew has drained and the clock stops (not in a brew's first 10 seconds, so a double press can't end it). On SCALE: tare. |
| Enter | the same as Space |
| `t` | tare (not while the clock runs). Off the brew screen, the scale's weight is in the title row, beside the battery, so the scale can be tried and zeroed without starting a brew |
| `p` / `c` | profiles, a rolling list (↑ ↓ and Enter pick one, or its number) / config (the settings) |
| `k` / `d` / `i` | from any screen: calibrate the scale against a known weight / choose the scale from the ones in range / telemetry (link, battery, counts per kg, readings a second) |
| `b`, held | batteries, for as long as the key is down: the scale's, and any AirPods heard nearby in the last 10 minutes (left, right and the case, and whether they're charging). AirPods say their battery to everyone while their case is open, so the console only listens, and keeps nothing. With none heard, the scale's figure and a bar across the whole screen. The title row has only a small bar. The scale's is green, yellow under 50 % and red under 30 %; a level from before the console last let go of her is grey (a low one stays red), and `b` says how old it is. [Design](docs/superpowers/specs/2026-12-08-battery-monitor-design.md) |
| `h` (or `?`) | help: every key and command |
| `v` | verbose: every word on the brew screen, or back to just the numbers |
| ↑ ↓ | choose on a list: what's on (coffee, the timer, baking, music or the scale), who is brewing, the size, a timer, a recipe, SOURDOUGH's or PIZZA's line |
| ← → | on the timer list, NEW TIMER's time; on SOURDOUGH, the flour (50 g) and the water (1 %); on PIZZA, the line chosen (a ball, 5 g, 1 %, the next rising, a step of a share); on MUSIC, quieter and louder. At Christmas, before a brew (the size screen, or a finished brew's): the catching game below. Otherwise the same as ↑ ↓ |
| Esc | back: close what's open, cancel a command, or, before the clock runs, one screen back. On coffee's first screen: up to WHAT'S ON? (coffee, the timer, baking, music or the scale); there, sleep (screen off, the Gina let go), or the screensaver while a timer runs. A size chosen after that starts a new brew: coffee locked before is let go and weighed again |
| Backspace | on the timer list, remove a running timer or a recent one, or stop the stopwatch; on SOURDOUGH, remove the running step |
| `m` | on the timer list, mute: on NEW TIMER, whether the next one is muted; on a running timer or a recent one, whether that one is |
| `/` | a command: `/tare`, `/start`, `/stop`, `/profile [n\|name]`, `/settings`, `/set <key> <value>`, `/check <g>`, `/calibrate [g]`, `/timer <minutes> [mute] <title> [dk\|en][: message]`, `/stopwatch [name]`, `/flour <g>`, `/water <%>`, `/ntfy test`, `/sonos test`, `/music [n\|name\|stop\|louder\|quieter]`, `/quit` |
| a tap (`--touch`) | the same as Space |

There's no `q` to quit: on the Pi's keyboard a stray one would end a
colleague's brew. `/quit` does it.

**The screen is quiet by default.** It shows the numbers only: the weight
(coffee brown while it's weighed, then the water in yellow, green or red
against the target), a band across the whole width that shrinks with
what's left to go (coffee, then water; all green on target, all red over),
and under it, big, the clock on the left with the dose under it and what's
left on the right (`30g` to go, `OK` on target, `+10g` over), and one key
for what comes next (`Space brew`, `Space stop`).
The clock turns green when a brew finishes inside `finish-goal`. `v` shows
every word: what to do, the target and the goals beside the clock, and the
console's messages. A typed `/command` is answered on either screen. The
screensaver switches back to the quiet screen, so a stray `v` doesn't stay
on. While the clock runs the quiet screen moves: a stripe of light sweeps
across the big digits, and a dim swirl turns behind them, faster as the
water goes in faster. On a list the chosen entry has a sheen of its own:
a shade of grey, darker in its middle, crossing its letters at a slant
every three seconds. (White on white letters, as it first was, doesn't show
on the Pi's 16-colour console.)

**Who is brewing can come first** (`/set guide on`; off by default, and
then every brew starts at the sizes). With it on, every brew starts with
two names in big letters: **Barista**, which is the numbers and nothing else, and **Wife**,
the guide for someone who doesn't make coffee. The list starts on Barista.
The guide asks "HOW MUCH COFFEE?" on the size screen and says what each
size amounts to ("one big mug"), then shows a card per step before the
scale matters (boil the water, weigh the beans, grind, the filter, rinse
it), Space for the next and Esc for the one before. The brew screen then
says in a sentence what to do at each moment: add the coffee, pour gently
to 50 g, wait until 0:45, pour on to the target, stop. The wording is in
`console/core/src/guide.cpp`.

**Then the size.** Before every brew the screen offers five sizes
as a rolling list: the `water` setting (250 g), half as much again (375 g),
twice it (500 g) and three times it (750 g), each with the coffee it takes
(15-16 g, 22.5-24 g, 30-32 g, 45-48 g), and RATIO. The chosen one sits in the middle, big, and the list
rolls to it. The arrows choose, Space or Enter confirms, and the brew screen follows with those targets. After a finished
brew, Space or Enter brings the choice back for the next one, and so do the
screensaver and the screen timeout. If the water just goes in, the brew
starts anyway, at the size last chosen, and the brew screen comes up over
whatever else was open (help, the settings). A size is that much water,
whatever the coffee weighs: on 250 g the target is 250 g with 15 g of
coffee, 18 g (an updose) or 16 g in a wet filter that weighs 20 g. More
coffee makes the brew stronger, not bigger. RATIO is the other way round:
the water follows the coffee weighed, 125 g for every 7.5 g (15 g asks for
250 g, 16 g for 267 g, 20 g for 333 g); until the coffee is weighed it
shows 250 g, and its coffee guidance is the first size's 15-16 g. The time
goals follow the water. The size sets a free brew's amounts; a profile
brings its own. [Design](docs/superpowers/specs/2026-12-11-size-is-water-design.md)

A brew goes like this. Tare, add the coffee, and it locks once the scale has
been steady for 2 s, with a tick if it is 15–16 g. The clock then starts by
itself when water arrives (`/set auto-start off` makes that a keypress).
Coffee added after the lock is still coffee: the clock starts on the first
2 g, but if the weight then sits still short of 20 g past the dose, that was
a spoonful more, and the clock goes back to waiting with the dose at what
settled (under 2 g more, the dose just follows it). A pour gets past 20 g,
and from there on it is water, through the bloom's wait too. If
the coffee went in before the tare, Space brews anyway: the water counts from
the coffee, and the dose goes into the history as unknown. And if nobody
presses anything, the pour itself starts the brew. Weight that climbs more
than 20 g past where it last sat still, gradually rather than all at once
(a cup set down doesn't count), is water going in. The clock is backdated
to its first 2 g, and coffee that sat still before it becomes the dose.
Settings live in `~/.config/gina/settings`.

**The chase.** Under the weight's band runs a thinner one, the time left to
have all the water in. The two start at the same length and shrink together,
so the longer one is the one behind. The last stretch of the time, green, is
the window to aim for, `pour-goal` (1:45-2:00): the water should run out while
the time is in it. The word under the grams says it too: `to go, 1:03 left`,
`to go, 0:05 late`, and then `on target at 1:52`. Once the water is in, the
chase stands: green for on time, yellow for early, red for late. A free brew
and the pour-over profile have it; an immersion goes in at once.

**The game.** All the water in within `pour-goal` sets off fireworks. Landing
on the target at any other time gets a short show, two bursts. The pour goal is
the same for every size. The time to finish the brew, `finish-goal`, is for
250 g; a bigger brew gets as much more as it has more water (375 g:
4:30-4:53; 500 g: 6:00-6:30; 750 g: 9:00-9:45). Every finished brew goes into
`~/.config/gina/brews.csv`, and the title bar keeps the count and the
on-time streak. A finished brew also shows the best run and the pour
closest to the goal.

**The screensaver** (after `saver-after` minutes, 2; not while a timer
runs, nor over a recipe in its first 20 quiet minutes) follows the season.
From 25 November to New Year's Day it is a Christmas scene: the snowy
forest every screen has then, with three reindeer walking across in front
of it, each stopping now and then to graze, and Santa's sleigh over it all
every 45 seconds. Up to 26 December its sky says MERRY over CHRISTMAS in
the big letters, red and green with snow on top, right of the star: Santa
flies in front of the words, and the snow falls behind them. Then the
banner wears a garland too, its baubles changing colour once a second and,
up to the 26th, "Merry Christmas" in its middle where there's room, and
every screen gets a Christmas of its
own behind it: snow falling, a forest of snow-covered pines along the
bottom, about half of them with a star on top blinking on a timer of its
own and, in December, the day of the month in a red bauble on one of the
tall ones, the next one along each day like an advent calendar; stars twinkling all over the sky above, and every 45 seconds Santa's
sleigh across the sky, Santa in his red hat with his sack of presents behind
him, three reindeer and Rudolph out in front on red traces hung with gold
bells. The reindeer gallop, legs reaching forward, swinging under and
pushing back, each a step behind the one in front, so a wave runs down the
team from Rudolph. A red light glows on and off in front of Rudolph's nose,
and gold stardust trails the sleigh, fading to white as it falls away. The
first time it goes left to right along the top, then each time its own way
and at a height of its own. Where words are in his way he goes through a wormhole:
in at a swirling mouth on one side of them and out of the one on the other,
a reindeer at a time, so for a moment the team is on both sides. Each time
he goes over he drops a present from his sack, which falls from under the
sleigh and lands on the snow in front of the trees, wrapped differently each time and
never in front of the day's bauble. Five seconds after one lands it opens, and a
toy jumps out and sits in the box: a squishy cat, a rubber duck, a mouse,
a robot, a teddy, a squishy fish, a frog or a bunny, a different one each
time. A minute after it lands it goes, toy and all, in a sparkle, so no
more than two lie there at once. A sixth of the way across the sky shines
the star the three wise men follow, over a stable on the snow with an empty
manger in it. It grows brighter every day of December, each day one of its
rays a cell longer or four more slanting ones, from a small `-*-` on the
first to its brightest on Christmas Eve, rays nine cells either side, a
long tail and white tips. On the 20th the wise men, crowned in gold and
robed in red, green and purple, come into sight from the east on their
camels, one after another in from the right, and ride a little nearer each
day, plodding as they go. On the 23rd Mary and Joseph come to the stable,
Mary in blue, and on Christmas Eve the baby Jesus lies in the manger between
them in a gold halo, in a beam of the star's light, the wise men off their
camels and side by side at the stable. From then on, every half minute, the star bursts: it
flares and spins, rings of light sweep out from it across the sky, and a
shower of gold falls down its beam onto the manger. Santa's presents
land clear of the stable, and the reindeer graze behind it. From the
12th to the 23rd, every four minutes, a family comes for their Christmas
tree: a father with an axe, a mother and two children walk in from the
right to one of the pines. He chops it down, the snow shaking off it at
each blow, the children cheer as it falls, and they carry it off home
between them, leaving a stump. Once in every
three minutes a blizzard blows up for most of a minute: three times the snow,
falling faster and blown sideways in gusts, and the stars gone behind it.
On the size screen snow settles on the numbers while the list stands still,
a flake at a time, then a layer, then drifts, and an arrow shakes it off:
it flies off the sides and falls. It all keeps
to the open space: never on a word or a digit, never in the gap between two
words, and a tree, a reindeer or a present whole or not at all. The rest of the year it is the time of day in big
digits, bouncing around the screen.

It doesn't change overnight: from 20 December Christmas sees a rocket go up
now and then, one every two minutes or so on the 20th and a few more each
day, one every fifteen seconds or so by the 26th.

**New Year** (27 December, when Danes may set off fireworks, to New Year's
Day) is Christmas with fireworks: the same scene on every screen and on
the screensaver, and rockets going up over it, a trail rising and a ring
of sparks bursting in red, yellow, green, cyan, magenta or orange. A
trickle by day, more in the evenings; on New Year's Eve more and more
through the evening until the sky is full from two minutes to midnight to
a quarter past, then fewer and fewer through New Year's Day. Moving the
sizes, or who's brewing, up or down sets off three rockets, beside the
list on either side and over it. Rockets keep to the open space like the
rest of Christmas, go up behind the trees, and the snow falls around them.

On New Year's Eve and New Year's Day the fireworks also spell HAPPY NEW
YEAR: a rocket for each letter, its sparks flying out into the shape of it,
each letter a colour of its own, glittering for a while and then falling. It
starts on New Year's Eve at four, every other minute, every minute from
eleven, and on the stroke of midnight, one after another until a quarter past;
then every minute until two and every five through the day. The screensaver
has room for the big letters; a screen with a list on it gets smaller ones
where they fit, or none, and a brew none. So that nobody misses it, the screen
doesn't go dark that night: from six until two it stays on the screensaver,
and a dark one comes on, `sleep-after` or not. The Gina is let go of as ever.

**The theme.** `theme` says what the screens dress for: `seasonal` (the
default) goes by the calendar, Christmas from 25 November to New Year's
Day with a rocket now and then from the 20th and New Year's fireworks from
27 December; `christmas` keeps Christmas
all year without them, `new-year` keeps it with as many rockets as late on
New Year's Eve, and `none` keeps the clock. On the settings
screen (`c`) ← and → go through them, and the choice is saved. A settings
file from before the theme says `saver = seasonal` or `saver = clock`;
it still reads, as `seasonal` or `none`. To see a day before it comes,
`--date 2026-12-20` (or `2026-12-31T23:58`) starts the clock there.

**Catch the presents.** At Christmas, before a brew, ← or → brings a
reindeer out onto the snow, and the screen gives way to a game: Santa comes
over three times in a row, throwing presents ahead of him and behind, and
the arrows move the reindeer to catch them on its back. Each catch shows
`+1`; what it misses lies on the snow. The round ends with the score and the
best ever (kept in `~/.config/gina/catch-best`). Esc stops it, and so does a
brew starting. ↑ and ↓ do nothing during a round: the sizes are hidden
behind it. The size screen says so over the footer.

**The timer.** Not coffee: timers and a stopwatch. Esc from the sizes goes
up to WHAT'S ON?, and TIMER opens TIMERS, laid out like a phone's timers:
the running ones first, their countdowns big; then NEW TIMER, a time of
your own; then STOPWATCH; then the recent ones in grey. The steps of a
bake are BAKING's (below). ↑↓ choose, ← → change NEW TIMER's time (a minute
at a time up to 10, 5 up to an hour, 15 above), Enter or Space starts a
recent one. On NEW TIMER, Enter opens the line to type its name (`/timer 25 `
is filled in; Enter alone calls it TIMER). A time typed there is the one
meant: `80`, or `6:00 bulk`, the way to a time the arrows step over. A timer
just started is where the cursor goes, wherever it lands in the list, and
an Enter in the next moment doesn't remove it. A running timer has no
pause: Enter or Backspace on it removes it; Backspace on a recent one takes
it off the list. `/timer 40 oven` starts one with a title of your own from anywhere.
A title is up to 16 letters, æ, ø and å among them. After a colon comes a
message for the speakers to say instead of the name: `/timer 20 skole: Nu
skal I gaa i skole`; `da` (or `dk`) or `en` as the title's first or last
word picks the voice for that one timer (`/timer 10 da foccacia`, `/timer
20 skole dk: …`, `/timer 25 pizza en`), and the start line says the
voice it will be ("SKOLE started: 20 min · Danish voice"). See "The alarm
says which timer, or what it's for" below.
`mute` as the title's first or last word makes a muted timer (`/timer 20
mute pizza`, `/timer 20 skole dk mute`): when it ends the speakers stay
silent and the push to the phone is all there is, besides the screen. On
the list it has a speaker with a red cross beside its big time, and when
it isn't the chosen one the cross alone after its time; the same among
the recent ones (Enter on one starts it muted again). The screen when it
ends says "muted", and it stays muted over a restart. With no phone set
(`/set ntfy <topic>`) the start line says so.
When any timer's end doesn't get through to the phone, it is tried again for
about ten minutes, and the screen that says it ended says so too.
`m` does it without typing. On NEW TIMER it puts the speaker and cross
beside NEW TIMER (the next one will be muted), and Enter then opens the
line with it written in (`/timer 25 mute `); once that timer has started,
the next new one rings again. On a running timer `m` mutes or
unmutes it where it stands, a bake's step among them, and on a recent one
it changes how that one will start. The footer says which `m` will do.
STOPWATCH, under NEW TIMER, counts up instead, to time a whole bake: Enter,
type its name (`dough`), Enter, or `/stopwatch dough` from anywhere. One at
a time, not one of the three; it sits at the top of the list and first in
the top bar (`DOUGH +2:14:05`), goes on through a restart and past a day,
and Enter or Backspace on it stops it, with its total on the screen and,
quietly, on the phone (`DOUGH: 26 h 14 min`). Up to three run at once, the same title twice if need be, and
their countdowns are in the top bar on every screen, coffee's too, and on
the screensaver. The timer needs no scale.

When one ends, the screen wakes and shows it, big, until any key; the Gina
isn't picked up for it. One nobody has seen doesn't keep the screen on: the
screensaver and `sleep-after` come as ever, and the key that wakes it finds
the ended timer still there. While a timer or the stopwatch runs, the screen
stays as you left it: it never goes off, and the screensaver doesn't come on
by itself (Esc on WHAT'S ON? still puts it up). The countdown is in the top
bar, and in the season the snow falls behind it: screensaver enough. The Gina
is still let go after `saver-after` minutes, as she is under the screensaver
(`saver-disconnect`), so a long timer doesn't flatten her battery; a key or a
tap brings her back. A recipe on the screen (SOURDOUGH or PIZZA) holds it the
same way without a timer, for 20 minutes after the last key or tap (or weight
moving on the Gina, while she is still connected): long enough to weigh the
dough out before the screensaver hides it. Running and recent timers are kept
in `~/.config/gina/timers` and `recent-timers`, so a restart picks them up;
one that ended meanwhile is shown as having ended while the console was off.
The console starts in the mode it was last in (`~/.config/gina/activity`).

**Baking.** BAKING, on WHAT'S ON?, opens WHAT ARE WE BAKING?: SOURDOUGH,
PIZZA and DOUGHS (the phone's, below). SOURDOUGH works out a loaf in baker's percentages: type the
flour in grams and the water in percent, and the water in grams, the
sourdough (20 % of the flour) and the salt (2 %) follow, rounded to the
gram. The recipe stays in view on a line under the headline:
`500 g flour · 375 g water · 100 g sourdough · 10 g salt`.
At Christmas the snow settles on the list. A number that changes keeps the
snow over what is still its top (83 to 81: all of it on the 8, two columns
of it on the 1), throws the rest off, and starts bare where its top is new.
Everything is a share of the flour typed; the sourdough's own flour and
water aren't counted. On FLOUR or WATER, ← → change it (to the next 50 g,
a percent at a time) and Enter types it; `/flour 650` and `/water 78` work
from any screen but PIZZA. Under them, the steps: PREFERMENT (20 min), FIRST STRETCH
(30 min), COIL FOLD (an hour, as often as it takes) and COLD RETARD. Enter
on a step starts its timer, an ordinary one, among TIMERS' and in the top
bar, with the push and the alarm, though not among the recents. One step
at a time: starting any step replaces the one running, so a step can be
skipped (a lively levain needs no PREFERMENT) and a fold done early starts
the hour again. The folds are numbered, so the alarm says `COIL FOLD 3`;
Backspace on a running step removes it, and a fold removed isn't counted.
When a step's alarm is put away, SOURDOUGH opens on the next step, so it's
one press away. COLD RETARD ends the bake, and a fold still running with
it: no timer, the fridge doesn't ring. A bake with no step for 12 hours
ends by itself. The recipe and the bake under way are kept in
`~/.config/gina/sourdough`.

PIZZA goes the other way, from the dough to the flour: so many balls of
such a weight, at a hydration. ↑↓ choose a line and ← → change the one
chosen:

| Line | ← → | From, to |
|---|---|---|
| BALLS | a ball | 1 to 20 |
| WEIGHT | 5 g | 100 to 500 g |
| WATER | 1 % | 50 to 100 % |
| RISING | the next of its three | SOURDOUGH (liquid sourdough), DRY YEAST (instant dry yeast), HYBRID (both) |
| SOURDOUGH | 1 % | 5 to 50 %; starts at 20 %, in the hybrid at 30 % |
| DRY YEAST | 0.05 %, and 0.01 % below 0.1 % | 0.05 to 1 %; starts at 0.3 %, in the hybrid at 0.2 % |
| SALT | 0.1 % | 1.5 to 4 %; starts at 3 % |

Only what the rising uses is on the list (SOURDOUGH has no DRY YEAST line),
and each rising remembers its own shares: the hybrid's sourdough is not
SOURDOUGH's. The numbers are as big as the screen allows whatever the
rising is called; its name is drawn a size smaller where it has to be. The
recipe stays in view on the line under the headline, as SOURDOUGH's does:
543 g flour, 337 g water, 163 g sourdough, 1.1 g dry yeast and 16 g salt
is four balls of 265 g at 62 %, the hybrid. As on SOURDOUGH, everything is
a share of the flour weighed, and the sourdough's own flour and water
aren't counted: the flour is the dough divided by one plus all the shares.
WATER's line says what that comes to in the dough, counting the sourdough
as half flour and half water: `water · 355 g · 65 % counting the
sourdough`. The dry yeast is given to a tenth of a gram, and under a gram
to a hundredth (`0.39 g`, the little a two-day dough takes). Enter, Space
and a tap do nothing there, so a floury hand on the screen changes no
recipe.
`/flour` and `/water` are SOURDOUGH's: typed on PIZZA they change nothing,
and the answer names the arrows. It has no steps: a timer for the dough is TIMER's, or `/timer` from any
screen. The recipe is kept in `~/.config/gina/pizza`, a line a value
(`balls = 4`, `salt = 3.0`, `hybrid dry yeast = 0.20`).

**A push to your phone.** A timer that ends also goes to the phone through
[ntfy](https://ntfy.sh), over the internet, not Bluetooth (the Pi's
Bluetooth is the Gina's). Install the ntfy app, subscribe to a topic of
your own on ntfy.sh, and `/set ntfy <topic>` on the console; `/ntfy test`
sends one to try it. A timer that starts sends a quiet one too ("FOLD
started", "45 min, done at 14:35"), so the phone shows what runs and until
when; the one at the end rings (high priority: through Focus on an iPhone,
not through silent mode). The topic is the only secret: anyone who knows it can
read and post to it, so pick one nobody would guess (`kitchen-timer-` and some
random letters). The push is sent by `curl` and never holds the screen up;
a failed one is said on the screen and written to the trace.

**An alarm on the speakers.** A timer that ends also rings Sonos speakers
(not a muted one, above):
`/set sonos Kitchen, Living Room` (the names the Sonos app gives them, a
comma between) or `/set sonos all`; `/sonos test` plays it. The alarm is
three rising notes struck like a marimba, twice (about 2 s), played over
whatever is on, the music turned down for it and not stopped:
an audio clip on the speaker's local websocket (port 1443), the way Home
Assistant announces, not AirPlay, which would stop the music. It plays at
the speaker's own volume. `tools/sonos_chime.py` does it (standard library,
Python 3.7, the Pi's): it makes the sound, serves it on a port of its own
for the seconds the speakers take to fetch it, and finds the speakers on the
Wi-Fi by name, so a new address doesn't lose them. The console runs it
without waiting; a failed one is said on the screen. Run it by hand to see
why: `tools/sonos_chime.py --speakers Kitchen`; `--sound alarm` plays the
old alarm clock's beeps, `--sound chime` Sonos's own chime.

**The alarm says which timer, or what it's for.** After the notes a voice
says the timer's name, "Pizza is done.", or the message typed after a
colon: `/timer 20 skole: Nu skal I gaa i skole` says "Nu skal I gå i
skole" (a keyboard without æ, ø and å can type aa, ae and oe; the voice
gets the letters, the screen and the files keep what was typed). The voice
is Danish or English: `da`, `dk` or `en` as the name's first or last word
says which (`/timer 10 da foccacia`, `/timer 25 pizza en`), never a
message's first word, "en" being Danish too; without it a message's
language is guessed, æ, ø or å or its small words ("er", "og", "skal"
against "the", "and", "you"), and the start line says the guess ("SKOLE
started: 20 min · Danish voice") so a wrong one can be put right before it
rings. A name alone is said in `/set voice en` or `da`, English unless set
(no need to type "is done": `/timer 10 focaccia` says "Focaccia is done.");
SOURDOUGH's steps in English always, their names being. `/sonos test`:
"This is the kitchen timer.". The message is on the screen under the name when it ends,
in the push to the phone, and kept with a recent timer.
It's [Piper](https://github.com/rhasspy/piper), a voice that runs on the Pi
itself, the American `en_US-lessac-medium` and the Danish
`da_DK-talesyntese-medium`; `sh tools/install_piper.sh` puts them in
`~/.local/share/piper`, every file checked against its checksum.
Piper's ready-made program wants a newer C library than the Pi's Debian 10,
so the script gives it Debian 11's in its own folder; nothing else uses
them. The voice is made while the speakers are looked for: on the Pi it
takes about 2 s and looking about 1.5 s, so the alarm comes about half a
second later than without it. Without Piper (on the Mac, say), or if it
fails or takes over 8 s, the notes play alone; run by hand, the script says
why. To hear it without the speakers:
`tools/sonos_chime.py --say "Oven is done." --write /tmp/oven.wav`
(`--voice da` for the Danish one), which saves the clip and asks no
speaker.

**The phone's doughs.** DOUGHS, the third line of WHAT ARE WE BAKING?, shows
the iPhone app's doughs, in the app's own stages: NOW is the bread under way
and any dough out of the fridge or in the oven, WAITING the ones in the
fridge, BAKES the ones that are over. ↑↓ choose and Space opens one: the
proofing box's temperature through it as a graph, the range the dough wants
between two dotted lines, the steps and the hours under it (a pause in the
fridge on the way is one mark, `fridge 8 h 37`, not a stretch of the graph:
the box says nothing of the dough then), then the
countdown of a running step, how far the bulk has come, and what is known of
the bake (bulk, folds, the box, the fridge, the oven). There ← → go to the
other doughs, and Space or a tap goes round them; Esc is back. Nothing can be
changed here: the phone has the buttons. `tools/doughs.py` reads what the app
left with the timers' page (`phone-now.json`, `phone-bakes.json` in
`~/.config/gina/`), asks the proofing box for the newest minutes of the bread
under way, and words all of it; the console asks it every 30 s while DOUGHS is
up. The bread under way is as new as the app's last visit to the kitchen's
Wi-Fi with a change to tell; its countdown is the timer's own.

**Music.** MUSIC, on WHAT'S ON? after BAKING, plays the Sonos favorites and
playlists on the speakers the `sonos` setting names, grouped so they play
together; no phone needed while baking. It opens WHAT ARE WE PLAYING?, the
favorites in the Sonos app's order, then the playlists made in the Sonos
app, and then STOP: ↑ ↓ choose, Enter (or Space, or a
tap) plays the chosen one or stops the music, ← → make it quieter and
louder, 5 at a time. A favorite is anything saved as one in the Sonos app,
a YouTube Music playlist, an album or a radio station: save it there once
and it's on the list the next time MUSIC opens. A playlist made in the
Sonos app is there too, with no need to save it as a favorite; one with no
songs yet is listed but not played, as loading it would stop the music.
If something is saved or deleted in the Sonos app while MUSIC is open,
Enter still plays the one on the screen, found by its name, or says it
has gone. The login stays with Sonos;
the console only asks the speakers to play what is saved, so YouTube Music
itself isn't browsed. From any screen, `/music` opens the list, `/music 2`
or `/music jazz` plays one (by its number, or the first whose name holds
the words), and `/music stop`, `/music louder`, `/music quieter` and
`/music next` do the rest. A timer's alarm still plays over the music, the
music turned down for it. `tools/sonos_music.py` does it, on the speakers'
local websocket as the alarm does (standard library, Python 3.7), and the
console never waits for it: what the speakers answer is shown when they
do. By hand: `tools/sonos_music.py --speakers "Kitchen, Living Room" list`,
then `play 2`, `stop`, `louder`; `--selftest` checks it against a fake
household, and plays nothing.

**Scale.** SCALE, last on WHAT'S ON?, is the weight and nothing else: in
grams to a tenth, in the big digits, from whatever scale the console is
connected to (the Gina, or any other it knows; the demo's under `--demo`),
named in the top bar with its battery. Space, Enter or a tap zeroes it, as
do `t` and `/tare`; Esc goes back. Nothing weighed there is coffee: no dose
locks and a pour doesn't start a brew, so a bowl can be filled with water
or flour. Once SCALE is left, what is on the scale is where the next pour
starts from, and `/start` on SCALE starts a brew. With no scale connected it
says what the link is doing, not the last weight, and `d` chooses one.
[Design](docs/superpowers/specs/2026-12-21-scale-mode-design.md)

**The weather.** `/set weather Odense` (a town as
[Open-Meteo](https://open-meteo.com)'s place search knows it, or
`55.40,10.39`) puts the temperature outside and the kind of weather at the
right of the top bar, `5° · overcast`, on every screen: after the profile
and the brews in coffee, alone on the kitchen screens. It takes only room
nothing else wants, so a timer, the weight and the link's status keep
their place. `tools/weather.py` asks Open-Meteo (no key; DMI's model over
Denmark) when the console starts and every 15 minutes, with the town's
coordinates rounded to about a kilometre; a reading more than an hour old
goes. The town stays in the settings file, on the Pi. After `/set
weather`, the message line says where the weather is for (`weather for
Odense, South Denmark, Denmark: 5° · overcast`), or why there is none; if
the search found another town of that name first, give `lat,lon`. By hand:
`tools/weather.py Odense`; `--selftest` checks it without the network.

**The proofing box.** `/set proofing kitchen-mac.local` (the computer that
serves the box's temperature, and `:port` if it isn't 8081) puts the
temperature where the dough is rising in the top bar, before the weather:
`proof 26.9°`, and in yellow `proof 24.2° cold` or `proof 28.6° warm` when it is out
of the range the box's server gives. A sensor that says what can't be is `proof
sensor fault`, and one that has said nothing for a minute `proof silent`; half
an hour of that, or a server that doesn't answer for two minutes, and it goes
from the bar. Like the weather it takes only room nothing else wants.
`tools/proofing.py` asks every 20 seconds, over the home Wi-Fi only. If the
sensor's dock is plugged into the Pi itself, with its server running there,
it is `/set proofing localhost`. After `/set proofing` the message line says
what came, or why nothing did. By hand: `tools/proofing.py kitchen-mac.local`.
While a bake is under way and the box has been below its range for ten
minutes, the phone gets a push (`PROOFING BOX too cold`, `24.6°, below 25° for
10 min`), to the same ntfy topic as the timers', and once for each time it gets
cold. Above its range for ten minutes is told the same way (`PROOFING BOX too
warm`, `28.6°, above 28° for 10 min`): fresh hot water can do that. Before
that, at the first reading of 27°, comes a word in time (`PROOFING BOX at 27°`,
`27.0° now: above 28° is too warm`), once until the box has been back at 26.5°. A bake is SOURDOUGH's here, until COLD RETARD, or one on the phone whose
steps ring here too: while a step's timer runs, and half an hour after it
rang. The phone's STARTER and PIZZA RISE count as well, while they run. In all that time ten minutes
without a temperature is a push too (`PROOFING BOX no readings`), which says
whether the computer doesn't answer, the sensor is silent, or a wire may be off.
[Design](docs/superpowers/specs/2026-12-26-proofing-box-design.md)

**The timers and the brew on the phone.** `tools/timer_page.py` serves a page
with the stopwatch, the running timers and the recent ones, counting, and above
them the brew under way, in the iPhone app's look, at
`http://raspberrypi.local:8080` on the home Wi-Fi (in Safari: Share → Add to
Home Screen, and it opens like an app). It reads the console's files and
only shows them; starting and stopping stay on the console. On the Pi it
runs as its own service, `console/pi/gina-timers.service`. The brew under way
(`/brew.json`, for the page and the iPhone app) is what the console writes to
`/dev/shm/gina-brew`, in memory, four times a second while it has the scale
(`--live-file`).
`python3 tools/timer_page.py --selftest` checks it.

**The screen timeout.** After `sleep-after` minutes unused the backlight goes
off and the console lets go of the Gina, to save her battery. On the Pi it
then checks that the link is really down, and ends it if not
(`console/pi/README.md`, "Without bluetoothd"). A key or a tap
wakes it, and does nothing else. Not while a timer or the stopwatch runs,
and with SOURDOUGH or PIZZA up only after 20 quiet minutes (see the timer
and Baking above).
A brew left 10 quiet minutes ends as abandoned.

**Checking the scale.** Tare with the Gina empty, put a known weight on, and
`/check 209` says how far off it reads (logged to `checks.csv`).
`/calibrate 209` sets a local factor from it. The Gina is never written to.

**The calibration screen** does the same a step at a time: `k` (or
`/calibrate` with no weight). Empty the scale and Space zeroes it; put
the known weight on and type what it weighs (it offers the weight used last
time), and the screen shows the known weight over what the scale reads and
how far off that is; Space sets the factor, saved in the settings and used
from then on. `r` there goes back to the scale's own factor.

The office Pi runs it from boot; see [console/pi/README.md](console/pi/README.md).

## Tools

Python scripts using [bleak](https://github.com/hbldh/bleak), tested on macOS.
They only read and subscribe; none of them writes to the device.

```sh
python3 -m venv .venv
.venv/bin/pip install -r tools/requirements.txt

.venv/bin/python tools/scan.py                 # find the Gina (30 s scan)
.venv/bin/python tools/dump_gatt.py            # print the GATT table, listen 15 s
.venv/bin/python tools/log_session.py --duration 300 --out captures/<name>.csv
```

On macOS the terminal app needs Bluetooth permission the first time.

## Prior art

[djgrant/coffee-app](https://github.com/djgrant/coffee-app) found the service
and the weight characteristic first.
