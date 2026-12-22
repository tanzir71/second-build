// Pond Watch: mounting plate for the electronics box.
// No screw pattern to match: every board is held with cable ties through the slots,
// so it does not matter which version of a module you were sold.
// No printer? Print this at 100 % on paper (see plate_template) and drill plywood.

plate_w  = 130;   // inside width of your box, minus 4
plate_h  = 90;    // inside height of your box, minus 4
plate_t  = 3;
pitch    = 15;    // distance between slot columns
slot_w   = 2.4;   // fits a 2.5 mm cable tie laid flat
slot_l   = 5;
corner_r = 5;
screw_d  = 4.2;   // corner screws, M4

module outline() {
  offset(corner_r) offset(-corner_r) square([plate_w, plate_h], center = true);
}

module slots() {
  for (x = [-3 : 3]) for (y = [-2 : 2])
    translate([x * pitch, y * pitch]) square([slot_w, slot_l], center = true);
}

module screws() {
  for (sx = [-1, 1]) for (sy = [-1, 1])
    translate([sx * (plate_w / 2 - 7), sy * (plate_h / 2 - 7)]) circle(d = screw_d, $fn = 32);
}

module plate_template() { difference() { outline(); slots(); screws(); } }

linear_extrude(plate_t) plate_template();
