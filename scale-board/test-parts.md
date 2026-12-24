# Parts for the first test

One load cell, one amplifier, one radio board, powered over USB. It answers one
question: does a 5 kg cell hold still enough for a pour?

Prices were seen in search results on 2026-12-24; check them, and delivery,
before ordering.

| Part | Where | Price seen |
|---|---|---|
| **Load cell:** Sauter CP 5-3P1, 5 kg | [Balance Express](https://balance-express.com/en/measuring-cells/4050-singlepoint-load-cell-cp-p1.html), France. 20 in stock, no shipping 25 December to 3 January | €60 before VAT, about €75 with Danish VAT |
| **Amplifier:** CJMCU-1232 board (ADS1232) | [AliExpress](https://www.aliexpress.us/item/3256809095228521.html) or [Banggood](https://usa.banggood.com/CJMCU-1232-ADS1232-24bit-Analog-to-Digital-Converter-Board-ADS1232IPWR-Ultra-Low-Noise-p-1103109.html) | about $1 to $14 before shipping |
| **Radio board:** Seeed XIAO nRF52840 | [TME](https://www.tme.eu/dk/en/details/seeed-102010448/development-kits-for-data-transmission/seeed-studio/xiao-nrf52840/), 172 in stock | 89 DKK with VAT |
| **Optional:** 500 g weight, class M1 | [Kalist](https://www.kalist.eu/m1-weights) | €36 with VAT |

Also: two stiff plates of about 18 × 18 cm, screws and spacers for the cell, a
USB-C data cable, some wire.

## The load cell

From [Kern & Sohn's datasheet](https://docs.kern-sohn.de/marketing-data/17_Technical_Datasheet/TD_CP-5-3P1_de.pdf):
2 mV/V, class C3, creep at most **0.0167 % of full scale in 30 minutes**, or
0.8 g. The common hobby cell allows 2.5 g in 3 minutes. It measures 130 × 30 ×
22 mm (the shop's figures).

Two things to know:

- **It is a 409 Ω cell,** not the 1 kΩ this design assumed, so it draws 8 mA at
  3.3 V, not 3.3. That doesn't matter for a test on USB. On a battery it cuts
  1000 mAh from about 6 days connected to about 4.
- **Its recommended supply starts at 5 V.** At 3.3 V it still works in
  principle, with less signal, which the noise figures already count. The test
  shows whether the accuracy holds.

## The amplifier board

No shop's page says how the board is wired. Before connecting it, check with a
meter:

- which pins carry REFP and REFN, and that they aren't tied to 5 V;
- whether GAIN0, GAIN1, SPEED and PDWN are on pins or fixed. We need gain 128
  and 80 a second.

**If the wait or the doubt is too much:** the bare chip (Mouser, €7.55) on a
[TSSOP-24 adapter](https://www.digikey.nl/en/products/detail/artekit-labs/DA-TSSOP24-P65/20485412)
(DigiKey, €2.96 before VAT). It means soldering legs 0.65 mm apart.
