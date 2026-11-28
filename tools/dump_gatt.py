"""Connect to the Gina, print its whole GATT table, then listen for 15 s.

Reads every readable characteristic and descriptor, then subscribes to every
notifying characteristic. Writes nothing except the notification-enable flag.

    python tools/dump_gatt.py | tee captures/<date>-gatt-dump.txt
"""
import asyncio, time
from bleak import BleakClient, BleakScanner

def fmt(b: bytes) -> str:
    asc = "".join(chr(c) if 32 <= c < 127 else "." for c in b)
    return f"{b.hex(' ')}  |{asc}|  ({len(b)} B)"

async def main():
    dev = await BleakScanner.find_device_by_filter(
        lambda d, a: (a.local_name or d.name or "").upper().startswith("GINA"), timeout=60.0)
    if not dev:
        print("Gina not found"); return
    print(f"found {dev.name} {dev.address}")
    async with BleakClient(dev, timeout=30.0) as c:
        print(f"connected, mtu={c.mtu_size}")
        notifiable = []
        for s in c.services:
            print(f"\nSERVICE {s.uuid}  ({s.description})  handle={s.handle}")
            for ch in s.characteristics:
                print(f"  CHAR {ch.uuid}  ({ch.description})  handle={ch.handle}  props={ch.properties}")
                if "read" in ch.properties:
                    try:
                        print(f"     value: {fmt(await c.read_gatt_char(ch))}")
                    except Exception as e:
                        print(f"     read failed: {e!r}")
                if {"notify", "indicate"} & set(ch.properties):
                    notifiable.append(ch)
                for d in ch.descriptors:
                    try:
                        v = fmt(await c.read_gatt_descriptor(d.handle))
                    except Exception as e:
                        v = f"read failed: {e!r}"
                    print(f"     DESC {d.uuid} ({d.description}) handle={d.handle}: {v}")
        t0 = time.monotonic()
        def cb_for(ch):
            def cb(_, data: bytearray):
                print(f"  t={time.monotonic()-t0:6.2f}s  {ch.uuid[:8]}  {fmt(bytes(data))}")
            return cb
        print(f"\nsubscribing to {len(notifiable)} characteristic(s) for 15 s")
        for ch in notifiable:
            try:
                await c.start_notify(ch, cb_for(ch))
            except Exception as e:
                print(f"  start_notify {ch.uuid} failed: {e!r}")
        await asyncio.sleep(15)
        for ch in notifiable:
            try: await c.stop_notify(ch)
            except Exception: pass
    print("disconnected")

asyncio.run(main())
