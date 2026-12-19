"""Log our own scale's weights to a CSV, for the bench tests.

Finds the scale by its service, subscribes to its weight and battery, and
writes one row per frame: the Mac's time, the scale's time, net and gross
in grams, the flags and the battery. The frame is the one in
docs/scale-protocol.md.

    python3 tools/scale_log.py --duration 600 --out captures/scale-drift.csv
    python3 tools/scale_log.py --tare
    python3 tools/scale_log.py --calibrate 500
    python3 tools/scale_log.py --selftest

--selftest checks the decoder against the protocol page's examples and
needs no scale (and no bleak).
"""
import argparse
import asyncio
import csv
import datetime as dt
import struct
import sys
import time

SERVICE = "47d40001-99aa-4f88-926c-dbf4d93e78b8"
WEIGHT = "47d40002-99aa-4f88-926c-dbf4d93e78b8"
CONTROL = "47d40003-99aa-4f88-926c-dbf4d93e78b8"
BATTERY = "00002a19-0000-1000-8000-00805f9b34fb"

FRAME_LEN = 13


def decode(b: bytes) -> dict:
    """One weight frame: 13 bytes, little-endian."""
    if len(b) < FRAME_LEN:
        raise ValueError(f"a weight frame is {FRAME_LEN} bytes, not {len(b)}")
    net_mg, t_ms, flags, gross_mg = struct.unpack("<iIBi", bytes(b[:FRAME_LEN]))
    return {
        "net_g": net_mg / 1000,
        "gross_g": gross_mg / 1000,
        "t_s": t_ms / 1000,
        "settled": bool(flags & 0x01),
        "over": bool(flags & 0x02),
        "uncalibrated": bool(flags & 0x04),
        "flags": flags,
    }


def selftest() -> int:
    cases = [
        ("98 3a 00 00 e8 03 00 00 01 d8 47 03 00", 15.0, 215.0, 1.0, True, False, False),
        ("c0 f2 fc ff 10 27 00 00 00 00 00 00 00", -200.0, 0.0, 10.0, False, False, False),
        ("20 0b 20 00 60 ea 00 00 02 20 0b 20 00", 2100.0, 2100.0, 60.0, False, True, False),
    ]
    bad = 0
    for h, net, gross, t, settled, over, uncal in cases:
        f = decode(bytes.fromhex(h))
        got = (f["net_g"], f["gross_g"], f["t_s"], f["settled"], f["over"], f["uncalibrated"])
        if got != (net, gross, t, settled, over, uncal):
            print(f"FAIL {h}: {got}")
            bad += 1
    try:
        decode(bytes(12))
        print("FAIL a 12-byte frame was accepted")
        bad += 1
    except ValueError:
        pass
    print("ok" if bad == 0 else f"{bad} failed")
    return 0 if bad == 0 else 1


async def find():
    from bleak import BleakScanner

    dev = await BleakScanner.find_device_by_filter(
        lambda d, a: SERVICE in [u.lower() for u in a.service_uuids], timeout=30.0
    )
    if not dev:
        print("scale not found (is it on, and advertising?)")
    return dev


async def command(payload: bytes, what: str) -> int:
    from bleak import BleakClient

    dev = await find()
    if not dev:
        return 1
    async with BleakClient(dev, timeout=30.0) as c:
        await c.write_gatt_char(CONTROL, payload, response=True)
    print(f"{what}: done")
    return 0


async def log(duration: float, out: str) -> int:
    from bleak import BleakClient

    dev = await find()
    if not dev:
        return 1
    t0 = time.monotonic()
    battery = [""]
    with open(out, "w", newline="") as fh:
        w = csv.writer(fh)
        w.writerow(["wall_time", "t_s", "scale_t_s", "net_g", "gross_g", "flags", "battery"])
        last = [None]

        def on_weight(_, data: bytearray) -> None:
            f = decode(bytes(data))
            now = dt.datetime.now().strftime("%H:%M:%S.%f")[:-3]
            t = time.monotonic() - t0
            w.writerow([now, f"{t:.3f}", f"{f['t_s']:.3f}", f"{f['net_g']:.3f}",
                        f"{f['gross_g']:.3f}", f["flags"], battery[0]])
            fh.flush()
            shown = round(f["net_g"], 1)
            if shown != last[0]:
                last[0] = shown
                mark = " settled" if f["settled"] else ""
                print(f"{now}  {f['net_g']:9.1f} g  (gross {f['gross_g']:.1f}){mark}", flush=True)

        def on_battery(_, data: bytearray) -> None:
            battery[0] = str(data[0]) if data else ""

        async with BleakClient(dev, timeout=30.0) as c:
            print(f"connected to {dev.name}; logging for {duration:.0f} s to {out}", flush=True)
            try:
                battery[0] = str((await c.read_gatt_char(BATTERY))[0])
                await c.start_notify(BATTERY, on_battery)
            except Exception as e:  # a scale without the battery service still logs
                print(f"no battery: {e}")
            await c.start_notify(WEIGHT, on_weight)
            end = time.monotonic() + duration
            while time.monotonic() < end and c.is_connected:
                await asyncio.sleep(0.5)
    return 0


def main() -> int:
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--duration", type=float, default=60.0, help="seconds to log")
    p.add_argument("--out", default="captures/scale.csv", help="the CSV to write")
    p.add_argument("--tare", action="store_true", help="tare it, then stop")
    p.add_argument("--calibrate", type=float, metavar="GRAMS",
                   help="what the weight on it weighs, above the last tare")
    p.add_argument("--selftest", action="store_true", help="check the decoder; needs no scale")
    a = p.parse_args()
    if a.selftest:
        return selftest()
    if a.tare:
        return asyncio.run(command(b"\x01", "tare"))
    if a.calibrate is not None:
        mg = round(a.calibrate * 1000)
        if mg <= 0:
            print("the weight must be more than 0 g")
            return 1
        return asyncio.run(command(b"\x02" + struct.pack("<I", mg), f"calibrated to {a.calibrate:g} g"))
    return asyncio.run(log(a.duration, a.out))


if __name__ == "__main__":
    sys.exit(main())
