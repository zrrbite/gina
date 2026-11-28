"""Record everything the Gina sends for a while, with timestamps.

Subscribes to every notifying characteristic and polls the readable ones every
couple of seconds, logging a row whenever a polled value changes. Writes the
full record to a CSV and prints a compact live view (weight only when it
changes, everything else always).

Never writes to a characteristic other than the notification-enable flag.

    python tools/log_session.py --duration 300 --out captures/<name>.csv
"""
import argparse
import asyncio
import csv
import datetime as dt
import time

from bleak import BleakClient, BleakScanner

BASE = "-bac2-42d9-bbb3-942f7a10976c"
NAMES = {
    "00002a19-0000-1000-8000-00805f9b34fb": "battery",
    "91341522" + BASE: "1522",
    "91341523" + BASE: "1523",
    "91341524" + BASE: "1524",
    "91341525" + BASE: "1525",
}


def decode(b: bytes) -> str:
    if len(b) in (1, 2, 4):
        return str(int.from_bytes(b, "little"))
    return ""


async def main(duration: float, out: str, poll: float) -> None:
    dev = await BleakScanner.find_device_by_filter(
        lambda d, a: (a.local_name or d.name or "").upper().startswith("GINA"),
        timeout=60.0,
    )
    if not dev:
        print("Gina not found")
        return
    t0 = time.monotonic()
    f = open(out, "w", newline="")
    w = csv.writer(f)
    w.writerow(["wall_time", "t_s", "source", "char", "hex", "uint_le"])
    last_weight = None

    def log(source: str, uuid: str, data: bytes) -> None:
        nonlocal last_weight
        name = NAMES.get(uuid, uuid)
        now = dt.datetime.now().strftime("%H:%M:%S.%f")[:-3]
        t = time.monotonic() - t0
        w.writerow([now, f"{t:.3f}", source, name, data.hex(), decode(data)])
        f.flush()
        if name == "1522" and source == "notify":
            v = int.from_bytes(data, "little")
            if last_weight is not None and abs(v - last_weight) < 2:
                return
            last_weight = v
        print(f"{now}  t={t:7.2f}  {source:6}  {name:7}  {data.hex(' '):12}  {decode(data)}", flush=True)

    def on_disconnect(_):
        print(f"t={time.monotonic() - t0:7.2f}  DISCONNECTED", flush=True)
        w.writerow([dt.datetime.now().strftime("%H:%M:%S.%f")[:-3], f"{time.monotonic() - t0:.3f}", "event", "disconnect", "", ""])
        f.flush()

    async with BleakClient(dev, timeout=30.0, disconnected_callback=on_disconnect) as c:
        print(f"connected to {dev.name}; recording for {duration:.0f} s", flush=True)
        readable, last = [], {}
        for s in c.services:
            for ch in s.characteristics:
                if {"notify", "indicate"} & set(ch.properties):
                    await c.start_notify(ch, lambda chr_, d, u=ch.uuid: log("notify", u, bytes(d)))
                if "read" in ch.properties:
                    readable.append(ch)
        end = time.monotonic() + duration
        while time.monotonic() < end and c.is_connected:
            for ch in readable:
                try:
                    v = bytes(await c.read_gatt_char(ch))
                except Exception as e:  # noqa: BLE001 - log and keep going
                    print(f"read {NAMES.get(ch.uuid, ch.uuid)} failed: {e!r}", flush=True)
                    continue
                if last.get(ch.uuid) != v:
                    last[ch.uuid] = v
                    log("read", ch.uuid, v)
            await asyncio.sleep(poll)
    f.close()
    print("done", flush=True)


if __name__ == "__main__":
    p = argparse.ArgumentParser()
    p.add_argument("--duration", type=float, default=300)
    p.add_argument("--poll", type=float, default=2.0)
    p.add_argument("--out", required=True)
    a = p.parse_args()
    asyncio.run(main(a.duration, a.out, a.poll))
