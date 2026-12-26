#!/usr/bin/env python3
"""The temperature in the proofing box, for the console's top bar.

    proofing.py <host[:port]>
    proofing.py --selftest

Asks the proofing box's own little server (proofing_box.py, port 8081,
GET /temperature.json), the one its iPhone app reads: on whichever machine on
the home Wi-Fi the box's sensor is plugged into. Prints "<state>\t<degrees
C>\t<low>\t<high>", low and high being the range the dough wants, and exits 0.
The state is "ok"; "fault" when the sensor says what can't be (a wire may be
off); or "silent" when nothing has come from it for a minute. For those two
the degrees are "-". Otherwise one line saying why, and exits 1: also when the
box has been silent for half an hour, since then nothing is proofing.

Python 3.7 (the Pi's), standard library only.
"""
import contextlib
import io
import json
import math
import re
import sys
import urllib.error
import urllib.request

PORT = 8081
TIMEOUT_S = 10
OVER_S = 30 * 60  # silent this long: put away, not in trouble
MAX_BYTES = 1 << 20  # half a day, a value a minute, is some 30 kB


class Failed(Exception):
    """What went wrong, as the console shows it."""


# No proxy: it is on the home network.
fetch = urllib.request.build_opener(urllib.request.ProxyHandler({})).open


def address(where):
    m = re.match(r"^([A-Za-z0-9_][A-Za-z0-9._-]*)(?::([0-9]{1,5}))?$", where)
    if not m or not 0 < int(m.group(2) or PORT) < 65536:
        raise Failed("%s: a computer's name or address, and :port if it isn't %d" % (where, PORT))
    return "http://%s:%d/temperature.json" % (m.group(1), int(m.group(2) or PORT))


def ask(where):
    url = address(where)
    try:
        with fetch(url, timeout=TIMEOUT_S) as answer:
            return json.loads(answer.read(MAX_BYTES).decode("utf-8"))
    except (urllib.error.URLError, OSError, ValueError) as e:
        why = getattr(e, "reason", None)
        raise Failed("the proofing box at %s didn't answer: %s" % (where, why if why else e))


def number(value):
    got = float(value)
    if not math.isfinite(got):
        raise ValueError(value)
    return got


def reading(page):
    """(state, degrees or None, low, high) of the sensor in the box; the page
    has the one outside it too."""
    try:
        low, high = number(page["low"]), number(page["high"])
        box = next(s for s in page["sensors"] if s["id"] == "box")
        if box.get("fault"):
            return "fault", None, low, high
        if box["celsius"] is not None:
            return "ok", number(box["celsius"]), low, high
        seen = box.get("seenAt")
        silent = None if seen is None else number(page["now"]) - number(seen)
    except (TypeError, KeyError, ValueError, AttributeError, StopIteration):
        raise Failed("the proofing box answered without a temperature")
    if silent is None or silent > OVER_S:
        raise Failed("the proofing box has had no temperature for a while")
    return "silent", None, low, high


def run(argv):
    args = list(argv)
    if args[:1] == ["--"]:
        args = args[1:]
    if len(args) != 1:
        print("proofing.py <host[:port]>")
        return 1
    try:
        state, celsius, low, high = reading(ask(args[0]))
    except Failed as e:
        print(e)
        return 1
    print("%s\t%s\t%g\t%g" % (state, "-" if celsius is None else "%.2f" % celsius, low, high))
    return 0


def selftest():
    global fetch
    real, asked = fetch, []

    def with_fake(body, *argv):
        """What it says, and how it ends, when the box answers body."""
        def fake(url, timeout=None):
            assert timeout == TIMEOUT_S, timeout
            asked.append(url)
            if isinstance(body, Exception):
                raise body
            return io.BytesIO(body if isinstance(body, bytes) else json.dumps(body).encode())

        global fetch
        fetch = fake
        del asked[:]
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            code = run(list(argv))
        return code, out.getvalue()

    def page(**box):
        sensor = dict({"id": "box", "celsius": 26.94, "fault": False, "seenAt": 990.0, "minutes": []}, **box)
        other = {"id": "other", "celsius": 21.0, "fault": False, "seenAt": 999.0, "minutes": []}
        return {"now": 1000.0, "low": 25.0, "high": 29.0, "sensors": [other, sensor]}

    without = (1, "the proofing box answered without a temperature\n")
    over = (1, "the proofing box has had no temperature for a while\n")
    try:
        def check(got, wanted):
            assert got == wanted, (got, wanted)

        check(with_fake(page(), "--", "kitchen-mac.local"), (0, "ok\t26.94\t25\t29\n"))
        check(asked, ["http://kitchen-mac.local:8081/temperature.json"])
        check(with_fake(page(), "localhost:9000"), (0, "ok\t26.94\t25\t29\n"))
        check(asked, ["http://localhost:9000/temperature.json"])
        check(with_fake(page(celsius=None, fault=True), "x"), (0, "fault\t-\t25\t29\n"))
        check(with_fake(page(celsius=None, seenAt=800.0), "x"), (0, "silent\t-\t25\t29\n"))
        check(with_fake(page(celsius=None, seenAt=-801.0), "x"), over)
        check(with_fake(page(celsius=None, seenAt=None), "x"), over)
        for broken in ({}, [], None, {"now": 1, "low": 25, "high": 29, "sensors": []}, page(celsius="warm"),
                       page(celsius=float("nan"))):
            check(with_fake(broken, "x"), without)
        check(with_fake(b"<html>", "x")[0], 1)
        check(with_fake(urllib.error.URLError("timed out"), "x"),
              (1, "the proofing box at x didn't answer: timed out\n"))
        for bad in ("", "http://x", "x/y", "x:0", "x:99999", "x:", "-x", "a@b", "a b"):
            code, _ = with_fake(page(), "--", bad)
            assert code == 1 and not asked, bad
        assert with_fake(page())[0] == 1 and not asked
    finally:
        fetch = real
    print("ok")


def main():
    if sys.argv[1:] == ["--selftest"]:
        selftest()
        return 0
    return run(sys.argv[1:])


if __name__ == "__main__":
    sys.exit(main())
