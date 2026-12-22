"""python check_linkage.py
Moves the drawn parts through a full lock and unlock, for several bolts, and looks for trouble:
the knob has to end up at each end, slide freely by hand when the arm is at rest, and nothing
may touch the legs of the bridge. Needs: python -m pip install shapely trimesh numpy
"""
import math
import pathlib
import sys

from shapely import affinity
from shapely.geometry import Point

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent.parent / "cad"))
import make_parts as mp  # noqa: E402


def check(b):
    r, off = b.knob / 2, 0.0                              # the bar rests on the knob: its middle is on the pin's line
    left, right = b.link - b.gap / 2, b.link + b.gap / 2
    link_shape, arm_shape = mp.link(b), mp.crank_arm(b)
    legs = [Point(x, y).buffer(mp.LEG_R) for x, y in b.legs]

    def pin(deg):
        t = math.radians(deg)
        return b.crank * math.sin(t), -b.crank * math.cos(t)

    def along(deg, x):                                    # where the knob sits along the link, and the link's tilt
        px, py = pin(deg)
        d = math.hypot(x - px, b.bolt_y - py)
        tilt = math.atan2(b.bolt_y - py, x - px) + math.asin(off / d)
        return math.sqrt(d * d - off * off), math.degrees(tilt)

    def knob_at(deg, s):                                  # the knob position that puts it at `s` along the link
        px, py = pin(deg)
        return px + math.sqrt(s * s + off * off - (b.bolt_y - py) ** 2)

    mid = knob_at(0, b.link)
    unlocked, locked = mid - b.travel / 2, mid + b.travel / 2
    worst = {"tilt": 0.0, "legs": 99.0, "past": 0.0}

    def sweep(x, to):
        step = 1 if to > 0 else -1
        for deg in [d / 2 for d in range(0, int(to * 2) + step, step)] + [to]:
            s, tilt = along(deg, x)
            if s - r < left:                              # left prong pushes the knob towards "locked"
                x = knob_at(deg, left + r)
            if s + r > right:                             # right prong pushes it back
                x = knob_at(deg, right - r)
            worst["past"] = max(worst["past"], x - locked, unlocked - x)
            x = min(max(x, unlocked), locked)             # the bolt has ends
            s, tilt = along(deg, x)
            worst["tilt"] = max(worst["tilt"], abs(tilt))
            px, py = pin(deg)
            placed = affinity.translate(affinity.rotate(link_shape, tilt, origin=(0, 0)), px, py)
            arm = affinity.rotate(arm_shape, deg - 90, origin=(0, 0))
            worst["legs"] = min([worst["legs"]] + [leg.distance(placed) for leg in legs] + [leg.distance(arm) for leg in legs])
        return x

    bad = []
    x = sweep(unlocked, b.swing)
    if abs(x - locked) > 0.01:
        bad.append(f"lock stops {locked - x:.1f} mm short")
    for at in (unlocked, locked):                         # arm back at rest: a hand must be able to slide the knob
        s, _ = along(0, at)
        if min(s - r - left, right - s - r) < b.slack - 0.6:
            bad.append("the knob is not free at rest")
    x = sweep(x, -b.swing)
    if abs(x - unlocked) > 0.01:
        bad.append(f"unlock stops {x - unlocked:.1f} mm short")
    if worst["tilt"] > 9:
        bad.append(f"link tilts {worst['tilt']:.1f} degrees")
    if worst["legs"] < 2:
        bad.append(f"only {worst['legs']:.1f} mm to a leg")
    if worst["past"] > b.extra + 0.6:
        bad.append(f"pushes {worst['past']:.1f} mm past the end")
    if mp.PRONG_LEN < b.knob + 8 or not link_shape.is_valid or link_shape.geom_type != 'Polygon':
        bad.append("prongs too short for this knob")
    for name, draw in mp.PARTS.items():
        solid = mp.extrude(draw(b))
        if not (solid.is_watertight and solid.volume > 0):
            bad.append(f"{name} is not a closed solid")
    print(f"travel {b.travel:g}, knob {b.knob:g}: arm {b.crank:g} mm, swing {b.swing:.0f} deg, tilt {worst['tilt']:.1f} deg, "
          f"{worst['legs']:.1f} mm to the legs, {'FAILED: ' + '; '.join(bad) if bad else 'ok'}")
    return len(bad)


if __name__ == "__main__":
    failed = sum(check(mp.Bolt(travel, knob)) for travel in (25, 30, 35, 40, 45) for knob in (8, 10, 12))
    print("linkage:", "FAILED" if failed else "all passed")
    sys.exit(bool(failed))
