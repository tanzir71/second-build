"""Door Hand: draws the three flat parts for your bolt.

    python make_parts.py                      the common 6 inch tower bolt
    python make_parts.py --travel 38 --knob 12

Writes link, crank_arm and bridge_plate as .stl (to print, 5 mm thick, lying flat) and as
.svg (to print on paper at 100 % and cut from a 5 mm board by hand).
Needs: python -m pip install shapely trimesh numpy
"""
import argparse
import math
import pathlib

import numpy as np
import shapely
import trimesh
from shapely import affinity
from shapely.geometry import MultiPoint, Point, Polygon, box
from shapely.geometry.polygon import orient

HERE = pathlib.Path(__file__).resolve().parent
THICK = 5.0          # all three parts
BAR = 16.0           # width of the link's bar
PRONG_W = 10.0
PRONG_LEN = 22.0     # how far the prongs hang below the bar
PIN = 4.3            # hole for an M4 bolt
LEG_R = 10.5         # half inch PVC pipe used as a spacer


class Bolt:
    """Measurements of one bolt, and everything that follows from them."""

    def __init__(self, travel=30.0, knob=10.0, slack=3.0, extra=1.0):
        self.travel, self.knob, self.slack, self.extra = travel, knob, slack, extra
        self.stroke = travel + slack + extra
        self.crank = max(36.0, math.ceil(self.stroke / 0.97))           # servo shaft to pin
        self.link = max(110.0, 3 * self.crank)                          # pin to the middle of the gap
        self.gap = travel + knob + 2 * slack                            # between the prongs
        self.swing = math.degrees(math.asin(self.stroke / self.crank))  # each way from rest
        # The pin hole is in line with the middle of the knob, so a tilted link pushes as far as a level one.
        # The bolt line sits halfway between the pin's lowest and highest point: the link tilts the same both ways.
        self.bolt_y = -(self.crank + self.crank * math.cos(math.radians(self.swing))) / 2
        # Lower legs: below a 38 mm wide barrel, and outside the circle the arm and the link's end sweep.
        self.leg_low = min(self.bolt_y - 33, -math.sqrt((self.crank + 8 + LEG_R + 3) ** 2 - 18 ** 2))
        self.legs = [(-38, 26), (18, 26), (-38, self.leg_low), (18, self.leg_low)]


def link(b):
    """Pin hole at 0, 0. The bar lies on top of the knob, so the knob's middle is on the line y = 0."""
    left, right, top = b.link - b.gap / 2, b.link + b.gap / 2, b.knob / 2
    shape = box(-8, top, right + PRONG_W, top + BAR).union(box(-8, 0, 8, top + 1)).union(Point(0, 0).buffer(8))
    for x in (left - PRONG_W, right):
        shape = shape.union(box(x, top - PRONG_LEN, x + PRONG_W, top + 1))
    shape = shape.buffer(-1.5).buffer(1.5)                              # round the outer corners
    return shape.difference(Point(0, 0).buffer(PIN / 2))


def crank_arm(b):
    shape = MultiPoint([(0, 0), (b.crank, 0)]).convex_hull.buffer(7).union(Point(0, 0).buffer(11))
    shape = MultiPoint(list(shape.exterior.coords)).convex_hull
    holes = [Point(0, 0).buffer(4.5), Point(0, 7).buffer(1.6), Point(0, -7).buffer(1.6), Point(b.crank, 0).buffer(PIN / 2)]
    return shape.difference(shapely.union_all(holes))


def bridge_plate(b):
    plate = box(-51, b.leg_low - 13, 31, 39).buffer(-6).buffer(6)                   # rounded corners
    servo = box(-30.5, -10.4, 10.5, 10.4)                                          # 40.6 x 20.6 body, shaft at 0, 0
    pilots = [Point(-10 + dx, dy).buffer(1.1) for dx in (-24.75, 24.75) for dy in (-5, 5)]
    legs = [Point(x, y).buffer(2.25) for x, y in b.legs]
    return plate.difference(shapely.union_all([servo, *pilots, *legs]))


def extrude(shape, height=THICK):
    """Turns a flat drawing into a closed solid."""
    shape = orient(shape, 1.0)
    verts, faces = [], []

    def add(*points):
        faces.append([len(verts) + i for i in range(3)])
        verts.extend(points)

    for tri in shapely.constrained_delaunay_triangles(shape).geoms:
        a, b, c = [np.array(p) for p in orient(tri, 1.0).exterior.coords[:3]]
        add((*a, height), (*b, height), (*c, height))
        add((*a, 0), (*c, 0), (*b, 0))
    for ring in [shape.exterior, *shape.interiors]:
        pts = list(ring.coords)
        for a, b in zip(pts, pts[1:]):
            add((*a, 0), (*b, 0), (*b, height))
            add((*a, 0), (*b, height), (*a, height))
    mesh = trimesh.Trimesh(np.array(verts), np.array(faces), process=True)
    mesh.merge_vertices()
    return mesh


def svg(shape, name, note):
    x0, y0, x1, y1 = shape.bounds
    pad, w, h = 10, x1 - x0 + 20, y1 - y0 + 34
    path = " ".join("M" + " L".join(f"{x - x0 + pad:.2f},{y1 - y + pad:.2f}" for x, y in ring.coords) + " Z" for ring in [shape.exterior, *shape.interiors])
    return (f'<svg xmlns="http://www.w3.org/2000/svg" width="{w:.1f}mm" height="{h:.1f}mm" viewBox="0 0 {w:.1f} {h:.1f}">'
            f'<path d="{path}" fill="#e7f0ec" fill-rule="evenodd" stroke="#14191b" stroke-width="0.3"/>'
            f'<path d="M{pad},{h - 12} h50 M{pad},{h - 14} v4 M{pad + 50},{h - 14} v4" stroke="#14191b" stroke-width="0.3" fill="none"/>'
            f'<text x="{pad}" y="{h - 4}" font-family="sans-serif" font-size="4">{name}. {note} The line above is 50 mm long: check it with a ruler.</text></svg>\n')


PARTS = {"link": link, "crank_arm": crank_arm, "bridge_plate": bridge_plate}

if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--travel", type=float, default=30, help="how far the bolt slides, in mm")
    ap.add_argument("--knob", type=float, default=10, help="thickness of the knob where the prongs touch it, in mm")
    ap.add_argument("--out", default=str(HERE))
    args = ap.parse_args()
    bolt = Bolt(args.travel, args.knob)
    if bolt.travel > 45:
        raise SystemExit("More than 45 mm of travel needs an arm too long for this servo.")
    out = pathlib.Path(args.out)
    for name, draw in PARTS.items():
        shape = draw(bolt)
        solid = extrude(shape)
        assert solid.is_watertight and solid.volume > 0, name
        solid.export(out / f"{name}.stl")
        (out / f"{name}.svg").write_text(svg(shape, name.replace("_", " "), f"Cut from a 5 mm board. Made for {bolt.travel:g} mm of travel and a {bolt.knob:g} mm knob."), encoding="utf-8")
        print(f"{name}: {solid.volume / 1000:.1f} cm3, closed solid")
    print(f"arm: pin {bolt.crank:g} mm from the shaft, swings {bolt.swing:.0f} degrees each way")
    print(f"gap between the prongs: {bolt.gap:g} mm")
    print(f"fit the servo shaft {-bolt.bolt_y:.0f} mm above the centre line of the bolt and {bolt.link:g} mm back from the middle of the knob's travel")
    print(f"push at the start of the stroke with a DS3218 at 5 V: {1.86 / (bolt.crank / 1000):.0f} N stalled, count on half")
