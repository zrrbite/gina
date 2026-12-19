#!/usr/bin/env python3
"""A chime on the Sonos speakers, for a timer that ends.

    sonos_chime.py --speakers "Kitchen, Living Room"
    sonos_chime.py --speakers all
    sonos_chime.py --selftest

Each speaker plays Sonos's own chime over what it plays, the music turned
down for it, not stopped: an audio clip, on the speaker's local websocket
(port 1443), the way Home Assistant announces. The speakers are found on
the network (SSDP) and picked by the names Sonos gives them, so a new
address doesn't lose them. Standard library only, Python 3.7 and up: the
Pi's. Exit 0 when every speaker asked took the chime, 1 otherwise.
"""
import argparse
import base64
import json
import os
import re
import socket
import ssl
import struct
import sys
import time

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


def clip_command(player_id):
    # No streamUrl: Sonos's own chime.
    return [{"namespace": "audioClip:1", "command": "loadAudioClip", "playerId": player_id},
            {"name": "gina timer", "appId": "gina-console"}]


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


def chime(wanted, host=None):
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
    for p in chosen:
        try:
            sp = Speaker(host_of(p["websocketUrl"]))
            try:
                head, body = sp.ask(clip_command(p["id"]))
            finally:
                sp.close()
            if head.get("success"):
                print("chime: " + p["name"])
            else:
                ok = False
                print("%s said no: %s" % (p["name"], body.get("errorCode", head)), file=sys.stderr)
        except (OSError, ValueError) as e:
            ok = False
            print("%s: %s" % (p["name"], e), file=sys.stderr)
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
    ap.add_argument("--selftest", action="store_true")
    a = ap.parse_args()
    if a.selftest:
        selftest()
        return 0
    return chime(a.speakers, a.host)


if __name__ == "__main__":
    sys.exit(main())
