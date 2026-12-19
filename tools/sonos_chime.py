#!/usr/bin/env python3
"""An alarm on the Sonos speakers, for a timer that ends.

    sonos_chime.py --speakers "Kitchen, Living Room"
    sonos_chime.py --speakers all --sound chime
    sonos_chime.py --selftest

Each speaker plays it over what it plays, the music turned down for it,
not stopped: an audio clip, on the speaker's local websocket (port 1443),
the way Home Assistant announces. The alarm is an alarm clock's beeps,
made here and served from here for the few seconds the speakers take to
fetch it; --sound chime is Sonos's own chime instead. The speakers are found on
the network (SSDP) and picked by the names Sonos gives them, so a new
address doesn't lose them. Standard library only, Python 3.7 and up: the
Pi's. Exit 0 when every speaker asked took the chime, 1 otherwise.
"""
import argparse
import base64
import http.server
import io
import json
import math
import os
import re
import socket
import ssl
import struct
import sys
import threading
import time
import wave

# What sonos-websocket (Home Assistant's) sends; the speakers ask for a key,
# not for this one.
API_KEY = "123e4567-e89b-12d3-a456-426655440000"
PROTOCOL = "v1.api.smartspeaker.audio"
TIMEOUT_S = 5


def pick(players, wanted):
    """The players named in wanted (a comma between, any case), or all of
    them that take a clip; and the names that found none."""
    able = [p for p in players if "AUDIO_CLIP" in p.get("capabilities", [])]
    if wanted.strip().lower() == "all":
        return able, []
    chosen, missing = [], []
    for name in [n.strip() for n in wanted.split(",") if n.strip()]:
        found = [p for p in able if p.get("name", "").lower() == name.lower()]
        if found:
            chosen += [p for p in found if p not in chosen]
        else:
            missing.append(name)
    return chosen, missing


def host_of(ws_url):
    m = re.match(r"wss://([^:/]+)", ws_url)
    return m.group(1) if m else ws_url


def ssdp_host(reply):
    m = re.search(r"^location:\s*https?://([^:/\s]+)", reply, re.I | re.M)
    return m.group(1) if m else None


def clip_command(player_id, url=None):
    """Without a url, Sonos's own chime; with one, the sound there."""
    body = {"name": "gina timer", "appId": "gina-console"}
    if url:
        body.update({"clipType": "CUSTOM", "streamUrl": url})
    return [{"namespace": "audioClip:1", "command": "loadAudioClip", "playerId": player_id}, body]


RATE = 22050
BEEP = (0.09, 0.06)  # seconds on, seconds off
BEEPS, BREATH, ROUNDS = 4, 0.45, 6
TONE_HZ = 1000.0


def alarm_wav():
    """An alarm clock's beeps as a WAV: four quick ones and a breath, six
    times, a buzzer's tone (odd harmonics), its edges softened so they
    don't click."""
    on, off = BEEP
    beep = []
    n_on = int(RATE * on)
    edge = int(RATE * 0.004)
    for i in range(n_on):
        t = i / RATE
        x = sum(math.sin(2 * math.pi * TONE_HZ * k * t) / k for k in (1, 3, 5))
        env = min(1.0, i / edge, (n_on - 1 - i) / edge)
        beep.append(x * env)
    round_ = []
    for _ in range(BEEPS):
        round_ += beep + [0.0] * int(RATE * off)
    round_ += [0.0] * int(RATE * BREATH)
    samples = round_ * ROUNDS
    scale = 0.8 * 32767 / max(abs(x) for x in samples)
    pcm = struct.pack("<%dh" % len(samples), *(int(round(x * scale)) for x in samples))
    out = io.BytesIO()
    w = wave.open(out, "wb")
    w.setnchannels(1)
    w.setsampwidth(2)
    w.setframerate(RATE)
    w.writeframes(pcm)
    w.close()
    return out.getvalue()


class Served:
    """The alarm on a port of its own, for the speakers to fetch; counts
    the fetches that got all of it."""

    def __init__(self, data):
        done = threading.Condition()
        count = [0]

        class Handler(http.server.BaseHTTPRequestHandler):
            def head(self):
                if self.path.split("?")[0] != "/alarm.wav":
                    self.send_error(404)
                    return False
                self.send_response(200)
                self.send_header("Content-Type", "audio/wav")
                self.send_header("Content-Length", str(len(data)))
                self.end_headers()
                return True

            def do_HEAD(self):
                self.head()

            def do_GET(self):
                if self.head():
                    self.wfile.write(data)
                    with done:
                        count[0] += 1
                        done.notify_all()

            def log_message(self, *_):
                pass

        self._done, self._count = done, count
        self.server = http.server.ThreadingHTTPServer(("", 0), Handler)
        self.server.daemon_threads = True
        self.port = self.server.server_address[1]
        threading.Thread(target=self.server.serve_forever, daemon=True).start()

    def wait_for(self, n, timeout_s):
        with self._done:
            return self._done.wait_for(lambda: self._count[0] >= n, timeout_s)

    def close(self):
        self.server.shutdown()
        self.server.server_close()


def encode_frame(data, mask):
    n = len(data)
    head = struct.pack("!BB", 0x81, 0x80 | n) if n < 126 else struct.pack("!BBH", 0x81, 0xFE, n)
    return head + mask + bytes(b ^ mask[i % 4] for i, b in enumerate(data))


def read_exact(sock, n):
    out = b""
    while len(out) < n:
        chunk = sock.recv(n - len(out))
        if not chunk:
            raise OSError("the speaker closed the connection")
        out += chunk
    return out


def read_frame(sock):
    b1 = read_exact(sock, 2)[1]
    n = b1 & 0x7F
    if n == 126:
        n = struct.unpack("!H", read_exact(sock, 2))[0]
    elif n == 127:
        n = struct.unpack("!Q", read_exact(sock, 8))[0]
    return read_exact(sock, n)


class Speaker:
    """One speaker's websocket."""

    def __init__(self, host):
        ctx = ssl.create_default_context()
        ctx.check_hostname = False
        ctx.verify_mode = ssl.CERT_NONE  # the speaker signs its own
        self.sock = ctx.wrap_socket(socket.create_connection((host, 1443), timeout=TIMEOUT_S))
        nonce = base64.b64encode(os.urandom(16)).decode()
        self.sock.sendall(("GET /websocket/api HTTP/1.1\r\nHost: %s:1443\r\n"
                           "Upgrade: websocket\r\nConnection: Upgrade\r\n"
                           "Sec-WebSocket-Key: %s\r\nSec-WebSocket-Version: 13\r\n"
                           "Sec-WebSocket-Protocol: %s\r\nX-Sonos-Api-Key: %s\r\n\r\n"
                           % (host, nonce, PROTOCOL, API_KEY)).encode())
        head = b""
        while b"\r\n\r\n" not in head:
            head += read_exact(self.sock, 1)
        status = head.split(b"\r\n", 1)[0].decode(errors="replace")
        if " 101 " not in status:
            raise OSError("the speaker said " + status)

    def ask(self, message):
        self.sock.sendall(encode_frame(json.dumps(message).encode(), os.urandom(4)))
        head, body = json.loads(read_frame(self.sock).decode())
        return head, body

    def close(self):
        self.sock.close()


def find_hosts(wait_s=1.5):
    """The Sonos speakers that answer a search, in the order they do."""
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.settimeout(0.3)
    s.sendto(b'M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: "ssdp:discover"\r\n'
             b"MX: 1\r\nST: urn:schemas-upnp-org:device:ZonePlayer:1\r\n\r\n",
             ("239.255.255.250", 1900))
    hosts, end = [], time.time() + wait_s
    while time.time() < end:
        try:
            reply, _ = s.recvfrom(4096)
        except socket.timeout:
            if hosts:
                break  # one is enough to ask for the rest
            continue
        h = ssdp_host(reply.decode(errors="replace"))
        if h and h not in hosts:
            hosts.append(h)
    s.close()
    return hosts


def players_from(host):
    sp = Speaker(host)
    try:
        head, _ = sp.ask([{}, {}])  # not a command, but it answers with the household
        _, body = sp.ask([{"namespace": "groups:1", "command": "getGroups",
                           "householdId": head.get("householdId")}, {}])
        return body.get("players", [])
    finally:
        sp.close()


def chime(wanted, host=None, sound="alarm"):
    hosts = [host] if host else find_hosts()
    if not hosts:
        print("no Sonos speaker answered on the network", file=sys.stderr)
        return 1
    players, why = None, ""
    for h in hosts:
        try:
            players = players_from(h)
            break
        except (OSError, ValueError) as e:
            why = "%s: %s" % (h, e)
    if players is None:
        print("no speaker would say who's there: " + why, file=sys.stderr)
        return 1
    chosen, missing = pick(players, wanted)
    ok = not missing
    for name in missing:
        print("no speaker called %s takes a chime" % name, file=sys.stderr)
    served = Served(alarm_wav()) if sound == "alarm" else None
    took = 0
    try:
        for p in chosen:
            try:
                sp = Speaker(host_of(p["websocketUrl"]))
                try:
                    # Our address as the speaker sees it: the one we reached it from.
                    url = ("http://%s:%d/alarm.wav" % (sp.sock.getsockname()[0], served.port)
                           if served else None)
                    head, body = sp.ask(clip_command(p["id"], url))
                finally:
                    sp.close()
                if head.get("success"):
                    took += 1
                    print("%s: %s" % (sound, p["name"]))
                else:
                    ok = False
                    print("%s said no: %s" % (p["name"], body.get("errorCode", head)),
                          file=sys.stderr)
            except (OSError, ValueError) as e:
                ok = False
                print("%s: %s" % (p["name"], e), file=sys.stderr)
        if served and took and not served.wait_for(took, 15.0):
            ok = False
            print("a speaker took the alarm but never fetched it", file=sys.stderr)
    finally:
        if served:
            served.close()
    return 0 if ok and chosen else 1


def selftest():
    players = [
        {"name": "Kitchen", "id": "RINCON_A", "capabilities": ["PLAYBACK", "AUDIO_CLIP"],
         "websocketUrl": "wss://192.168.86.123:1443/websocket/api"},
        {"name": "Living Room", "id": "RINCON_B", "capabilities": ["AUDIO_CLIP"],
         "websocketUrl": "wss://192.168.86.90:1443/websocket/api"},
        {"name": "Sub", "id": "RINCON_C", "capabilities": [],
         "websocketUrl": "wss://192.168.86.7:1443/websocket/api"},
    ]
    ids = lambda ps: [p["id"] for p in ps]
    # Names as Sonos has them, any case, a comma between.
    assert pick(players, "kitchen, Living Room") == (players[:2], [])
    # all: every one that takes a clip.
    assert ids(pick(players, "all")[0]) == ["RINCON_A", "RINCON_B"]
    # One that isn't there is said, the others still chime.
    assert pick(players, "Kitchen, Bathroom") == ([players[0]], ["Bathroom"])
    assert pick(players, "Sub") == ([], ["Sub"])
    assert host_of(players[1]["websocketUrl"]) == "192.168.86.90"
    assert ssdp_host("HTTP/1.1 200 OK\r\nCACHE-CONTROL: max-age = 1800\r\n"
                     "Location: http://192.168.86.123:1400/xml/device_description.xml\r\n\r\n") == "192.168.86.123"
    assert ssdp_host("HTTP/1.1 200 OK\r\n\r\n") is None
    assert clip_command("RINCON_A") == [
        {"namespace": "audioClip:1", "command": "loadAudioClip", "playerId": "RINCON_A"},
        {"name": "gina timer", "appId": "gina-console"}]
    # The alarm: a sound of our own, which the speaker fetches from us.
    url = "http://192.168.86.40:8123/alarm.wav"
    assert clip_command("RINCON_A", url)[1] == {
        "name": "gina timer", "appId": "gina-console", "clipType": "CUSTOM", "streamUrl": url}

    # Martin: "a more alarm-sounding alarm". An alarm clock's beeps, four
    # quick ones and a breath, again and again: loud, not clipped, silent
    # between the beeps so they stand apart.
    import io
    import wave
    w = wave.open(io.BytesIO(alarm_wav()))
    assert (w.getnchannels(), w.getsampwidth(), w.getframerate()) == (1, 2, RATE)
    n = w.getnframes()
    assert 4.0 <= n / RATE <= 8.0
    pcm = struct.unpack("<%dh" % n, w.readframes(n))
    peak = max(abs(x) for x in pcm)
    assert 0.5 * 32767 < peak < 32767
    beep_s, gap_s = BEEP
    assert max(abs(x) for x in pcm[int(RATE * (beep_s + 0.01)):int(RATE * (beep_s + gap_s - 0.01))]) == 0
    assert max(abs(x) for x in pcm[int(RATE * 0.6):int(RATE * 1.0)]) == 0  # the breath

    # Served for the speaker to fetch, and counted when it has it all.
    import urllib.request
    served = Served(b"RIFF-a-sound")
    try:
        got = urllib.request.urlopen("http://127.0.0.1:%d/alarm.wav" % served.port, timeout=3).read()
        assert got == b"RIFF-a-sound"
        assert served.wait_for(1, 3.0)
        try:
            urllib.request.urlopen("http://127.0.0.1:%d/other" % served.port, timeout=3)
            assert False, "only the alarm is served"
        except urllib.error.HTTPError as e:
            assert e.code == 404
    finally:
        served.close()

    # A frame out is masked; one in is not, and may have a 16-bit length.
    class Wire:
        def __init__(self, data):
            self.data = data

        def recv(self, n):
            out, self.data = self.data[:n], self.data[n:]
            return out

    out = encode_frame(b"x" * 200, b"\x01\x02\x03\x04")
    assert out[:4] == b"\x81\xfe\x00\xc8" and out[4:8] == b"\x01\x02\x03\x04"
    assert bytes(b ^ (1, 2, 3, 4)[i % 4] for i, b in enumerate(out[8:])) == b"x" * 200
    assert read_frame(Wire(b"\x81\x07" + b'[{},{}]')) == b"[{},{}]"
    assert read_frame(Wire(b"\x81\x7e\x00\xc8" + b"y" * 200)) == b"y" * 200
    print("ok")


def main():
    ap = argparse.ArgumentParser(description="A chime on the Sonos speakers.")
    ap.add_argument("--speakers", default="all", help='names, "Kitchen, Living Room", or all')
    ap.add_argument("--host", help="a speaker's address, to skip looking for one")
    ap.add_argument("--sound", choices=["alarm", "chime"], default="alarm",
                    help="the alarm clock's beeps (made here), or Sonos's own chime")
    ap.add_argument("--selftest", action="store_true")
    a = ap.parse_args()
    if a.selftest:
        selftest()
        return 0
    return chime(a.speakers, a.host, a.sound)


if __name__ == "__main__":
    sys.exit(main())
