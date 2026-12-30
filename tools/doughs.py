#!/usr/bin/env python3
"""The doughs of the iPhone app, for the console's DOUGHS screens.

    doughs.py [--dir ~/.config/gina] [--cols 64] [<box host[:port]> | -]
    doughs.py --selftest

Reads what the phone left with tools/timer_page.py: phone-now.json, the dough
under way, and phone-bakes.json, the ones that went into the fridge. Sorts
them as the app does: NOW the one in hand, and those out of the fridge or in
the oven; WAITING those in the fridge, a paused one too; BAKES the rest. With a
box host, asks the proofing box (as tools/proofing.py does) for the minutes
of the dough under way that the phone hasn't.

Prints everything the screens say, worded and laid out here, so the console
only draws it. Tab-separated lines; a dough is its "dough" line and the lines
after it:

    doughs  <now>  <waiting>  <bakes>
    dough   <now|waiting|bakes>  <NAME>  <label>
    title   <text>
    sub     <text>
    step    <the running step's timer, as the phone named it>
    bulk    <percent>  <text>
    graph   <low>  <high>  <coldest~warmest a column, or ->, with commas>
    mark    <column>  <column its text starts at>  <text>  <done|next|now|fridge>
    hour    <column its text starts at>  <HH:MM>
    fact    <name>  <text>

Exits 0, also with nothing to show. Python 3.7 (the Pi's), standard library
only.
"""
import contextlib
import io
import json
import math
import os
import re
import sys
import time
import urllib.error
import urllib.request

REFERENCE = 978307200  # the phone counts its seconds from 2001
COLS = 64
PORT = 8081
TIMEOUT_S = 5
MAX_BYTES = 1 << 20
WAITS_S = 4 * 86400.0  # one in the fridge is asked after this long, as on the phone
LOW, HIGH = 25.0, 28.0
FRESH_S = 300.0  # a minute of the box this new is how warm it is now
DOT = " \u00b7 "
MONTHS = "Jan Feb Mar Apr May Jun Jul Aug Sep Oct Nov Dec".split()

fetch = urllib.request.build_opener(urllib.request.ProxyHandler({})).open


def read(path):
    try:
        with open(path, encoding="utf-8") as f:
            return json.load(f)
    except (OSError, ValueError):
        return None


def num(value):
    if isinstance(value, bool) or not isinstance(value, (int, float)) or not math.isfinite(value):
        raise ValueError(value)
    return float(value)


def date(value):
    """The phone's moment, in Unix seconds; None stays None."""
    return None if value is None else num(value) + REFERENCE


def spans(value):
    return [(date(p["start"]), date(p["start"]) + num(p["duration"])) for p in value or []]


def clean(text):
    """One line's worth of a name."""
    return re.sub(r"\s+", " ", str(text)).strip()[:24]


class Dough:
    """A bake's record, as the phone keeps it (ios: BakeRecord)."""

    def __init__(self, raw):
        self.flour, self.water, self.folds = int(num(raw["flourG"])), int(num(raw["waterPct"])), int(num(raw["folds"]))
        self.laps = [(int(num(l["step"])), clean(l["run"]["title"]), date(l["run"]["from"]), date(l["run"]["to"]))
                     for l in raw["laps"]]
        self.fridge = date(raw["fridgeAt"])
        self.out, self.oven, self.baked = date(raw.get("outAt")), date(raw.get("ovenAt")), date(raw.get("bakedAt"))
        self.away = raw.get("isAway")
        self.pauses = spans(raw.get("pauses"))
        self.name = clean(raw.get("name") or "").upper() or "BREAD"
        stars = raw.get("stars")
        self.stars = int(stars) if isinstance(stars, int) and 1 <= stars <= 5 else None
        aim = raw.get("aim") or {}
        self.aim_s = num(aim["minutes"]) * 60 if "minutes" in aim else None
        self.low, self.high, self.minutes = LOW, HIGH, []
        for box in (raw.get("early"), raw.get("box")):
            if box:
                self.low, self.high = num(box["low"]), num(box["high"])
                last = self.minutes[-1][0] if self.minutes else -math.inf
                self.minutes += [(date(m["at"]), num(m["celsius"])) for m in box["minutes"] if date(m["at"]) > last]
        self.paused = None  # under way, and since when it waits in the fridge
        self.under_way = False

    @property
    def start(self):
        return self.laps[0][2] if self.laps else self.fridge

    @property
    def bulk_from(self):
        return next((l[2] for l in self.laps if l[0] > 0), None)

    @property
    def stage_at(self):
        return self.baked or self.oven or self.out or self.fridge

    def paused_s(self, begin, end):
        return sum(max(0.0, min(b, end) - max(a, begin)) for a, b in self.pauses)

    def add(self, minutes, low, high):
        last = self.minutes[-1][0] if self.minutes else -math.inf
        fresh = [m for m in minutes if m[0] > last]
        if fresh:
            self.low, self.high = low, high
            self.minutes += fresh


def length(seconds):
    """"40 min", "2 h 05"."""
    minutes = int(round(max(0.0, seconds) / 60))
    return "%d min" % minutes if minutes < 60 else "%d h %02d" % divmod(minutes, 60)


def clock(at):
    return time.strftime("%H:%M", time.localtime(at))


def day(at):
    t = time.localtime(at)
    return "%d %s" % (t.tm_mday, MONTHS[t.tm_mon - 1])


def when(at, now):
    """The time of day, and the day when it isn't today's."""
    return clock(at) if day(at) == day(now) else "%s on %s" % (clock(at), day(at))


def short(title):
    """A step's timer as the graph names it: "BREAD FOLD 2" and "COIL FOLD 2"
    are FOLD 2."""
    return re.sub(r"^(BREAD|COIL|FIRST) ", "", title)


def stage(d, now):
    if d.under_way:
        return "waiting" if d.paused is not None else "now"
    # As the app's stages have it: one that is baked, put away, or left
    # untold for days is a bake; out of the fridge or in the oven it is in
    # hand again; in the fridge it waits.
    if d.away is True or d.baked is not None:
        return "bakes"
    if d.away is not False and now - d.stage_at >= WAITS_S:
        return "bakes"
    return "waiting" if d.out is None and d.oven is None else "now"


def stars(d):
    return "%d of 5 stars" % d.stars if d.stars else ""


def label(d, where, now):
    if d.under_way and d.paused is None:
        return DOT.join(filter(None, [bulk_text(d, now), folds_text(d)]))
    if d.under_way:
        return "paused in the fridge %s%ssince %s" % (length(now - d.paused), DOT, when(d.paused, now))
    if where == "bakes":
        return DOT.join(filter(None, [day(d.fridge), stars(d)]))
    if d.oven is not None:
        return "in the oven %s" % length(now - d.oven)
    if d.out is not None:
        return "out of the fridge %s" % length(now - d.out)
    return "in the fridge %s%ssince %s" % (length(now - d.fridge), DOT, when(d.fridge, now))


def title(d, where, now):
    if where != "bakes":
        return d.name + DOT + where.upper()
    told = ("BAKED " if d.baked is not None else "") + day(d.baked or d.fridge).upper()
    return DOT.join(filter(None, [d.name, told, stars(d).upper()]))


def sub(d, now):
    parts = ["%d g flour" % d.flour, "%d %% water" % d.water]
    if d.laps:
        parts.append("begun " + when(d.start, now))
        # The whole fermentation: from the first step until the oven, with no
        # timer set and in the fridge too, as on the phone.
        over = d.oven or d.baked
        # One put away or left untold has no end to count to: nothing is said.
        if over or d.under_way or stage(d, now) != "bakes":
            parts.append("%s %s" % ("fermented" if over else "fermenting", length((over or now) - d.start)))
    return DOT.join(parts)


def end(d, now):
    """Where the dough's time in the box ends: now, or the fridge."""
    return (d.paused if d.paused is not None else now) if d.under_way else d.fridge


def bulk_s(d, now):
    begin = d.bulk_from
    if begin is None:
        return None
    to = max(begin, end(d, now))
    return to - begin - d.paused_s(begin, to)


def bulk_text(d, now):
    done = bulk_s(d, now)
    if done is None:
        return ""
    if d.under_way:
        return "bulk %s%s" % (length(done), " of %s" % length(d.aim_s) if d.aim_s else "")
    return length(done) + (", aimed at %s" % length(d.aim_s) if d.aim_s else "")


def folds_text(d):
    return "%d fold%s done" % (d.folds, "" if d.folds == 1 else "s") if d.folds else ""


def in_box(d, now):
    """The box's minutes while the dough was in it: from its first step to
    the fridge, without the pauses there."""
    begin, to = d.start, end(d, now)
    return [(at, c) for at, c in d.minutes
            if begin <= at <= to and not any(a <= at <= b for a, b in d.pauses)]


def box_text(d, now):
    begin = d.bulk_from
    minutes = [(at, c) for at, c in in_box(d, now) if begin is None or at >= begin]
    got = [c for _, c in minutes]
    if not got:
        return ""
    right = sum(1 for c in got if d.low <= round(c, 1) <= d.high)
    text = "average %.1f\u00b0, %.1f to %.1f\u00b0, in the green %d %%" % (
        sum(got) / len(got), min(got), max(got), int(round(100.0 * right / len(got))))
    fresh = d.under_way and d.paused is None and now - minutes[-1][0] < FRESH_S
    return ("now %.1f\u00b0, " % got[-1] if fresh else "") + text


def facts(d, now):
    out = []
    if not d.under_way:
        out.append(("bulk", bulk_text(d, now)))
        out.append(("folds", str(d.folds)))
    out.append(("box", box_text(d, now)))
    waited = d.paused_s(d.start, end(d, now))
    if waited > 0:
        out.append(("paused", "%s in the fridge on the way" % length(waited)))
    if d.under_way:
        if d.paused is not None:
            out.append(("fridge", "paused since %s, %s so far" % (when(d.paused, now), length(now - d.paused))))
        return [f for f in out if f[1]]
    left = d.out or d.oven
    if left is not None:
        out.append(("fridge", "%s, out %s" % (length(left - d.fridge), when(left, now))))
    elif stage(d, now) == "bakes":
        # Put away, or left untold: nobody says it is in there still.
        out.append(("fridge", "in %s, the rest wasn't told" % when(d.fridge, now)))
    else:
        out.append(("fridge", "since %s, %s so far" % (when(d.fridge, now), length(now - d.fridge))))
    if d.oven is not None and d.baked is not None:
        out.append(("oven", "in %s, out %s: %s" % (clock(d.oven), clock(d.baked), length(d.baked - d.oven))))
    elif d.oven is not None:
        out.append(("oven", "in since %s, %s so far" % (when(d.oven, now), length(now - d.oven))))
    return [f for f in out if f[1]]


def graph(d, now, cols):
    """The graph's lines: the temperatures a column, the steps under it and
    the hours under those. Nothing without a step to count from."""
    if not d.laps or cols < 16:
        return []
    begin, to = d.start, end(d, now)
    last = to
    if d.under_way and d.paused is None:
        # Room for what is to come: to the bulk's aim, or a fifth more.
        aimed = d.bulk_from + d.aim_s + d.paused_s(d.bulk_from, now) if d.bulk_from and d.aim_s else 0
        last = max(aimed, begin + (to - begin) * 1.2, begin + 1800)
    last = max(last, begin + 60)
    # The time in the fridge on the way isn't drawn: the box says nothing of
    # the dough then, and a night there would be most of the graph. The line
    # of time is the dough's time in the box; a pause is one mark on it.
    waits = sorted((max(a, begin), min(b, last)) for a, b in d.pauses if a < last and b > begin)

    def warm(at):
        """Seconds in the box from the start to then."""
        return at - begin - sum(max(0.0, min(b, at) - a) for a, b in waits)

    def moment(seconds):
        """When it had been that long in the box."""
        at = begin + seconds
        for a, b in waits:
            if at >= a:
                at += b - a
        return at

    whole = max(60.0, warm(last))

    def col(at):
        return min(cols - 1, max(0, int(warm(at) / whole * (cols - 1) + 0.5)))

    # A column is several minutes: it is drawn from the coldest of them to
    # the warmest, so the few minutes the lid was off for a fold still show.
    spans = [None] * cols
    for at, c in in_box(d, now):
        k = col(at)
        spans[k] = (c, c) if spans[k] is None else (min(spans[k][0], c), max(spans[k][1], c))
    lines = []
    if any(spans):
        lines.append(("graph", "%g" % d.low, "%g" % d.high,
                      ",".join("%.2f~%.2f" % s if s else "-" for s in spans)))

    # The marks, each centred under its moment where there is room.
    marks = [(col(a), "fridge " + length(b - a), "fridge") for a, b in waits]
    # A step's timer runs towards it: the fold is done when its timer ends,
    # as the app counts them. One that the fridge cut short wasn't done; one
    # that went on after a pause ends with its last lap; the one whose timer
    # still runs is yet to come.
    marks.append((0, "START", "done"))
    ends = {}
    for step, name, _, ended in d.laps:
        ends[name] = ended
    for name, ended in ends.items():
        if ended <= to and (d.under_way and d.paused is None or ended < to):
            marks.append((col(ended), short(name), "done"))
        elif d.under_way and d.paused is None and ended <= last:
            marks.append((col(ended), short(name).lower(), "next"))
    if d.under_way and d.paused is None:
        marks.append((col(now), "now", "now"))
    elif d.under_way:
        marks.append((col(to), "FRIDGE", "fridge"))
    else:
        marks.append((cols - 1, "FRIDGE", "fridge"))
    # Where it has come to and the fridge are always named, then what is to
    # come, then the steps, the latest first: one with no room is left out.
    rank = {"now": 0, "fridge": 0, "next": 1, "done": 2}

    def place(brief):
        """The marks that found room, and whether every fold did. brief: the
        folds as F1, F2, and a name may stand a little before its tick."""
        placed, all_folds = [], True
        for at, text, kind in sorted(marks, key=lambda m: (rank[m[2]], -m[0])):
            fold = re.match(r"^FOLD (\d+)$", text, re.I)
            name = ("F" if text.isupper() else "f") + fold.group(1) if brief and fold else text
            ideal = min(max(0, at - len(name) // 2), cols - len(name))
            reach = len(name) + (6 if brief else 0)
            fits = [left for left in range(max(0, at - reach), min(at + 1, cols - len(name)) + 1)
                    if all(left > l + len(t) or left + len(name) < l for _, l, t, _ in placed)]
            if fits:
                placed.append((at, min(fits, key=lambda l: abs(l - ideal)), name, kind))
            elif fold:
                all_folds = False
        return placed, all_folds

    # Beside its moment when there is no room under it. When a fold finds no
    # room even so (the last one, just before the fridge), the folds are F1,
    # F2, F3: all of them named beats some of them spelled out.
    placed, all_folds = place(False)
    if not all_folds:
        placed = place(True)[0]
    lines += [("mark", str(at), str(left), text, kind) for at, left, text, kind in sorted(placed)]
    for k in range(4):
        text = clock(moment(whole * k / 3.0))
        lines.append(("hour", str(min(max(0, (cols - 1) * k // 3 - 2), cols - len(text))), text))
    return lines


def running(d, now):
    """The step whose timer runs: the console has its countdown."""
    if d.under_way and d.paused is None and d.laps and d.laps[-1][3] > now:
        return d.laps[-1][1]
    return ""


def box_minutes(where):
    """(minutes, low, high) of the box's own server, or None."""
    m = re.match(r"^([A-Za-z0-9_][A-Za-z0-9._-]*)(?::([0-9]{1,5}))?$", where or "")
    if not m:
        return None
    try:
        with fetch("http://%s:%d/temperature.json" % (m.group(1), int(m.group(2) or PORT)), timeout=TIMEOUT_S) as answer:
            page = json.loads(answer.read(MAX_BYTES).decode("utf-8"))
        box = next(s for s in page["sensors"] if s["id"] == "box")
        return [(num(a), num(c)) for a, c in box["minutes"]], num(page["low"]), num(page["high"])
    except (urllib.error.URLError, OSError, ValueError, TypeError, KeyError, StopIteration, AttributeError):
        return None


def doughs(folder, now, box=None):
    """The doughs with where each is: now, waiting, bakes, in the screen's order."""
    found = []
    told = read(os.path.join(folder, "phone-now.json"))
    try:
        if isinstance(told, dict) and told.get("bake"):
            d = Dough(told["bake"])
            d.under_way, d.paused = True, date(told.get("pausedAt"))
            if d.laps:
                if d.paused is None and box:
                    got = box_minutes(box)
                    if got:
                        d.add(*got)
                found.append(d)
    except (TypeError, KeyError, ValueError, AttributeError):
        pass
    kept = read(os.path.join(folder, "phone-bakes.json"))
    for raw in kept if isinstance(kept, list) else []:
        try:
            found.append(Dough(raw))
        except (TypeError, KeyError, ValueError, AttributeError):
            pass  # one this doesn't understand: the others are shown
    order = {"now": 0, "waiting": 1, "bakes": 2}
    staged = [(stage(d, now), d) for d in found]
    # The one under way first; then the oldest first, as on the phone; the
    # bakes: the newest first.
    staged.sort(key=lambda s: (order[s[0]], not s[1].under_way if s[0] == "now" else 0,
                               -s[1].fridge if s[0] == "bakes" else s[1].fridge))
    return staged


def lines(folder, now, cols=COLS, box=None):
    staged = doughs(folder, now, box)
    out = [("doughs",) + tuple(str(sum(1 for s, _ in staged if s == w)) for w in ("now", "waiting", "bakes"))]
    for where, d in staged:
        out.append(("dough", where, d.name, label(d, where, now)))
        out.append(("title", title(d, where, now)))
        out.append(("sub", sub(d, now)))
        if running(d, now):
            out.append(("step", running(d, now)))
        done = bulk_s(d, now)
        if d.under_way and done is not None and d.aim_s:
            out.append(("bulk", str(min(100, int(100 * done / d.aim_s))), bulk_text(d, now)[len("bulk "):]))
        out += graph(d, now, cols)
        out += [("fact",) + f for f in facts(d, now)]
    return ["\t".join(part.replace("\t", " ").replace("\n", " ") for part in line) for line in out]


def run(argv):
    folder, cols, box = os.path.expanduser("~/.config/gina"), COLS, None
    args = list(argv)
    try:
        while args:
            a = args.pop(0)
            if a == "--dir":
                folder = args.pop(0)
            elif a == "--cols":
                cols = int(args.pop(0))
            elif a == "--":
                continue
            elif a == "-":
                continue  # the console's "no box to ask"
            elif a.startswith("-") or box is not None:
                raise ValueError(a)
            else:
                box = a
    except (IndexError, ValueError):
        print("doughs.py [--dir folder] [--cols n] [<box host[:port]>]")
        return 1
    print("\n".join(lines(folder, time.time(), cols, box)))
    return 0


def selftest():
    import tempfile

    global fetch
    os.environ["TZ"] = "UTC"
    time.tzset()
    bad = []

    def check(got, wanted, what):
        if got != wanted:
            bad.append(what)
            print("FAIL %s:\n  got    %r\n  wanted %r" % (what, got, wanted))

    base = 1798000000 - 1798000000 % 86400 + 9 * 3600  # 09:00 on a day

    def at(minutes):
        return base + minutes * 60 - REFERENCE

    def lap(step, name, begin, to):
        return {"step": step, "run": {"title": name, "from": at(begin), "to": at(to)}}

    def box(begin, to, celsius=lambda m: 26.0):
        return {"low": 25, "high": 28,
                "minutes": [{"at": at(m), "celsius": celsius(m)} for m in range(begin, to + 1)]}

    laps = [lap(0, "BREAD PREFERMENT", 0, 20), lap(1, "BREAD STRETCH", 20, 50), lap(2, "BREAD FOLD 1", 50, 110),
            lap(2, "BREAD FOLD 2", 110, 170), lap(2, "BREAD FOLD 3", 170, 230)]
    done = {"id": "A", "flourG": 600, "waterPct": 75, "folds": 3, "laps": laps, "fridgeAt": at(335),
            "aim": {"minutes": 300, "risen": 30}, "stars": 4, "name": "Rolls",
            "box": box(0, 335, lambda m: 24.0 if m < 40 else 26.5),
            "outAt": at(335 + 1060), "ovenAt": at(335 + 1125), "bakedAt": at(335 + 1167)}
    cold = {"id": "B", "flourG": 500, "waterPct": 80, "folds": 2, "laps": laps[:4], "fridgeAt": at(3000),
            "pauses": [{"start": at(60), "duration": 1800}]}
    old = {"id": "C", "flourG": 500, "waterPct": 70, "folds": 0, "laps": [], "fridgeAt": at(-20000)}
    live = {"at": at(3100), "pausedAt": None,
            "bake": {"id": "N", "flourG": 500, "waterPct": 80, "folds": 1, "fridgeAt": at(3050), "name": "Focaccia",
                     "laps": [lap(1, "BREAD STRETCH", 2980, 3010), lap(2, "BREAD FOLD 1", 3010, 3070),
                              lap(2, "BREAD FOLD 2", 3070, 3130)],
                     "aim": {"minutes": 300, "risen": 30}, "early": box(2980, 3000)}}

    with tempfile.TemporaryDirectory() as d:
        def put(name, what):
            with open(os.path.join(d, name), "w", encoding="utf-8") as f:
                json.dump(what, f)

        now = base + 3105 * 60
        check(lines(d, now), ["doughs\t0\t0\t0"], "nothing left by the phone: nothing to show")
        put("phone-bakes.json", [cold, done, old, {"id": "broken"}, 7])
        put("phone-now.json", live)
        got = lines(d, now, 64)
        check(got[0], "doughs\t1\t1\t2", "one of each, and the broken ones left out")
        check([l for l in got if l.startswith("dough\t")],
              ["dough\tnow\tFOCACCIA\tbulk 2 h 05 of 5 h 00" + DOT + "1 fold done",
               "dough\twaiting\tBREAD\tin the fridge 1 h 45" + DOT + "since 11:00",
               "dough\tbakes\tROLLS\t%s%s4 of 5 stars" % (day(base), DOT),
               "dough\tbakes\tBREAD\t%s" % day(base - 20000 * 60)], "the doughs, by stage")
        focaccia = got[1:got.index(next(l for l in got if l.startswith("dough\twaiting")))]
        check(focaccia[1:5], ["title\tFOCACCIA" + DOT + "NOW",
                              "sub\t500 g flour" + DOT + "80 % water" + DOT + "begun 10:40" + DOT
                              + "fermenting 2 h 05",
                              "step\tBREAD FOLD 2", "bulk\t41\t2 h 05 of 5 h 00"], "the one under way")
        values = focaccia[5].split("\t")
        check(values[:3] + [len(values[3].split(","))], ["graph", "25", "28", 64], "its graph, a value a column")
        check(values[3].split(",")[0], "26.00~26.00", "from the minutes the phone had, coldest to warmest")
        check(values[3].split(",")[-1], "-", "and none where the time is yet to come")
        check([l.split("\t")[3:] for l in focaccia if l.startswith("mark\t")],
              [["STRETCH", "done"], ["FOLD 1", "done"], ["now", "now"], ["fold 2", "next"]],
              "its steps under it, each where its timer ended, and the one to come")
        check([l.split("\t")[2] for l in focaccia if l.startswith("hour\t")][0], "10:40", "and the hours")
        check([l for l in focaccia if l.startswith("fact\t")],
              ["fact\tbox\taverage 26.0\u00b0, 26.0 to 26.0\u00b0, in the green 100 %"], "what is known of the box")

        rolls = got[got.index(next(l for l in got if l.startswith("dough\tbakes"))):]
        check(rolls[1], "title\tROLLS%sBAKED %s%s4 OF 5 STARS" % (DOT, day(base + 1502 * 60).upper(), DOT),
              "a baked one's title")
        check(rolls[2].split(DOT)[-1], "fermented 24 h 20", "the whole fermentation, until the oven")
        check([l for l in rolls[:20] if l.startswith("fact\t")],
              ["fact\tbulk\t5 h 15, aimed at 5 h 00", "fact\tfolds\t3",
               "fact\tbox\taverage 26.3\u00b0, 24.0 to 26.5\u00b0, in the green 94 %",
               "fact\tfridge\t17 h 40, out 08:15 on %s" % day(base + 1395 * 60),
               "fact\toven\tin 09:20, out 10:02: 42 min"], "and what it came to")
        check([l.split("\t")[3] for l in rolls[:20] if l.startswith("mark\t")][-1], "FRIDGE", "the fridge ends its graph")
        late = dict(done, laps=laps[:4] + [lap(2, "COIL FOLD 3", 170, 328)])
        put("phone-bakes.json", [late])
        check([l.split("\t")[1:4] for l in lines(d, now, 64) if l.startswith("mark\t")][-2:],
              [["62", "55", "F3"], ["63", "58", "FRIDGE"]], "a fold just before the fridge is still named: F1, F2, F3")
        put("phone-bakes.json", [cold, done, old, {"id": "broken"}, 7])
        waiting = got[got.index(next(l for l in got if l.startswith("dough\twaiting"))):]
        check([l for l in waiting[:16] if l.startswith("fact\t")],
              ["fact\tbulk\t49 h 10", "fact\tfolds\t2", "fact\tpaused\t30 min in the fridge on the way",
               "fact\tfridge\tsince 11:00, 1 h 45 so far"], "one in the fridge")
        paused = [l.split("\t") for l in waiting[:16]]
        check([m[3:] for m in paused if m[0] == "mark"],
              [["fridge 30 min", "fridge"], ["FRIDGE", "fridge"]],
              "a pause in the fridge is a mark, not a stretch of the graph")
        check([h[2] for h in paused if h[0] == "hour"][-1], clock(base + 3000 * 60), "and the hours go on after it")

        # Paused in the fridge: it waits. Baked a while ago: a bake.
        put("phone-now.json", dict(live, pausedAt=at(3080)))
        got = lines(d, now)
        check((got[0], got[1]), ("doughs\t0\t2\t2", "dough\twaiting\tBREAD\tin the fridge 1 h 45" + DOT + "since 11:00"),
              "a paused one waits, after the older one")
        check(got[got.index(next(l for l in got if "FOCACCIA" in l))].split("\t")[3],
              "paused in the fridge 25 min" + DOT + "since 12:20", "and says since when")
        put("phone-now.json", {"at": 1, "bake": None})
        put("phone-bakes.json", [dict(done, bakedAt=at(3000))])
        check(lines(d, now)[:2], ["doughs\t0\t0\t1", "dough\tbakes\tROLLS\t%s%s4 of 5 stars" % (day(base), DOT)],
              "baked: a bake")
        put("phone-now.json", live)
        put("phone-bakes.json", [dict(done, bakedAt=None, ovenAt=at(3090)), dict(cold, outAt=at(3075))])
        got = lines(d, now)
        check([l for l in got if l.startswith("dough\t")],
              ["dough\tnow\tFOCACCIA\tbulk 2 h 05 of 5 h 00" + DOT + "1 fold done",
               "dough\tnow\tROLLS\tin the oven 15 min", "dough\tnow\tBREAD\tout of the fridge 30 min"],
              "out of the fridge or in the oven: in hand again, after the one under way")
        check(next(l for l in got if l.startswith("title\tROLLS")), "title\tROLLS" + DOT + "NOW", "and titled so")
        put("phone-now.json", {"at": 1, "bake": None})
        put("phone-bakes.json", [dict(cold, isAway=True)])
        check(lines(d, now)[0], "doughs\t0\t0\t1", "put away: a bake")
        check(lines(d, now)[3].split(DOT)[-1][:5], "begun", "and no fermentation that counts on for ever")

        # The box's own minutes for the one under way.
        put("phone-now.json", live)
        real, asked = fetch, []

        def fake(url, timeout=None):
            asked.append(url)
            page = {"now": now, "low": 25, "high": 28, "sensors": [
                {"id": "other", "minutes": []},
                {"id": "box", "minutes": [[base + m * 60, 29.0] for m in range(2990, 3106)]}]}
            return io.BytesIO(json.dumps(page).encode())

        try:
            fetch = fake
            got = lines(d, now, 64, "kitchen-mac.local")
            check(asked, ["http://kitchen-mac.local:8081/temperature.json"], "the box is asked")
            check(next(l for l in got if l.startswith("fact\tbox")),
                  "fact\tbox\tnow 29.0\u00b0, average 28.5\u00b0, 26.0 to 29.0\u00b0, in the green 17 %",
                  "and its minutes follow the phone's")
            fetch = lambda url, timeout=None: (_ for _ in ()).throw(urllib.error.URLError("no"))
            check(next(l for l in lines(d, now, 64, "x") if l.startswith("fact\tbox")).split("\t")[2][:7], "average",
                  "a box that doesn't answer: the phone's minutes")
        finally:
            fetch = real

        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            code = run(["--dir", d, "--cols", "40", "--", "-"])
        check((code, out.getvalue().splitlines()[0]), (0, "doughs\t1\t0\t1"), "as the console runs it")
        with contextlib.redirect_stdout(io.StringIO()):
            check([run(a) for a in (["--cols"], ["--what"], ["a", "b"], ["--cols", "x"])], [1, 1, 1, 1], "what it can't be asked")
    print("%d failed" % len(bad) if bad else "ok")
    return 1 if bad else 0


def main():
    if sys.argv[1:] == ["--selftest"]:
        return selftest()
    return run(sys.argv[1:])


if __name__ == "__main__":
    sys.exit(main())
