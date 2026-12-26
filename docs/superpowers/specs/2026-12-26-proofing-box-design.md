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
- An alarm on the speakers or a push. The box's own server can push.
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
