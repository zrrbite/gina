#!/usr/bin/env python3
"""Checks the board three ways: KiCad's electrical check, KiCad's board check
(which also compares the board with the circuit), and every pin against a list
typed by hand, not taken from the drawing.

    python3 check.py

A clean result means the drawing is what was intended. It doesn't mean the
scale works."""

import json, os, shutil, subprocess, sys, tempfile
import xml.etree.ElementTree as ET

HERE = os.path.dirname(os.path.abspath(__file__))
SCH = os.path.join(HERE, "solder-board.kicad_sch")
PCB = os.path.join(HERE, "solder-board.kicad_pcb")
MAC = "/Applications/KiCad/KiCad.app/Contents/"
CLI = shutil.which("kicad-cli") or MAC + "MacOS/kicad-cli"

# Pin number to line. None: must not be connected.
WANT = {
    # XIAO nRF52840: Seeed's own board file, v1.3. Pins 1-7 run down from the
    # USB end on D0's side, 14-8 on the other. 15 is the BAT+ pad underneath.
    "U1": {1: "CELL_TEMP", 2: "BUTTON", 3: "ANALOG_OFF", 4: "D3", 5: "SDA", 6: "SCL", 7: "D6",
           8: "ADC_SPEED", 9: "ADC_SCLK", 10: "ADC_DATA", 11: "ADC_PDWN", 12: "3V3", 13: "GND", 14: None,
           15: "VBAT"},
    # CJMCU-1232: the names printed on its back, in the seller's photos, seen
    # from the chip side. 1-9: 3.3V GND TEMP A0 CLKIN AINN1 AINP1 AINN2 AINP2.
    # 18-10: +5V GND REFP SCLK DOUT PDWN SPEED GAIN1 GAIN0.
    "U2": {1: "3V3A", 2: "GND", 3: "GND", 4: "GND", 5: "GND", 6: "IN-", 7: "IN+", 8: "GND", 9: "GND",
           18: "3V3A", 17: "GND", 16: "EXC+", 15: "ADC_SCLK", 14: "ADC_DATA", 13: "ADC_PDWN",
           12: "ADC_SPEED", 11: "3V3A", 10: "3V3A"},
    # DMG2301L, SOT-23: gate, source, drain. Q1's body diode points from 3V3A
    # to 3V3, so off is off. Q2's drain faces the battery: its body diode
    # starts it, and a battery the wrong way round is blocked.
    "Q1": {1: "GATE", 2: "3V3", 3: "3V3A"},
    "Q2": {1: "GND", 2: "VBAT", 3: "BAT_F"},
    "F1": {1: "BAT_IN", 2: "BAT_F"},
    "J2": {1: "BAT_IN", 2: "GND"},
    "J3": {1: "EXC+", 2: "CELL+", 3: "CELL-", 4: "EXC-", 5: "GND"},
    "J4": {1: "CELL_TEMP", 2: "GND"},
    "J5": {1: "3V3", 2: "GND", 3: "SCL", 4: "SDA", 5: "D3", 6: "D6"},
    "SW1": {1: "BUTTON", 2: "GND"},
    "JP1": {1: "3V3", 2: "3V3A"},
    "R1": {1: "3V3A", 2: "EXC+"}, "R2": {1: "EXC-", 2: "GND"},
    "R3": {1: "CELL+", 2: "IN+"}, "R4": {1: "CELL-", 2: "IN-"},
    "R5": {1: "3V3", 2: "GATE"}, "R6": {1: "GATE", 2: "ANALOG_OFF"}, "R7": {1: "3V3A", 2: "CELL_TEMP"},
    "C1": {1: "IN+", 2: "IN-"}, "C2": {1: "IN+", 2: "GND"}, "C3": {1: "IN-", 2: "GND"},
    "C4": {1: "3V3A", 2: "GND"}, "C5": {1: "3V3A", 2: "GND"}, "C6": {1: "3V3A", 2: "GND"},
    "C7": {1: "CELL_TEMP", 2: "GND"}, "C8": {1: "3V3", 2: "GATE"}, "C9": {1: "3V3", 2: "GND"},
}


def run(kind, *args):
    env = dict(os.environ)
    if os.path.isdir(MAC):  # so the check works before KiCad was ever opened
        config = tempfile.mkdtemp()
        os.makedirs(config + "/10.0")
        for t in ("sym-lib-table", "fp-lib-table"):
            shutil.copy(MAC + "SharedSupport/template/" + t, config + "/10.0/")
        env.update(KICAD_CONFIG_HOME=config, KICAD10_SYMBOL_DIR=MAC + "SharedSupport/symbols",
                   KICAD10_FOOTPRINT_DIR=MAC + "SharedSupport/footprints")
    subprocess.run([CLI, kind, *args, SCH if kind == "sch" else PCB], check=True, env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def main():
    out, bad = tempfile.mkdtemp(), 0
    run("sch", "erc", "--severity-all", "--format", "json", "-o", out + "/erc.json")
    for sheet in json.load(open(out + "/erc.json"))["sheets"]:
        for v in sheet["violations"]:
            print(f"KiCad {v['severity']}: {v['description']}: " + "; ".join(i["description"] for i in v["items"]))
            bad += v["severity"] == "error"
    run("pcb", "drc", "--severity-all", "--schematic-parity", "--format", "json", "-o", out + "/drc.json")
    board = json.load(open(out + "/drc.json"))
    for v in board["violations"] + board["unconnected_items"] + board["schematic_parity"]:
        print(f"Board {v['severity']}: {v['description']}: " + "; ".join(i["description"] for i in v["items"]))
        bad += v["severity"] == "error"
    run("sch", "export", "netlist", "--format", "kicadxml", "-o", out + "/net.xml")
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
    print(f"{pins} pins compared, {bad} problems")
    return bool(bad)


if __name__ == "__main__":
    sys.exit(main())
