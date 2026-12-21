#!/usr/bin/env python3
"""Music on the Sonos speakers: their favorites and playlists, for the
console's MUSIC.

    sonos_music.py --speakers "Kitchen, Living Room" list
    sonos_music.py --speakers "Kitchen, Living Room" play 2
    sonos_music.py --speakers all play jazz for dinner
    sonos_music.py --speakers "Kitchen, Living Room" stop
    sonos_music.py --speakers "Kitchen, Living Room" louder
    sonos_music.py --selftest

A favorite is what the Sonos app saves: a playlist, an album, a station,
from YouTube Music or any service the app has. The playlists made in the
Sonos app come after the favorites, numbered on. The login stays with
Sonos; this only asks the speakers to play what is saved. play groups the
named speakers, so they play together, and plays the favorite or playlist
there: by its number in list, or the first whose name holds the words, any
case; a playlist with no songs, not at all, as that would stop the music.
--expect NAME is the console's check, as the list may have changed since
it was shown: play only what is called NAME, the one at the number if it
is, else the first called that. stop, next, louder and quieter (5 at a time, or the number of steps after
them: louder 2) go to every group that holds a named speaker, and one
saying no doesn't keep it from the others. The speakers are found and asked as sonos_chime.py does,
on their local websocket. Every line goes to stdout, for the console to
show: list's, one a line, "<n>\t<name>\t<service>", a playlist's service
being "Sonos playlist"; the others', one line. Exit 0 when it was done, 1
when not.
"""
import argparse
import contextlib
import io
import os
import re
import socket
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import sonos_chime as sc  # noqa: E402  (beside this one)

find_hosts = sc.find_hosts
Speaker = sc.Speaker


STEP = 5  # louder and quieter


class Refused(Exception):
    """What a speaker said no with, or why none could be asked."""


def names(players):
    n = [p["name"] for p in players]
    return n[0] if len(n) == 1 else ", ".join(n[:-1]) + " and " + n[-1]


class Household:
    """The speakers as the first that answers sees them: the household,
    its groups and its players."""

    def __init__(self, hosts):
        why = ""
        for h in hosts:
            try:
                head, _ = self._ask(h, [{}, {}])
                self.host, self.id = h, head.get("householdId")
                self.refresh()
                return
            except (OSError, ValueError, Refused) as e:
                why = "%s: %s" % (h, e)
        raise Refused("no speaker would say who's there: " + why if why
                      else "no Sonos speaker answered on the network")

    @staticmethod
    def _ask(host, message):
        sp = Speaker(host)
        try:
            return sp.ask(message)
        finally:
            sp.close()

    def ask(self, namespace, command, body=None):
        head, reply = self._ask(self.host, [{"namespace": namespace, "command": command,
                                             "householdId": self.id}, body or {}])
        if not head.get("success"):
            raise Refused(reply.get("errorCode") or head.get("type") or "no")
        return reply

    def refresh(self):
        reply = self.ask("groups:1", "getGroups")
        self.groups, self.players = reply.get("groups", []), reply.get("players", [])

    def player(self, pid):
        p = next((p for p in self.players if p["id"] == pid), None)
        if p is None:
            raise Refused("the speakers don't know %s" % pid)
        return p

    def group_of(self, pid):
        g = next((g for g in self.groups if pid in g.get("playerIds", [])), None)
        if g is None:
            raise Refused("%s is in no group" % self.player(pid)["name"])
        return g

    def leads(self, chosen):
        """One chosen speaker for each group they are in."""
        out, seen = [], []
        for p in chosen:
            g = self.group_of(p["id"])
            if g["id"] not in seen:
                seen.append(g["id"])
                out.append(p["id"])
        return out

    def adopt(self, group):
        """A group as a command's answer gives it, over what getGroups said:
        right after a regrouping, getGroups may not show it yet."""
        ids = group.get("playerIds", [])
        for g in self.groups:
            g["playerIds"] = [p for p in g.get("playerIds", []) if p not in ids]
        self.groups = [g for g in self.groups if g["playerIds"]] + [group]

    def ask_group(self, pid, namespace, command, body=None):
        """To the speaker that leads pid's group. If another leads it now,
        the groups are asked again, and it goes to the new leader under the
        group's id as it is now; once."""
        for again in (False, True):
            g = self.group_of(pid)
            host = sc.host_of(self.player(g["coordinatorId"])["websocketUrl"])
            head, reply = self._ask(host, [{"namespace": namespace, "command": command,
                                            "groupId": g["id"]}, body or {}])
            if head.get("success"):
                return reply
            if again or head.get("type") != "groupCoordinatorChanged":
                break
            self.refresh()
        raise Refused(reply.get("errorCode") or head.get("type") or "no")

    def each_group(self, chosen, namespace, command, body=None):
        """The command to every group a chosen speaker is in; one saying no
        doesn't keep it from the others. The answers of those that took it,
        or the first no when none did."""
        answers, refused = [], None
        for pid in self.leads(chosen):
            try:
                answers.append(self.ask_group(pid, namespace, command, body))
            except Refused as e:
                refused = refused or e
        if not answers:
            raise refused or Refused("no")
        return answers


def one_line(s):
    """A name, its tabs and line breaks one space: a line is one item."""
    return re.sub(r"[\t\r\n]+", " ", s or "")


def saved(home):
    """The favorites in Sonos's order, then the Sonos playlists: what list
    numbers and play chooses from. Speakers that won't give the playlists
    still give the favorites."""
    items = [{"kind": "favorite", "id": f.get("id"), "name": one_line(f.get("name")),
              "service": one_line((f.get("service") or {}).get("name")), "tracks": None}
             for f in home.ask("favorites:1", "getFavorites").get("items") or []]
    try:
        playlists = home.ask("playlists:1", "getPlaylists").get("playlists") or []
    except Refused:
        playlists = []
    return items + [{"kind": "playlist", "id": p.get("id"), "name": one_line(p.get("name")),
                     "service": "Sonos playlist", "tracks": p.get("trackCount")}
                    for p in playlists]


def choose(items, words, expect=None):
    """By its number in list, or the first whose name holds the words. With
    expect, the name the list showed with that number: the one there if it
    is called that, else the first called that, since the list has changed;
    else none."""
    if expect is not None:
        at = int(words) if words.isdigit() else 0
        if 1 <= at <= len(items) and items[at - 1]["name"] == expect:
            return items[at - 1]
        for it in items:
            if it["name"] == expect:
                return it
        raise Refused("%s has gone from the list: open MUSIC again" % (expect or "that one"))
    if words.isdigit():
        n = int(words)
        if 1 <= n <= len(items):
            return items[n - 1]
        raise Refused("no favorite or playlist %d: there are %d" % (n, len(items)))
    for it in items:
        if words.lower() in it["name"].lower():
            return it
    raise Refused("no favorite or playlist called " + words)


def play(home, chosen, words, expect=None):
    items = saved(home)
    if not items:
        raise Refused("no Sonos favorites or playlists yet: save one in the Sonos app")
    it = choose(items, words, expect)
    if it["kind"] == "playlist" and it["tracks"] == 0:
        # Loaded, it would replace the queue with nothing, and the music stop.
        raise Refused("%s has no songs yet" % (it["name"] or "that playlist"))
    want = [p["id"] for p in chosen]
    if sorted(home.group_of(want[0]).get("playerIds", [])) != sorted(want):
        reply = home.ask_group(want[0], "groups:1", "setGroupMembers", {"playerIds": want})
        if (reply.get("group") or {}).get("id"):
            home.adopt(reply["group"])
        else:
            home.refresh()
    if it["kind"] == "playlist":
        home.ask_group(want[0], "playlists:1", "loadPlaylist",
                       {"playlistId": it["id"], "playOnCompletion": True, "action": "REPLACE"})
    else:
        home.ask_group(want[0], "favorites:1", "loadFavorite",
                       {"favoriteId": it["id"], "playOnCompletion": True, "action": "REPLACE"})
    return "playing %s on %s" % (it["name"] or "it", names(chosen))


def steps(words):
    """louder and quieter's steps: 1, or the number after them."""
    if not words:
        return 1
    if words.isdigit() and 1 <= int(words) <= 10:
        return int(words)
    raise Refused("louder or quieter by how many steps? a number from 1 to 10")


def volume(home, chosen, delta):
    home.each_group(chosen, "groupVolume:1", "setRelativeVolume", {"volumeDelta": delta})
    level = home.each_group(chosen[:1], "groupVolume:1", "getVolume")[0].get("volume")
    return "volume %s" % level


def run(argv):
    ap = argparse.ArgumentParser(description="The Sonos favorites and playlists, on the speakers.")
    ap.add_argument("--speakers", default="all", help='names, "Kitchen, Living Room", or all')
    ap.add_argument("--expect", metavar="NAME",
                    help="play only what is called NAME: the one at the number if it is, else "
                         "the first called that (the console's check, as the list changed)")
    ap.add_argument("what", choices=["list", "play", "stop", "louder", "quieter", "next"])
    ap.add_argument("words", nargs="*", help="what play plays: its number, or words of its name")
    a = ap.parse_args(argv)
    words = " ".join(a.words).strip()
    if a.what == "play" and not words:
        print("play which? a number from list, or words of a name")
        return 1
    try:
        home = Household(find_hosts())
        if a.what == "list":
            for n, it in enumerate(saved(home), 1):
                print("%d\t%s\t%s" % (n, it["name"], it["service"]))
            return 0
        chosen, missing = sc.pick(home.players, a.speakers, need="PLAYBACK")
        if not chosen:
            print("no speaker called %s plays music" % ", ".join(missing) if missing
                  else "no speaker here plays music")
            return 1
        if a.what == "play":
            line = play(home, chosen, words, a.expect)
        elif a.what in ("louder", "quieter"):
            n = steps(words)
            line = volume(home, chosen, STEP * n if a.what == "louder" else -STEP * n)
        else:
            command = "pause" if a.what == "stop" else "skipToNextTrack"
            home.each_group(chosen, "playback:1", command)
            line = "stopped" if a.what == "stop" else "next track"
        print(line + "".join("; no speaker called " + m for m in missing))
        return 0
    except Refused as e:
        print(e)
    except (OSError, ValueError) as e:
        print("the speakers didn't answer: %s" % e)
    return 1


class Fake:
    """A household of two speakers, apart, three favorites and two
    playlists; what is
    asked of it, written down. Like the real ones, a speaker that doesn't
    lead a group sends a group's command to the one that does."""

    K, L = "RINCON_TEST_K", "RINCON_TEST_L"
    HOSTS = {K: "10.0.0.1", L: "10.0.0.2"}

    def __init__(self, grouped=False, volume=20):
        self.players = [
            {"name": "Kitchen", "id": self.K, "capabilities": ["PLAYBACK", "AUDIO_CLIP"],
             "websocketUrl": "wss://10.0.0.1:1443/websocket/api"},
            {"name": "Living Room", "id": self.L, "capabilities": ["PLAYBACK", "AUDIO_CLIP"],
             "websocketUrl": "wss://10.0.0.2:1443/websocket/api"},
        ]
        if grouped:
            self.groups = [{"id": self.K + ":1", "coordinatorId": self.K,
                            "playerIds": [self.K, self.L]}]
        else:
            self.groups = [{"id": self.K + ":1", "coordinatorId": self.K, "playerIds": [self.K]},
                           {"id": self.L + ":1", "coordinatorId": self.L, "playerIds": [self.L]}]
        self.favorites = [
            {"id": "1", "name": "Fantasy Playlist", "service": {"name": "YouTube Music"}},
            {"id": "7", "name": "Jazz for Dinner", "service": {"name": "YouTube Music"}},
            {"id": "9", "name": "Café del Mar", "service": {"name": "TuneIn"}},
        ]
        self.playlists = [
            {"id": "P1", "name": "Christmas Baking", "type": "playlist", "trackCount": 24},
            {"id": "P2", "name": "Empty One", "type": "playlist", "trackCount": 0},
        ]
        self.no_playlists = False  # speakers that don't know the playlists
        self.volume = volume
        self.lead_moves = False  # the next group command finds a new leader
        self.renames = False     # and the group gets a new id with it
        self.stale = None        # what getGroups answers once, after a regrouping
        self.refuse = {}         # (group id, command): the error a group says no with
        self.asked = []

    def url_of(self, pid):
        return "wss://%s:1443/websocket/api" % self.HOSTS[pid]

    def group(self, gid):
        return next((g for g in self.groups if g["id"] == gid), None)

    def speaker(self, host):
        fake = self

        class One:
            def ask(self, message):
                head, body = message
                fake.asked.append((host, head.get("namespace"), head.get("command"), body))
                return fake.answer(host, head, body)

            def close(self):
                pass

        return One()

    def answer(self, host, head, body):
        ok = {"success": True}
        ns, cmd = head.get("namespace"), head.get("command")
        if not ns:
            return {"householdId": "HH_TEST", "success": True}, {}
        if (ns, cmd) == ("groups:1", "getGroups"):
            if isinstance(self.stale, list):
                groups, self.stale = self.stale, None
                return ok, {"groups": groups, "players": [dict(p) for p in self.players]}
            return ok, {"groups": [dict(g) for g in self.groups],
                        "players": [dict(p) for p in self.players]}
        if (ns, cmd) == ("favorites:1", "getFavorites"):
            return ok, {"items": [dict(f) for f in self.favorites]}
        if (ns, cmd) == ("playlists:1", "getPlaylists"):
            if self.no_playlists:
                return {"success": False, "type": "globalError"}, {"errorCode": "ERROR_UNSUPPORTED_NAMESPACE"}
            return ok, {"version": "1", "playlists": [dict(p) for p in self.playlists]}
        g = self.group(head.get("groupId"))
        if g is None:
            return {"success": False, "type": "globalError"}, {"errorCode": "ERROR_INVALID_OBJECT_ID"}
        if self.lead_moves:
            self.lead_moves = False
            g["coordinatorId"] = next(p for p in g["playerIds"] if p != g["coordinatorId"])
            if self.renames:
                g["id"] = g["coordinatorId"] + ":2"
                return ({"success": False, "type": "groupCoordinatorChanged"},
                        {"groupStatus": "GROUP_STATUS_MOVED",
                         "websocketUrl": self.url_of(g["coordinatorId"])})
        if (g["id"], cmd) in self.refuse:
            return {"success": False, "type": "globalError"}, {"errorCode": self.refuse[(g["id"], cmd)]}
        if host != self.HOSTS[g["coordinatorId"]]:
            return ({"success": False, "type": "groupCoordinatorChanged"},
                    {"groupStatus": "GROUP_STATUS_MOVED",
                     "websocketUrl": self.url_of(g["coordinatorId"])})
        if (ns, cmd) == ("groups:1", "setGroupMembers"):
            if self.stale == "next":
                self.stale = [dict(o, playerIds=list(o["playerIds"])) for o in self.groups]
            wanted = body["playerIds"]
            for other in self.groups:
                if other is not g:
                    other["playerIds"] = [p for p in other["playerIds"] if p not in wanted]
            self.groups = [o for o in self.groups if o is g or o["playerIds"]]
            g["playerIds"] = list(wanted)
            g["id"] = g["coordinatorId"] + ":3"  # a new group, a new id
            return ok, {"group": dict(g)}
        if (ns, cmd) == ("favorites:1", "loadFavorite"):
            if not any(f["id"] == body.get("favoriteId") for f in self.favorites):
                return {"success": False, "type": "globalError"}, {"errorCode": "ERROR_INVALID_OBJECT_ID"}
            return ok, {}
        if (ns, cmd) == ("playlists:1", "loadPlaylist"):
            if not any(p["id"] == body.get("playlistId") for p in self.playlists):
                return {"success": False, "type": "globalError"}, {"errorCode": "ERROR_INVALID_OBJECT_ID"}
            return ok, {}
        if (ns, cmd) == ("groupVolume:1", "setRelativeVolume"):
            self.volume = max(0, min(100, self.volume + body["volumeDelta"]))
            return ok, {}
        if (ns, cmd) == ("groupVolume:1", "getVolume"):
            return ok, {"volume": self.volume, "muted": False, "fixed": False}
        if ns == "playback:1" and cmd in ("pause", "skipToNextTrack"):
            return ok, {}
        return {"success": False, "type": "globalError"}, {"errorCode": "ERROR_UNSUPPORTED_COMMAND"}

    def commands(self, name):
        return [a for a in self.asked if a[2] == name]


def selftest():
    global find_hosts, Speaker
    real = (find_hosts, Speaker, socket.socket)

    def no_network(*_a, **_k):
        raise AssertionError("the self-test touched the network")

    def with_fake(fake, *argv, hosts=("10.0.0.2", "10.0.0.1")):
        global find_hosts, Speaker
        find_hosts = lambda *_a, **_k: list(hosts)
        Speaker = fake.speaker
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            code = run(list(argv))
        return code, out.getvalue()

    socket.socket = no_network
    try:
        both = "Kitchen, Living Room"
        # list: one line a favorite, a tab between, in Sonos's order; then
        # the Sonos playlists, numbered on.
        code, out = with_fake(Fake(), "--speakers", both, "list")
        assert code == 0, out
        assert out.splitlines() == ["1\tFantasy Playlist\tYouTube Music",
                                    "2\tJazz for Dinner\tYouTube Music",
                                    "3\tCafé del Mar\tTuneIn",
                                    "4\tChristmas Baking\tSonos playlist",
                                    "5\tEmpty One\tSonos playlist"], out
        # None saved: no lines, and that's not a failure.
        f = Fake()
        f.favorites, f.playlists = [], []
        assert with_fake(f, "--speakers", both, "list") == (0, "")

        # play 2: the two grouped, then Jazz loaded there, playing.
        f = Fake()
        code, out = with_fake(f, "--speakers", both, "play", "2")
        assert (code, out) == (0, "playing Jazz for Dinner on Kitchen and Living Room\n"), (code, out)
        (sg,) = f.commands("setGroupMembers")
        assert sorted(sg[3]["playerIds"]) == [Fake.K, Fake.L], sg
        (lf,) = f.commands("loadFavorite")
        assert lf[3] == {"favoriteId": "7", "playOnCompletion": True, "action": "REPLACE"}, lf
        # By words: any case, the name as Sonos gives it, accents and all.
        f = Fake()
        assert with_fake(f, "--speakers", both, "play", "dinner")[0] == 0
        assert f.commands("loadFavorite")[0][3]["favoriteId"] == "7"
        f = Fake()
        code, out = with_fake(f, "--speakers", both, "play", "CAFÉ")
        assert code == 0 and out.startswith("playing Café del Mar"), out
        # Already together: no regrouping.
        f = Fake(grouped=True)
        assert with_fake(f, "--speakers", both, "play", "1")[0] == 0
        assert f.commands("setGroupMembers") == [] and len(f.commands("loadFavorite")) == 1
        # No such favorite.
        assert with_fake(Fake(), "--speakers", both, "play", "9") == (
            1, "no favorite or playlist 9: there are 5\n")
        assert with_fake(Fake(), "--speakers", both, "play", "polka") == (
            1, "no favorite or playlist called polka\n")
        # The console puts "--" before a play's words, so none is an option.
        code, out = with_fake(Fake(), "--speakers", both, "play", "--", "2")
        assert (code, out) == (0, "playing Jazz for Dinner on Kitchen and Living Room\n"), out
        assert with_fake(Fake(), "--speakers", both, "play", "--", "-5 jazz") == (
            1, "no favorite or playlist called -5 jazz\n")
        # A speaker that isn't there: the others play, and it's said.
        f = Fake()
        code, out = with_fake(f, "--speakers", "Kitchen, Bedroom", "play", "1")
        assert (code, out) == (0, "playing Fantasy Playlist on Kitchen; no speaker called Bedroom\n"), out
        assert f.commands("setGroupMembers") == []  # Kitchen alone is its group already
        # The leader moved: followed once, and the retry asked of the new one.
        f = Fake(grouped=True)
        f.lead_moves = True
        code, out = with_fake(f, "--speakers", both, "play", "1")
        assert code == 0, out
        assert [a[0] for a in f.commands("loadFavorite")] == ["10.0.0.1", "10.0.0.2"], f.asked

        # A playlist: played as a favorite is, by its own command.
        f = Fake()
        code, out = with_fake(f, "--speakers", both, "play", "4")
        assert (code, out) == (0, "playing Christmas Baking on Kitchen and Living Room\n"), (code, out)
        (lp,) = f.commands("loadPlaylist")
        assert lp[3] == {"playlistId": "P1", "playOnCompletion": True, "action": "REPLACE"}, lp
        assert f.commands("loadFavorite") == [] and len(f.commands("setGroupMembers")) == 1
        f = Fake()
        assert with_fake(f, "--speakers", both, "play", "baking")[0] == 0
        assert f.commands("loadPlaylist")[0][3]["playlistId"] == "P1"
        # An empty one isn't loaded: it would empty the queue and stop the
        # music. Nothing is asked of the speakers, not even the grouping.
        f = Fake()
        assert with_fake(f, "--speakers", both, "play", "5") == (1, "Empty One has no songs yet\n")
        assert f.commands("loadPlaylist") == [] and f.commands("setGroupMembers") == []
        # A count the speakers leave out isn't taken for none.
        f = Fake()
        f.playlists[1]["trackCount"] = None
        assert with_fake(f, "--speakers", both, "play", "5")[0] == 0
        assert f.commands("loadPlaylist")[0][3]["playlistId"] == "P2"
        f = Fake()
        del f.playlists[1]["trackCount"]
        assert with_fake(f, "--speakers", both, "play", "5")[0] == 0
        # Speakers that don't know playlists: the favorites, as before.
        f = Fake()
        f.no_playlists = True
        code, out = with_fake(f, "--speakers", both, "list")
        assert (code, out.splitlines()) == (0, ["1\tFantasy Playlist\tYouTube Music",
                                                "2\tJazz for Dinner\tYouTube Music",
                                                "3\tCafé del Mar\tTuneIn"]), out
        assert with_fake(f, "--speakers", both, "play", "2")[1].startswith("playing Jazz for Dinner")
        assert with_fake(f, "--speakers", both, "play", "4") == (
            1, "no favorite or playlist 4: there are 3\n")
        # No favorites: the playlists from 1.
        f = Fake()
        f.favorites = []
        code, out = with_fake(f, "--speakers", both, "list")
        assert (code, out.splitlines()) == (0, ["1\tChristmas Baking\tSonos playlist",
                                                "2\tEmpty One\tSonos playlist"]), out
        assert with_fake(f, "--speakers", both, "play", "1")[0] == 0
        assert f.commands("loadPlaylist")[0][3]["playlistId"] == "P1"
        # Neither: play says how to get one.
        f = Fake()
        f.favorites, f.playlists = [], []
        assert with_fake(f, "--speakers", both, "play", "1") == (
            1, "no Sonos favorites or playlists yet: save one in the Sonos app\n")
        # The same words in both: the favorite, first on the list.
        f = Fake()
        f.playlists.insert(0, {"id": "P0", "name": "Jazz Classics", "trackCount": 3})
        assert with_fake(f, "--speakers", both, "play", "jazz")[0] == 0
        assert f.commands("loadFavorite")[0][3]["favoriteId"] == "7" and f.commands("loadPlaylist") == []

        # Enter on MUSIC sends the number and the name the list showed with
        # it. Still there: played by its number.
        f = Fake()
        code, out = with_fake(f, "--speakers", both, "--expect=Christmas Baking", "play", "--", "4")
        assert (code, out) == (0, "playing Christmas Baking on Kitchen and Living Room\n"), (code, out)
        # A favorite saved since moves the playlists on one, and Café del Mar
        # is 4 now: Christmas Baking is played, by its name.
        f = Fake()
        f.favorites.insert(0, {"id": "3", "name": "Morning Radio", "service": {"name": "TuneIn"}})
        code, out = with_fake(f, "--speakers", both, "--expect=Christmas Baking", "play", "--", "4")
        assert (code, out) == (0, "playing Christmas Baking on Kitchen and Living Room\n"), (code, out)
        assert f.commands("loadPlaylist")[0][3]["playlistId"] == "P1" and f.commands("loadFavorite") == []
        # Only the whole name: Jazz for Dinner isn't "Jazz".
        f = Fake()
        assert with_fake(f, "--speakers", both, "--expect=Jazz", "play", "--", "2") == (
            1, "Jazz has gone from the list: open MUSIC again\n")
        # Gone since: nothing played, and the speakers left as they were.
        f = Fake()
        del f.playlists[0]
        assert with_fake(f, "--speakers", both, "--expect=Christmas Baking", "play", "--", "4") == (
            1, "Christmas Baking has gone from the list: open MUSIC again\n")
        assert f.asked and all(a[2] not in ("loadPlaylist", "loadFavorite", "setGroupMembers")
                               for a in f.asked), f.asked
        # A name that starts with a dash is still a name.
        f = Fake()
        f.playlists[0]["name"] = "-Chill-"
        code, out = with_fake(f, "--speakers", both, "--expect=-Chill-", "play", "--", "4")
        assert (code, out) == (0, "playing -Chill- on Kitchen and Living Room\n"), (code, out)
        # Tabs and line breaks in a name: still one line an item.
        f = Fake()
        f.favorites = [{"id": "1", "name": "Fantasy\nPlaylist", "service": {"name": "You\tTube"}}]
        f.playlists = [{"id": "P3", "name": "Bake\tand\r\nchill", "trackCount": 2}]
        code, out = with_fake(f, "--speakers", both, "list")
        assert out.splitlines() == ["1\tFantasy Playlist\tYou Tube",
                                    "2\tBake and chill\tSonos playlist"], out
        # The leader moved: the playlist asked again, of the new one.
        f = Fake(grouped=True)
        f.lead_moves = True
        assert with_fake(f, "--speakers", both, "play", "4")[0] == 0
        assert [a[0] for a in f.commands("loadPlaylist")] == ["10.0.0.1", "10.0.0.2"], f.asked

        # Louder and quieter: 5 at a time, and the level after.
        f = Fake(grouped=True)
        assert with_fake(f, "--speakers", both, "louder") == (0, "volume 25\n")
        assert f.commands("setRelativeVolume")[0][3] == {"volumeDelta": 5}
        assert with_fake(f, "--speakers", both, "quieter") == (0, "volume 20\n")
        assert f.commands("setRelativeVolume")[1][3] == {"volumeDelta": -5}
        # Louder by 2 steps at once: the console's held arrow, sent as one.
        f = Fake(grouped=True)
        assert with_fake(f, "--speakers", both, "louder", "--", "2") == (0, "volume 30\n")
        assert f.commands("setRelativeVolume")[0][3] == {"volumeDelta": 10}
        assert with_fake(f, "--speakers", both, "quieter", "--", "3") == (0, "volume 15\n")
        assert with_fake(f, "--speakers", both, "louder", "--", "lots")[0] == 1
        # The leader moved and the group took a new id: found again, by a
        # speaker in it, and asked under its new id.
        f = Fake(grouped=True)
        f.lead_moves = f.renames = True
        code, out = with_fake(f, "--speakers", both, "play", "1")
        assert code == 0, out
        assert [a[0] for a in f.commands("loadFavorite")] == ["10.0.0.1", "10.0.0.2"], f.asked
        # A regrouping the next getGroups doesn't show yet: the answer to
        # setGroupMembers says where the group is.
        f = Fake()
        f.stale = "next"
        code, out = with_fake(f, "--speakers", both, "play", "2")
        assert code == 0, out
        assert f.commands("loadFavorite")[0][0] == "10.0.0.1"
        assert f.commands("loadFavorite")[0][3]["favoriteId"] == "7"
        # One group saying no doesn't keep the others playing.
        f = Fake()
        f.refuse[(Fake.K + ":1", "pause")] = "ERROR_PLAYBACK_NO_CONTENT"
        assert with_fake(f, "--speakers", both, "stop") == (0, "stopped\n")
        assert [a[0] for a in f.commands("pause")] == ["10.0.0.1", "10.0.0.2"]
        f = Fake()
        f.refuse[(Fake.K + ":1", "pause")] = f.refuse[(Fake.L + ":1", "pause")] = "ERROR_X"
        assert with_fake(f, "--speakers", both, "stop") == (1, "ERROR_X\n")

        # Stop: every group that holds a named speaker.
        f = Fake()
        assert with_fake(f, "--speakers", both, "stop") == (0, "stopped\n")
        assert sorted(a[0] for a in f.commands("pause")) == ["10.0.0.1", "10.0.0.2"]
        f = Fake(grouped=True)
        assert with_fake(f, "--speakers", both, "next") == (0, "next track\n")
        assert len(f.commands("skipToNextTrack")) == 1

        # A speaker in no group: said, not a traceback.
        f = Fake()
        f.groups = f.groups[1:]
        assert with_fake(f, "--speakers", "Kitchen", "stop") == (1, "Kitchen is in no group\n")

        # Nobody on the network.
        code, out = with_fake(Fake(), "--speakers", both, "list", hosts=())
        assert (code, out) == (1, "no Sonos speaker answered on the network\n"), out

        # The chime's pick, for music: a player that plays, clip or not.
        players = [{"name": "Kitchen", "id": "A", "capabilities": ["PLAYBACK"]}]
        assert sc.pick(players, "Kitchen", need="PLAYBACK") == (players, [])
        assert sc.pick(players, "Kitchen") == ([], ["Kitchen"])
    finally:
        find_hosts, Speaker, socket.socket = real
    print("ok")


def main():
    if sys.argv[1:] == ["--selftest"]:
        selftest()
        return 0
    return run(sys.argv[1:])


if __name__ == "__main__":
    sys.exit(main())
