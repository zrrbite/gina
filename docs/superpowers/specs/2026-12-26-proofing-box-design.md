# The proofing box in the top bar: design

2026-12-26. A short design for a small change.

## Why

Martin has a styrofoam box for proofing dough at about 27 °C, with an old
Shimmer sensor in it, a graph on the Mac and an app on the phone. They asked:
"Is it possible we could get this proofing data into the KitchenPi?" The
kitchen screen is where they are looking while baking.

## Goals

- The top bar shows the temperature in the box, `proof 26.9°`, and says when it
  is out of the range the dough wants: `proof 24.2° cold`, in yellow.
- Where to ask is a setting, so the sensor's dock can move from the Mac to the
  Pi with `/set proofing localhost` and nothing else here.
- Trouble shows as trouble: a sensor fault, or silence, is never an old
  temperature.

## Non-goals

- A graph, or the second sensor, the one outside the box. The Mac's page and
  the phone have them.
- An alarm on the speakers. (A push came the same evening: below.)
- Reading the sensor here. Only one program can have the dock.
- Changes to the iPhone app: the box has an app of its own.

## Anti-goals

- The Mac's name or address in the public repo. It is in the Pi's settings
  only; docs and tests use other names.
- The box pushing a timer, the weight or the link's status off the top bar.
- The console waiting on the network.

## The design

- **`tools/proofing.py <host[:port]>`** asks the server the phone's app uses
  (`GET /temperature.json`, port 8081), which already listens on the home
  Wi-Fi, and prints `<ok|fault|silent>\t<°C or ->\t<low>\t<high>`. The range
  is the server's, so it is set in one place. A box silent for half an hour
  is put away, not in trouble: that is a failure, and the top bar drops it.
  `--selftest` checks it against a fake server.
- **`kitchen/proofing`** reads that line and words it. In or out of the range
  is judged on the tenth shown, so `25.0°` is never called cold.
- **`kitchen::AskSchedule`** is the weather's schedule, taken out for both to
  use. The box is asked every 20 s, a minute after a failure (the Mac may be
  off for days), and a reading goes after two minutes.
- **The setting `proofing`**: `none`, or a computer's name or address, with a
  port if it isn't 8081. The first answer after `/set` is said on the message
  line, or what went wrong.
- **The top bar**: at the right, before the weather. Both take only room
  nothing else wants, and the weather gives way first.

## The push when it is cold

Martin: "Would it make sense to create a notification/alarm when the temp
drops below the green", as an ntfy push like the timers'.

- `kitchen::ColdWatch` says when: a bake is under way, and the box has been
  below its range for ten minutes, so a lid lifted for a fold isn't told. Once
  for each time: around the limit the temperature goes to and fro, so it has to
  have been right for ten minutes before it is told again. Five minutes without
  a reading and the count starts over.
- Too warm is told the same way since 2026-12-29 (`PROOFING BOX too warm`), by
  a second `ColdWatch` asked `warm()`: fresh hot water can take the box over
  its range, and the screen's red is only seen by one who looks.
- Reaching 27° is told too since 2026-12-31 (`PROOFING BOX at 27°`), by
  `kitchen::NearWatch`: Martin's ask, 27° being where it starts to be too warm
  for him, though the range ends at 28°. At the first reading shown as 27.0,
  with no wait, and once until the box has been at 26.5° or under.
- A bake is under way when SOURDOUGH here says so, or a step's timer runs,
  the phone's among them (`BREAD FOLD 1`), or rang within half an hour. The
  phone doesn't tell the console of the fridge, so after that the dough may be
  there, and the box is cooling because it is empty.
- The push goes where the timers' go, as loud, and is tried again as theirs.
- Not when it is too warm: the top bar says that.

## The push when readings stop

Martin, 2026-12-27: yes to an alert "when readings stop", since a sleeping Mac
or a loose dock can go unnoticed.

- `kitchen::SilentWatch` says when: something is in the box (as above, or the
  phone's STARTER runs, which now counts for the cold push too), and there has
  been no temperature for ten minutes, counted from the start of the bake at the
  earliest. Once, until they have been back for ten minutes.
- It says which: no answer, a silent sensor, or a fault.
