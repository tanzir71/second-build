// Pond Watch: holds one 6 mm steel temperature probe in the end of a PVC pipe,
// with open sides so pond water can move past it.
// No printer? Drill a bottle cap that fits the pipe and glue it on.

pipe_id  = 18;    // inside diameter of your pipe. Measure it: "1/2 inch" pipe varies
probe_d  = 6.4;   // 6 mm probe plus a loose fit
plug_h   = 12;
cage_h   = 48;    // a little shorter than the probe, so the tip is guarded
lip      = 2;
wall     = 2.4;
$fn = 64;

module plug() {
  difference() {
    union() {
      cylinder(d1 = pipe_id - 0.6, d2 = pipe_id - 0.2, h = plug_h);
      translate([0, 0, plug_h]) cylinder(d = pipe_id + 2 * lip, h = 3);
    }
    translate([0, 0, -1]) cylinder(d = probe_d, h = plug_h + 6);
  }
}

module cage() {
  translate([0, 0, plug_h + 3]) {
    for (a = [0 : 90 : 270]) rotate(a)
      translate([pipe_id / 2 + lip - wall, -wall / 2, 0]) cube([wall, wall, cage_h]);
    translate([0, 0, cage_h]) difference() {
      cylinder(d = pipe_id + 2 * lip, h = 3);
      translate([0, 0, -1]) cylinder(d = pipe_id - 4, h = 5);
    }
  }
}

plug();
cage();
