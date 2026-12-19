# The scale's Bluetooth protocol

A coffee scale with no display. It sends its weight over Bluetooth LE, ten
times a second, and any app can show it. This page is everything an app
needs: hand it to an AI and ask for the app you want.

The scale weighs up to 2 kg, to about 0.1 g. It needs no pairing, no
handshake and no keep-alive: subscribe to the weight and the weights come.
Up to three apps can be connected at once.

## Finding it and connecting

- **Name:** `SCALE-` and four hex digits, from its address: `SCALE-1A2B`.
  (`SCALE` stands in until the scale has its real name.)
- **Advertised service:** `47d40001-99aa-4f88-926c-dbf4d93e78b8`. Filter a
  scan on it rather than on the name.
- **Connect** as to any Bluetooth LE device. There is no pairing or bonding,
  and nothing to write first.
- It keeps advertising while fewer than three apps are connected, so a
  second or third app can join at any time.

## Services and characteristics

| What | UUID | Properties |
|---|---|---|
| Scale service | `47d40001-99aa-4f88-926c-dbf4d93e78b8` | |
| Weight | `47d40002-99aa-4f88-926c-dbf4d93e78b8` | read, notify |
| Control | `47d40003-99aa-4f88-926c-dbf4d93e78b8` | write with response |
| Battery service | `180F` (Bluetooth standard) | |
| Battery level | `2A19` | read, notify; one byte, percent |
| Device information | `180A` (Bluetooth standard) | |
| Manufacturer, model, firmware revision | `2A29`, `2A24`, `2A26` | read; text |

## The weight

Every notification of the weight characteristic is one frame of 13 bytes,
little-endian (least significant byte first). It is never split across
notifications, and nothing else is ever sent on it.

| Bytes | Type | Meaning |
|---|---|---|
| 0–3 | signed 32-bit | **net weight** in milligrams: from the last tare, negative below it |
| 4–7 | unsigned 32-bit | when it was measured: milliseconds since the scale was switched on; wraps after 49 days |
| 8 | 8 bits | **flags**: bit 0 settled, bit 1 over the range, bit 2 not calibrated; bits 3–7 are always 0 |
| 9–12 | signed 32-bit | **gross weight** in milligrams: from the zero the scale takes when it is switched on |

- **Grams:** divide the milligrams by 1000. The scale is good to about
  0.1 g, so show one decimal.
- **Settled** (bit 0): every reading in the last second was within 0.2 g of
  this one.
- **Over the range** (bit 1): more than 2 kg on it. The weight can't be
  trusted.
- **Not calibrated** (bit 2): it has never been calibrated, so the numbers
  are raw counts, not milligrams. Show a "calibrate me" message rather than
  a weight.

### Net and gross

A tare, from the scale's button or from any app, makes the net weight zero
for **every** connected app. The gross weight never moves with a tare.

- **To show the weight as a kitchen scale does,** use the net weight. Tare
  with the control characteristic.
- **To keep your own zero,** for example to weigh the water poured since a
  brew began, use the gross weight and subtract your own starting value.
  Someone pressing the button, or another app taring, then can't disturb you.

### Worked examples

`98 3a 00 00 e8 03 00 00 01 d8 47 03 00`

- net: bytes `98 3a 00 00` are 0x00003a98 = 15000 mg = **15.0 g**
- time: `e8 03 00 00` is 0x000003e8 = 1000 ms = **1.000 s**
- flags: `01`, so **settled**
- gross: `d8 47 03 00` is 0x000347d8 = 215000 mg = **215.0 g**

That is 15 g of coffee in a 200 g dripper that was tared.

`c0 f2 fc ff 10 27 00 00 00 00 00 00 00`

- net: `c0 f2 fc ff` is 0xfffcf2c0, as a signed number −200000 mg =
  **−200.0 g**
- time: 0x00002710 = 10000 ms = **10.000 s**
- flags: `00`, so **not settled**
- gross: **0.0 g**

The dripper was tared, then lifted off.

`20 0b 20 00 60 ea 00 00 02 20 0b 20 00`

- net and gross: 0x00200b20 = 2100000 mg = **2,100.0 g**
- time: 0x0000ea60 = 60000 ms = **60.000 s**
- flags: `02`, so **over the range**

## How often

- **While anything changes:** one frame every 100 ms.
- **Once nothing has changed by more than 0.5 g for two minutes:** one every
  500 ms.
- **After any change (or a tare):** back to every 100 ms at once.

A read of the weight characteristic gives the latest frame at any time.

## Control

Write with response to `47d40003-…`. The first byte is the command.

| Bytes | Command |
|---|---|
| `01` | **Tare:** the weight on it now becomes the net zero, for every connected app. |
| `02` + 4 bytes | **Calibrate:** the weight on it now, above the last tare, weighs this many milligrams (unsigned 32-bit, little-endian). Kept through power-off. |

To calibrate:

1. Tare with it empty (`01`).
2. Put a known weight on it.
3. Write `02` and the weight. For 500 g that's 500000 mg = 0x0007a120, so
   `02 20 a1 07 00`.

A write that fails comes back as a Bluetooth error. Apps usually see it as
an exception from the write.

| Error | Why |
|---|---|
| `0x80` | unknown command |
| `0x81` | wrong length for the command |
| `0x82` | calibration refused: the weight given wasn't more than 0, or nothing is on the scale |

## Battery and device information

- **Battery level** (`2A19`): read it once on connecting, then subscribe
  for changes.
- **Device information:** the manufacturer, model and firmware revision
  are plain text.

## What it never does

- No pairing, no bonding, no encryption.
- No command to write before the weights come.
- No keep-alive: it stays connected while the app stays connected.
- No frame split across notifications. Every frame fits the smallest
  Bluetooth packet (20 bytes), so it works on every phone, computer and Pi.
- It doesn't switch off while an app is connected. It switches itself off
  after 10 minutes with none, and its button wakes it.

## Example: Python, with bleak

```python
import asyncio
import struct

from bleak import BleakClient, BleakScanner

SERVICE = "47d40001-99aa-4f88-926c-dbf4d93e78b8"
WEIGHT = "47d40002-99aa-4f88-926c-dbf4d93e78b8"
CONTROL = "47d40003-99aa-4f88-926c-dbf4d93e78b8"


def decode(b: bytes) -> dict:
    net_mg, t_ms, flags, gross_mg = struct.unpack("<iIBi", b[:13])
    return {"net_g": net_mg / 1000, "gross_g": gross_mg / 1000, "t_s": t_ms / 1000,
            "settled": bool(flags & 1), "over": bool(flags & 2),
            "uncalibrated": bool(flags & 4)}


async def main():
    device = await BleakScanner.find_device_by_filter(
        lambda d, adv: SERVICE in adv.service_uuids)
    async with BleakClient(device) as client:
        await client.start_notify(WEIGHT, lambda _, b: print(decode(bytes(b))))
        await client.write_gatt_char(CONTROL, b"\x01", response=True)  # tare
        await asyncio.sleep(30)

asyncio.run(main())
```

## Example: a web page, with Web Bluetooth

Web Bluetooth works in Chrome and Edge on a computer or Android phone, not
in Safari.

```html
<button id="go">Connect</button> <span id="weight">–</span>
<script>
const SERVICE = "47d40001-99aa-4f88-926c-dbf4d93e78b8";
const WEIGHT = "47d40002-99aa-4f88-926c-dbf4d93e78b8";
const CONTROL = "47d40003-99aa-4f88-926c-dbf4d93e78b8";

function decode(v) { // v: the DataView of one 13-byte frame
  return { netG: v.getInt32(0, true) / 1000, tS: v.getUint32(4, true) / 1000,
           flags: v.getUint8(8), grossG: v.getInt32(9, true) / 1000 };
}

document.getElementById("go").onclick = async () => {
  const device = await navigator.bluetooth.requestDevice({
    filters: [{ services: [SERVICE] }],
    optionalServices: ["battery_service", "device_information"] });
  const service = await (await device.gatt.connect()).getPrimaryService(SERVICE);
  const weight = await service.getCharacteristic(WEIGHT);
  weight.addEventListener("characteristicvaluechanged", (e) => {
    document.getElementById("weight").textContent = decode(e.target.value).netG.toFixed(1) + " g";
  });
  await weight.startNotifications();
  const control = await service.getCharacteristic(CONTROL);
  await control.writeValueWithResponse(new Uint8Array([0x01])); // tare
};
</script>
```
