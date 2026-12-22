// Door Hand: the fork that screws to the servo horn.
// At rest its two posts sit clear of the vane, so the lock turns freely by hand or key.
include <params.scad>

fork_d = 2 * post_r + post_d + 6;
fork_t = 5;

module fork() {
  difference() {
    union() {
      cylinder(d = fork_d, h = fork_t);
      for (s = [-1, 1]) translate([s * post_r, 0, fork_t]) cylinder(d = post_d, h = post_len);
    }
    translate([0, 0, -0.01]) cylinder(d = horn_d + 0.6, h = 2.4);        // recess for the metal horn
    translate([0, 0, -1]) cylinder(d = 7, h = fork_t + 2);               // horn screw
    for (a = [0 : 90 : 270]) rotate(a + 45) translate([horn_hole / 2, 0, -1]) cylinder(d = 3.3, h = fork_t + 2, $fn = 24);
  }
}

fork();
