// Door Hand: holds the servo in line with the thumb turn.
// Legs are above and below, so the wheel can be gripped from left and right.
include <params.scad>

top_t   = 6;
width   = 32;
leg_t   = 6;
span    = wheel_d + 14;             // clear distance between the legs
foot    = 26;
stack   = turn_high + wheel_t + vane_high + gap + 5;  // door plate to back of fork
height  = stack - 2.4 + servo_drop;                        // to the servo's mounting ears

module slot_hole(d) { cylinder(d = d, h = 40, center = true, $fn = 24); }

module bridge() {
  difference() {
    union() {
      translate([-width / 2, -span / 2 - leg_t, height - top_t]) cube([width, span + 2 * leg_t, top_t]);
      for (s = [-1, 1]) scale([1, s, 1]) {
        translate([-width / 2, span / 2, 0]) cube([width, leg_t, height]);
        translate([-width / 2, span / 2, 0]) cube([width, leg_t + foot, 5]);
        for (x = [-width / 2, width / 2 - 4]) translate([x, span / 2 + leg_t, 5])   // ribs
          rotate([90, 0, 90]) linear_extrude(4) polygon([[0, 0], [foot - 6, 0], [0, foot]]);
      }
    }
    // servo body and ear screws; the shaft lands on the centre line
    translate([-servo_w / 2, -servo_axis, height - top_t - 1]) cube([servo_w, servo_l, top_t + 2]);
    for (x = [-1, 1]) for (y = [-1, 1])
      translate([x * servo_hole_w / 2, servo_l / 2 - servo_axis + y * servo_hole_l / 2, height]) slot_hole(4.3);
    // feet: two wood screws each
    for (s = [-1, 1]) for (x = [-7, 7])
      translate([x, s * (span / 2 + leg_t + foot * 0.62), 0]) slot_hole(4.5);
  }
}

bridge();
