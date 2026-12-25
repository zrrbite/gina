# Options and sources

## Amplifier

| | ADS1232 | NAU7802 | HX711 |
|---|---|---|---|
| Noise, gain 128, 10 a second | 18 nV | 50 nV | 50 nV |
| Noise, gain 128, 80 a second | **48 nV** | 150 nV | 90 nV |
| Current | 1.4 mA | 2.1 mA | 1.5 mA |
| Connection | 2 wires, SPI-like, plus control pins | I2C | 2 wires, its own |
| Package | TSSOP-24 | SOP-16 | SOP-16 |
| Driver in Zephyr | none | none | yes (`hx711_spi`) |

All from the datasheets; the ADS1232's at 3 V. The other two datasheets don't
give the noise at 3.3 V.

**ADS1232.** The quietest by far, and noise decides whether 0.1 g holds still.
Its cost is a driver of our own, but the NAU7802 needs one too.

**Pick the NAU7802 instead** if the driver exercise planned for the
hand-wired scale matters more than the last 0.1 g. Use a 2 mV/V cell and a
3.3 V analog supply. **Breakouts often run it at 3.0 V:** its datasheet
leaves no input range there at gain 128, so check that on the hand-wired
version too.

## Radio

| | nRF52840 module | nRF54L15 module | ESP32-C3 |
|---|---|---|---|
| Receive / send at 0 dBm | 6.4 / 6.4 mA | 3.4 / 4.8 mA | several times more |
| USB | yes | none found in the sources read | serial and debug only |
| Same chip as the hand-wired scale | yes | no | no |
| Example | Raytac MDBT50Q-1MV2; nRF52833: MDBT50Q-512K | Ezurio BL54L15, Raytac AN54LQ-15 | |

**nRF52840, in its smaller version, the nRF52833** (2026-12-25): half the memory,
the same pads on Raytac's module, about €2 less. The radio is on only a few
percent of the time, so halving its current saves far less than the 3.3 mA the load cell takes. USB makes flashing
and logging easy. **The nRF54L15** is the one to choose for a design that must
last many years; its modules are small, with pads underneath, so have them
assembled.

**A bare chip** in place of a module means tuning an antenna and paying for
radio tests. Not worth it for a handful.

## Power chip

**nPM1300:** charger, 3.3 V supply, battery gauge and storage mode in one, with
Zephyr drivers. **The simpler way** is a small charger chip and one regulator:
cheaper and easier to solder, but with a rough battery level and no storage
mode. **USB only** needs neither.

## Pairing

| Way | Verdict |
|---|---|
| **Window on plugging in USB** | chosen: no button, needs someone at the scale |
| Fixed code on a label | unsafe: the code leaks, attempt by attempt |
| A pattern of knocks | fun, but unreliable, and cooking knocks too |
| Hidden button | works; kept inside for forgetting devices |
| NFC tap | the nRF52840 can do it, but I haven't confirmed iPhones can pair this way |

## Not checked

- Prices, and whether parts are in stock.
- Raytac's design guide: the antenna's keep-out area.
- The AO3401A's datasheet itself; search results confirm its pins (1 gate,
  2 source, 3 drain).
- Apple's Accessory Design Guidelines (connection timing, advertising).
- The Bluetooth specification's own wording on reusing a code; the claim rests
  on the sources below.

## Sources

Read 2026-12-24.

- ADS1232: [noise](https://www.ti.com/document-viewer/ADS1232/datasheet/GUID-102F0B36-49AF-46C4-B556-E5E408FE4414),
  [operating limits](https://www.ti.com/document-viewer/ADS1232/datasheet/GUID-4CE23BD2-235D-4E90-83EC-6C1FEE4C502B),
  [pins](https://www.ti.com/document-viewer/ADS1232/datasheet/GUID-E2A93D18-DFA3-47F7-84F2-5C38559183BE)
- [NAU7802 datasheet](https://cdn.sparkfun.com/assets/e/c/8/7/6/NAU7802_Data_Sheet_V1.7.pdf):
  noise, input range (7.2), application circuit (9.4)
- [HX711 datasheet](https://cdn.sparkfun.com/datasheets/Sensors/ForceFlex/hx711_english.pdf)
- [TPS7A20](https://www.ti.com/product/TPS7A20)
- [LIS2DW12 application note AN5038](https://www.st.com/resource/en/application_note/an5038-lis2dw12-alwayson-3d-accelerometer-stmicroelectronics.pdf):
  table 7, sections 5.4 and 5.6
- [nPM1300](https://www.nordicsemi.com/Products/nPM1300) and
  [its ship mode](https://docs.nordicsemi.com/r/bundle/ps_npm1300/page/chapters/core_components/ship/doc/ship-mode.html)
- [Raytac MDBT50Q-1MV2](https://www.raytac.com/product/ins.php?index_id=24),
  [MDBT50Q-512K specification, version A](https://pdf.direnc.net/upload/mdbt50q-512k-dusuk-enerji-bluetoth-modul-datasheet.pdf) (a copy at a shop)
- Read for the circuit, 2026-12-25:
  [ADS1232, revision H](https://www.ti.com/lit/ds/symlink/ads1232.pdf),
  [nPM1300 specification v1.1](https://download.mikroe.com/documents/datasheets/nPM1300_datasheet.pdf) (a copy at Mikroe),
  [MDBT50Q specification, version L](https://www.raytac.com/download/index.php?index_id=43),
  [TPS7A20](https://www.ti.com/lit/ds/symlink/tps7a20.pdf),
  [LIS2DW12](https://www.st.com/resource/en/datasheet/lis2dw12.pdf),
  [USBLC6-2](https://www.st.com/resource/en/datasheet/usblc6-2.pdf),
  [USB4105](https://gct.co/files/drawings/usb4105.pdf),
  [TPD2E2U06](https://ti.com/lit/gpn/TPD2E2U06) (its pin table, seen in search results only)
- [Ezurio BL54L15 datasheet](https://www.ezurio.com/documentation/datasheet-bl54l10-and-bl54l15-series)
- [nRF54L current figures](https://devzone.nordicsemi.com/nordic/nordic-blog/b/blog/posts/next-level-nrf54l-series-cutting-power-consumption-even-further)
- Load cell: [TAL220 datasheet](https://proto-pic.co.uk/wp-content/uploads/2016/05/TAL220_Datasheet.pdf)
  (1 mV/V, 1 kΩ)
- Fixed codes: [Linux kernel list, 2019](https://lkml.indiana.edu/1902.1/08075.html),
  [arXiv 1908.10497](https://arxiv.org/pdf/1908.10497)
- iPhone pairing: answers on Apple's developer forum, seen only as search
  excerpts; the threads wouldn't load
- Zephyr: the options named in [access.md](access.md), in nRF Connect SDK 3.4.3
