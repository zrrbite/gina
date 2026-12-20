#!/usr/bin/env python3
"""The weather outside, for the console's top bar.

    weather.py Odense
    weather.py 55.40,10.39
    weather.py --selftest

Asks Open-Meteo (open-meteo.com: free, no key, and DMI's model over
Denmark). A town is found with its place search, the first match; a name
with a comma that isn't found is tried again up to the comma ("Odense,
Fyn" as Odense). Coordinates, given or found, are rounded to two
decimals, about a kilometre, before the forecast is asked. Prints
"<degrees C>\t<WMO weather code>\t<1 by day, 0 by night>", then the place
it found ("Odense, South Denmark, Denmark", or the coordinates), and
exits 0; otherwise one line saying why, and exits 1.
"""
import contextlib
import io
import json
import math
import socket
import sys
import urllib.error
import urllib.parse
import urllib.request

PLACES = "https://geocoding-api.open-meteo.com/v1/search"
FORECAST = "https://api.open-meteo.com/v1/forecast"
TIMEOUT_S = 10


class Failed(Exception):
    """What went wrong, as the console shows it."""


def ask(url, params):
    full = url + "?" + urllib.parse.urlencode(params)
    try:
        with urllib.request.urlopen(full, timeout=TIMEOUT_S) as answer:
            return json.loads(answer.read().decode("utf-8"))
    except (urllib.error.URLError, OSError, ValueError) as e:
        why = getattr(e, "reason", None)
        raise Failed("the weather service didn't answer: %s" % (why if why is not None else e))


def search(name):
    found = ask(PLACES, {"name": name, "count": 1, "language": "en", "format": "json"})
    results = found.get("results") if isinstance(found, dict) else None
    if not results:
        return None
    try:
        first = results[0]
        lat, lon = float(first["latitude"]), float(first["longitude"])
    except (TypeError, KeyError, ValueError, IndexError, AttributeError):
        return None
    # What was found, for the console to show: the town, its region, its
    # country, each once.
    said = []
    for part in (first.get("name"), first.get("admin1"), first.get("country")):
        part = " ".join(str(part or "").split())
        if part and part not in said:
            said.append(part)
    return lat, lon, ", ".join(said)


def coordinates(place):
    """(lat, lon, what was found): given as "lat,lon", or by the place search."""
    parts = place.split(",")
    if len(parts) == 2:
        try:
            lat, lon = float(parts[0]), float(parts[1])
        except ValueError:
            pass
        else:
            if -90 <= lat <= 90 and -180 <= lon <= 180:
                return lat, lon, "%.2f,%.2f" % (lat, lon)
            raise Failed("%s: latitude -90 to 90, longitude -180 to 180" % place)
    found = search(place)
    if found is None and "," in place:
        found = search(place.split(",")[0].strip())
    if found is None:
        raise Failed("no place called %s" % place)
    return found


def weather(lat, lon):
    got = ask(FORECAST, {"latitude": "%.2f" % lat, "longitude": "%.2f" % lon,
                         "current": "temperature_2m,weather_code,is_day"})
    now = got.get("current") if isinstance(got, dict) else None
    if not isinstance(now, dict):
        raise Failed("the weather service answered without the weather")
    try:
        celsius = float(now["temperature_2m"])
        code = int(now["weather_code"])
        day = 1 if int(now["is_day"]) else 0
    except (TypeError, KeyError, ValueError):
        raise Failed("the weather service answered without the weather")
    if not math.isfinite(celsius):
        raise Failed("the weather service answered without the weather")
    return celsius, code, day


def run(argv):
    args = list(argv)
    if args[:1] == ["--"]:
        args = args[1:]
    place = " ".join(args).strip()
    if not place:
        print("weather.py <town or lat,lon>")
        return 1
    try:
        lat, lon, found = coordinates(place)
        celsius, code, day = weather(lat, lon)
    except Failed as e:
        print(e)
        return 1
    print("%.1f\t%d\t%d" % (celsius, code, day))
    print(found)
    return 0


def selftest():
    real = (urllib.request.urlopen, socket.socket)
    asked = []

    class Answer:
        def __init__(self, body):
            self.body = body

        def read(self):
            return self.body

        def __enter__(self):
            return self

        def __exit__(self, *_a):
            return False

    def fake(places, current=None, fail=None):
        def urlopen(url, timeout=None):
            assert timeout == TIMEOUT_S, timeout
            asked.append(url)
            if fail is not None:
                raise fail
            query = urllib.parse.parse_qs(urllib.parse.urlparse(url).query)
            if url.startswith(PLACES):
                hit = places.get(query["name"][0])
                return Answer(json.dumps({"results": [hit]} if hit else {}).encode())
            assert url.startswith(FORECAST), url
            body = {"latitude": float(query["latitude"][0])}
            if current is not None:
                body["current"] = current
            return Answer(json.dumps(body).encode())
        return urlopen

    def no_network(*_a, **_k):
        raise AssertionError("the self-test touched the network")

    places = {"Odense": {"name": "Odense", "latitude": 55.39594, "longitude": 10.38831,
                         "admin1": "South Denmark", "country": "Denmark"},
              "Nørre Snede": {"name": "Nørre Snede", "latitude": 56.0, "longitude": 9.4,
                              "admin1": "Central Jutland", "country": "Denmark"},
              "Aabenraa": {"name": "Aabenraa", "latitude": 55.04, "longitude": 9.42,
                           "admin1": "Aabenraa", "country": "Denmark"}}
    overcast = {"time": "2026-12-20T23:15", "temperature_2m": 4.9, "weather_code": 3, "is_day": 0}
    odense = "4.9\t3\t0\nOdense, South Denmark, Denmark\n"

    def with_fake(urlopen, *argv):
        del asked[:]
        urllib.request.urlopen = urlopen
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            code = run(list(argv))
        return code, out.getvalue()

    socket.socket = no_network
    try:
        code, out = with_fake(fake(places, overcast), "--", "Odense")
        assert (code, out) == (0, odense), (code, out)
        assert "name=Odense&count=1" in asked[0], asked
        assert "latitude=55.40&longitude=10.39" in asked[1], asked
        assert len(asked) == 2, asked

        code, out = with_fake(fake(places, overcast), "55.39581,10.38831")
        assert (code, out) == (0, "4.9\t3\t0\n55.40,10.39\n"), (code, out)
        assert len(asked) == 1 and "latitude=55.40&longitude=10.39" in asked[0], asked

        code, out = with_fake(fake(places, dict(overcast, temperature_2m=-12, is_day=1)), "--",
                              "Nørre", "Snede")
        assert (code, out) == (0, "-12.0\t3\t1\nNørre Snede, Central Jutland, Denmark\n"), out
        assert "name=N%C3%B8rre+Snede" in asked[0], asked

        code, out = with_fake(fake(places, overcast), "Odense, Fyn")
        assert (code, out) == (0, odense), (code, out)
        assert "name=Odense%2C+Fyn" in asked[0] and "name=Odense&" in asked[1], asked

        code, out = with_fake(fake(places, overcast), "Aabenraa")  # a region of its name
        assert (code, out) == (0, "4.9\t3\t0\nAabenraa, Denmark\n"), (code, out)

        code, out = with_fake(fake(places, overcast), "Skagenx")
        assert (code, out) == (1, "no place called Skagenx\n"), (code, out)

        code, out = with_fake(fake(places, overcast), "95,10")
        assert code == 1 and "latitude -90 to 90" in out and not asked, (code, out)

        code, out = with_fake(fake(places), "Odense")
        assert (code, out) == (1, "the weather service answered without the weather\n"), out

        code, out = with_fake(fake(places, dict(overcast, temperature_2m=None)), "Odense")
        assert (code, out) == (1, "the weather service answered without the weather\n"), out

        failing = fake(places, overcast, fail=urllib.error.URLError("timed out"))
        code, out = with_fake(failing, "Odense")
        assert (code, out) == (1, "the weather service didn't answer: timed out\n"), out

        code, out = with_fake(fake(places, overcast, fail=socket.timeout("timed out")), "Odense")
        assert (code, out) == (1, "the weather service didn't answer: timed out\n"), out

        code, out = with_fake(fake(places, overcast), "--")
        assert code == 1 and not asked, (code, out)
    finally:
        urllib.request.urlopen, socket.socket = real
    print("ok")


def main():
    if sys.argv[1:] == ["--selftest"]:
        selftest()
        return 0
    return run(sys.argv[1:])


if __name__ == "__main__":
    sys.exit(main())
