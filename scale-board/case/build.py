#!/usr/bin/env python3
"""Checks the 3D model, then makes the files to print and cut, and the pictures.

Needs OpenSCAD and KiCad. Run: python3 build.py
"""
import pathlib
import re
import subprocess
import sys

HERE = pathlib.Path(__file__).parent
OUT = HERE / "out"
KICAD = "/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli"
OUT.mkdir(exist_ok=True)


def scad(part, out, *extra):
    cmd = ["nice", "-n", "15", "openscad", "--backend", "manifold", "-D", f'part="{part}"',
           "-D", f'board_stl="{OUT / "board.stl"}"', "-o", str(OUT / out), *extra, str(HERE / "case.scad")]
    return subprocess.run(cmd, capture_output=True, text=True)


def main():
    subprocess.run([sys.executable, str(HERE / "layout.py")], check=True)
    subprocess.run([KICAD, "pcb", "export", "stl", "--force", "--subst-models", "--user-origin", "100x80mm",
                    "-o", str(OUT / "board.stl"), str(HERE.parent / "kicad" / "scale.kicad_pcb")],
                   capture_output=True, check=True)
    bad = 0
    for part, what in (("clash", "moving parts, pushed down and sideways"), ("fit", "things in the base"), ("cell", "load cell")):
        (OUT / "x.stl").unlink(missing_ok=True)
        r = scad(part, "x.stl")
        empty = "top level object is empty" in r.stderr
        if not empty:
            bad += 1
            pts = [tuple(map(float, m)) for m in re.findall(r"vertex (\S+) (\S+) (\S+)", (OUT / "x.stl").read_text())] if (OUT / "x.stl").exists() else []
            where = [f"{min(p[i] for p in pts):.1f}..{max(p[i] for p in pts):.1f}" for i in range(3)] if pts else r.stderr[-600:]
            print(f"COLLISION in {what}: x, y, z = {where}")
        else:
            print(f"no collision: {what}")
    (OUT / "x.stl").unlink(missing_ok=True)
    for part, out in (("base", "base.stl"), ("platform", "platform.stl"), ("upper", "upper-plate.dxf"),
                      ("lower", "lower-plate.dxf"), ("spacer", "spacer.dxf"), ("sheet", "bottom-sheet.dxf")):
        r = scad(part, out)
        print(out, "ok" if r.returncode == 0 and "WARNING" not in r.stderr else r.stderr[-600:])
    for part, cam in (("assembly", "0,0,0,65,0,208,0"), ("open", "0,0,0,48,0,28,0"), ("exploded", "0,0,0,68,0,28,0")):
        r = scad(part, f"{part}.png", "--render", "--camera", cam, "--autocenter", "--viewall", "--imgsize", "1600,1200", "--colorscheme", "Tomorrow")
        print(part, "ok" if r.returncode == 0 else r.stderr[-600:])
    return bad


if __name__ == "__main__":
    sys.exit(bool(main()))
