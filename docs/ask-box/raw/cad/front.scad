// Ask Box: front shell. Print face down, no supports.
include <params.scad>

module grille() {
  for (ring = [0 : 4]) let (n = ring == 0 ? 1 : ring * 6)
    for (i = [0 : n - 1]) rotate(i * 360 / n) translate([ring * 5.2, 0]) circle(d = 2.8, $fn = 20);
}

module front() {
  difference() {
    linear_extrude(d - wall) shape();
    translate([0, 0, wall]) linear_extrude(d) shape(wall);
    translate([0, speaker_y, -1]) linear_extrude(wall + 2) grille();
    translate([0, button_y, -1]) cylinder(d = button_d, h = wall + 2);
    translate([32, button_y, -1]) cylinder(d = 2.5, h = wall + 2, $fn = 24);     // microphone
    translate([-32, button_y, -1]) cylinder(d = 5.2, h = wall + 2, $fn = 24);    // light: microphone has power
  }
  translate([0, speaker_y, wall - 0.01]) difference() {                          // speaker ring
    cylinder(d = speaker_d + 6, h = 4); translate([0, 0, -1]) cylinder(d = speaker_d + 1, h = 6);
  }
  for (sx = [-1, 1]) for (sy = [-1, 1])                                         // screw posts
    translate([sx * (w / 2 - 9), sy * (h / 2 - 9), wall - 0.01]) difference() {
      cylinder(d = 8, h = d - 2 * wall - 0.2); translate([0, 0, 6]) cylinder(d = 2.6, h = d, $fn = 24);
    }
}

front();
