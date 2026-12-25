#!/usr/bin/env python3
"""The case, as numbers: checks that nothing collides, draws case.svg, and
writes sizes.scad for the 3D model (case.scad).

Millimetres. x from the left, y from the back, z up from the underside of the
base (the metal sheet and the feet are below that). Run: python3 layout.py
"""
import itertools
import math
import pathlib
import sys

W = 180                         # the space inside; the platform is OVER wider all round
OVER = 2
FEET, SHEET, FLOOR, LOWER, CELL, SPACER, UPPER, TOP, MAT, GLASS = 3.8, 4, 3, 4, 22, 3, 4, 6, 1, 4
z_cell = FLOOR + LOWER
z_spacer = z_cell + CELL
z_upper = z_spacer + SPACER
z_top = z_upper + UPPER
HEIGHT = FEET + SHEET + z_top + TOP + MAT + GLASS

# name: (x, y, z, width, depth, height, group). "still" is fixed to the base,
# "moves" hangs on the free end of the cell. The cell itself is both.
BOX = {
    "lower plate":      (69, 18, FLOOR, 42, 50, LOWER, "still"),
    "load cell":        (75, 25, z_cell, 30, 130, CELL, "cell"),
    "spacer":           (75, 131, z_spacer, 30, 24, SPACER, "moves"),
    "upper plate":      (25, 46, z_upper, 130, 114, UPPER, "moves"),
    "upper plate, tab": (25, 20, z_upper, 85, 26, UPPER, "moves"),
    "platform":         (-OVER, -OVER, z_top, W + 2 * OVER, W + 2 * OVER, TOP, "moves"),
    "mat and glass":    (-OVER, -OVER, z_top + TOP, W + 2 * OVER, W + 2 * OVER, MAT + GLASS, "moves"),
    "board":            (114, 5, 7.5, 60, 40, 1.6, "still"),
    "parts on board":   (114, 5, 9.1, 60, 40, 3.5, "still"),
    "battery":          (120, 66, FLOOR, 36, 54, 9, "still"),
    "spare cable":      (12, 60, FLOOR, 48, 60, 12, "still"),
}
MAGNETS = [(33, 28), (147, 54), (33, 152), (147, 152)]
STOPS = [(48, 28), (132, 55), (48, 152), (132, 152)]
POST_TOP = 24
STOP_GAP = [1.4, 1.2, 1.2, 1.2]   # above each post, in the order of STOPS; assumes the cell bends 0.5 mm at 5 kg
for i, (x, y) in enumerate(STOPS):
    BOX[f"post {i + 1}"] = (x - 5, y - 5, FLOOR, 10, 10, POST_TOP - FLOOR, "still")
SKIRT_BOTTOM, WALL_TOP = 20, 24    # platform's edge, and the base's wall inside it
MOVE = 2.0                         # room anything that moves must have
TOUCH = {("lower plate", "load cell"), ("board", "parts on board"), ("spacer", "load cell"),
         ("load cell", "spacer"), ("spacer", "upper plate")}


def gap(a, b):
    """Shortest distance between two boxes; 0 when they touch or overlap."""
    return math.sqrt(sum(max(b[i] - (a[i] + a[i + 3]), a[i] - (b[i] + b[i + 3]), 0) ** 2 for i in range(3)))


def check():
    bad = []
    tight = (99, "")
    for (n, a), (m, b) in itertools.combinations(BOX.items(), 2):
        if (n, m) in TOUCH or (a[6] == b[6] == "moves"):
            continue
        need = MOVE if "moves" in (a[6], b[6]) else 1.0
        g = gap(a, b)
        if "moves" in (a[6], b[6]):
            tight = min(tight, (g, f"{n} / {m}"))
        if g < need:
            bad.append(f"{n} and {m}: {g:.1f} mm apart, need {need}")
    for n, b in BOX.items():
        if b[6] == "still" and (min(b[0], b[1]) < 4.5 or max(b[0] + b[3], b[1] + b[4]) > W - 4.5):
            bad.append(f"{n} sticks into the base's wall")
    print(f"{len(BOX)} parts, height {HEIGHT:.1f} mm with feet, tightest moving gap {tight[0]:.1f} mm ({tight[1]})")

    # Tipping: 5 kg on the very corner, about each edge of the magnets' outline.
    def lift(points, corner):
        worst = 0
        c = [sum(p[i] for p in points) / len(points) for i in (0, 1)]
        for a, b in zip(points, points[1:] + points[:1]):
            n = (b[1] - a[1], a[0] - b[0])
            l = math.hypot(*n)
            side = lambda q: ((q[0] - a[0]) * n[0] + (q[1] - a[1]) * n[1]) / l
            s = -1 if side(c) > 0 else 1
            out = side(corner) * s
            if out > 0:
                worst = max(worst, 5 * 9.81 * out / max(abs(side(p)) for p in points))
        return worst
    ring = [MAGNETS[0], MAGNETS[1], MAGNETS[3], MAGNETS[2]]
    small = [(71, 120), (109, 120), (109, 158), (71, 158)]
    corners = [(x, y) for x in (-OVER, W + OVER) for y in (-OVER, W + OVER)]
    print("pull needed to hold the platform with 5 kg on its worst corner: "
          f"{max(lift(ring, c) for c in corners):.0f} N; "
          f"with the first idea's small plate {max(lift(small, c) for c in corners):.0f} N")
    return bad


def draw():
    o = []
    sand, dark, al, al2, ink = "#ead9b5", "#d9c08a", "#aeb6bd", "#cdd4da", "#222"

    def text(t, x, y, s=20, c=ink, a="start", w="normal"):
        o.append(f'<text x="{x:.0f}" y="{y:.0f}" font-size="{s}" fill="{c}" text-anchor="{a}" font-weight="{w}">{t}</text>')

    def rect(x, y, w, h, f, r=0, e=""):
        o.append(f'<rect x="{x:.1f}" y="{y:.1f}" width="{w:.1f}" height="{h:.1f}" rx="{r}" fill="{f}" stroke="{ink}" stroke-width="1.5" {e}/>')

    k, ox, oz = 6, 330, 425
    P = lambda y, z: (ox + y * k, oz - z * k)

    def side(y, z, w, h, f, r=0):
        rect(*P(y, z + h), w * k, h * k, f, r)

    def label(t, y, z, tx, tz, a="start"):
        (x1, y1), (x2, y2) = P(y, z), P(tx, tz)
        o.append(f'<path d="M{x1} {y1} L{x2} {y2}" stroke="#555" stroke-width="1.5"/><circle cx="{x1}" cy="{y1}" r="3.5" fill="#555"/>')
        text(t, x2 + (6 if a == "start" else -6), y2 + 6, 19, ink, a)

    text("From the side", 40, 45, 28, w="bold")
    text("Grey is aluminium, sand is printed plastic, orange can be adjusted. The walls are cut open.", 40, 76, 19, "#666")
    for y in (8, W - 20):
        side(y, -SHEET - FEET, 12, FEET, "#444")
    side(2, -SHEET, W - 4, SHEET, al)
    side(2, 0, W - 4, FLOOR, dark)
    for y in (2, W - 4.5):
        side(y, FLOOR, 2.5, WALL_TOP - FLOOR, dark)
    b = BOX["board"]
    side(b[1], b[2], b[4], b[5], "#24432f")
    side(b[1], 9.1, 9, 3.2, "#ddd")
    for y in (8, 41):
        side(y - 3.25, FLOOR, 6.5, 4.5, dark)
    for n, f in (("lower plate", al), ("load cell", al2), ("spacer", al)):
        b = BOX[n]
        side(b[1], b[2], b[4], b[5], f)
    side(20, z_upper, 140, UPPER, al)
    side(65, 16, 50, 4, "#fff")
    for y in (65, 115):
        cx, cy = P(y, 18)
        o.append(f'<circle cx="{cx}" cy="{cy}" r="27" fill="#fff" stroke="{ink}" stroke-width="1.5"/>')
    x, y = P(65, 19.7)
    o.append(f'<rect x="{x}" y="{y}" width="{50 * k}" height="{3.4 * k}" fill="#fff"/>')
    side(34, FLOOR + 0.3, 6, 13, "#6f7a84")
    side(140, z_upper - 13, 6, 13 + UPPER - 0.3, "#6f7a84")
    side(-OVER, z_top, W + 2 * OVER, TOP, sand)
    side(-OVER, z_top + TOP, W + 2 * OVER, MAT, "#8b979d")
    side(-OVER, z_top + TOP + MAT, W + 2 * OVER, GLASS, "#bfe3e0")
    for y in (-OVER, W + OVER - 1.6):
        side(y, SKIRT_BOTTOM, 1.6, z_top - SKIRT_BOTTOM, sand)
    side(147, FLOOR, 10, POST_TOP - FLOOR, dark)
    side(150, POST_TOP + STOP_GAP[2], 4, 10, "#e08a2e")
    text("load cell", *P(90, 23.6), 20, a="middle", w="bold")
    label("platform, held by magnets", 60, z_top + 3, 50, 51.5)
    label("upper plate", 120, z_upper + 2, 112, 51.5)
    label("glass on a silicone mat", 150, z_top + TOP + MAT + 2, 156, 51.5)
    label("metal sheet", 70, -2, 76, -12)
    label("USB-C", 5, 10.7, -8, 13, "end")
    label("fixed end", 37, 5, 30, -12)
    label("free end, carries the platform", 143, 24, 118, -12)
    label("stop screw", 152, 26, 187, 20)
    label("edge covers the gap, so drips stay out", W + 1, 30, 187, 31)
    (x, y), (_, y2) = P(0, -SHEET - FEET), P(0, z_top + TOP + MAT + GLASS)
    x -= 150
    o.append(f'<path d="M{x} {y} V{y2} M{x - 8} {y} h16 M{x - 8} {y2} h16" stroke="{ink}" stroke-width="2"/>')
    text(f"{HEIGHT:.0f} mm", x - 14, (y + y2) / 2 + 7, 22, a="end", w="bold")
    text("BACK", P(-4, 0)[0], oz + 40, 18, "#666", "end")
    text("FRONT", P(W + 4, 0)[0], oz + 40, 18, "#666")

    k2, tx, ty = 3.3, 60, 600

    def Q(x, y):
        return tx + x * k2, ty + y * k2

    def top(n, f, r=4, e=""):
        b = BOX[n]
        rect(*Q(b[0], b[1]), b[3] * k2, b[4] * k2, f, r, e)
    text("From above, platform lifted off", 40, 545, 28, w="bold")
    rect(*Q(2, 2), (W - 4) * k2, (W - 4) * k2, dark, 24)
    rect(*Q(4.5, 4.5), (W - 9) * k2, (W - 9) * k2, "#f8f3e6", 18)
    top("lower plate", al)
    top("load cell", al2, 0)
    top("board", "#24432f")
    rect(*Q(131.3, 2), 9 * k2, 10 * k2, "#ddd")
    top("battery", "#3f7fc4")
    top("spare cable", "#eee", 40, 'stroke-dasharray="4 5"')
    pts = " ".join("%.1f,%.1f" % Q(*p) for p in [(25, 20), (110, 20), (110, 46), (155, 46), (155, 160), (25, 160)])
    o.append(f'<polygon points="{pts}" fill="{al}" fill-opacity="0.35" stroke="#59636c" stroke-width="2.5" stroke-dasharray="10 6"/>')
    for x, y in MAGNETS:
        cx, cy = Q(x, y)
        o.append(f'<circle cx="{cx}" cy="{cy}" r="17" fill="#8c5fa8" stroke="{ink}" stroke-width="1.5"/>')
    for x, y in STOPS:
        cx, cy = Q(x, y)
        o.append(f'<circle cx="{cx}" cy="{cy}" r="8" fill="#e08a2e" stroke="{ink}" stroke-width="1.5"/>')
    for x, y in ((82.5, 37), (97.5, 37), (82.5, 143), (97.5, 143)):
        cx, cy = Q(x, y)
        o.append(f'<circle cx="{cx}" cy="{cy}" r="9.5" fill="#6f7a84" stroke="{ink}"/>')
    text("load cell", *Q(90, 92), 20, a="middle", w="bold")
    text("board", *Q(146, 28), 20, "#fff", "middle", "bold")
    text("battery", *Q(138, 94), 20, "#fff", "middle", "bold")
    text("spare cable", *Q(36, 92), 17, "#555", "middle")
    text("upper plate", *Q(29, 140), 17, "#444")
    text("USB-C", *Q(135.8, -3), 18, a="middle", w="bold")
    text("BACK", *Q(4, -3), 16, "#666")
    text("18.4 cm with the platform on", *Q(90, 189), 20, a="middle", w="bold")

    x0 = 770
    text("How it works", x0, 545, 28, w="bold")
    for i, (h, t) in enumerate([
        ("Only the load cell holds the platform.", "Nothing else may touch it, or the weight is wrong."),
        ("A wide metal plate under the platform.", "So it stays put when you put something near the edge."),
        ("Four stop screws, in orange.", "They catch a hard push before the load cell bends too far."),
        ("Four magnets, in purple, hold the platform.", "The glass and the mat on top lift off for washing."),
        ("A metal sheet under the base.", "Without it the floor twists, and the stop screws touch too early."),
        ("Metal wherever the load cell is bolted.", "Plastic slowly gives under a screw, and the scale would drift."),
        ("A corner is cut out of the plate.", "Metal above the board would weaken Bluetooth."),
        ("USB-C goes into the base, at the back.", "So the cable can stay in while you weigh."),
    ]):
        text(h, x0, 590 + i * 72, 22, w="bold")
        text(t, x0, 616 + i * 72, 19, "#444")
    text("Load cell and board are to size. The battery is a typical one.", x0, 1160, 18, "#666")
    body = "\n".join(s for s in o if s)
    return ('<svg xmlns="http://www.w3.org/2000/svg" width="1800" height="1250" font-family="Helvetica">\n'
            f'<rect width="1800" height="1250" fill="#fff"/>\n{body}\n</svg>\n')


if __name__ == "__main__":
    problems = check()
    here = pathlib.Path(__file__).parent
    (here / "case.svg").write_text(draw())
    names = "W OVER FEET SHEET FLOOR LOWER CELL SPACER UPPER TOP MAT GLASS z_cell z_spacer z_upper z_top POST_TOP SKIRT_BOTTOM WALL_TOP"
    lines = [f"{n} = {globals()[n]};" for n in names.split()]
    lines += [f"{n} = {[list(p) for p in globals()[n]]};" for n in ("STOPS", "MAGNETS")] + [f"STOP_GAP = {STOP_GAP};"]
    lines += [f"{n.replace(' ', '_')}_box = {list(BOX[n][:6])};" for n in ("lower plate", "load cell", "spacer", "battery", "board")]
    (here / "sizes.scad").write_text("// Written by layout.py; change it there.\n" + "\n".join(lines) + "\n")
    print("\n".join(problems) or "nothing collides")
    sys.exit(bool(problems))
