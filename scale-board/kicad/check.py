#!/usr/bin/env python3
"""Checks the circuit two ways: KiCad's own electrical check, and every chip pin
against a list typed from the makers' pin tables, not from the drawing.

    python3 check.py

A clean result means the drawing is what was intended. It doesn't mean the
scale works."""

import json, os, shutil, subprocess, sys, tempfile
import xml.etree.ElementTree as ET

HERE = os.path.dirname(os.path.abspath(__file__))
SCH = os.path.join(HERE, "scale.kicad_sch")
MAC = "/Applications/KiCad/KiCad.app/Contents/"
CLI = shutil.which("kicad-cli") or MAC + "MacOS/kicad-cli"

# Pin number to line. None: must not be connected.
WANT = {
    # Nordic nPM1300 product specification v1.1: table 35, figure 56, 6.3.1-2
    "U2": {1: "VSYS", 2: "GND", 3: None, 4: "VSYS", 5: "SW2", 6: "GND", 7: "PMIC_INT", 8: None, 9: None,
           10: None, 11: None, 12: "3V3", 13: "SDA", 14: "SCL", 15: "BUTTON", 16: "VSET2", 17: "GND",
           18: "BAT_NTC", 19: "VBAT", 20: "VSYS", 21: "VBUS", 22: "VBUS_MCU", 23: "CC1", 24: "CC2",
           25: None, 26: None, 27: None, 28: "GND", 29: "GND", 30: "GND", 31: "GND", 32: "3V3", 33: "GND"},
    # TI ADS1232, SBAS350H: table 4-1, figure 8-1
    "U3": {1: "3V3A", 2: "GND", 3: "GND", 4: None, 5: "GND", 6: "GND", 7: "GND", 8: "GND", 9: "CAP_A",
           10: "CAP_B", 11: "IN+", 12: "IN-", 13: "GND", 14: "GND", 15: "EXC-", 16: "EXC+", 17: "GND",
           18: "3V3A", 19: "3V3A", 20: "3V3A", 21: "ADC_SPEED", 22: "U3_PDWN", 23: "U3_SCLK", 24: "U3_DATA"},
    # TI TPS7A20, SOT-23
    "U4": {1: "VSYS", 2: "GND", 3: "ANALOG_EN", 4: None, 5: "3V3A"},
    # ST LIS2DW12, DS11811 rev 9: table 1
    "U5": {1: "SCL", 2: "3V3", 3: "3V3", 4: "SDA", 5: None, 6: "GND", 7: "GND", 8: "GND", 9: "3V3",
           10: "3V3", 11: None, 12: "MOTION_INT"},
    # ST USBLC6-2SC6
    "U6": {1: "USB_D+", 2: "GND", 3: "USB_D-", 4: "USB_D-", 5: "VBUS", 6: "USB_D+"},
    # TI TPD2E2U06, SC-70
    "U7": {1: "CC1", 2: "CC2", 3: "GND"},
    # AO3401A: gate, source, drain. The drain faces the battery, so the body
    # diode starts it and a battery the wrong way round is blocked.
    "Q1": {1: "GND", 2: "VBAT", 3: "BAT_IN"},
    "J2": {1: "BAT_IN", 2: "BAT_NTC", 3: "GND", "MP": "GND"},
    "J3": {1: "EXC+", 2: "CELL+", 3: "CELL-", 4: "EXC-"},
    "J6": {1: "SCL", 2: "VSYS", 3: "SDA", 4: "P0.05", 5: "3V3", 6: "P0.07", 7: "GND", 8: "P1.08", 9: "P0.29",
           10: "P0.12"},
    # USB-C, 16 pins
    "J1": {"A1": "GND", "A12": "GND", "B1": "GND", "B12": "GND", "SH": "GND", "A4": "VBUS", "A9": "VBUS",
           "B4": "VBUS", "B9": "VBUS", "A5": "CC1", "B5": "CC2", "A6": "USB_D+", "B6": "USB_D+",
           "A7": "USB_D-", "B7": "USB_D-", "A8": None, "B8": None},
}
# Raytac MDBT50Q-512K specification, version A: 2.5. The pins used here are the
# same on the MDBT50Q-1MV2 (version L). Every other pin is unused.
WANT["U1"] = {n: None for n in range(1, 62)}
WANT["U1"].update({1: "GND", 2: "GND", 15: "GND", 33: "GND", 55: "GND", 28: "3V3", 30: "3V3", 32: "VBUS_MCU",
                   34: "MCU_D-", 35: "MCU_D+", 51: "SWDIO", 53: "SWCLK", 40: "RESET",  # P0.18
                   37: "ADC_SCLK", 39: "ADC_DATA", 41: "ADC_PDWN", 48: "ADC_SPEED",  # P0.13 .15 .17 .24
                   44: "ANALOG_EN", 11: "CELL_TEMP", 19: "SDA", 16: "SCL",  # P0.20 .02 .26 .27
                   46: "PMIC_INT", 27: "MOTION_INT", 22: "LED",  # P0.22 .11 .06
                   21: "P0.05", 23: "P0.07", 25: "P1.08", 29: "P0.12", 10: "P0.29"})  # to J6


def run(*args):
    env = dict(os.environ)
    if os.path.isdir(MAC):  # so the check works before KiCad was ever opened
        config = tempfile.mkdtemp()
        os.makedirs(config + "/10.0")
        for t in ("sym-lib-table", "fp-lib-table"):
            shutil.copy(MAC + "SharedSupport/template/" + t, config + "/10.0/")
        env.update(KICAD_CONFIG_HOME=config, KICAD10_SYMBOL_DIR=MAC + "SharedSupport/symbols",
                   KICAD10_FOOTPRINT_DIR=MAC + "SharedSupport/footprints")
    subprocess.run([CLI, "sch", *args, SCH], check=True, env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def main():
    out, bad = tempfile.mkdtemp(), 0
    run("erc", "--severity-all", "--format", "json", "-o", out + "/erc.json")
    for sheet in json.load(open(out + "/erc.json"))["sheets"]:
        for v in sheet["violations"]:
            print(f"KiCad {v['severity']}: {v['description']}: " + "; ".join(i["description"] for i in v["items"]))
            bad += v["severity"] == "error"
    run("export", "netlist", "--format", "kicadxml", "-o", out + "/net.xml")
    have = {}
    for net in ET.parse(out + "/net.xml").getroot().iter("net"):
        name = net.get("name").lstrip("/")
        for node in net.iter("node"):
            have[node.get("ref"), node.get("pin")] = None if name.startswith("unconnected-") else name
    pins = 0
    for ref, want in WANT.items():
        extra = {p for r, p in have if r == ref} - {str(p) for p in want}
        if extra:
            print(f"{ref}: pins not on the list: {sorted(extra)}")
            bad += 1
        for pin, line in want.items():
            pins += 1
            if have.get((ref, str(pin)), "missing") != line:
                print(f"{ref} pin {pin}: is {have.get((ref, str(pin)), 'missing')}, should be {line}")
                bad += 1
    print(f"{pins} chip pins compared, {bad} problems")
    return bool(bad)


if __name__ == "__main__":
    sys.exit(main())
