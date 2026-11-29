// A foot for the 7" touch display that carries the Gina console's Pi.
//
// Print two. Each screws into one of the display's two lower mounting holes
// (M3) and reaches back to the table like a kickstand; the display's own
// bottom edge is the front contact. Small enough for a Toybox-sized bed
// (about 70 x 80 mm): print it lying on its side, as modelled, no supports.
//
// Measure these on the display before printing.
hole_height  = 22;   // bottom edge of the display up to the centre of a lower hole
edge_forward = 3;    // how far the bottom edge sits in front of the surface the
                     // foot screws against (the glass and bezel overhang it)

// Choices.
lean        = 25;    // degrees the display leans back from upright
leg_length  = 55;    // how far back along the table the foot reaches
width       = 16;    // of the foot
screw_d     = 3.4;   // clearance for M3
head_d      = 7.5;   // pocket for the screw head and a driver
wall        = 4;     // plastic between the screw head and the display
above_hole  = 9;     // foot above the hole's centre
window_wall = 5;     // rim left around the weight-saving window; 0 for solid

// The side view, in the display's own frame: x is back from the mounting
// surface, y is up along the display. The table is a line through the
// display's bottom edge, rising towards the back because the display leans.
top  = hole_height + above_hole;
base = edge_forward * tan(lean);
tip  = [leg_length * cos(lean) - edge_forward, leg_length * sin(lean)];
profile = [[0, base], [0, top], tip];

module side() {
    difference() {
        polygon(profile);
        if (window_wall > 0)
            offset(delta = -window_wall) polygon(profile);
    }
    // Solid around the screw, whatever the window removed.
    intersection() {
        polygon(profile);
        translate([0, hole_height - head_d / 2 - 2])
            square([wall + 6, head_d + 4]);
    }
}

difference() {
    linear_extrude(height = width) side();
    // The screw, and the pocket its head sits in, reached from behind.
    translate([-1, hole_height, width / 2]) rotate([0, 90, 0]) {
        cylinder(d = screw_d, h = wall + 2, $fn = 32);
        translate([0, 0, wall + 1]) cylinder(d = head_d, h = leg_length, $fn = 48);
    }
}

echo(str("fits a bed of ", ceil(tip[0]), " x ", ceil(max(top, tip[1])), " mm, ", width, " mm tall"));
