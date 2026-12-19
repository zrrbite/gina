# Other Bluetooth scales

The console reads the Gina. These are the scales that could stand in for
her, should it get a second source: how each one talks, how well it fits
the console, and which to buy first.

First looked up on 2026-11-30 from makers' pages. Analysed again on
2026-12-06 from the makers' protocol documents and firmware, and from the
source code of the apps that already read these scales (Beanconqueror,
de1app, Decenza, decaid, aioacaia, pyacaia, AcaiaArduinoBLE, pyfelicita).
**Nothing here was bought or tested.** Every fact is labelled:

- **maker**: published by the manufacturer, in a document or its own
  firmware;
- **community ×N**: worked out by others, and N independent apps agree;
- **unverified**: one secondary source, sources that disagree, or a search
  snippet.

Prices are from December 2026. Check a model's firmware and price before
ordering.

## In short

- **No scale found needs pairing**, so the Pi's link, which cannot pair,
  rules none out.
- **Buy a Half Decent Scale** (about €125 or $140, from Decent; check EU
  shipping and VAT first). The console already has an untried row for it.
  The maker publishes the protocol and the firmware, which say it sends
  10 weights a second at 0.1 g and never sleeps while connected or on USB.
  The row's one write is exactly what stops it disconnecting after
  5 seconds.
- **If that can't be had, a Felicita Parallel** (1,049 DKK, in stock at
  Cremashop.dk). It needs no write at all, and five apps agree on its
  bytes. Its rate and its sleep are unknown.
- **Rows to add next:** Felicita, then Bookoo and DiFluid (both
  maker-published under MIT), then Eureka and Varia.
- **Acaia, the best-known brand, fits worst** of the buyable scales: a
  two-step handshake, a heartbeat every 1–3 s, frames split across
  notifications, and about 5 weights a second by Acaia's own SDK.
- **Before most new rows, the links need four changes** (below). They are
  invisible with the Gina alone, but each one breaks a candidate.

## What the console needs from a scale

A weight about ten times a second, at 0.1 g, over Bluetooth LE, and a
protocol that is published or already worked out. No display is needed,
since the console is the display. It is on all day, so a scale that
sleeps by itself, or takes only one connection (a phone app left
connected locks the console out), matters.

A model is a row in `console/core/src/scales.cpp`: how to recognise it (a
service it advertises, or the start of its name), which characteristic
notifies its weight, how the bytes are read, and at most one fixed command
written once after subscribing. The console zeroes in software and never
tares the scale. Battery comes from the standard Battery Service when there
is one, or from the scale's own packets.

The Pi's link is a bare ATT socket to the kernel, without bluetoothd, so it
cannot pair. Its receive loop wakes every 200 ms, so a periodic keep-alive,
or a few fixed writes at connect, would be small additions. Gluing frames
back together across notifications would be a bigger one.

## How they fit

**Tier 1** is a row as rows are today. **Tier 2** needs small link features:
several writes at connect, a periodic keep-alive, or a larger MTU.
**Tier 3** needs a frame reassembler, or a protocol nobody has published.

| Scale | Tier | Writes | Keep-alive | Rate | Awake while connected | Protocol from | Price (Dec 2026) |
|---|---|---|---|---|---|---|---|
| Decent / Half Decent | 1, row exists | one | none, once that write lands | **10 Hz** (maker) | **yes, and always on USB** (maker) | maker, open firmware | HDS ~€125 / $140; no DK shop found |
| Felicita Arc, Parallel | 1 | none | none | unknown | unknown | community ×5 | **Parallel 1,049 DKK, Arc 1,349 DKK** (Cremashop.dk) |
| Bookoo Themis Mini, Ultra | 1 for a brew, 2 all day | none | every ≤60 s to stay on | unknown | **no: sleeps after 5–30 min** (maker) | **maker, MIT** | Mini ~€129 in Germany (unverified); not in DK |
| DiFluid Microbalance, Ti | 1, after a link fix | one | none | ~5 Hz (unverified) | unknown | **maker, MIT** | Ti €139–180, plain €89–100 (unverified) |
| Eureka Precisa BT | 1, after identity by name | none | none | unknown | unknown | community ×3–4 | ~€90 (Eureka's shop) |
| Varia AKU family | 1, plus reconnect on silence | none | none | unknown | unknown | community ×4 | AKU Mini 1,389 DKK (Cremashop.dk) |
| Hiroia Jimmy | 1 | none | none | unknown | **yes: auto-off is off by default** (maker) | community ×3 | discontinued in the EU (unverified) |
| Acaia Pearl, Lunar, Pyxis | 2 | two, repeated until weight | heartbeat every 1–3 s | **~5 Hz** (maker) | yes, but drains the battery off USB | community ×8 | Pearl €192, Lunar €309 (Acaia EU); Lunar 2,619 DKK |
| Timemore Black Mirror Dot, Basic 3 | 2–3 | 2 to 6, disputed | every ~10 s, disputed | unknown | unknown | community, apps disagree | **Dot 299 DKK**, Basic 3 599 DKK |

Three things hold for nearly all of them:

- **Recognise by name, not service.** Service `FFF0` is shared by the
  Decent family, Eureka, Varia, Smartchef, WeighMaster, Futula and
  Timemore's newer scales. Only DiFluid (`00EE`, `00DD`), Bookoo (`0FFE`)
  and the Jimmy (a 128-bit UUID) advertise something of their own.
- **One connection at a time.** Documented for the Half Decent, Acaia and
  Bookoo, and assumed for the rest. Only two home-made firmwares take a
  second one.
- **Never re-subscribe on a timer.** Decenza found that writing the
  subscription again while connected makes Eureka, Smartchef, Varia,
  Eclair, Felicita and Bookoo disconnect. When a subscription goes silent,
  as Varia's and Eclair's sometimes do, reconnect.

## What the console has, and what it needs first

| Row | Recognised by | Weight | Tried on a real one |
|---|---|---|---|
| Goat Story Gina | her service, or a name starting `GINA` | load-cell counts, with her own factor | Yes: every brew so far |
| Decent Scale | a name starting `Decent Scale` | tenths of a gram, in `FFF4`'s packets | No: written from the maker's page |
| Bluetooth weight scale | the Weight Scale service, `181D` | Weight Measurement, `2A9D` | No: written from the specification |

### The links: four changes that unlock most new rows

1. **Identity.** Both links decide which model is connected from its
   characteristics: the first row whose weight UUID is there wins
   (`scaleModelWith` on the Pi, the characteristic loop in
   `ble_source_mac.mm`). That holds while every row's weight characteristic
   is its own, but `FFF4` is shared by Decent, EspressiScale, WeighMaster and
   Futula, and `FFF1` by Eureka, Varia, Smartchef and Timemore. The scan has
   already chosen a model by name; carry that choice into the connection.
   Felicita, Bookoo, DiFluid and the Jimmy don't depend on it; every
   `FFF0`-family row does.
2. **A command on the weight characteristic is never written** (Pi only).
   The Pi's characteristic loop is an `if` / `else if` chain that tests the
   weight UUID first, so when a row's command characteristic is also its
   weight characteristic, the command handle is never set and the start
   write is skipped without a word. DiFluid (`AA01`, write required),
   Felicita (`FFE1`) and Acaia's older scales (`2A80`) are like that. The Mac
   link looks for the command in a pass of its own and would work.
3. **The MTU stays at 23** (Pi only). The link answers a scale's MTU request
   with 23 and never asks for more, so a notification carries at most
   20 bytes and longer ones are cut, not split. Every tier-1 frame fits
   (Bookoo's 20 bytes exactly, DiFluid's 19, Felicita's 18). Acaia's Pyxis
   and Timemore's framed scales are given an MTU of 247 by other apps. One
   Exchange MTU Request after connecting fixes it.
4. **Write type and silence.** "Write with response when the
   characteristic allows it" is wrong for Acaia's older scales and the
   Skale, where an unanswered acknowledged write stalls everything after
   it; a per-row "write without response" flag covers that. And for a
   subscription that stays silent: no weight for some seconds after
   subscribing means drop the link and reconnect.

### The Decent row: right in what it does, five gaps

The write `03 0A 01 01 00 00 09` is the documented "display on, grams, no
heartbeat" command, and on the Half Decent it switches off the heartbeat
even when the scale's menu has it on (maker). The decoder already takes 7-
and 10-byte frames and both weight types (`CE` and `CA`), ignores the
checksum, and reads the battery from the command's answer, leaving out
`FF` (on USB). Both links send the write with response when the
characteristic allows it, which the Half Decent's `36F5` requires. What it
lacks:

1. **The write goes once.** The original Decent Scale can drop a command
   and sends no weight until one lands; on the Half Decent a lost write
   means a disconnect 5 seconds in, and a reconnect loop. de1app,
   Beanconqueror and Decenza all send it twice, about 200 ms apart (maker:
   "send each command twice"). Repeat it once, or until the first weight.
2. **Any length from 7 up is taken.** The Half Decent also sends a 41-byte
   debug notification (community). Take weight only from 7 or 10 bytes.
3. **It is told apart by `FFF4` alone**, the identity change above.
4. **The battery is read once a connection.** Sending the same write again
   every few minutes would refresh it, once the links can repeat a write.
5. **One name prefix.** EspressiScale and ButtsHaus Scale speak the same
   protocol on the same characteristics; `namePrefix` could be a list.

### The weight-scale row reads coffee scales wrongly

The standard Weight Measurement is a 16-bit count in 5 g steps, made for
bathroom scales, and no commercial coffee scale uses it. The two coffee
scales found on `181D` / `2A9D` use their own payloads on those UUIDs, and
this row misreads both:

- Timemore's older "Timemore Scale" sends 100.0 g as flags, then
  `E8 03 00 00` (32-bit little-endian tenths); the row shows 5,000 g.
- coffee-scale-app, a home-made scale, sends 100.0 g as `00 00 27 10`
  (32-bit big-endian hundredths); the row shows 49,920 g. It advertises
  `181D`, so the scan would offer it under this row today.

Remove the row, or replace it with name rows for `coffee-scale` and
`timemore scale` once identity goes by name.

## The scales, byte by byte

Byte offsets count from 0. Weights are grams.

### Decent Scale and Half Decent Scale

Decent sells only the Half Decent Scale V1.1 now; the original turns up
second-hand. Both speak the same protocol and advertise the same name, so
nothing on air tells them apart. Sources: the maker's
[API page](https://decentespresso.com/decentscale_api), the Half Decent's
open firmware, [decentespresso/openscale](https://github.com/decentespresso/openscale)
(`include/ble.h`, `include/decent_protocol.h`, `src/hds.ino`), and Decenza's
[issue #630](https://github.com/Kulitorum/Decenza/issues/630).

| | | |
|---|---|---|
| Recognise | name prefix `Decent Scale`; `espressiscale` and `ButtsHaus Scale` use the same protocol | maker; community |
| Characteristics | service `FFF0`; weight `FFF4` (notify); command `36F5` (on the Half Decent, write with response only) | maker |
| Start | `03 0A 01 01 00 00 09`. The original sends nothing until a command arrives. The Half Decent streams as soon as it is subscribed to, but by default disconnects 5 s after connecting unless it hears a heartbeat (`03 0A 03 FF FF 00 0A`) every 5 s; a `00` in byte [5] of this write turns that off until it restarts | maker |
| Weight | `03 CE` (settled) or `03 CA` (changing), then a signed 16-bit big-endian count of tenths at [2..3]. Original up to 1.1: 7 bytes; 1.2 on: 10 (minutes, seconds, tenths, two spare, checksum). Half Decent: always 7, always `CE` | maker |
| Checksum | XOR in the last byte; don't reject a frame on it (the original fails it, and some answers have none) | maker; community |
| Rate | 10 a second; fixed at 100 ms in the Half Decent's firmware | maker |
| Battery | no Battery Service; byte [4] of the answer to the `03 0A` write, `FF` on USB; the original always says 100 % | maker |
| Sleep | Half Decent: never while connected or on USB, otherwise after 15 min. Original: never on USB; on battery, after 2 min (1.0) or 10 min (1.1) with no connection | maker |
| Tare | `03 0F 00 00 00 00 0C` (the console doesn't need it) | maker |

### Felicita Arc and Parallel

The Parallel is Felicita's pour-over scale (2 kg, micro-USB); the Arc is for
espresso (2 kg, USB-C). Sources:
[pyfelicita](https://github.com/kevinstampe/pyfelicita) (MIT),
[AcaiaArduinoBLE](https://github.com/tatemazer/AcaiaArduinoBLE) (MIT),
Beanconqueror's `src/classes/devices/felicita/`, de1app's `bluetooth.tcl`,
Decenza's `felicitascale.cpp`.

| | | |
|---|---|---|
| Recognise | name prefix `FELICITA` (service `FFE0` is a generic serial-port UUID) | community ×4 |
| Characteristics | `FFE1` both notifies weight and takes commands | community ×5 |
| Start | none; weight streams once subscribed. de1app and Decenza wait 2 s after connecting before subscribing. Optional `32` (weight and timer mode) | community |
| Weight | 18 bytes: `01 02`, [2] sign as ASCII `+` or `-`, [3..8] six ASCII digits in hundredths of a gram, [9..10] unit as ASCII (`" g"`), [15] battery (raw), [16..17] CR LF. No checksum known. Example: `01 02 2B 30 30 30 30 30 30 20 67 53 4F 30 22 89 0D 0A` is +0.00 g | community ×4 |
| Decode | take 18 bytes starting `01 02` with digits only; negative on `-` (Beanconqueror ignores the sign, a bug); not grams: drop it | community |
| Battery | byte [15], raw; apps map it to percent differently (129–158 or 137–161) | community, conflicting |
| Commands | tare `54`; timer start `52`, stop `53`, reset `43` | community |
| Unknown | rate, sleep ("customizable smart auto-off"), connections; whether Parallel Plus and Incline use the same packet | |

### Bookoo Themis Mini and Ultra

The maker publishes the protocol under MIT, last updated 17 November 2026:
[BooKooCode/OpenSource](https://github.com/BooKooCode/OpenSource)
(`bookoo_mini_scale/protocols.md`, `bookoo_ultra_scale/protocols.md`).

| | | |
|---|---|---|
| Recognise | name prefix `BOOKOO_SC` (not `BOOKOO_EM`, their pressure sensor), or advertised service `0FFE`; Mini and Ultra look the same | maker; community |
| Characteristics | weight `FF11` (notify), command `FF12` | maker |
| Start | none; weight streams once subscribed | maker; community ×3 |
| Weight | 20 bytes: [0] `03`, [1] `0B`, [2..4] timer in ms (24-bit big-endian), [5] unit, [6] sign as ASCII `+` or `-`, [7..9] hundredths of a gram (24-bit big-endian), [10..12] flow, [13] **battery %**, [14..15] standby time, [19] XOR of [0..18]. Always grams | maker |
| Decode | 20 bytes, `03 0B`, XOR right. The Ultra also sends 20-byte packets of types `0D` and `0F`, which Decenza and Beanconqueror would read as weight | maker; community |
| Sleep | auto-off between 5 and 30 min, no "never". Staying on needs the keep-alive `03 0A 25 00 00 2C` sent periodically (decaid's driver: every 60 s), from Mini firmware 1.4.3 and Ultra 4.0.1; Mini 1.4.2 used `03 0A 12 00 00 1B`. To set 30 min once: `03 0A 03 00 1E 14` | maker |
| Commands | `03 0A cmd d1 d2 xor`; tare `03 0A 01 00 00 08`. The timer commands' checksums were corrected in July 2026 and the open apps still send the old ones | maker |
| Other | one connection. Decenza reports that Bookoo refuses the subscription write but streams anyway; the Pi's link carries on when a subscription fails, which is right here | community |

### DiFluid Microbalance and Microbalance Ti

The maker publishes the protocol under MIT:
[difluid-sdk-demo, `docs/protocolMicrobalance.md`](https://github.com/DiFluid/difluid-sdk-demo/blob/master/docs/protocolMicrobalance.md).
It needs firmware V300 or later (Ti: V010).

| | | |
|---|---|---|
| Recognise | advertised service `00EE` (Microbalance) or `00DD` (Ti); names `Microbalance…`, `MB Ti` | maker; community |
| Characteristics | `AA01` both notifies and takes commands. The maker's document also says `FF01`; all three apps use `AA01` | maker, conflicting; community ×3 |
| Start | `DF DF 01 00 01 01 C1` turns sending on. The apps then send `DF DF 01 04 01 00 C4` (grams); not needed if the decoder reads the unit | maker; community ×3 |
| Weight | 19 bytes `DF DF 03 00 0D`, [5..8] signed 32-bit big-endian (grams × 10, or ounces × 1000), [9..10] flow × 10, [11..16] timer, [17] unit (0 grams, 1 ounces), [18] sum of the bytes before it, mod 256. Example: `DF DF 03 00 0D 00 00 02 F8 00 00 00 00 00 0A 27 B0 00 A9` is 76.0 g | maker |
| Decode | walk each notification 19 bytes at a time (Decenza saw two frames in one on a sibling device); skip the short echoes of setting writes; read the weight signed | community |
| Battery | only on request: `DF DF 03 05 00 C6` | maker |
| Other | tare `DF DF 03 02 01 01 C5`; ~5 a second (a code comment, unverified); no auto-off setting in the protocol | |

### Eureka Precisa (Bluetooth) and Solo Barista

Sources: Beanconqueror's `eurekaPrecisaScale.ts`, Decenza's
`eurekaprecisascale.cpp`, de1app's `bluetooth.tcl`. All GPL.

| | | |
|---|---|---|
| Recognise | names `CFS-9002` (Precisa), `LSJ-001` (Solo Barista) | community ×3 |
| Characteristics | service `FFF0`; weight `FFF1`; command `FFF2` (write without response) | community ×4 |
| Start | none | community ×2 |
| Weight | about 11 bytes `AA 09 41`, [3] timer running, [4..5] timer, [6] sign (1 = negative), [7..8] tenths of a gram (16-bit little-endian). No checksum checked, no battery | community ×3 |
| Tare | `AA 02 31 31` | community |
| Unknown | rate, sleep, connections | |

### Varia AKU family

Sources: Beanconqueror's `variaAku.ts`, de1app's `bluetooth.tcl`, Decenza's
`variaakuscale.cpp`, decaid's `varia_aku_scale.dart`. de1app mentions
"Varia API docs", but no public copy was found. Varia is releasing a new
app with firmware updates in December 2026, which may change all this.

| | | |
|---|---|---|
| Recognise | names starting `Varia AKU` or `AKU MINI` | community |
| Characteristics | service `FFF0`; weight `FFF1`; command `FFF2` | community ×4 |
| Start | none; subscribe about 200 ms after discovery. A subscription sometimes goes silent: reconnect | community ×3 |
| Weight | 7 bytes `FA 01 03 w1 w2 w3 xor`; grams = ((w1 AND `0F`) × 65,536 + w2 × 256 + w3) / 100; negative when w1 AND `10` | community ×4 |
| Battery | its own frame, `FA 85 01 pct xor` | community |
| Tare | `FA 82 01 01 82` | community |

### Hiroia Jimmy

The only scale here whose manual says it stays on: auto-off is off by
default, and it runs while charging. Reportedly discontinued in Europe
(unverified), so worth a row only if one turns up second-hand. Sources:
Beanconqueror's `jimmyScale.ts`, de1app's `bluetooth.tcl`.

| | | |
|---|---|---|
| Recognise | name `HIROIA JIMMY`, or service `06c31822-8682-4744-9211-febc93e3bece` | community ×3 |
| Characteristics | weight `06c31824-…`, command `06c31823-…` (same base) | community ×3 |
| Start | none | community ×3 |
| Weight | [0] mode (plus `08` in ounces), [4..6] signed 24-bit little-endian, tenths of a gram (ounces: thousandths) | community ×3 |
| Tare | `07 00` | community |

### Acaia Pearl, Pearl S, Lunar and Pyxis

Every byte Acaia needs is a constant: no pairing, session or counter. But
it needs four things a row can't say today: two writes at connect, a
heartbeat, frames that may arrive in pieces, and battery from its own
messages. Sources: [aioacaia](https://github.com/zweckj/aioacaia) (MIT,
Home Assistant's library), AcaiaArduinoBLE (MIT), de1app, Decenza,
Beanconqueror and pyacaia (all GPL or AGPL). Acaia's own SDK is a 2022
binary whose licence forbids reverse engineering.

There are two layouts with one message protocol, and the name does not
settle which one a scale has (some 2021 Lunars use the older one), so pick
after discovering its services.

| | Older layout | Newer layout | |
|---|---|---|---|
| Names | `ACAIA…` (Lunar before 2021), `PROCHBT001` (first Pearl) | `LUNAR-`, `PYXIS-`, `PEARL-` (Pearl 2021), `PEARLS` (Pearl S) | community |
| Service | `1820` | `49535343-FE7D-4AE5-8FA9-9FAFD205E455` | community ×3 |
| Weight | `2A80` | `49535343-1E4D-4BD9-BA61-23C647249616` | community ×3 |
| Command | `2A80` too, write without response | `49535343-8841-43F4-A8D4-ECBE34729BB3`, write with response | community ×2 |
| Ident (20 bytes) | `EF DD 0B 30 31 32 33 34 35 36 37 38 39 30 31 32 33 34 9A 6D`; repeat until weight arrives (an unidentified scale sends only "info" frames) | same | community ×4 |
| Then, 100–500 ms later | `EF DD 0C 09 00 01 01 02 02 05 03 04 15 06` (de1app and Decenza: `…02 01 03 04 11 06`) | same | community ×7, two variants |
| Heartbeat | `EF DD 00 02 00 02 00`; de1app sends none to pre-2021 Lunars; the first Pearl needs it | every 1–3 s | community ×5 |

- **Frames** are `EF DD`, a command, a length, the payload and two checksum
  bytes, `length + 5` bytes in all; the checksums are the sums of the even
  and the odd bytes from the length on. A frame can split across
  notifications (Pyxis and older Lunars send the 3-byte header alone, then
  the rest), and one notification can hold two frames.
- **Weight** is event `0C`, type `05`: a 24-bit little-endian value, then a
  unit byte that is a power of ten (grams = value / 10^unit), then a byte
  whose bit `02` means negative. The 16-bit readers in pyacaia, aioacaia and
  Beanconqueror roll over at 655.35 g. Example:
  `EF DD 0C 0C 05 DF 06 00 00 01 00 07 00 00 02 F3 0D` is 175.9 g.
- **Battery** is in the settings frame (command `08`), byte [4] AND `7F`. No
  Battery Service was found.
- **Rate**: about 5 a second, by Acaia's SDK.
- **Sleep**: Pearl and Lunar don't sleep while connected, so the console
  keeps them on, on the 30–40 h battery unless they're on USB.
- The **first Pearl** (`PROCHBT001`) gives no weight to aioacaia, pyacaia or
  Home Assistant; only de1app reads it. For pour-over, the Pearl and
  Pearl S have the capacity; the Pyxis (about 500 g) doesn't.

### Timemore Black Mirror Dot and Basic 3

Cheap, and the Dot has no display ("cannot be used independently without
the app"), but the protocol is unsettled. All apps send at least two
writes to start it; de1app and Decenza, copying the official app, send six
twice and poll every ~10 s; Beanconqueror sends two and doesn't poll. The
captured frames' checksums don't match the CRC the others compute, and
other apps ask for an MTU of 247. The one C++ reference
(Timemore-Scale-BLE) has no licence file. Wait.

| | | |
|---|---|---|
| Recognise | names containing `dot` or `tes017` (Dot), `basic3` or `basic 3` (Basic 3) | community, inconsistent |
| Characteristics | service `FFF0`; weight `FFF1`; command `FFF2` | community ×3 |
| Frame | `A5 5A op cmd len_hi len_lo data… crc_hi crc_lo`, CRC-16/MODBUS | community |
| Weight | op `01` or `02`, command `01`: signed 32-bit big-endian tenths at bytes [6..9] (de1app and Decenza read 16 bits at [8..9]) | community ×3 |

### The rest

All of these stream once subscribed unless noted; none is sold in Denmark,
or they are home-made.

| Scale | Recognise | Weight (command) | Weight bytes | Note |
|---|---|---|---|---|
| MantaBrew WeighMaster | `WeighMaster`, `mantabrew` | `FFF4` (`FFF1`) | 7 bytes `01 02 xx st w2 w1 w0`, 24-bit big-endian tenths | the sign bit is disputed (`st` AND `10` or `01`); community ×2 |
| Futula / LEFU | `LFSmart Scale`, `lefu` | `FFF4` (`FFF1`) | 16-bit little-endian tenths at [3..4], negative if [5] > 0 | one write for grams; sends only when the weight changes; Battery Service; community ×1 |
| Atomheart Eclair | `ECLAIR` | `B905EAEB-…` in service `B905EAEA-6C7E-4F73-B43D-2CDFCAB29570` | 10 bytes `57`, signed 32-bit little-endian milligrams, XOR | reconnect if silent; community ×3 |
| Smartchef | `smartchef` | `FFF1` | 16-bit big-endian tenths at [5..6] | community ×3 |
| Blackcoffee | `blackcoffee`, `my_scale` | `FFB2` in `FFB0` | 32-bit big-endian thousandths at [3..6] | the sign is disputed; community ×2 |
| WeighMyBru (home-made) | `WeighMyBru` | `6E400004-B5A3-F393-E0A9-E50E24DCCA9E` | 32-bit float, little-endian, grams | 20 a second; never sleeps by default; its tare is `03 0A 01 01 00`, so never send it the Decent write; CC BY-NC-SA |
| coffee-scale-app (home-made) | `coffee-scale` | `2A9D` in `181D` | 32-bit big-endian hundredths (not the standard format) | 5 a second; Battery Service; MIT |
| Timemore Scale (older) | name contains `timemore scale` | `2A9D` in `181D` | [1..4] 32-bit little-endian tenths | which retail models: unknown; community ×2 |
| Atomax Skale II | | `EF81` (`EF80`) in `FF08` | disputed: 16-bit tenths, or 24 bits with a power of ten | three writes at connect, without response; Battery Service; not found on sale |

### No protocol known

- **Acaia Umbra and Umbra Duo**: no open code recognises them, Acaia's SDK
  doesn't cover them, and the manual says they turn off "regardless of
  whether it is connected" to a paired device, which rules them out for an
  always-on display anyway.
- **Fellow Tally, Timemore Nano, Pour X, Ikape**: on Beanconqueror's
  unsupported list, and nothing found on GitHub. The Gina is on that list
  too; this repository is her protocol. (MantaBrew, on the same list, has
  since been decoded: above.)

### Or build one

A load cell, an HX711 amplifier and an ESP32 or nRF52 board. Then the
protocol is ours to choose: `almost-decent-scale` (ESP32) speaks the
Decent Scale's, so the existing row would read it, and WeighMyBru's
firmware is open too (above).

We are building one: an nRF52840 and a NAU7802 in a gutted coffee scale,
with a protocol of our own that the console's `own` row reads.
[scale-build.md](scale-build.md) says what to buy and how to wire it,
[scale-protocol.md](scale-protocol.md) what it sends, and the
[design](superpowers/specs/2026-12-14-own-scale-design.md) why.

## What the first real scale has to measure

No source measured any of this on a scale. Each is cheap to log on the Pi
(`btmon`, or the console's trace).

| Measure | How | Why |
|---|---|---|
| Weights a second, and the longest gap | time every notification for 5 min idle and through a pour; on a Bookoo, against the timer in each packet | only Decent's 10 a second is known from firmware |
| Time to the first weight, with and without the start write | connect twice, once with the write left out | the Half Decent should stream without it, the original Decent should not |
| Life without a keep-alive | after the start write, send nothing for 2 h; note when weight stops and the disconnect reason | the Half Decent drops at 5 s if the write was lost; Bookoo by 30 min |
| Sleep while connected, on battery and on USB | the same idle test both ways | documented only for the Half Decent, Acaia, the Jimmy and Bookoo |
| Wake and reconnect | after it sleeps: what wakes it, and seconds until weight shows again | Home Assistant users saw 15–25 s on Acaia |
| Lock-out | with the console connected, can a phone see it; with the phone app connected, can the console | one connection is assumed for every commercial scale |
| Cut at MTU 23 | log notification lengths: frames stopping at exactly 20 bytes are cut | the Pi never raises the MTU |
| Sign around zero | tare on the scale, lift the cup, read the negative | Felicita's and WeighMaster's signs differ between apps |

## Ranked

Weighed in order: what the console must grow, how the protocol is known and
how many agree, rate, staying awake, price and availability in Denmark, and
the licence of the references.

| | Scale | Do | Why, and what holds it back |
|---|---|---|---|
| 1 | **Half Decent Scale V1.1** | Buy one; fix the Decent row's gaps | The row exists, so the purchase tests real code. Maker documents and open firmware; 10 a second at 0.1 g; awake while connected or on USB. No shop in Denmark or the EU found |
| 2 | **Felicita Parallel** (or Arc) | Add the row, with a test from the sample packet; buy one if the Half Decent costs too much to land | No write, five apps agree, MIT references, a pour-over scale in stock at 1,049 DKK. Rate and sleep unknown |
| 3 | **Bookoo Themis Mini / Ultra** | Add the row; the keep-alive later, for all-day use | Maker-published, MIT, battery in every packet; but sleeps within 30 min without a keep-alive, and isn't sold in Denmark |
| 4 | **DiFluid Microbalance Ti** | Add the row after link change 2, with a test from the maker's 76.0 g example | Maker-published, MIT, its own service UUID; one write; ~5 a second, unverified |
| 5 | **Eureka Precisa BT** | After identity by name | Cheapest at about €90, no write; GPL references only, everything else unknown |
| 6 | **Varia AKU Mini** | After identity by name and reconnect on silence; let December's firmware settle | 0.01 g, 1,389 DKK; silent subscriptions, a protocol that may change |
| 7 | **Acaia Pearl / Pearl S** | Once the links can write a short script at connect, repeat a write, and raise the MTU; one row per layout | The most owned, with MIT references; but ~5 a second, a heartbeat, split frames |
| 8 | **Hiroia Jimmy** | A trivial row, if one turns up second-hand | Stays on by default; discontinued |
| 9 | **Timemore Dot / Basic 3** | Wait | 299 DKK, but the start, the poll and the checksum are disputed |
| | Bluetooth weight scale row | Remove, or replace with name rows | Misreads both coffee scales on those UUIDs |
| | Umbra, Tally, Nano, Pour X, Ikape | Skip | No protocol; the Umbra also sleeps while connected |

## Licences

This repository has no licence file. The only C++ scale code found,
Decenza's, is GPL-3.0, as are Beanconqueror, de1app and decaid, so don't
copy from them. MIT references cover the top candidates: Bookoo's and
DiFluid's own documents, AcaiaArduinoBLE (Acaia, Felicita, Bookoo),
pyfelicita and aioacaia. Byte layouts are facts, so rows written from
this page are fine.

## Sources

- Decent Scale API: <https://decentespresso.com/decentscale_api>
- Half Decent Scale, programmer's guide:
  <https://decentespresso.com/docs/programmers_guide_to_the_half_decent_scale>;
  firmware: <https://github.com/decentespresso/openscale>
- Bookoo's protocols: <https://github.com/BooKooCode/OpenSource>
- DiFluid's protocol:
  <https://github.com/DiFluid/difluid-sdk-demo/tree/master/docs>
- Beanconqueror's scale code (GPL-3.0):
  <https://github.com/graphefruit/Beanconqueror/tree/master/src/classes/devices>;
  compatible devices:
  <https://beanconqueror.gitbook.io/beanconqueror/devices/compatible-devices>
- de1app (GPL-3.0): <https://github.com/decentespresso/de1app>
  (`de1plus/bluetooth.tcl`)
- Decenza (GPL-3.0, C++): <https://github.com/Kulitorum/Decenza>
  (`src/ble/scales/`)
- decaid: <https://github.com/decentespresso/decaid>
  (`lib/src/models/device/impl/`)
- aioacaia (MIT): <https://github.com/zweckj/aioacaia>; Home Assistant's
  Acaia integration: <https://www.home-assistant.io/integrations/acaia>
- AcaiaArduinoBLE (MIT): <https://github.com/tatemazer/AcaiaArduinoBLE>
- pyacaia: <https://github.com/lucapinello/pyacaia>
- pyfelicita (MIT): <https://github.com/kevinstampe/pyfelicita>
- `pybookoo` (MIT): <https://pypi.org/project/pybookoo/>
- `pydecentscale`: <https://pypi.python.org/project/pydecentscale/>
- `almost-decent-scale` (ESP32, speaks the Decent protocol):
  <https://github.com/tadelv/almost-decent-scale>
- WeighMyBru: <https://github.com/031devstudios/weighmybru2>
- coffee-scale-app: <https://github.com/beeb/coffee-scale-app>
- Timemore-Scale-BLE: <https://github.com/Chameleon0ff/Timemore-Scale-BLE>
- Acaia Umbra: <https://acaia.co/products/umbra>
- Prices: Cremashop.dk (Felicita, Varia, Acaia Lunar, Timemore),
  eu.acaia.co, shop.eureka.co.it
