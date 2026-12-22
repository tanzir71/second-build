"""python3 -m pip install trimesh scipy manifold3d && python3 check_geometry.py
Puts wheel, fork and bridge together as on the door and looks for contact."""
import pathlib
import sys

import numpy as np
import trimesh

CAD = pathlib.Path(__file__).resolve().parent.parent / "cad"
rot, move = trimesh.transformations.rotation_matrix, trimesh.transformations.translation_matrix
wheel, fork, bridge = (trimesh.load(CAD / f"{n}.stl") for n in ("hand_wheel", "fork", "bridge"))
wheel.apply_transform(move([0, 0, 1]))                      # hub stops 1 mm above the lock plate
back_of_fork = 16 + 6 + 8 + 1.5 + 5                         # knob, wheel, bar, gap, fork: as in bridge.scad
fork.apply_transform(rot(np.pi, [1, 0, 0]))                 # posts point to the door
fork.apply_transform(move([0, 0, back_of_fork]))


def turned(m, deg):
    c = m.copy()
    c.apply_transform(rot(np.radians(deg), [0, 0, 1]))
    return c


def overlap(a, b):
    i = trimesh.boolean.intersection([a, b], engine="manifold")
    return 0 if i.is_empty else i.volume


bad = 0
for name, m in (("wheel", wheel), ("fork", fork), ("bridge", bridge)):
    bad += not m.is_watertight
rest = turned(fork, -45)
free = max(overlap(turned(wheel, t), rest) for t in range(0, 91, 3))
print(f"fork at rest, wheel through the whole quarter turn: {free:.2f} mm3 overlap")
bridge_hit = max([overlap(turned(wheel, t), bridge) for t in range(0, 91, 10)] + [overlap(turned(fork, f), bridge) for f in range(-153, 64, 12)])
print(f"wheel and fork against the bridge: {bridge_hit:.2f} mm3 overlap")
locked = overlap(turned(wheel, 90), turned(fork, 58)), overlap(turned(wheel, 90), turned(fork, 66))
print(f"fork reaches the locked bar between 58 and 66 degrees: {locked[0]:.1f}, {locked[1]:.1f} mm3")
bad += free > 0 or bridge_hit > 0 or locked[0] > 0 or locked[1] == 0
print("geometry:", "FAILED" if bad else "all passed")
sys.exit(bool(bad))
