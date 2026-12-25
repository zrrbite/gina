// The scale's case. Sizes come from layout.py, in millimetres.
//   part = "assembly" | "open" | "exploded" | "base" | "platform" | "upper" | "lower" | "spacer" | "sheet" | "clash"
// layout.py counts y from the back towards you; here that is -y.
include <sizes.scad>
part = "assembly";
board_stl = "";          // KiCad's 3D board, given by build.py
$fn = 48;
e = 0.01;

module at(x, y, z = 0) translate([x, -y, z]) children();
module box(b) translate([b[0], -(b[1] + b[4]), b[2]]) cube([b[3], b[4], b[5]]);
module slab(x, y, w, d, z, h, r) translate([0, 0, z]) linear_extrude(h)
    translate([x + r, -(y + d) + r]) offset(r) square([w - 2 * r, d - 2 * r]);

M6 = [[82.5, 37], [97.5, 37], [82.5, 143], [97.5, 143]];
BOARD = [for (x = [3.5, 47], y = [3.5, 36.5]) [board_box[0] + x, board_box[1] + y]];
FIX = [[72, 23], [108, 23], [72, 63], [108, 63]];   // sheet, base and lower plate together, M4 from below
FEET_AT = [[16, 16], [164, 16], [16, 164], [164, 164]];
USB_X = board_box[0] + 22;

// Countersunk hole through h, the wide side up.
module sunk(d, head, h) { translate([0, 0, -1]) cylinder(d = d, h = h + 2);
    translate([0, 0, h - (head - d) / 2]) cylinder(d1 = d, d2 = head + 0.02, h = (head - d) / 2 + e); }

// Rounds the foot of a post of diameter d, so that it doesn't snap off.
module foot(d, r) rotate_extrude() translate([d / 2 - e, 0]) difference() { square(r + e); translate([r + e, r]) circle(r); }

module base() difference() {
    union() {
        difference() {
            slab(2, 2, W - 4, W - 4, 0, WALL_TOP, 5);
            slab(4.5, 4.5, W - 9, W - 9, FLOOR, WALL_TOP, 2.5);
        }
        for (p = STOPS) at(p[0], p[1], FLOOR - e) cylinder(d = 10, h = POST_TOP - FLOOR);
        for (p = BOARD) at(p[0], p[1], FLOOR - e) { cylinder(d = 6.5, h = 4.5 + e); foot(6.5, 2); }
        b = battery_box;                            // a low fence keeps the battery in place
        difference() {
            slab(b[0] - 2.5, b[1] - 2.5, b[3] + 5, b[4] + 5, FLOOR - e, 5, 2);
            slab(b[0] - 0.5, b[1] - 0.5, b[3] + 1, b[4] + 1, FLOOR - 1, 9, 0.5);
            at(b[0] + b[3] / 2 - 6, b[1] + 4, FLOOR) translate([0, 0, 0]) cube([12, 12, 9]);
        }
    }
    for (p = BOARD) at(p[0], p[1], 1.2) cylinder(d = 2.1, h = 20);
    for (p = FIX) at(p[0], p[1], -1) cylinder(d = 4.4, h = FLOOR + 2);
    at(USB_X, 0, 10.7) rotate([90, 0, 0]) translate([0, 0, -1]) linear_extrude(7)   // room for the plug
        offset(2) square([9.5, 3.6], center = true);
}

// Stiffens the base, so that the floor doesn't twist under the load cell.
module sheet() difference() {
    slab(2, 2, W - 4, W - 4, -SHEET, SHEET, 5);
    for (p = FIX) at(p[0], p[1], 0) mirror([0, 0, 1]) sunk(4.4, 8.4, SHEET);
}

// Rounded corners: a sharp one presses into the platform and can crack it.
module plate_outline() offset(r = 8) offset(r = -16) offset(r = 8) polygon([for (p = [[25, 20], [110, 20], [110, 46], [155, 46], [155, 160], [25, 160]]) [p[0], -p[1]]]);

module platform() {
    difference() {
        union() {
            slab(-OVER, -OVER, W + 2 * OVER, W + 2 * OVER, SKIRT_BOTTOM, z_top + TOP - SKIRT_BOTTOM, 9);
        }
        slab(1.6 - OVER, 1.6 - OVER, W + 2 * OVER - 3.2, W + 2 * OVER - 3.2, SKIRT_BOTTOM - 1, z_top - SKIRT_BOTTOM + 1, 7.4);
        for (p = MAGNETS) at(p[0], p[1], z_top - e) cylinder(d = 10.2, h = 3.1);
    }
    translate([0, 0, z_top - 3.5]) linear_extrude(3.5 + e)       // a rim round the metal plate
        difference() { offset(2.3) plate_outline(); offset(0.3) plate_outline(); }
}

module upper() translate([0, 0, z_upper]) difference() {
    linear_extrude(UPPER) plate_outline();
    for (p = [M6[2], M6[3]]) at(p[0], p[1]) sunk(6.4, 12.6, UPPER);
    for (p = STOPS) at(p[0], p[1], -1) cylinder(d = 3.3, h = 9);      // tap M4
    for (p = MAGNETS) at(p[0], p[1], -1) cylinder(d = 10.1, h = 9);   // magnet glued in, flush
}
module lower() difference() {
    box(lower_plate_box);
    for (p = [M6[0], M6[1]]) at(p[0], p[1], z_cell) mirror([0, 0, 1]) sunk(6.4, 12.6, LOWER);
    for (p = FIX) at(p[0], p[1], FLOOR - 1) cylinder(d = 3.3, h = 9);  // tap M4
}
module spacer() difference() { box(spacer_box); for (p = [M6[2], M6[3]]) at(p[0], p[1], z_spacer - 1) cylinder(d = 6.4, h = 9); }

module cell() difference() {
    box(load_cell_box);
    for (p = M6) at(p[0], p[1], 0) cylinder(d = 5, h = 50);
    translate([70, 0, z_cell + CELL / 2]) rotate([0, 90, 0]) linear_extrude(40) {
        translate([0, -65]) circle(6); translate([0, -115]) circle(6); translate([-3, -115]) square([6, 50]); }
}
module pcb() if (board_stl != "") at(board_box[0], board_box[1], board_box[2]) import(board_stl); else box(board_box);
module plug() at(USB_X, 0, 10.7) translate([-6, -5, -3.25]) cube([12, 25, 6.5]);   // a USB-C plug's body
module stops() for (i = [0:3]) let (p = STOPS[i]) at(p[0], p[1], POST_TOP + STOP_GAP[i]) cylinder(d = 4, h = 10);
module magnets(z) for (p = MAGNETS) at(p[0], p[1], z) cylinder(d = 10, h = 3);

metal = "#b4bcc4"; sand = "#ead9b5"; 
module still() { color(metal) sheet(); color("#d9c08a") base(); color(metal) lower(); color("#24432f") pcb(); color("#3f7fc4") box(battery_box); }
module feet() color("#444") for (p = FEET_AT) at(p[0], p[1], -SHEET - FEET) cylinder(d = 12, h = FEET);
module mat() slab(-OVER, -OVER, W + 2 * OVER, W + 2 * OVER, z_top + TOP, MAT, 9);
module glass() slab(-OVER, -OVER, W + 2 * OVER, W + 2 * OVER, z_top + TOP + MAT, GLASS, 9);
module carried() { color(metal) { upper(); spacer(); } color("#e08a2e") stops(); color("#8c5fa8") magnets(z_top - 3); }

if (part == "assembly") { still(); feet(); color("#d5dbe0") cell(); carried(); color(sand) platform();
    color("#8b979d") mat(); color("#bfe3e0") glass(); }
if (part == "open") { still(); feet(); color("#d5dbe0") cell(); carried(); }
if (part == "exploded") { color("#d9c08a") base();
    translate([0, 0, -25]) { color(metal) sheet(); feet(); }
    translate([0, 0, 30]) { color(metal) lower(); color("#24432f") pcb(); color("#3f7fc4") box(battery_box); }
    translate([0, 0, 50]) color("#d5dbe0") cell();
    translate([0, 0, 80]) color(metal) spacer();
    translate([0, 0, 100]) { color(metal) upper(); color("#e08a2e") stops(); color("#8c5fa8") magnets(z_top - 3); }
    translate([0, 0, 145]) color(sand) platform();
    translate([0, 0, 165]) color("#8b979d") mat();
    translate([0, 0, 185]) color("#bfe3e0") glass(); }
if (part == "base") base();
if (part == "platform") translate([0, 0, z_top + TOP]) rotate([180, 0, 0]) platform();   // printed upside down
if (part == "upper") projection() translate([0, 0, -z_upper]) upper();
if (part == "lower") projection() lower();
if (part == "spacer") projection() spacer();
if (part == "sheet") projection() translate([0, 0, SHEET]) sheet();
PUSH = min(STOP_GAP) - 0.05;
// What moves, pushed down until the stop screws almost land and a little to each side, against what doesn't.
if (part == "clash") intersection() {
    union() { base(); lower(); pcb(); box(battery_box); }
    union() for (d = [[1, 1], [-1, 1], [1, -1], [-1, -1]]) translate([d[0], d[1], -PUSH]) { upper(); spacer(); stops(); platform(); }
}
if (part == "fit") intersection() { base(); translate([0, 0, 0.02]) { lower(); pcb(); box(battery_box); cell(); plug(); } }
if (part == "cell") intersection() { cell(); union() { base(); pcb(); box(battery_box); translate([0, 0, -PUSH]) upper(); } }
