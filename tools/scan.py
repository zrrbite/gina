"""List every BLE advertiser in range for 30 s, with its advertisement data.

The Gina advertises slowly when idle (a 10 s scan can miss it). It shows up as
GINA<digits>, advertising service 91341521-bac2-42d9-bbb3-942f7a10976c.

    python tools/scan.py
"""
import asyncio
from bleak import BleakScanner

async def main():
    found = await BleakScanner.discover(timeout=30.0, return_adv=True)
    print(f"{len(found)} advertisers seen")
    for addr, (dev, adv) in sorted(found.items(), key=lambda kv: -kv[1][1].rssi):
        print(f"{addr} rssi={adv.rssi} name={adv.local_name or dev.name!r}")
        if adv.service_uuids: print(f"   uuids={adv.service_uuids}")
        if adv.manufacturer_data: print(f"   mfr={ {hex(k): v.hex() for k, v in adv.manufacturer_data.items()} }")
        if adv.service_data: print(f"   svcdata={ {k: v.hex() for k, v in adv.service_data.items()} }")

asyncio.run(main())
