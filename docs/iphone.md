# Gina on an iPhone

How to make an iPhone app, get it onto a phone, and what it takes to have
the kitchen display's jobs on the phone. Asked for by Martin: when the power
is out, only what runs on a battery works.

Checked against Apple's pages on 2026-12-24. What those pages didn't settle
is marked **(not confirmed)**.

## The short version

- Install **Xcode** (free, Mac App Store) and sign in with an Apple Account.
- Plug the phone in, press Run: the app is on it. No App Store involved.
- Free, an install lasts **7 days**. With the Apple Developer Program, **$99 a
  year**, about a year, so a backup you rely on wants the paid one.
- In a power cut the phone can do the timers, SOURDOUGH and PIZZA, and the
  scale over Bluetooth. Not the Sonos speakers.

## What you need

- **A Mac with Apple silicon and macOS 26.6 or later**, for Xcode 27.
  ([requirements](https://developer.apple.com/support/xcode/))
- **An iPhone with iOS 26 or later.** Xcode 27 can debug on iOS 17 and later,
  but the alarms the timers need (AlarmKit) came with iOS 26.
- **A cable** for the first install. After that Xcode can also reach the
  phone over Wi-Fi.
- **Developer Mode on the phone**: Settings → Privacy & Security → Developer
  Mode, then a restart. The switch shows once the phone has been connected
  to Xcode. **(menu path not confirmed)**

The app's language is Swift, its screens SwiftUI. C++ can be compiled into
an iPhone app beside it, which is how the console's own code is reused.

## The accounts

An Apple Account (the one for iCloud) is enough to start. The Apple Developer
Program is a yearly membership on top of it.

| | Free Apple Account | Developer Program |
|---|---|---|
| Price | nothing | [$99 a year](https://developer.apple.com/programs/) |
| Your own phone, from Xcode | yes | yes |
| An install lasts | [7 days](https://developer.apple.com/support/compare-memberships/) | about a year |
| Devices | 3 | 100 iPhones a year **(not confirmed)** |
| Your apps on one phone | 3 | no such limit **(not confirmed)** |
| App IDs | 10, each for 7 days | no such limit **(not confirmed)** |
| TestFlight and the App Store | no | yes |

When a free install's 7 days are up the app won't open until it is run from
Xcode again. What it had saved is still there, as long as the app isn't
deleted.

**Which one:** start free, to see whether the app is any good. Pay when it is
meant to be there in a power cut: the week could end the day before.

## Getting the app onto a phone

1. **From Xcode, by cable or Wi-Fi.** Pick the phone at the top of the window
   and press Run. The first time: choose your account as the *Team* under
   Signing & Capabilities, and on the phone trust it under Settings → General
   → VPN & Device Management. **(menu path not confirmed)**
2. **TestFlight** (paid). Upload a build from Xcode, install it on the phone
   with Apple's TestFlight app, no cable. A build can be used for
   [90 days](https://developer.apple.com/help/app-store-connect/test-a-beta-version/testflight-overview/),
   then a newer one must be uploaded. Good for the family's phones. The first
   build for people outside the team is
   [reviewed by Apple](https://developer.apple.com/testflight/).
3. **The App Store** (paid, and reviewed). Not needed for this.

For a backup, installing from Xcode with a paid account lasts longest without
anyone thinking about it.

## What works in a power cut

The router is dead too, so nothing may depend on the Wi-Fi or on the Pi.

| | On the phone alone |
|---|---|
| Timers | yes, with AlarmKit (below) |
| SOURDOUGH and PIZZA | yes: only sums |
| The scale and the brew | yes, over Bluetooth, while the scale has charge |
| The weather | over mobile data |
| Music and spoken alarms on the Sonos | no, the speakers have no power |
| A timer already running on the Pi | only if the phone had copied it before |

**The timers.** An app on an iPhone is stopped soon after it leaves the
screen, so it can't count down by itself. It hands the alarm to the system
instead. AlarmKit is made for this:

- it [breaks through silent mode and Focus](https://developer.apple.com/wwdc25/230);
- you allow it once, the first time;
- the app says why it asks (`NSAlarmKitUsageDescription`);
- a countdown on the lock screen is possible, but needs a second small
  program in the app, a
  [widget extension](https://developer.apple.com/documentation/alarmkit/scheduling-an-alarm-with-alarmkit).
  Without one, the alarm alone still rings.

Developers have [reported alarms that came late](https://developer.apple.com/forums/thread/846063)
on a locked phone. Ours has to be tried on the real phone, locked, for an
hour, before it is trusted.

**Copying the Pi's timers.** The Pi already serves them at port 8080
(`/timers.json`, from `tools/timer_page.py`). The app can fetch them whenever
it is open at home and set the same alarms. It can't be counted on to do that
while it is closed.

**The other way.** A power bank that can run the Pi 4 and its screen would
carry the whole kitchen display through a short cut, with no app.

## Our app

In [`ios/`](../ios): COFFEE, TIMERS and DOUGH. DOUGH has the doughs by where
they are, as a task has its stages: NOW, WAITING and BAKES, a tap apart (below). The proofing box is at
the top of NOW: a tap there opens PROOFING. The
timers ring as the phone's own alarms; one whose alarm can't be set doesn't
start, and says why. It needs no network and no Pi.

![TIMERS, SOURDOUGH and PIZZA](iphone.png)

**NOW, WAITING and BAKES.** NOW has only what is in hand: the box, the step the bread has come to with its
countdown, how far the bulk is, a dough that is out of the fridge or in the oven, and the starter's or a pizza's timer.
WAITING has what can be taken up again: a bread paused in the fridge (RESUME), the doughs in the fridge until they are
baked (OUT OF THE FRIDGE), and a plan that is on. The number on WAITING is how many, so none is forgotten there. BAKES
has the ones that are over, with their stars. A dough moves by its own buttons: FRIDGE… asks whether it is a pause or
the end of the folds, and sends it to WAITING; RESUME and OUT OF THE FRIDGE bring it back to NOW, which comes up by itself;
OUT OF THE OVEN sends it to BAKES. The three stay at the top while the page under them scrolls. **+** begins anything new: a bread, a pizza, a levain (the starter's timer: it is read as LEVAIN on the phone, and still kept and sent as STARTER, which the kitchen display, the watch and saved graphs go by), a plan. One bread
at a time: while one is under way or paused, + has no other. The step's **•••** has what is seldom wanted: the recipe,
going to another step, stopping the step's timer, and *Stop bake*, away from a floury thumb. The pictures further down
are from before this and show the old single page; the cards are the same.

![Now, Waiting and Bakes](iphone-stages.png)

**A running timer** shows on the lock screen and in the Dynamic Island, and
should show in the watch's Smart Stack, until it ends or is taken away. A timer
of 8 hours or more rings but shows no countdown: iOS takes anything off the
lock screen after 8 hours. The countdown has not been seen on a phone yet.

**After an install over the app** iOS takes the countdowns off the lock
screen: it ends the cards of the app it replaced, and keeps the alarms, which
still ring. The app, when it is next opened, finds an alarm that counts with
no card and sets it again for the time it has left, which puts the card back
(`restoreCards` in `ios/App/PhoneAlarms.swift`). A timer with less than two
minutes left is left alone.

**Two timers at once.** iOS folds their countdowns on the lock screen into one
card, with the edge of the second under it; a tap opens both, and locking folds
them again. The app has no say in that. To see every running timer without a
tap there is a widget for the home screen, *Timers* (hold the home screen, Edit,
Add Widget, Gina): small, or wide with the time each one ends. It has room for
three timers, soonest first; with more it shows two and counts the rest. A
timer that has rung says DONE, or NOW for a step of the bake, until it is put
away in the app.

The widget is another program than the app, so the app writes the running
timers down for it in a folder the two share (the app group
`group.com.zrrbite.gina`, in `ios/Gina.entitlements` and
`ios/Countdown.entitlements`) and has it drawn anew whenever they change.
Between those the system counts by itself. Built without the group, the widget
stays empty. `GINA_PICTURES=/tmp/phone ios/check.sh --filter drawTheBoard` draws
it. It has not been seen on a phone yet.

![The Timers widget, small and wide](iphone-widget.png)

**The box's temperature on the lock screen.** The countdown cards can't carry
it: they belong to the phone's alarms, and are drawn anew only when an alarm
starts or rings, so a temperature on one would be as old as its timer. A
second card of the app's own would be fresh only while the app is open: to
change it with the app closed takes Apple's push service, which free signing
doesn't have. What can ask by itself is a widget. *Proofing box* goes under the
lock screen's clock (hold the lock screen, Customise, Lock Screen, Add
Widgets, Gina), or in the line above it. The app writes down where the box's
page is, and each time iOS lets the widget be drawn anew it asks the box, with
the phone locked and the app closed. iOS decides how often: every 15 minutes
to an hour, by Apple's own count, and at once whenever the app has a new
reading. So the number can be up to an hour old, and it always stands with the
time it was read ("at 14.32, in range"). After half an hour without a new one
it is no longer the number: "no reading, last 26.8° at 13.10". The lock screen
has no colours, so too cold and too warm are words.
`GINA_PICTURES=/tmp/phone ios/check.sh --filter drawTheBoxNote` draws it. Not
seen on a phone yet: whether iOS lets a widget reach the home network while
the phone is locked is to be found out there.

![The proofing box under the lock screen's clock](iphone-box-widget.png)

**The kitchen display.** *Show the kitchen's timers*, at the bottom of TIMERS, finds
the Pi on the home Wi-Fi and lists the timers running there; RING HERE TOO
sets the phone's own alarm for one. From then on timers started on the phone
also show there and ring on its Sonos speakers, unless *Ring in the kitchen
too* is turned off; a long press on that line disconnects the display. The speaker button on a running
timer turns the kitchen's speakers on or off for that one, whether or not it
was started with the switch on. The phone's own alarm always comes first and always
sounds, and needs no Pi. The steps of SOURDOUGH ring there as well, under names
of their own (BREAD FOLD 1): the display counts its own bake by its steps' names.
A timer removed on the display still rings on the phone.

**SOURDOUGH** counts the step under way down in large numbers, over a row of the
steps: ticked behind, ringed where it is now, quiet ahead. At the top is the
proofing box: its temperature, blue when too cold, green when right and red when
too warm, a lamp that is lit while it is right,
and a small graph of the last three hours, the same on PIZZA, that opens PROOFING. The recipe is folded into a
line, with *Stop bake* beside it: that gives the bake up, after asking, and keeps nothing of it. Two buttons are there from
the first step on: FRIDGE PAUSE, whenever the dough has to wait, and INTO THE FRIDGE, the last step, which asks first
if a step is still to come. SKIP leaves out the preferment or the first stretch, and a tap on
a later step goes straight there, after asking. As on the
console one step runs at a time, so a fold's alarm can't ring with the dough
in the fridge.

A step's timer runs toward the thing to do: the dough is stretched when FIRST STRETCH rings, not while it counts. So the
countdown is headed by what is waited for (MIX THE DOUGH IN for the preferment, FIRST STRETCH IN, COIL FOLD 2 IN, with
*fold at 15.30* beside it), the alarm says *Time for coil fold 2*, and the button that starts the next wait says what was
just done: FOLD 2 DONE, START THE WAIT. These are words on the screen only (`StepWords.swift`): the timers are still
titled PREFERMENT, FIRST STRETCH and COIL FOLD 2, which is what a bake's record, the graph, TIMERS, the watch and the
kitchen display go by.

**A pause in the fridge** doesn't end the bake, however long it is. The step under way
keeps what it has left, nothing rings, and a plan sends no reminders. RESUME, as the dough comes out, starts a timer:
the step goes on with what it had left, or the next one begins, with time on top for the dough
to warm up. So does each fold after that until the dough is warm. DONE, BAKE IT FROM COLD ends the
bake instead, as of when it went in. ONLY A PAUSE, GO ON LATER, on a bake that went in as done, makes a pause of it, as
long as NEW BAKE hasn't been pressed. The bulk leaves the time in the fridge
out, and so does a comparison of two bakes. The watch has no button for a pause; a step started there
takes the dough out.

How long a dough takes to warm up is a calculation (`DoughHeat.swift`), and hasn't been measured:
from 3° to 25° in a box of 27° it is about 3 hours for half a kilo, 5 for one and 8½
for two, for a round tub in still air. The dough's weight is the recipe's: 400 g of flour
at 75 % warms up in 4 hours, 500 g in 5. It is half warm in a third of that. WARMS UP IN sets it, by a
thermometer in the dough, and is kept for the next one. Until 25° it ferments
slower, twice as slow for each 5° as with a cold box, so a one-kilo dough straight from the fridge needs about
3 hours for a fold of one.

From the pause on, the dough has the top of the page: how warm it should be by now, and a graph of that, dashed, beside
what the box measured, with the time in the fridge shaded. The bulk's bar has a part for the time it was warm, by the clock, and
striped, as they are estimates, for what it did while it cooled down and while it warms up. A kilo rises on for about an hour and a half's worth overnight; nothing is taken off the folds for it: one
fewer may do. *Measured it?* takes what a thermometer in the dough says. The estimate goes by that from then on, the
one for the next dough too, and if the step under way turns out 10 minutes off or more, its new time is offered; no
alarm moves by itself. The bake's record keeps the dough's curve and what it rose.

![A pause in the fridge: before it, during and after](iphone-pause.png)

**How far the bulk is** has a bar under the steps, which fills toward the end of the bulk, and says when that should be. It counts
from the bake's first step, when the starter goes in, as hours in a warm box: slower in a cold one and faster in a warm one, by the
same rule as the steps, and through a pause by the dough's own estimated warmth. While the dough is in the fridge it says when the
bulk would be ready if it came out now. At first it aims for 5½ hours and 30 % risen,
[The Sourdough Journey's](https://thesourdoughjourney.com/wp-content/uploads/2024/08/TSJ-Dough-Temping-Guide.pdf) for a dough of 27° with
20 % starter that goes into the fridge afterwards; *Change* sets both, and they are kept.

The clock can't tell how strong the starter is, but a jar can: a small one with straight sides and a piece of the same dough, filled
after the first stretch, kept in the box against the tub (and in the fridge with it), and not folded. RISE IN THE JAR takes how
much it has risen, between two folds or with RISE CHECK while one runs, and the bar goes on from there; a white dot is where the jar put
it. Left alone, nothing is noted. For ten minutes a reading can be put right, or taken back with *Not read*. It is asked for once the jar
should have risen 3 %, in the third fold's time: a dough rises slowly for long. How it gets from nothing to 30 % is a guess
(`Bulk.swift`), made to end at the 20 % an hour that they give for a warm dough, and hasn't been measured.

When the bar is full, INTO THE FRIDGE is the button that stands out. Nothing rings for it, and no fold's alarm moves by itself: look
at the dough. The jar's readings are kept in the bake's record.

![How far the bulk is, through a bake](iphone-bulk.png)

At the foot, STARTER times the sourdough starter: how long it is given (6
hours at first; the last choice is kept), and when it was fed, so the timer can
be started late. It then says when it was fed, how long ago that is and when it
rings. With no bake under way it has the top of the page, in large numbers, with
the box's temperature, lamp and graph over it. It belongs to no bake: it moves none on, and is in no summary.

**A levain with stops.** One that is fed on its way is one timer still, like a route: + ADD A STOP puts something to do
(feed, stir, into the box, or one's own words) and a wait after it on its way, and the stops are kept for the next one. Only
the leg under way has an alarm. When that rings nothing goes on by itself: FED, START THE WAIT counts the next leg from
then, so being late moves the end, and SKIP counts it from when the alarm rang, which leaves the end where it was. FEED NOW
does it before its time. + STOP puts one on the way of a levain that runs already. The lock screen and the *Timers* widget
say `LEVAIN · FEED IN`, and the wide widget when all of it is ready. The timer's title stays STARTER for the kitchen display, which gets
each leg as a timer. On the graph each leg is a stretch of its own. A pizza's rise can have stops too.

**Longer or shorter.** Every running timer, a bread's steps too, has − and + under it, which change it by as much as they do
when it is set. It counts from the same start; the alarm, the lock screen, the widget, the graph and the kitchen display's copy move with it.

PIZZA has a timer of the same kind, RISE, which has the top of the page while it runs: two hours at
first, and started again for the balls. Rises with less than three hours between
them are of one dough, and three hours after the last they leave the graph. On
the PROOFING graph they are numbered and coloured as a bake's steps are.

A cold proofing box slows them all, and a warm one hurries them. While it is
out of its range, or has been, the running step, the starter and the pizza say when
they will really be ready (`At this temperature, ready at 16:40`), and the alarm can be moved
there or kept: twice the time for each 5° below the range, half for each 5° above, and
never more than that. No alarm moves by itself. It is a rough
guide, since the box is measured and not the dough; look at the dough. The rule is
[Weekend Bakery's](https://www.weekendbakery.com/posts/the-temperature-equation-timing-your-fermentation/),
and lies between the tables of
[The Sourdough Journey](https://thesourdoughjourney.com/wp-content/uploads/2024/08/TSJ-Dough-Temping-Guide.pdf)
and others.

PLAN, on SOURDOUGH and on PIZZA, counts back from when it is to be ready to every
step, from feeding the starter to the oven. It goes by your times, which can be changed
there (at first 4 folds, 12 hours in the fridge, 45 minutes for the oven to heat and as
long to bake, and an hour to cool). Followed, it sends a notification at each step but
the ones a timer rings for, sees by the timers what has begun, and moves the rest when a
step is late; a longer night in the fridge takes up what was early. A tap ticks a step
that has no timer. The plans are in the phone's `plans.json`.

With the dough in the fridge the page sums the bulk up: the coil folds, the
bulk fermentation (from the first stretch, or the first fold, to the fridge),
the recipe, and how far the bulk had come of what it aimed for, as the bar had it. Every bake
has the same graph from its first step to the fridge: the box in its green range, the folds by their numbers when they
were done, and the jar's readings. One that was paused has the dough's estimated warmth on it as well, and the pauses shaded; under it stands everything that happened, by the clock: each step, pause,
jar and thermometer reading. One that was never paused was as warm as the box, so its graph shows only the degrees around the green.

![A whole bake, with a night in the fridge](iphone-whole.png)

**After the fridge** the bake goes on, on a card of its own at the top of the page: IN THE FRIDGE and for how long,
then one button for what was just done: OUT OF THE FRIDGE, INTO THE OVEN, OUT OF THE OVEN. Each is kept with its
time in the bake's record, so BAKES tells the cold retard, how long the dough was out before the oven and how long it
baked, and the list of what happened runs on to BAKED. Nothing is timed there: the Timers page does that. The card is no
part of the bake under way, so NEW BAKE loses nothing: a new dough can begin while one is in the fridge (its card is then below the
step's buttons), and two can wait at once, the oldest first, each told by the name typed on its card (rolls, focaccia; BAKES has it too) and by its flour, water, folds and bulk. *Undo* takes the last press back;
*Put away* takes a dough off the page as it is, and *Not baked yet: show it* in BAKES brings one back. Baked, it
is the open row at the top of BAKES and nowhere else on that page: its name can be typed there (as on any bake's open row, and
never corrected by the keyboard), its stars set, and for six hours *Not baked yet* takes the last press back; one that is never told leaves the page after four days. A bake from before this is simply in the fridge still.

![After the fridge: beside a new bake, in the oven, baked](iphone-after.png)

**The whole fermentation** is counted beside all of that, by the clock alone: from the bake's first step (the preferment,
or the first stretch without one) until INTO THE OVEN. It doesn't stop when a timer has rung and the next isn't started,
nor in the fridge: the cold retards the dough and doesn't stop it. A bake with a step begun is never
forgotten either, however long no timer runs: it goes on until INTO THE FRIDGE or *Stop bake*. The bulk's card, a paused bake and a dough's card after
the fridge say "Fermenting 19 h 40 min, since 22.26", and once it was in the fridge how much of that was warm, how much
cold retard, and what the cold was worth in warm hours (an estimate: the dough cools slowly, so the first hours in the
fridge do most of it). BAKES has it once the bread is baked, and the kitchen display's DOUGHS says it under a dough's title.

They leave the PROOFING page then, which has the bake under way only.
The bakes are kept for good, under BAKES there and on PROOFING, in the phone's `bakes.json`.
The box keeps its readings for half a day only, so the phone asks for them when
the bake is paused and when it ends, or at the next visit if the box can't be reached then. Bakes
counted on the kitchen display aren't in it.

The bakes and their stars are copied to the kitchen display by themselves (once
it is connected on TIMERS), whenever something of them is new and it is in reach;
the foot of BAKES says whether they are there. A phone without them, a new one or
the app put on anew, gets them back the same way. The display keeps the list in
`~/.config/gina/phone-bakes.json`, and the lists of 30 earlier days in
`phone-bakes-old/`.

The kitchen display shows them on its own screen too: DOUGHS, under BAKING
(the README's "The phone's doughs"). For that the app also tells it of the
bread under way, whenever something about it is new while the app is open:
its steps so far, its pauses, and the box's minutes from before a pause
(`DoughNow`, posted to the display's `/now.json` and kept there in
`phone-now.json`). The display asks the box for the minutes after that itself.

In BAKES a bake can be given one to five stars, and COMPARE TWO puts two of them
side by side: the box's temperature on one graph, counted from the first step of
the dough, and under it the bulk, the folds, how warm the box was, the recipe and
the length of each step.

![SOURDOUGH through a bake](iphone-sourdough.png)

**PROOFING** shows the temperature in the proofing box, in the same colours and
with the same lamp, how long it has been, what is running with the time it has left,
and a graph. Scrolled down, a bar at the
top keeps the temperature in sight. It finds the box's server
(`proofing_box.py`, on whichever computer the sensor's dock is plugged into)
on the home Wi-Fi, and asks it only while the page is up, or SOURDOUGH's or
PIZZA's with something rising. The page is
`ios/GinaKit/Sources/ProofingKit`, a module that knows nothing of bakes: the
same files are the whole of an app of its own, Proofing, in a private repo.
Change them there first and copy them here, tests too.

The steps of the bake under way are marked on the graph, the phone's and the
kitchen display's own, with how warm the box was during each. The starter is
there beside them, marked S, and colours the line where no step does, so a dough
and a starter can ferment at once. Other timers aren't. Each has a
colour, for its stretch of the box's line, its number there and in the list.
Where two were on at once, the later one's colour is on top. One that is over,
as a step is when the next one starts, is summed up in the list. Each has one line there; a tap opens
its times, average, lowest and highest, and the time in the green. The
display keeps the ones that are over for two days and tells them in `timers.json`
(`log`), once *Show the kitchen's timers* is on under TIMERS and the Pi has a console
that keeps them.

**By voice:** "Start a Gina timer", and Siri asks for the minutes; "Gina time
left" says what is running. Both are in the Shortcuts app too, where a timer
can have a name. Not tried on a phone yet.

**The watch app** starts with what is under way: the brew, the phone's timers
and, outlined, the kitchen display's own; then Timer, Coffee, Bread, and the
recent timers. A timer opens large, to stop it or to turn the kitchen's
speakers on or off for it; one of the kitchen's can be muted there or made to
ring here too. A new one takes its time from the crown or - and +, and a name
if you say one. Bread starts the steps of SOURDOUGH and counts the folds. The
phone does the work and sets the alarms, so it has to be in reach; the
countdowns go on without it.

Coffee shows the brew, the phone's own or the kitchen display's: the coffee as
it goes in, then the grams to go, the clock and two rings that race, the water
outside and the time to pour inside; and at the end how it went. The crown
turns down to the recipe's step and the next, the dose and the battery. It only
shows. The app stays in front with the wrist down during
a brew, up to 10 minutes, and a brew under way comes up when you open the app.
The watch asks the phone, and the phone asks the display, so both have to be at
home; the phone can stay in the pocket. While the phone has the Gina itself,
its app has to be open.

**What the hand feels.** Brew on the kitchen display with this app open, on any
page, and the phone taps along; or brew with the phone itself. There is nothing
to press, and the screen stays on. The rules are the wrist's, below, without the
timers, which ring. The taps are the phone's own: ticks that come faster and
harder, one long hum for *enough*, knocks for the rest. WHAT YOU FEEL under
BREWS has each of them to try, and a pour that isn't there. iOS lets no app be
felt while locked or behind another. The hum and the knocks are in
`ios/App/Haptics.swift`. Not felt in a brew yet.

**What the wrist feels,** in the watch's own haptics:

| When | What |
|---|---|
| the last 3 g of coffee or 30 g of water (less for a small pour) | ticks, from one a second to three, while it goes in |
| enough: the coffee is in, or the water at its target | *success* |
| too much water | *failure*, twice |
| pour now, or the recipe's next step | *up* |
| the clock starts with the water | *start* |
| 1:45, the water should soon be in; 2:00, and it isn't | *notification*; *retry* |
| the brew is done | *stop* |
| that was no pour: the clock is off again | *down* |
| the weight is lost, so nothing more will be felt | *down*, twice |
| a timer's last three seconds, and its end, with the app open | ticks, *notification* |
| what you asked for is started, stopped or changed; it failed | *start*, *stop*, a tick; *failure* |

The weight comes about twice a second, so the ticks go by where it will be, from
how quickly it rises, and *enough* comes about 2 g early for the water still in
the air. They stop when the pouring does. Too much coffee isn't told: a wet filter weighs
too; nor is a carafe lifted and put back, or a brew nobody came back to. None of it
knows which scale it is, so another one is felt the same once the phone or the
display reads it. How it feels has not been tried: the numbers are in
`BrewFeel.swift`.

![The watch's screens, drawn on the Mac](iphone-watch.png)

It is built for watchOS 11 and later, and has not run on a watch yet. Its
screens can be drawn on the Mac:
`GINA_PICTURES=/tmp/watch ios/check.sh --filter drawTheWatch`.

**COFFEE** talks to the Gina itself over Bluetooth, with the console's own
brewing rules: put the coffee in, pour, and the clock starts with the water.
The weight is yellow under the target, green on it, red over it. Under the
water's bar runs the time to have it all in, 2:00 whatever the size, its last
15 seconds green: the water should be in while the time is there.

![COFFEE: before connecting, weighing the coffee, pouring, done](iphone-coffee.png)

RECIPE has the console's four [profiles](brew-profiles.md), a step at a time:
pours and waits go on by themselves, and what the Gina can't sense (the valve,
a stir, the drawdown) waits for DONE. BREWS keeps every finished brew, by
the console's rules and in its file format. Once the kitchen display is
connected (under TIMERS), its brews are shown and counted along with the
phone's; each keeps its own log, and only the phone's can be removed here. The
arrow shares them all as a file.

![A profile: weighing, the first step, a pour, and the log](iphone-profiles.png)

**The kitchen's brew.** While the kitchen display has the Gina, COFFEE shows
its brew: the weight, the clock, the target and the recipe's step, a few
times a second over the home Wi-Fi. It only shows; the buttons are on the display.
It needs the display connected (under TIMERS). Not tried on a phone yet.

The Gina takes one connection at a time, so the phone and the kitchen display
can't both have her. The phone asks only when you press CONNECT, and lets go
when you say so, when nothing has moved for 5 minutes, or 15 seconds after you
leave the app. A brew goes on when you come back. It only reads: nothing is
ever written to the Gina.

**What has been tried:** the app installs and opens on an iPhone 13 mini. No
alarm has rung on it yet. COFFEE has connected to a real Gina and handed her
back to the kitchen display.

**Putting it on a phone:**

1. Install Xcode from the Mac App Store, open it once, and let it add iOS.
2. Xcode → Settings → Accounts → +: sign in with your Apple Account.
3. Open `ios/Gina.xcodeproj`. Under the *Gina* target → Signing &
   Capabilities, choose your *Team*. If the bundle identifier is taken,
   change it to one of your own. To keep your team out of git, put it in
   `ios/Team.xcconfig` instead (`ios/Config.xcconfig` says how).
4. Connect the phone, pick it at the top of the window, press Run. The first
   time, the phone asks for Developer Mode and to trust you (above).
5. Start a timer of 1 minute, allow alarms, lock the phone. It rings, so
   pick the moment.

Then the test that counts: a timer of an hour, the phone locked and silent.

**Working on it:** `ios/check.sh` builds the package and runs its tests, with
or without Xcode. Nothing rings.

| | |
|---|---|
| `ios/GinaKit/Sources/CKitchen` | the console's `console/kitchen`, through symlinks, with a plain C front that Swift can call |
| `ios/GinaKit/Sources/CBrew` | the same for the brewing code, `console/core` |
| `ios/GinaKit/Sources/GinaKit` | the timers, the recipes, the brew, the Bluetooth link, what is saved |
| `ios/GinaKit/Sources/GinaViews` | the pages |
| `ios/App` | the app itself, and AlarmKit |
| `ios/Watch` | the watch app; in the package, `WristViews` has its screens and `Wrist` what it and the phone say to each other |
| `ios/Countdown` | the countdown outside the app and the home screen's widget; `ios/Shared` is what the two agree on |

Left out so far: spoken messages.

## How ours is built

- `console/kitchen` (timers, recipes) and `console/core` (the brewing) are
  plain C++17 that know nothing of a terminal. The app compiles the same
  files, so a recipe can't come out differently on the phone.
- The screens are new, in SwiftUI, made for a thumb. The console's own are
  drawn in text and stay where they are.
- The scale goes over Core Bluetooth, which `console/app/ble_source_mac.mm`
  already uses on the Mac.

In this order:

1. Timers, SOURDOUGH and PIZZA (written, to be tried on a phone).
2. A copy of the Pi's running timers.
3. The scale and the brew.
