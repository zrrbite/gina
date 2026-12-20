#!/usr/bin/env python3
"""An alarm on the Sonos speakers, for a timer that ends.

    sonos_chime.py --speakers "Kitchen, Living Room"
    sonos_chime.py --speakers all --say "Coil fold 3 is done."
    sonos_chime.py --speakers all --say "Pizza er færdig." --voice da
    sonos_chime.py --speakers all --sound chime
    sonos_chime.py --say "Oven is done." --write /tmp/clip.wav
    sonos_chime.py --selftest

Each speaker plays it over what it plays, the music turned down for it,
not stopped: an audio clip, on the speaker's local websocket (port 1443),
the way Home Assistant announces. The sound is a marimba, three rising
notes twice, made here and served from here for the few seconds the
speakers take to fetch it; --sound alarm is an alarm clock's beeps, --sound
chime Sonos's own chime. The speakers are found on
the network (SSDP) and picked by the names Sonos gives them, so a new
address doesn't lose them. --say adds a voice after the beeps, which timer
ended, made by --speak (Piper, from tools/install_piper.sh): text in, a WAV
out; --voice da uses the Danish one (speak-da). Without it, or if it fails
or takes over 8 s, the sound plays alone.
--write makes the clip and saves it instead, asking no speaker: a silent
check. Standard library only, Python 3.7 and up: the Pi's. Exit 0 when
every speaker asked took the chime, 1 otherwise.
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
import subprocess
import sys
import tempfile
import threading
import time
import wave

# What sonos-websocket (Home Assistant's) sends; the speakers ask for a key,
# not for this one.
API_KEY = "123e4567-e89b-12d3-a456-426655440000"
PROTOCOL = "v1.api.smartspeaker.audio"
TIMEOUT_S = 5


def pick(players, wanted, need="AUDIO_CLIP"):
    """The players named in wanted (a comma between, any case), or all of
    them that can do what's needed (a clip; for music, PLAYBACK); and the
    names that found none."""
    able = [p for p in players if need in p.get("capabilities", [])]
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


def struck(out, f, start, partials, dur):
    """A struck bar into out, a list of samples: partials (ratio, amp,
    decay_s) of f, from start for dur seconds, a 3 ms attack."""
    n0, n = int(start * RATE), int(dur * RATE)
    if len(out) < n0 + n:
        out.extend([0.0] * (n0 + n - len(out)))
    att = int(0.003 * RATE)
    for i in range(n):
        t = i / RATE
        x = sum(a * math.exp(-t / d) * math.sin(2 * math.pi * f * r * t) for r, a, d in partials)
        out[n0 + i] += x * min(1.0, i / att)


def pcm_wav(samples, peak):
    """Samples as a mono 16-bit WAV at RATE, scaled to peak of full."""
    scale = peak * 32767 / max(abs(x) for x in samples)
    pcm = struct.pack("<%dh" % len(samples), *(int(round(x * scale)) for x in samples))
    out = io.BytesIO()
    w = wave.open(out, "wb")
    w.setnchannels(1)
    w.setsampwidth(2)
    w.setframerate(RATE)
    w.writeframes(pcm)
    w.close()
    return out.getvalue()


MARIMBA = [(1.0, 1.0, 0.35), (4.0, 0.25, 0.08), (9.2, 0.06, 0.04)]
MARIMBA_NOTES = (523.25, 659.25, 783.99)  # C5 E5 G5


def marimba_wav():
    """Martin's pick of three on the Kitchen speaker: C, E, G on a marimba,
    0.16 s apart, twice with a breath between, about 2 s."""
    samples = []
    for k, f in enumerate(MARIMBA_NOTES * 2):
        struck(samples, f, k * 0.16 + (0.55 if k >= 3 else 0.0), MARIMBA, 0.9)
    return pcm_wav(samples, 0.6)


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


# The voice after the beeps (tools/install_piper.sh): text on standard
# input, a WAV to the path it's given.
SPEAK = os.path.expanduser("~/.local/share/piper/speak")
SPEAK_DA = os.path.expanduser("~/.local/share/piper/speak-da")
VOICE_TIMEOUT_S = 8.0
PAUSE_S = 0.4  # between the beeps and the voice
# Piper's voice peaks at full scale but its body is far softer than the
# beeps ("the voice is a bit quiet"). A soft curve, tanh, makes the body
# about twice as loud (+6 dB) and keeps the peaks where they were: louder
# without clipping.
VOICE_DRIVE = 2.0


def louder(pcm):
    """16-bit samples with their quiet parts raised and their peaks kept."""
    top = math.tanh(VOICE_DRIVE)
    s = struct.unpack("<%dh" % (len(pcm) // 2), pcm)
    return struct.pack("<%dh" % len(s),
                       *(int(round(32767 * math.tanh(VOICE_DRIVE * x / 32768) / top)) for x in s))


def voice_wav(text, speak=SPEAK, timeout_s=VOICE_TIMEOUT_S):
    """The voice saying text, as a WAV, and ""; or None and why. A voice
    that's missing, fails or hangs costs nothing but itself."""
    if not (os.path.isfile(speak) and os.access(speak, os.X_OK)):
        return None, "no voice: %s isn't there" % speak
    fd, path = tempfile.mkstemp(prefix="sonos-voice-", suffix=".wav")
    os.close(fd)
    # Its errors to a file, not a pipe: a pipe left full could stall it.
    errors = tempfile.TemporaryFile()

    def last_error():
        errors.seek(0)
        said = [l for l in errors.read().decode("utf-8", "replace").splitlines() if l.strip()]
        return ": " + said[-1].strip() if said else ""

    try:
        done = subprocess.run([speak, path], input=text.encode("utf-8"),
                              stdout=subprocess.DEVNULL, stderr=errors,
                              timeout=timeout_s)
        if done.returncode != 0:
            return None, "the voice failed (exit %d)%s" % (done.returncode, last_error())
        with open(path, "rb") as f:
            data = f.read()
        return (data, "") if data else (None, "the voice made nothing" + last_error())
    except subprocess.TimeoutExpired:
        return None, "the voice took longer than %g s" % timeout_s
    except OSError as e:
        return None, "the voice: %s" % e
    finally:
        errors.close()
        try:
            os.unlink(path)
        except OSError:
            pass


def joined(alarm, voice):
    """The alarm, a pause, then the voice, at the alarm's rate: a voice made
    at another rate is resampled, so it keeps its pitch. One that isn't
    16-bit mono is left off."""
    a = wave.open(io.BytesIO(alarm))
    pcm = a.readframes(a.getnframes())
    try:
        v = wave.open(io.BytesIO(voice))
        if (v.getnchannels(), v.getsampwidth()) != (1, 2):
            print("the voice isn't 16-bit mono: the beeps alone", file=sys.stderr)
            return alarm
        rate = v.getframerate()
        spoken = v.readframes(v.getnframes())
    except (wave.Error, EOFError) as e:
        print("the voice isn't a WAV (%s): the beeps alone" % e, file=sys.stderr)
        return alarm
    if rate != RATE:
        src = struct.unpack("<%dh" % (len(spoken) // 2), spoken)
        n = int(len(src) * RATE / rate)
        spoken = struct.pack("<%dh" % n,
                             *(src[min(len(src) - 1, int(i * rate / RATE))] for i in range(n)))
    spoken = louder(spoken)
    out = io.BytesIO()
    w = wave.open(out, "wb")
    w.setnchannels(1)
    w.setsampwidth(2)
    w.setframerate(RATE)
    w.writeframes(pcm + b"\0\0" * int(RATE * PAUSE_S) + spoken)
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


SOUNDS = {"marimba": marimba_wav, "alarm": alarm_wav}


def chime(wanted, host=None, sound="marimba", say=None, speak=None, write=None, voice="en"):
    # The sound and the voice are made while the speakers are looked for:
    # on the Pi the voice takes about 2 s, the marimba 1.1 s and looking
    # 1.5 s, side by side, not one after another.
    spoken = {}
    maker = None
    speak = speak or (SPEAK_DA if voice == "da" else SPEAK)
    if say and sound in SOUNDS:
        def make():
            spoken["wav"], spoken["why"] = voice_wav(say, speak)
        maker = threading.Thread(target=make, daemon=True)
        maker.start()
    made = {}
    sounder = None
    if sound in SOUNDS:
        def make_sound():
            made["wav"] = SOUNDS[sound]()
        sounder = threading.Thread(target=make_sound, daemon=True)
        sounder.start()

    def clip():
        if sounder:
            sounder.join()
        data = made["wav"] if "wav" in made else SOUNDS[sound]()  # its error, here
        if maker:
            maker.join()
            if spoken.get("wav"):
                try:
                    data = joined(data, spoken["wav"])
                except Exception as e:  # the voice never costs the alarm
                    print("the voice couldn't be joined (%r): the sound alone" % e,
                          file=sys.stderr)
            else:
                print(spoken.get("why", "no voice") + ": the sound alone", file=sys.stderr)
        return data

    try:
        if write:
            with open(write, "wb") as f:
                f.write(clip())
            print("wrote " + write)
            return 0
        return chime_on(wanted, host, sound, clip)
    finally:
        for t in (maker, sounder):
            if t:
                t.join()  # nothing still being made is left behind


def chime_on(wanted, host, sound, clip):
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
    served = Served(clip()) if sound in SOUNDS else None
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

    # Martin: "the sound should say which timer it is". A voice after the
    # beeps, from a speak command: text in, a WAV out. Fakes stand in for
    # Piper here, and nothing reaches a speaker.
    tmp = tempfile.mkdtemp(prefix="sonos-voice-")

    def fake(name, body):
        path = os.path.join(tmp, name)
        with open(path, "w") as f:
            f.write("#!/usr/bin/env python3\nimport sys, time, wave\n" + body)
        os.chmod(path, 0o755)
        return path

    def tone(rate, seconds):
        return ("sys.stdin.read()\nw = wave.open(sys.argv[1], 'wb')\n"
                "w.setnchannels(1); w.setsampwidth(2); w.setframerate(%d)\n"
                "w.writeframes(b'\\x10\\x00' * %d)\nw.close()\n" % (rate, int(rate * seconds)))

    def frames(data):
        w = wave.open(io.BytesIO(data))
        assert (w.getnchannels(), w.getsampwidth(), w.getframerate()) == (1, 2, RATE)
        return w.getnframes(), w.readframes(w.getnframes())

    alarm = alarm_wav()
    n_alarm, alarm_pcm = frames(alarm)
    good = fake("speak", tone(22050, 0.5))
    voice, why = voice_wav("Oven is done.", good)
    assert voice and why == "", why
    n, pcm = frames(joined(alarm, voice))
    assert abs(n - (n_alarm + int(RATE * PAUSE_S) + int(RATE * 0.5))) <= 1, n
    assert pcm[:len(alarm_pcm)] == alarm_pcm  # the beeps as they were
    # Martin, at the first listen: "the voice is a bit quiet". Speech like
    # Piper's, a full-scale peak over a much softer body, comes out about
    # twice as loud in its body (+6 dB), its peak still not clipped.
    speech = [int(0.15 * 32767 * math.sin(2 * math.pi * 300 * i / RATE)) for i in range(RATE // 2)]
    speech[1000] = 32767
    buf = io.BytesIO()
    w = wave.open(buf, "wb")
    w.setnchannels(1)
    w.setsampwidth(2)
    w.setframerate(RATE)
    w.writeframes(struct.pack("<%dh" % len(speech), *speech))
    w.close()
    n, pcm = frames(joined(alarm, buf.getvalue()))
    said = struct.unpack("<%dh" % (n - n_alarm - int(RATE * PAUSE_S)),
                         pcm[len(alarm_pcm) + 2 * int(RATE * PAUSE_S):])
    rms = lambda s: math.sqrt(sum(x * x for x in s) / len(s))
    assert rms(said) >= 1.8 * rms(speech), (rms(said), rms(speech))
    assert max(abs(x) for x in said) <= 32767 and said[1000] >= 32000, said[1000]
    # A "low" Piper voice is 16 kHz: brought to the alarm's rate, not sped up.
    low, _ = voice_wav("Oven is done.", fake("speak-low", tone(16000, 0.5)))
    n, _ = frames(joined(alarm, low))
    assert abs(n - (n_alarm + int(RATE * PAUSE_S) + int(RATE * 0.5))) <= 2, n
    # No voice, a failing one, a hanging one: none, and why.
    voice, why = voice_wav("x", os.path.join(tmp, "nothing-here"))
    assert voice is None and "nothing-here" in why, why
    voice, why = voice_wav("x", fake("speak-fails", "sys.exit(1)\n"))
    assert voice is None and why, why
    # One that fails says why: its last line of error is passed on, so a
    # first install on the Pi that doesn't work can be told apart.
    voice, why = voice_wav("x", fake("speak-says", "sys.stderr.write('[piper] info\\n"
                                     "piper: error while loading shared libraries: libfoo.so.1\\n')\n"
                                     "sys.exit(127)\n"))
    assert voice is None and "exit 127" in why and "libfoo.so.1" in why, why
    # Piper can exit 0 and write nothing (a path it can't write): why, too.
    voice, why = voice_wav("x", fake("speak-empty", "sys.stderr.write('piper: can\\'t open /x.wav\\n')\n"))
    assert voice is None and "made nothing" in why and "/x.wav" in why, why
    t0 = time.time()
    voice, why = voice_wav("x", fake("speak-hangs", "time.sleep(5)\n"), timeout_s=0.5)
    assert voice is None and why and time.time() - t0 < 2.0, (why, time.time() - t0)

    # --write: the clip to a file, and no speaker asked; not even looked for.
    real_socket = socket.socket

    def no_network(*_a, **_k):
        raise AssertionError("--write touched the network")

    socket.socket = no_network
    try:
        out = os.path.join(tmp, "clip.wav")
        assert chime("all", sound="alarm", say="Oven is done.", speak=good, write=out) == 0
        with open(out, "rb") as f:
            n, _ = frames(f.read())
        assert abs(n - (n_alarm + int(RATE * PAUSE_S) + int(RATE * 0.5))) <= 1
        # On the Mac, or before Piper is installed: the beeps alone, as before.
        assert chime("all", sound="alarm", say="Oven is done.", speak=os.path.join(tmp, "none"), write=out) == 0
        with open(out, "rb") as f:
            assert frames(f.read())[0] == n_alarm
        # A voice whose WAV is broken (a rate of 0) still leaves the beeps:
        # the voice never costs the alarm.
        zero = fake("speak-zero", "import struct\nsys.stdin.read()\nd = b'\\x10\\x00' * 100\n"
                    "open(sys.argv[1], 'wb').write(b'RIFF' + struct.pack('<I', 36 + len(d)) + b'WAVEfmt '"
                    " + struct.pack('<IHHIIHH', 16, 1, 1, 0, 0, 2, 16) + b'data' + struct.pack('<I', len(d)) + d)\n")
        assert chime("all", sound="alarm", say="Oven is done.", speak=zero, write=out) == 0
        with open(out, "rb") as f:
            assert frames(f.read())[0] == n_alarm

        # Martin: "the beeping is like an alarm clock". The marimba he picked
        # on the Kitchen speaker, three rising notes twice, comes first now:
        # short, softer than the beeps.
        n_marimba, marimba_pcm = frames(marimba_wav())
        assert 1.5 <= n_marimba / RATE <= 3.5, n_marimba / RATE
        m = struct.unpack("<%dh" % n_marimba, marimba_pcm)
        assert 0.4 * 32767 < max(abs(x) for x in m) < 0.8 * 32767
        assert chime("all", say="Oven is done.", speak=good, write=out) == 0
        with open(out, "rb") as f:
            n, pcm = frames(f.read())
        assert abs(n - (n_marimba + int(RATE * PAUSE_S) + int(RATE * 0.5))) <= 1, n
        assert pcm[:len(marimba_pcm)] == marimba_pcm
        # --voice da: the Danish speak; not installed, the marimba alone.
        global SPEAK_DA
        real_da = SPEAK_DA
        try:
            SPEAK_DA = good
            assert chime("all", say="Pizza er færdig.", voice="da", write=out) == 0
            with open(out, "rb") as f:
                assert abs(frames(f.read())[0] - (n_marimba + int(RATE * PAUSE_S) + int(RATE * 0.5))) <= 1
            SPEAK_DA = os.path.join(tmp, "no-danish")
            assert chime("all", say="Pizza er færdig.", voice="da", write=out) == 0
            with open(out, "rb") as f:
                assert frames(f.read())[0] == n_marimba
        finally:
            SPEAK_DA = real_da

        # The sound is made while the speakers are looked for, as the voice
        # is: on the Pi the marimba takes 1.1 s, and came after finding them
        # (the review). A sound and a search of 0.5 s each: 0.5 s, not 1.
        global chime_on
        real_on = chime_on

        def slow_sound():
            time.sleep(0.5)
            return b"sound"

        def finding(wanted, host, sound, clip):
            time.sleep(0.5)
            assert clip() == b"sound"
            return 0

        SOUNDS["slow"] = slow_sound
        try:
            chime_on = finding
            t = time.time()
            assert chime("all", sound="slow") == 0
            assert time.time() - t < 0.85, time.time() - t
        finally:
            chime_on = real_on
            del SOUNDS["slow"]
    finally:
        socket.socket = real_socket
    import shutil
    shutil.rmtree(tmp, ignore_errors=True)
    print("ok")


def main():
    ap = argparse.ArgumentParser(description="A chime on the Sonos speakers.")
    ap.add_argument("--speakers", default="all", help='names, "Kitchen, Living Room", or all')
    ap.add_argument("--host", help="a speaker's address, to skip looking for one")
    ap.add_argument("--sound", choices=["marimba", "alarm", "chime"], default="marimba",
                    help="a marimba or an alarm clock's beeps (made here), or Sonos's own chime")
    ap.add_argument("--say", help='a voice after the sound: "Coil fold 3 is done."')
    ap.add_argument("--voice", choices=["en", "da"], default="en",
                    help="which voice says it: English (speak) or Danish (speak-da)")
    ap.add_argument("--speak", help="the voice: text in, a WAV to its argument (instead of --voice's)")
    ap.add_argument("--write", metavar="FILE", help="save the clip there, and ask no speaker")
    ap.add_argument("--selftest", action="store_true")
    a = ap.parse_args()
    if a.selftest:
        selftest()
        return 0
    return chime(a.speakers, a.host, a.sound, a.say, a.speak, a.write, a.voice)


if __name__ == "__main__":
    sys.exit(main())
