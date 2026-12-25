#!/usr/bin/env python3
"""Show and record what the Gramma prototype weighs, over USB. Needs nothing installed.

    python3 record.py

Type one of these and press Enter:
    zero        the empty plate is 0
    cal 500     what is on it now weighs 500 g
    quit        stop
Anything else becomes a note in the recording, like: hot jar on

Every weight, ten a second, goes into a file named after the time it started.
The screen also shows how still the weight has been since it last changed by
more than 5 g: how far it swings either side of its middle, and how far it has
moved from where it started. The first 5 seconds don't count.
"""
import argparse
import csv
import datetime as dt
import glob
import os
import select
import sys
import termios
import time
import tty

CHANGE_G = 5.0
SETTLE_S = 5.0
COMMANDS = ("zero", "cal", "info")


class Stillness:
    """How still the weight has been since something was last put on or taken off."""

    def __init__(self):
        self.level, self.ms = None, 0

    def restart(self, ms, grams):
        self.level, self.start = grams, ms + SETTLE_S * 1000
        self.low = self.high = None
        self.first, self.last = [], []

    def add(self, ms, grams):
        # A clock that went backwards means the board has restarted.
        if self.level is None or abs(grams - self.level) > CHANGE_G or ms < self.ms:
            self.restart(ms, grams)
        self.ms = ms
        if ms < self.start:
            self.level = grams
            return
        self.low = grams if self.low is None else min(self.low, grams)
        self.high = grams if self.high is None else max(self.high, grams)
        if len(self.first) < 20:
            self.first.append(grams)
        self.last = (self.last + [grams])[-20:]

    def text(self):
        if self.level is None or self.low is None:
            return "settling"
        mean = lambda xs: sum(xs) / len(xs)
        return (f"still for {(self.ms - self.start) / 1000:.0f} s: ±{(self.high - self.low) / 2:.2f} g, "
                f"moved {mean(self.last) - mean(self.first):+.2f} g")


def parse(line):
    """A reading as (ms, raw, grams, celsius or None, flags), or None if it isn't one."""
    parts = line.split(",")
    if len(parts) != 6 or parts[0] != "r":
        return None
    try:
        return (int(parts[1]), int(parts[2]), int(parts[3]) / 1000,
                int(parts[4]) / 100 if parts[4] else None, int(parts[5]))
    except ValueError:
        return None


def find_port():
    ports = sorted(glob.glob("/dev/cu.usbmodem*") + glob.glob("/dev/ttyACM*"))
    if len(ports) > 1:
        sys.exit("More than one USB device looks right. Pick one with --port:\n  " + "\n  ".join(ports))
    return ports[0] if ports else None


def open_port(path):
    fd = os.open(path, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
    tty.setraw(fd, termios.TCSANOW)
    return fd


class Recorder:
    def __init__(self, port, out):
        self.wanted, self.fd, self.pending = port, None, b""
        self.still, self.reading, self.typed = Stillness(), None, ""
        self.live = sys.stdin.isatty() and sys.stdout.isatty()
        self.file = open(out, "x", newline="")
        self.csv = csv.writer(self.file)
        self.csv.writerow(["time", "ms", "raw", "grams", "celsius", "flags", "note"])

    def row(self, *cells):
        self.csv.writerow([dt.datetime.now().isoformat(timespec="milliseconds"), *cells])

    def tell(self, text):
        print(("\r\033[K" if self.live else "") + text, flush=True)

    def note(self, text):
        self.row("", "", "", "", "", text)
        self.file.flush()

    def connect(self):
        path = self.wanted or find_port()
        if path is None:
            return
        try:
            self.fd = open_port(path)
        except OSError:
            return
        self.pending = b""
        self.tell(f"Connected to {path}")
        self.note("connected")
        self.send("info")

    def lost(self):
        os.close(self.fd)
        self.fd, self.reading, self.still = None, None, Stillness()
        self.tell("The board is gone. Waiting for it to come back.")
        self.note("disconnected")

    def send(self, text):
        try:
            os.write(self.fd, text.encode() + b"\n")
        except OSError:
            self.lost()

    def hear(self):
        try:
            data = os.read(self.fd, 4096)
        except BlockingIOError:
            return
        except OSError:
            data = b""
        if not data:
            self.lost()
            return
        *lines, self.pending = (self.pending + data).split(b"\n")
        for line in lines:
            self.line(line.decode(errors="replace").strip())

    def line(self, line):
        reading = parse(line)
        if reading:
            self.reading = reading
            ms, raw, grams, celsius, flags = reading
            self.still.add(ms, grams)
            self.row(ms, raw, f"{grams:.3f}", "" if celsius is None else f"{celsius:.2f}", flags, "")
        elif line.startswith("# "):
            self.tell(line[2:])
            self.note("board: " + line[2:])
            if line in ("# zero is set", "# calibrated"):
                self.still = Stillness()

    def command(self, text):
        text = text.strip()
        if not text:
            return
        self.note(text)
        if text.split()[0] not in COMMANDS:
            self.tell(f"Noted: {text}")
        elif self.fd is None:
            self.tell("The board isn't connected.")
        else:
            self.send(text)

    def show(self):
        if not self.live:
            return
        if self.reading is None:
            status = "No weight yet" if self.fd is not None else "Waiting for the board"
        else:
            _, _, grams, celsius, flags = self.reading
            warm = "no temperature" if celsius is None else f"{celsius:.1f} °C"
            uncalibrated = "  NOT CALIBRATED" if flags & 4 else ""
            status = f"{grams:9.2f} g  {warm}  {self.still.text()}{uncalibrated}"
        print(f"\r\033[K{status}  > {self.typed}", end="", flush=True)

    def key(self, data):
        """Returns False when it is time to stop."""
        for c in data:
            if c in "\r\n":
                text, self.typed = self.typed, ""
                if text.strip() == "quit":
                    return False
                self.command(text)
            elif c in "\x7f\b":
                self.typed = self.typed[:-1]
            elif c.isprintable():
                self.typed += c
        return True

    def run(self):
        shown = tried = 0.0
        stdin_open = True
        while True:
            now = time.monotonic()
            if self.fd is None and now - tried > 1:
                tried = now
                self.connect()
            if now - shown > 0.25:
                shown = now
                self.show()
                self.file.flush()
            watch = [fd for fd in (self.fd, sys.stdin.fileno() if stdin_open else None) if fd is not None]
            ready, _, _ = select.select(watch, [], [], 0.25)
            if self.fd in ready:
                self.hear()
            if sys.stdin.fileno() in ready:
                data = os.read(sys.stdin.fileno(), 1024).decode(errors="ignore")
                if not data:
                    stdin_open = False
                elif not self.key(data):
                    return


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--port", help="which USB device, if there are several")
    p.add_argument("--out", default=dt.datetime.now().strftime("gramma-%Y-%m-%d-%H%M%S.csv"),
                   help="the file to record into")
    a = p.parse_args()
    recorder = Recorder(a.port, a.out)
    print(f"Recording into {os.path.abspath(a.out)}\nType zero, cal 500, a note, or quit.")
    before = termios.tcgetattr(sys.stdin) if recorder.live else None
    try:
        if before:
            tty.setcbreak(sys.stdin.fileno())
        recorder.run()
    except KeyboardInterrupt:
        pass
    finally:
        if before:
            termios.tcsetattr(sys.stdin, termios.TCSADRAIN, before)
        recorder.file.close()
    print(f"\nSaved in {os.path.abspath(a.out)}")


if __name__ == "__main__":
    main()
