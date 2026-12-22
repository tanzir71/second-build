// Ask Box: back plate, with a slot for the USB cable and a loop to hang it.
include <params.scad>

module back() {
  difference() {
    linear_extrude(wall) shape();
    for (sx = [-1, 1]) for (sy = [-1, 1])
      translate([sx * (w / 2 - 9), sy * (h / 2 - 9), -1]) cylinder(d = 3.3, h = wall + 2, $fn = 24);
    translate([0, -h / 2 + 4, -1]) linear_extrude(wall + 2) square([12, 14], center = true);
    translate([0, h / 2 - 16, -1]) { cylinder(d = 8, h = wall + 2, $fn = 32); translate([-2, 0, 0]) cube([4, 9, wall + 2]); }
  }
}

back();
