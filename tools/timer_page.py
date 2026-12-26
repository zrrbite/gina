"""The kitchen timers on a phone: a page the Pi serves on the home Wi-Fi.

gina-console keeps its running timers in ~/.config/gina/timers, the recent
ones in recent-timers, the ones that are over in timer-log and a stopwatch
in stopwatch; this reads those files
and serves a page with the countdowns, and the stopwatch counting up, laid
out like the phone's own timers. The page only shows them. Save it to the
home screen and it opens like an app.

The iPhone app (ios/) may also start, stop, mute and unmute timers here: POST
/timers, /timers/stop, /timers/mute, /timers/unmute. Each is left as a file in inbox/, which gina-console empties,
since the timers are its own; it checks them again (kitchen/inbox.hpp).
GET /brews.csv is the console's log of brews, for the same app, and GET
/brew.json the brew under way there, which the console writes to a file in
memory (core/live.hpp) while it has the scale.
Anyone on the home Wi-Fi can ask. A web page open in a browser there can't:
see from_app().

    python3 tools/timer_page.py                 # http://raspberrypi.local:8080
    python3 tools/timer_page.py --port 8081 --dir ~/.config/gina
    python3 tools/timer_page.py --selftest

Python 3.7 (the Pi's), standard library only.
"""
import argparse
import ipaddress
import json
import math
import os
import re
import sys
import threading
import time
import urllib.error
import urllib.request
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer


def name_and_message(text):
    """"<name> [mute] [dk]: <message>", as the console writes a timer: the
    name, the message ("" if none) and whether it is muted (the speakers stay
    silent for it); the dk or en is the voice's, not shown."""
    name, _, message = text.partition(":")
    name, muted = name.strip(), False
    for _ in range(2):
        m = re.search(r" \[(dk|en|mute)\]$", name)
        if not m:
            break
        muted = muted or m.group(1) == "mute"
        name = name[:m.start()]
    return name, message.strip(), muted


def parse_timers(text):
    """The timers file: "<length_s> <ends_at> <step>" a line, soonest first;
    a step may have " [mute]", " [dk]" and ": <message>" after it."""
    out = []
    for line in text.splitlines():
        if not line or line.startswith("#"):
            continue
        parts = line.split(None, 2)
        try:
            length, ends = int(parts[0]), int(parts[1])
        except (ValueError, IndexError):
            continue
        if length <= 0 or len(parts) < 3 or not parts[2].strip():
            continue
        step, message, muted = name_and_message(parts[2])
        out.append({"step": step, "message": message, "muted": muted, "lengthS": length, "endsAt": ends})
    return sorted(out, key=lambda t: t["endsAt"])


def parse_recents(text):
    """The recent-timers file: "<minutes> <title>" a line, newest first."""
    out = []
    for line in text.splitlines():
        if not line or line.startswith("#"):
            continue
        parts = line.split(None, 1)
        try:
            minutes = int(parts[0])
        except (ValueError, IndexError):
            continue
        if minutes <= 0 or len(parts) < 2 or not parts[1].strip():
            continue
        title, message, muted = name_and_message(parts[1])
        out.append({"title": title, "minutes": minutes, "message": message, "muted": muted})
    return out


def parse_stopwatch(text):
    """The stopwatch file: "<started_at> <name>", or just its header if none."""
    for line in text.splitlines():
        if not line or line.startswith("#"):
            continue
        parts = line.split(None, 1)
        try:
            started = int(parts[0])
        except (ValueError, IndexError):
            continue
        if started > 0 and len(parts) == 2 and parts[1].strip():
            return {"name": parts[1].strip(), "startedAt": started}
    return None


def parse_log(text):
    """The timer-log file: "<started_at> <ended_at> <step>" a line, the timers
    that are over, as the console keeps them for two days."""
    out = []
    for line in text.splitlines():
        parts = line.split(None, 2)
        try:
            started, ended = int(parts[0]), int(parts[1])
        except (ValueError, IndexError):
            continue
        if 0 < started <= ended and len(parts) == 3:
            out.append({"step": parts[2].strip(), "startedAt": started, "endedAt": ended})
    return out


def _read(path):
    try:
        with open(path, encoding="utf-8") as f:
            return f.read()
    except OSError:
        return ""


def state(folder, now):
    """What the page shows: the time, the running timers and the recent ones;
    and the ones that are over, which only the iPhone app shows."""
    return {
        "now": now,
        "timers": parse_timers(_read(os.path.join(folder, "timers"))),
        "recents": parse_recents(_read(os.path.join(folder, "recent-timers"))),
        "stopwatch": parse_stopwatch(_read(os.path.join(folder, "stopwatch"))),
        "log": parse_log(_read(os.path.join(folder, "timer-log"))),
    }


LIVE = "/dev/shm/gina-brew"  # gina-console's --live-file
LIVE_FOR_S = 3  # it is written 4 times a second: older than this, nobody writes it any more
LIVE_NUMBERS = {"netG", "waterG", "targetG", "doseMinG", "doseMaxG", "doseG", "elapsedS", "pouredS",
                "pourFromS", "pourToS"}
LIVE_COUNTS = {"battery", "step", "steps"}
LIVE_FLAGS = {"abandoned", "batteryLow", "batteryOld"}
LIVE_WORDS = {"profile", "now", "then"}
LIVE_CHOICES = {"phase": {"none", "coffee", "ready", "brewing", "done"}, "zone": {"under", "on", "over"}}
LIVE_ALWAYS = {"phase", "zone"} | LIVE_NUMBERS - {"doseG", "pouredS", "pourFromS", "pourToS"}


def parse_live(text):
    """The console's live file, "<key> <value>" a line: the brew as it stands,
    or None if something every brew has is missing. Unknown lines are skipped."""
    out = {"abandoned": False}
    for line in text.splitlines():
        key, _, value = line.partition(" ")
        try:
            if key in LIVE_NUMBERS:
                number = float(value)
                if math.isfinite(number):
                    out[key] = number
            elif key in LIVE_COUNTS:
                out[key] = int(value)
            elif key in LIVE_WORDS or value in LIVE_CHOICES.get(key, ()):
                out[key] = value
            elif key in LIVE_FLAGS:
                out[key] = value == "1"
        except ValueError:
            continue
    return out if LIVE_ALWAYS <= out.keys() else None


def live_brew(path, now):
    """The brew on the kitchen display now; None when it doesn't have the scale."""
    try:
        if abs(now - os.stat(path).st_mtime) > LIVE_FOR_S:
            return None
    except OSError:
        return None
    return parse_live(_read(path))


PAGE = """<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
<meta name="apple-mobile-web-app-capable" content="yes">
<meta name="apple-mobile-web-app-status-bar-style" content="black">
<meta name="apple-mobile-web-app-title" content="Timers">
<meta name="theme-color" content="#000000">
<title>Timers</title>
<style>
  body { margin: 0; background: #000; color: #fff;
         font-family: -apple-system, system-ui, sans-serif;
         padding: env(safe-area-inset-top) 20px 40px; }
  h1 { font-size: 40px; font-weight: 700; margin: 28px 0 8px; }
  h2 { font-size: 22px; font-weight: 600; margin: 28px 0 0; }
  .row { border-top: 1px solid #333; padding: 14px 0; }
  .time { font-size: 64px; font-weight: 200; font-variant-numeric: tabular-nums;
          line-height: 1.05; }
  .label { font-size: 18px; color: #fff; margin-top: 2px; }
  .recent .time { color: #8e8e93; }
  .recent .label { color: #8e8e93; }
  .done .time { color: #ff9f0a; }
  .stopwatch .time { color: #30d158; }
  .none { color: #8e8e93; font-size: 18px; padding: 14px 0; border-top: 1px solid #333; }
  .stale { color: #ff453a; font-size: 14px; margin-top: 18px; }
</style>
</head>
<body>
<h1>Timers</h1>
<div id="running"></div>
<h2 id="recents-head">Recents</h2>
<div id="recents"></div>
<div id="stale" class="stale"></div>
<script>
let data = {now: 0, timers: [], recents: [], stopwatch: null};
let skew = 0;          // the Pi's clock minus the phone's
let fetchedAt = 0;
function gone(s) {  // the stopwatch: rounded down, the hours go on past a day
  s = Math.max(0, Math.floor(s));
  const h = Math.floor(s / 3600), m = Math.floor(s / 60) % 60, x = s % 60;
  const two = n => String(n).padStart(2, "0");
  return h > 0 ? h + ":" + two(m) + ":" + two(x) : m + ":" + two(x);
}
function left(s) {
  s = Math.max(0, Math.ceil(s));
  const h = Math.floor(s / 3600), m = Math.floor(s / 60) % 60, x = s % 60;
  const two = n => String(n).padStart(2, "0");
  return h > 0 ? h + ":" + two(m) + ":" + two(x) : m + ":" + two(x);
}
function length(min) {
  const h = Math.floor(min / 60), m = min % 60;
  if (h === 0) return m + " min";
  return m === 0 ? h + " h" : h + " h " + m + " min";
}
function clock(unix) {
  const d = new Date(unix * 1000);
  return String(d.getHours()).padStart(2, "0") + ":" + String(d.getMinutes()).padStart(2, "0");
}
function row(cls, time, label) {
  const r = document.createElement("div");
  r.className = "row " + cls;
  const t = document.createElement("div"); t.className = "time"; t.textContent = time;
  const l = document.createElement("div"); l.className = "label"; l.textContent = label;
  r.append(t, l);
  return r;
}
function draw() {
  const now = Date.now() / 1000 + skew;
  const running = document.getElementById("running");
  running.replaceChildren();
  const w = data.stopwatch;  // counting up, first
  if (w) {
    running.append(row("stopwatch", gone(now - w.startedAt),
                       w.name + " \u00b7 since " + clock(w.startedAt)));
  }
  if (data.timers.length === 0 && !w) {
    const n = document.createElement("div"); n.className = "none";
    n.textContent = "No timers running";
    running.append(n);
  }
  for (const t of data.timers) {
    const s = t.endsAt - now;
    const label = t.step + (t.message ? " \u00b7 " + t.message : "") + " \u00b7 " +
                  length(Math.round(t.lengthS / 60)) + (t.muted ? " \u00b7 muted" : "") +
                  (s > 0 ? " \u00b7 done at " + clock(t.endsAt) : " \u00b7 done");
    running.append(row(s > 0 ? "" : "done", left(s), label));
  }
  const recents = document.getElementById("recents");
  recents.replaceChildren();
  document.getElementById("recents-head").style.display = data.recents.length ? "" : "none";
  for (const r of data.recents) {
    recents.append(row("recent", left(r.minutes * 60),
                       r.title + (r.message ? " \u00b7 " + r.message : "") + " \u00b7 " + length(r.minutes) +
                       (r.muted ? " \u00b7 muted" : "")));
  }
  document.getElementById("stale").textContent =
    fetchedAt && Date.now() - fetchedAt > 30000 ? "Can't reach the kitchen Pi" : "";
}
async function fetchTimers() {
  try {
    const r = await fetch("timers.json", {cache: "no-store"});
    data = await r.json();
    skew = data.now - Date.now() / 1000;
    fetchedAt = Date.now();
  } catch (e) { /* shown as stale after 30 s */ }
  draw();
}
fetchTimers();
setInterval(fetchTimers, 5000);
setInterval(draw, 250);
document.addEventListener("visibilitychange", () => { if (!document.hidden) fetchTimers(); });
</script>
</body>
</html>
"""


MAX_TIMERS = 3  # kitchen::Timers::MAX
MAX_WAITING = 20
ASKS = {"/timers": "start", "/timers/stop": "stop", "/timers/mute": "mute", "/timers/unmute": "unmute"}
MAX_BODY = 1000


def request_line(path, body, now):
    """The inbox's line for a request, or None for one that makes no sense."""
    try:
        asked = json.loads(body.decode("utf-8"))
        title, ends = asked["title"], asked["endsAt"]
        length = asked["lengthS"] if path == "/timers" else 60
    except (ValueError, KeyError, TypeError):
        return None
    if not isinstance(title, str) or type(ends) is not int or type(length) is not int:
        return None
    if not re.match(r"^[^\W_]+([ -]+[^\W_]+)*$", title) or len(title) > 16 or not title.isprintable():
        return None
    if not 60 <= length <= 24 * 3600 or not now < ends <= now + 24 * 3600 + 30:
        return None
    if path == "/timers":
        return "start %d %d %s\n" % (length, ends, title)
    return "%s %d %s\n" % (ASKS[path], ends, title)


def leave(folder, line):
    """Puts a request in the inbox, whole or not at all. False if it is full:
    nobody is emptying it."""
    inbox = os.path.join(folder, "inbox")
    os.makedirs(inbox, exist_ok=True)
    if len(os.listdir(inbox)) >= MAX_WAITING:
        return False
    name = os.path.join(inbox, "%020d-%d" % (time.time_ns(), threading.get_ident()))
    with open(name + ".new", "w", encoding="utf-8") as f:
        f.write(line)
    os.rename(name + ".new", name + ".ask")
    return True


def from_app(headers):
    """Whether a request can only be from an app. A web page can post to any
    address, but not with a header of its own, unless this server says it may,
    and it never does; and a page that has pointed its own name here (DNS
    rebinding) gives that name as the Host."""
    if headers.get("X-Gina") != "1" or headers.get("Origin"):
        return False
    host = re.sub(r":\d+$", "", headers.get("Host", "")).strip("[]").rstrip(".").lower()
    if host == "localhost" or host.endswith(".local"):
        return True
    try:
        ipaddress.ip_address(host.split("%")[0])
        return True
    except ValueError:
        return False


def make_server(folder, host, port, live=LIVE):
    """A server for the page and /timers.json, reading the files in folder, and
    for the brew in the file live."""

    class Handler(BaseHTTPRequestHandler):
        timeout = 10  # for one that connects and says nothing

        def do_GET(self):
            path = self.path.split("?", 1)[0]
            if path == "/":
                body, kind = PAGE.encode("utf-8"), "text/html; charset=utf-8"
            elif path == "/timers.json":
                body = json.dumps(state(folder, time.time())).encode("utf-8")
                kind = "application/json"
            elif path == "/brews.csv":
                body, kind = _read(os.path.join(folder, "brews.csv")).encode("utf-8"), "text/csv; charset=utf-8"
            elif path == "/brew.json":
                body = json.dumps({"brew": live_brew(live, time.time())}).encode("utf-8")
                kind = "application/json"
            else:
                self.send_error(404)
                return
            self.send_response(200)
            self.send_header("Content-Type", kind)
            self.send_header("Content-Length", str(len(body)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(body)

        def do_POST(self):
            path = self.path
            if path not in ASKS:
                self.answer(404)
                return
            if not from_app(self.headers):
                self.answer(403)
                return
            try:
                size = int(self.headers.get("Content-Length", ""))
            except ValueError:
                size = -1
            if not 0 < size <= MAX_BODY:
                self.answer(400)
                return
            now = time.time()
            line = request_line(path, self.rfile.read(size), now)
            if line is None:
                self.answer(400)
            elif path == "/timers" and len(state(folder, now)["timers"]) >= MAX_TIMERS:
                self.answer(409)
            else:
                try:
                    self.answer(202 if leave(folder, line) else 503)
                except OSError:
                    self.answer(500)

        def answer(self, code):
            self.close_connection = True  # a body left unread would be the next request
            self.send_response(code)
            self.send_header("Content-Length", "0")
            self.end_headers()

        def log_message(self, *args):
            pass  # a phone asks every 5 s: no log of it

    return ThreadingHTTPServer((host, port), Handler)


def selftest():
    import tempfile

    bad = []

    def check(cond, what):
        if not cond:
            bad.append(what)
            print("FAIL " + what)

    t = parse_timers("# timers: length_s ends_at step\n2700 4000 BENCH REST\nx y\n"
                     "0 50 FOLD\n1800 2800 FOLD\n")
    check(t == [{"step": "FOLD", "message": "", "muted": False, "lengthS": 1800, "endsAt": 2800},
                {"step": "BENCH REST", "message": "", "muted": False, "lengthS": 2700, "endsAt": 4000}],
          "timers are read, soonest first, bad lines skipped: %r" % (t,))
    r = parse_recents("# recent\n40 PIZZA OVEN\n0 X\n45 FOLD\n")
    check(r == [{"title": "PIZZA OVEN", "minutes": 40, "message": "", "muted": False},
                {"title": "FOLD", "minutes": 45, "message": "", "muted": False}],
          "recents are read: %r" % (r,))
    # A timer's message, and the dk or en asked for, after its name.
    t = parse_timers("1200 5000 SKOLE [dk]: Nu skal I gå i skole\n60 900 PIZZA [en]\n")
    check([(x["step"], x["message"]) for x in t] == [("PIZZA", ""), ("SKOLE", "Nu skal I gå i skole")],
          "a message and a voice after the name: %r" % (t,))
    r = parse_recents("20 SKOLE [dk]: Nu skal I gå\n")
    check(r == [{"title": "SKOLE", "minutes": 20, "message": "Nu skal I gå", "muted": False}],
          "a recent's message: %r" % (r,))
    # A muted timer ([mute] after its name, before or after the voice): the
    # speakers stay silent for it, and the page says so.
    t = parse_timers("1200 5000 SKOLE [mute] [dk]: Nu skal I\n60 900 PIZZA [mute]\n30 800 FOLD [en] [mute]\n"
                     "90 950 OVEN\n")
    check([(x["step"], x["muted"], x["message"]) for x in t] ==
          [("FOLD", True, ""), ("PIZZA", True, ""), ("OVEN", False, ""), ("SKOLE", True, "Nu skal I")],
          "muted timers: %r" % (t,))
    r = parse_recents("20 PIZZA [mute]\n45 FOLD\n")
    check([(x["title"], x["muted"]) for x in r] == [("PIZZA", True), ("FOLD", False)], "a muted recent: %r" % (r,))
    check('" \u00b7 muted"' in PAGE, "the page says which are muted")
    w = parse_stopwatch("# stopwatch: started_at name\n900 PIZZA DOUGH\n")
    check(w == {"name": "PIZZA DOUGH", "startedAt": 900}, "the stopwatch is read: %r" % (w,))
    check(parse_stopwatch("# stopwatch: started_at name\n") is None, "no stopwatch: None")
    check(parse_stopwatch("x DOUGH\n") is None, "a bad line: None")
    g = parse_log("# timer log: started_at ended_at step\n100 200 COIL FOLD 1\nx 2 A\n5 4 B\n5 6\n")
    check(g == [{"step": "COIL FOLD 1", "startedAt": 100, "endedAt": 200}], "the log is read: %r" % (g,))
    with tempfile.TemporaryDirectory() as d:
        s = state(d, 1000.0)
        check(s == {"now": 1000.0, "timers": [], "recents": [], "stopwatch": None, "log": []},
              "no files: nothing runs: %r" % (s,))
        with open(os.path.join(d, "stopwatch"), "w") as f:
            f.write("900 DOUGH\n")
        with open(os.path.join(d, "timers"), "w") as f:
            f.write("1800 2800 FOLD\n")
        with open(os.path.join(d, "recent-timers"), "w") as f:
            f.write("45 FOLD\n")
        s = state(d, 1000.0)
        check(len(s["timers"]) == 1 and s["recents"][0]["title"] == "FOLD"
              and s["stopwatch"]["name"] == "DOUGH", "files read: %r" % (s,))
        live = os.path.join(d, "live")
        server = make_server(d, "127.0.0.1", 0, live)
        port = server.server_address[1]
        threading.Thread(target=server.serve_forever, daemon=True).start()
        try:
            got = json.loads(urllib.request.urlopen(
                "http://127.0.0.1:%d/timers.json" % port, timeout=5).read())
            check(got["timers"][0]["step"] == "FOLD" and abs(got["now"] - time.time()) < 5,
                  "/timers.json: %r" % (got,))
            brews = "http://127.0.0.1:%d/brews.csv" % port
            check(urllib.request.urlopen(brews, timeout=5).read() == b"", "no brews yet: an empty file")
            with open(os.path.join(d, "brews.csv"), "w") as f:
                f.write("when,profile\n2026-12-24 08:05,Pour-over\n")
            check(b"Pour-over" in urllib.request.urlopen(brews, timeout=5).read(), "the brews")

            # The brew under way, while the console writes it.
            def brew():
                url = "http://127.0.0.1:%d/brew.json" % port
                return json.loads(urllib.request.urlopen(url, timeout=5).read())["brew"]

            check(brew() is None, "no live file: no brew")
            with open(live, "w") as f:
                f.write("phase brewing\nnetG 157.6\nwaterG 142.0\ntargetG 250.0\ndoseMinG 15.0\ndoseMaxG 16.0\n"
                        "doseG 15.6\nelapsedS 62.2\nzone under\nbattery 27\nbatteryLow 1\nprofile Pour-over\nstep 1\nsteps 5\n"
                        "now Pour to 150 g by 1:15\nnews 1\npouredS nan\n")
            b = brew()
            check(b == {"phase": "brewing", "netG": 157.6, "waterG": 142.0, "targetG": 250.0, "doseMinG": 15.0,
                        "doseMaxG": 16.0, "doseG": 15.6, "elapsedS": 62.2, "zone": "under", "battery": 27,
                        "batteryLow": True,
                        "profile": "Pour-over", "step": 1, "steps": 5, "now": "Pour to 150 g by 1:15",
                        "abandoned": False}, "the brew: %r" % (b,))
            old = time.time() - LIVE_FOR_S - 1
            os.utime(live, (old, old))
            check(brew() is None, "a live file nobody writes any more: no brew")
            with open(live, "w") as f:
                f.write("phase brewing\nnetG x\n")
            check(brew() is None, "half a brew is none")
            page = urllib.request.urlopen("http://127.0.0.1:%d/" % port, timeout=5).read().decode()
            check("Timers" in page and "timers.json" in page, "the page fetches the timers")
            check("stopwatch" in page and "since" in page, "the page shows the stopwatch")
            try:
                urllib.request.urlopen("http://127.0.0.1:%d/nope" % port, timeout=5)
                check(False, "an unknown path is a 404")
            except urllib.error.HTTPError as e:
                check(e.code == 404, "an unknown path is a 404, not %d" % e.code)

            # What an app may ask.
            def ask(path, body, headers=None):
                h = {"Content-Type": "application/json", "X-Gina": "1"}
                h.update(headers or {})
                h = {k: v for k, v in h.items() if v is not None}
                q = urllib.request.Request("http://127.0.0.1:%d%s" % (port, path), method="POST", headers=h,
                                           data=body if isinstance(body, bytes) else json.dumps(body).encode())
                try:
                    return urllib.request.urlopen(q, timeout=5).status
                except urllib.error.HTTPError as e:
                    return e.code

            def waiting():
                box = os.path.join(d, "inbox")
                return [open(os.path.join(box, n), encoding="utf-8").read()
                        for n in sorted(os.listdir(box))] if os.path.isdir(box) else []

            ends = int(time.time()) + 1200
            pizza = {"title": "PIZZA", "lengthS": 1200, "endsAt": ends}
            check(ask("/timers", pizza) == 202, "a start is taken")
            check(ask("/timers/stop", {"title": "ÆBLE 2", "endsAt": ends}) == 202, "a stop is taken")
            check(waiting() == ["start 1200 %d PIZZA\n" % ends, "stop %d ÆBLE 2\n" % ends],
                  "and left in the inbox, in order: %r" % (waiting(),))
            for h, what in (({"X-Gina": None}, "no header"), ({"Origin": "http://evil.example"}, "a web page"),
                            ({"Host": "evil.example:8080"}, "another name")):
                check(ask("/timers", pizza, h) == 403, "refused: " + what)
            check(ask("/timers", pizza, {"Host": "raspberrypi.local.:8080"}) == 202, "the Pi's own name will do")
            for b in (b"", b"x", b"[]", b"9" * 2000, {"title": "PIZZA"}, dict(pizza, title="A\nstop 1 B"),
                      dict(pizza, title="PIZZA: SAY IT"), dict(pizza, title="PIZZA [mute]"), dict(pizza, title=""),
                      dict(pizza, title="X" * 17), dict(pizza, lengthS=0), dict(pizza, lengthS=True),
                      dict(pizza, endsAt=5), dict(pizza, endsAt=float(ends)), dict(pizza, endsAt=ends + 10 ** 6)):
                check(ask("/timers", b) == 400, "makes no sense: %r" % (b,))
            check(ask("/", pizza) == 404, "nothing else to post to")
            check(ask("/timers/mute", pizza) == 202 and ask("/timers/unmute", pizza) == 202
                  and waiting()[3:] == ["mute %d PIZZA\n" % ends, "unmute %d PIZZA\n" % ends],
                  "mute and unmute: %r" % (waiting()[3:],))
            check(len(waiting()) == 5, "nothing refused was left: %r" % (waiting(),))
            for _ in range(MAX_WAITING - 5):
                ask("/timers", pizza)
            check(ask("/timers", pizza) == 503, "a full inbox takes no more")
            with open(os.path.join(d, "timers"), "w") as f:
                f.write("60 2800 A\n60 2900 B\n60 3000 C\n")
            check(ask("/timers", pizza) == 409, "three are running: no room")
        finally:
            server.shutdown()
            server.server_close()
    print("ok" if not bad else "%d failed" % len(bad))
    return 0 if not bad else 1


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--dir", default=os.path.expanduser("~/.config/gina"), help="where the timers are kept")
    p.add_argument("--host", default="0.0.0.0", help="the address to listen on (all, so a phone can reach it)")
    p.add_argument("--port", type=int, default=8080)
    p.add_argument("--live", default=LIVE, help="where gina-console tells the brew (its --live-file)")
    p.add_argument("--selftest", action="store_true", help="check it, with no Pi and no phone")
    a = p.parse_args()
    if a.selftest:
        try:
            return selftest()
        except NotImplementedError:
            print("FAIL not built yet")
            return 1
    server = make_server(a.dir, a.host, a.port, a.live)
    print("serving the timers on port %d" % server.server_address[1], flush=True)
    server.serve_forever()
    return 0


if __name__ == "__main__":
    sys.exit(main())
