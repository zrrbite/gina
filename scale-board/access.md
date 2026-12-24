# Who can do what

Two levels. **Open:** connect and read, no pairing. **Paired:** control, and
the data behind the weight.

| | Anyone | Paired |
|---|---|---|
| Weight, ten times a second | ✓ | ✓ |
| Battery level | ✓ | ✓ |
| Model and firmware version | ✓ | ✓ |
| Whether pairing is possible right now | ✓ | ✓ |
| Tare | | ✓ |
| Calibrate | | ✓ |
| Settings: name, sleep time, filter, open or paired-only reading | | ✓ |
| Raw counts, temperature, battery voltage | | ✓ |
| Install new firmware | | ✓ |
| Open the pairing window, forget devices | | ✓ |

**Tare is on the paired side** because it changes the number for everyone. An
unpaired app keeps its own zero, as apps do with the Gina: every message also
holds the *gross* weight, which a tare never moves. gina-console already works
this way, and it matters: on the Pi it can't pair.

## Pairing with nothing to press

**Plug in the USB cable. For 60 seconds, the scale accepts a new device.**

1. Plug the scale into USB.
2. In the app, tap *Pair*. The phone shows its own pairing question.
3. Done. The phone is remembered, up to 4 devices.

Outside the window, new pairings are refused; paired devices connect as
usual. If it is already on USB, unplug it and plug it in again. A paired device
can also open the window from its app, to add another.

**To forget everyone,** hold the button inside the case for 5 seconds and let
go. Held for 10, it restarts the scale and forgets nobody.

### Why not a code on a label?

It looks safer, and isn't. In Bluetooth's current pairing method each attempt
reveals part of the code, so a code that never changes can be worked out in
about 10–20 tries. It is meant to be used once, and a scale with no screen
can't show a new one.

So this uses "Just Works" pairing: encrypted, with no code. **The risk:**
somebody in Bluetooth range during those 60 seconds could pair, or sit between
the phone and the scale. For a kitchen scale that is acceptable. Two things
limit it: the app shows how many devices are paired, and firmware must carry
our signature whoever sends it.

### Limits to know about

- **iPhone apps can't start pairing.** iOS does it when an app touches
  something protected and the scale answers "Insufficient Authentication". The
  app should first check *Status* that the window is open, then read
  *Settings*.
- **gina-console on the Pi stays a reader.** It uses a bare Bluetooth socket
  with no pairing.
- **Open means open.** A neighbour in range can see that you weighed 18 g. An
  owner can turn on paired-only reading.
- **Strangers could use up the connections.** The scale allows 4 at once.
  Paired-only reading is the answer to that too.

## On the air (draft)

The UUIDs share `47d4xxxx-99aa-4f88-926c-dbf4d93e78b8` with the hand-wired
design. Numbers are little-endian, and every message fits in 20 bytes, so it
works on every phone and on the Pi.

| Characteristic | UUID | Open | Paired |
|---|---|---|---|
| Weight | `47d40002` | read, notify | same |
| Control | `47d40003` | | write |
| Status | `47d40004` | read, notify | same |
| Settings | `47d40005` | | read, write |
| Raw | `47d40006` | | notify |
| Battery level | `2A19` in `180F` | read, notify | same |
| Model, firmware | in `180A` | read | same |
| Firmware update | Zephyr's SMP service | | write, notify |

**Weight**, 13 bytes, as in the hand-wired design:

| Bytes | Meaning |
|---|---|
| 0–3 | net weight, signed, mg: from the last tare |
| 4–7 | when it was measured, ms since start |
| 8 | flags: bit 0 settled, bit 1 overloaded (above 5 kg), bit 2 not calibrated |
| 9–12 | gross weight, signed, mg: no tare moves it |

`98 3a 00 00 e8 03 00 00 01 d8 47 03 00` is 15.0 g net, at 1.000 s, settled,
215.0 g gross.

**Status**, 4 bytes:

| Byte | Meaning |
|---|---|
| 0 | protocol version, 1 |
| 1 | flags: bit 0 pairing window open, bit 1 on USB, bit 2 charging, bit 3 reading is paired-only |
| 2 | seconds left of the pairing window |
| 3 | how many devices are paired |

**Raw**, 12 bytes: signed 32-bit counts, 32-bit ms, signed 16-bit cell
temperature in 0.01 °C, 16-bit battery mV.

**Control:**

| Bytes | Command |
|---|---|
| `01` | tare |
| `02` + uint32 mg | calibrate: the weight on it now weighs this much |
| `03` | open the pairing window for 60 s |
| `04` | forget every device but this one |

## In the firmware (Zephyr)

- Control, Settings and Raw use `BT_GATT_PERM_WRITE_ENCRYPT` and
  `BT_GATT_PERM_READ_ENCRYPT`. That alone makes phones offer to pair. For Raw,
  put it on the subscription (CCC) too.
- `CONFIG_BT_SMP_APP_PAIRING_ACCEPT` gives a callback that can refuse a
  pairing: this is the 60-second window.
- `CONFIG_BT_SMP_SC_PAIR_ONLY` (on by default) keeps the old, weaker pairing
  out. `CONFIG_BT_MAX_PAIRED=4`.
- **Set `MCUMGR_TRANSPORT_BT_PERM_RW_ENCRYPT` for firmware updates.** The
  default asks for pairing *with a code*, which this scale can't do, so
  updates would always be refused.
- MCUboot checks the signature. **Never ship its example key;** keep ours out
  of this public repo.
- "Paired-only reading" can't be a fixed permission, since it changes while
  running. Check the connection's security level in the read and subscribe
  callbacks, and before each notification.
