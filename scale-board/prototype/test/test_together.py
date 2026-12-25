"""The real program and the real record.py, with a pretend amplifier and cell.

    python3 test_together.py <build dir of native_sim>/zephyr/zephyr.exe
"""
import csv
import os
import re
import subprocess
import sys
import tempfile
import time

here = os.path.dirname(os.path.abspath(__file__))
exe = os.path.abspath(sys.argv[1])
work = tempfile.mkdtemp()
load, out, flash = (os.path.join(work, n) for n in ("load", "out.csv", "flash.bin"))


def put(grams, celsius=22.0, state="ok"):
    with open(load + ".new", "w") as f:
        f.write(f"{grams} {celsius} {state}\n")
    os.replace(load + ".new", load)


def board():
    p = subprocess.Popen([exe, f"--flash={flash}"], env={**os.environ, "GRAMMA_LOAD": load},
                         stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, bufsize=1)
    for line in p.stdout:
        if m := re.search(r"/dev/pts/\d+", line):
            return p, m.group()
    sys.exit("the program didn't start")


def recorder(port, name):
    return subprocess.Popen([sys.executable, os.path.join(here, "../record.py"), "--port", port, "--out", name],
                            stdin=subprocess.PIPE, stdout=subprocess.DEVNULL, text=True, bufsize=1)


def say(r, text, wait=1.0):
    r.stdin.write(text + "\n")
    time.sleep(wait)


def rows(name):
    return list(csv.DictReader(open(name)))


def check(ok, what):
    print(("ok    " if ok else "WRONG ") + what)
    if not ok:
        print("in", work)
        os._exit(1)


put(0)
sim, port = board()
try:
    r = recorder(port, out)
    time.sleep(4)
    say(r, "zero")
    say(r, "cal 500")            # nothing on it: refused
    put(500)
    say(r, "cal 500")            # just put on: refused
    time.sleep(3)
    say(r, "cal 500")
    say(r, "steady from here", 6)
    say(r, "steady to here")
    put(500, 35.0)
    time.sleep(6)
    put(0, 35.0, "silent")
    time.sleep(2)
    put(0, 35.0, "stuck")
    time.sleep(4)
    put(500, 35.0, "swapped")
    time.sleep(4)
    say(r, "cal 500")
    r.stdin.write("quit\n")
    r.wait(5)
    sim.terminate()
    sim.wait(5)
    put(250)
    sim, port = board()          # a restart keeps the calibration
    again = os.path.join(work, "again.csv")
    r = recorder(port, again)
    time.sleep(3)
    r.stdin.write("quit\n")
    r.wait(5)
finally:
    sim.kill()

seen = rows(out)
notes = [x["note"] for x in seen if x["note"]]
for text in ("zero is set", "far from what", "wasn't still", "board: calibrated", "nothing from the amplifier",
             "DOUT is always low", "Swap green and white"):
    check(any(text in n for n in notes), f"it said: {text}")

a, b = (next(i for i, x in enumerate(seen) if x["note"] == f"steady {w} here") for w in ("from", "to"))
grams = [float(x["grams"]) for x in seen[a:b] if x["grams"]]
check(50 <= len(grams) <= 80, f"ten weights a second ({len(grams)} in about 7 s)")
check(all(abs(g - 500) < 0.1 for g in grams), f"500 g reads {min(grams):.3f} to {max(grams):.3f}")
temps = [float(x["celsius"]) for x in seen if x["celsius"]]
check(abs(temps[20] - 22) < 0.5 and abs(max(temps) - 35) < 0.5, f"22 and 35 C read {temps[20]} and {max(temps)}")
grams = [float(x["grams"]) for x in rows(again) if x["grams"]]
check(grams and all(abs(g - 250) < 0.15 for g in grams), f"after a restart, 250 g reads {grams[-1]:.3f}")
