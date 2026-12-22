// Door Hand, sliding bolt version: an arm on the servo with two prongs
// that push the bolt's knob one way or the other, then return to the middle.
include <params.scad>

bolt_travel = 40;    // how far your bolt slides
knob_d      = 10;    // thickness of the bolt's knob
arm         = 60;    // servo shaft to knob
clear       = 4;
prong       = 7;
t           = 6;
opening     = bolt_travel + knob_d + clear;   // wide enough that the knob is free at both ends

module slide_bolt_fork() {
  difference() {
    union() {
      cylinder(d = 32, h = t);
      translate([-9, 0, 0]) cube([18, arm - 14, t]);
      translate([-opening / 2 - prong, arm - 20, 0]) cube([opening + 2 * prong, 8, t]);
      for (s = [-1, 1]) translate([s * (opening / 2 + prong / 2) - prong / 2, arm - 20, 0]) cube([prong, 34, t]);
    }
    translate([0, 0, -0.01]) cylinder(d = horn_d + 0.6, h = 2.4);
    translate([0, 0, -1]) cylinder(d = 7, h = t + 2);
    for (a = [0 : 90 : 270]) rotate(a + 45) translate([horn_hole / 2, 0, -1]) cylinder(d = 3.3, h = t + 2, $fn = 24);
  }
}

slide_bolt_fork();
