// Door Hand: the wheel that clamps on the thumb turn.
// The wheel is fixed to the lock, so a hand always turns the lock directly.
include <params.scad>

pocket_h = turn_high - 1;          // the hub stops 1 mm short of the lock plate, so it cannot rub
hub_d    = turn_len + 10;

module wheel_rim() {
  difference() {
    cylinder(d = wheel_d, h = wheel_t);
    for (a = [0 : 15 : 345]) rotate(a) translate([wheel_d / 2 + 1.6, 0, -1]) cylinder(d = 6, h = wheel_t + 2, $fn = 24);
  }
}

module hand_wheel() {
  difference() {
    union() {
      cylinder(d = hub_d, h = pocket_h);                                  // hub, sits over the thumb turn
      translate([0, 0, pocket_h]) wheel_rim();
      translate([-vane_len / 2, -vane_thick / 2, pocket_h + wheel_t])     // vane, pushed by the fork
        cube([vane_len, vane_thick, vane_high]);
    }
    translate([-turn_len / 2 - 0.4, -turn_thick / 2 - 0.4, -0.01])        // pocket for the thumb turn
      cube([turn_len + 0.8, turn_thick + 0.8, pocket_h]);
    for (s = [-1, 1]) translate([s * turn_len / 4, 0, pocket_h * 0.55])   // two M3 clamp screws
      rotate([s * 90, 0, 0]) cylinder(d = 2.7, h = hub_d, $fn = 24);
    translate([wheel_d / 2 - 8, 0, pocket_h - 0.01]) cylinder(d = 8.2, h = 3.2); // 8 x 3 mm magnet, from behind
    translate([-24, 9, pocket_h + wheel_t - 0.8]) linear_extrude(2)       // arrow: this way opens
      polygon([[0, 0], [8, 7], [8, 3], [18, 3], [18, -3], [8, -3], [8, -7]] * 0.7);
  }
}

hand_wheel();
