"""Draws the project pictures without Blender.

    python tools/render/draw.py door-hand        hero and exploded view, large and small
    python tools/render/draw.py all              door-hand, power-log, call-bell
    python tools/render/draw.py call-bell --to some/folder     previews as PNG, the project is not touched

Needs: numpy, trimesh, shapely, Pillow.  (scene.py in this folder does the same job with Blender, for Pond Watch and Ask Box.)

How it works: every part is a mesh of triangles. They are projected through a camera and filled in
with a depth buffer, so nearer parts cover farther ones. Light is one lamp plus a soft fill. Parts
throw a blurred shadow on the ground, and get a thin dark outline so they read at small sizes.
"""
import math
import sys
from pathlib import Path

import numpy as np
import trimesh
from PIL import Image, ImageDraw, ImageFilter, ImageFont
from shapely.geometry import Point, box as rect

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "projects" / "door-hand" / "cad"))
from make_parts import extrude  # noqa: E402  (flat shape -> closed solid)

W, H, SS = 1200, 900, 2          # picture size, and how much larger it is drawn before scaling down


def rgb(h):
    h = h.lstrip("#")
    return np.array([int(h[i:i + 2], 16) for i in (0, 2, 4)], float) / 255


MADE, SHELL, DARK, STEEL = rgb("#1f6b52"), rgb("#d9dedf"), rgb("#23282b"), rgb("#b9bec1")
PCB, BLUE, WHITE, PVC = rgb("#1d3140"), rgb("#2f5fa3"), rgb("#f1f2f1"), rgb("#eef0f0")
GROUND, INK = rgb("#e6eaeb"), rgb("#14191b")


def unit(v):
    v = np.asarray(v, float)
    return v / np.linalg.norm(v)


def place(at=(0, 0, 0), rot=(0, 0, 0)):
    m = trimesh.transformations.euler_matrix(*np.radians(rot), "sxyz")
    m[:3, 3] = at
    return m


def font(size, bold=False):
    return ImageFont.truetype("C:/Windows/Fonts/segoeuib.ttf" if bold else "C:/Windows/Fonts/segoeui.ttf", size)


class Scene:
    def __init__(self, ground=GROUND, light=(-0.45, -0.35, 0.82)):
        self.items, self.ground, self.light = [], ground, unit(light)

    def add(self, mesh, color, m=None, alpha=1.0, shadow=True, uv=None, tex=None):
        v = np.asarray(mesh.vertices, float)
        if m is not None:
            v = v @ m[:3, :3].T + m[:3, 3]
        self.items.append(dict(v=v, f=np.asarray(mesh.faces), color=np.asarray(color, float), alpha=alpha,
                               shadow=shadow and alpha == 1, uv=uv, tex=tex))

    def box(self, size, at, color, rot=(0, 0, 0), **kw):
        self.add(trimesh.creation.box(extents=size), color, place(at, rot), **kw)

    def cyl(self, d, h, at, color, rot=(0, 0, 0), sections=56, **kw):
        self.add(trimesh.creation.cylinder(radius=d / 2, height=h, sections=sections), color, place(at, rot), **kw)

    def cone(self, d, h, at, color, **kw):
        self.add(trimesh.creation.cone(radius=d / 2, height=h, sections=56), color, place(at), **kw)

    def slab(self, w, h, t, r, at, color, rot=(0, 0, 0), **kw):
        """A box with rounded corners, lying flat, centred on `at`."""
        mesh = extrude(rect(-w / 2 + r, -h / 2 + r, w / 2 - r, h / 2 - r).buffer(r, 12), t)
        mesh.apply_translation((0, 0, -t / 2))
        self.add(mesh, color, place(at, rot), **kw)

    def part(self, path, color, m, **kw):
        self.add(trimesh.load(path), color, m, **kw)

    def wire(self, points, color, d=3.0):
        parts = [trimesh.creation.cylinder(radius=d / 2, segment=[a, b], sections=10) for a, b in zip(points, points[1:])]
        for p in points[1:-1]:
            ball = trimesh.creation.icosphere(1, d / 2)
            ball.apply_translation(p)
            parts.append(ball)
        self.add(trimesh.util.concatenate(parts), color)            # one part, so the outline runs along it, not across

    def screen(self, w, h, at, image, rot=(0, 0, 0)):
        """A flat picture (a phone screen, a display), facing +z before it is turned."""
        v = np.array([[-w / 2, -h / 2, 0], [w / 2, -h / 2, 0], [w / 2, h / 2, 0], [-w / 2, h / 2, 0]])
        mesh = trimesh.Trimesh(v, [[0, 1, 2], [0, 2, 3]], process=False)
        uv = np.array([[0, 1], [1, 1], [1, 0], [0, 0]], float)
        self.add(mesh, WHITE, place(at, rot), shadow=False, uv=uv, tex=np.asarray(image.convert("RGB"), float) / 255)

    # ---------------------------------------------------------------- drawing
    def render(self, eye, target, up=(0, 0, 1), fov=30):
        eye, target = np.asarray(eye, float), np.asarray(target, float)
        fwd = unit(target - eye)
        right = unit(np.cross(fwd, up))
        upv = np.cross(right, fwd)
        wd, hd = W * SS, H * SS
        focal = hd / 2 / math.tan(math.radians(fov) / 2)

        def project(p):
            c = p - eye
            z = c @ fwd
            return np.stack([wd / 2 + focal * (c @ right) / z, hd / 2 - focal * (c @ upv) / z], 1), 1 / z

        color = np.tile(self.ground.astype(np.float32), (hd, wd, 1))
        zbuf, ids = np.zeros((hd, wd), np.float32), np.zeros((hd, wd), np.int32)
        glass, gz, gid = np.zeros((hd, wd, 3), np.float32), np.zeros((hd, wd), np.float32), np.zeros((hd, wd), np.int32)
        galpha = np.zeros((hd, wd), np.float32)
        shadow = Image.new("L", (wd, hd), 0)
        pen = ImageDraw.Draw(shadow)

        for n, it in enumerate(self.items, start=1):
            v, f = it["v"], it["f"]
            tri = v[f]
            normal = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0])
            length = np.linalg.norm(normal, axis=1)
            keep = length > 1e-12
            normal[keep] /= length[keep, None]
            facing = np.einsum("ij,ij->i", normal, eye - tri.mean(1)) > 0
            if it["uv"] is not None:
                facing[:] = True
            lit = 0.60 + 0.42 * np.clip(normal @ self.light, 0, 1) + 0.10 * np.clip(normal @ unit((0.7, 0.2, 0.3)), 0, 1)
            cols = np.clip(it["color"][None, :] * lit[:, None], 0, 1).astype(np.float32)
            p, zi = project(v)

            if it["shadow"]:                       # flatten the part onto the ground, along the light
                flat = v - self.light * (v[:, 2] / self.light[2])[:, None]
                q, _ = project(flat)
                for a, b, c in f[(normal @ self.light > 0) & keep]:
                    pen.polygon([tuple(q[a]), tuple(q[b]), tuple(q[c])], fill=255)

            see = it["alpha"] < 1
            for k in np.nonzero(facing & keep)[0]:
                a, b, c = f[k]
                (xa, ya), (xb, yb), (xc, yc) = p[a], p[b], p[c]
                area = (xb - xa) * (yc - ya) - (xc - xa) * (yb - ya)
                if abs(area) < 1e-9:
                    continue
                x0, x1 = max(int(min(xa, xb, xc)), 0), min(int(max(xa, xb, xc)) + 1, wd - 1)
                y0, y1 = max(int(min(ya, yb, yc)), 0), min(int(max(ya, yb, yc)) + 1, hd - 1)
                if x0 > x1 or y0 > y1:
                    continue
                xs, ys = np.arange(x0, x1 + 1) + 0.5, (np.arange(y0, y1 + 1) + 0.5)[:, None]
                w0 = ((xb - xs) * (yc - ys) - (xc - xs) * (yb - ys)) / area
                w1 = ((xc - xs) * (ya - ys) - (xa - xs) * (yc - ys)) / area
                w2 = 1 - w0 - w1
                inside = (w0 >= 0) & (w1 >= 0) & (w2 >= 0)
                z = w0 * zi[a] + w1 * zi[b] + w2 * zi[c]
                inside &= z > zbuf[y0:y1 + 1, x0:x1 + 1]
                if see:
                    inside &= z > gz[y0:y1 + 1, x0:x1 + 1]
                    gz[y0:y1 + 1, x0:x1 + 1][inside] = z[inside]
                    glass[y0:y1 + 1, x0:x1 + 1][inside] = cols[k]
                    gid[y0:y1 + 1, x0:x1 + 1][inside] = n
                    galpha[y0:y1 + 1, x0:x1 + 1][inside] = it["alpha"]
                    continue
                if not inside.any():
                    continue
                zbuf[y0:y1 + 1, x0:x1 + 1][inside] = z[inside]
                ids[y0:y1 + 1, x0:x1 + 1][inside] = n
                if it["tex"] is None:
                    color[y0:y1 + 1, x0:x1 + 1][inside] = cols[k]
                else:                              # look the colour up in the picture, corrected for perspective
                    uv, tex = it["uv"], it["tex"]
                    u = (w0 * uv[a, 0] * zi[a] + w1 * uv[b, 0] * zi[b] + w2 * uv[c, 0] * zi[c]) / z
                    t = (w0 * uv[a, 1] * zi[a] + w1 * uv[b, 1] * zi[b] + w2 * uv[c, 1] * zi[c]) / z
                    px = np.clip((u * tex.shape[1]).astype(int), 0, tex.shape[1] - 1)
                    py = np.clip((t * tex.shape[0]).astype(int), 0, tex.shape[0] - 1)
                    color[y0:y1 + 1, x0:x1 + 1][inside] = tex[py, px][inside]

        soft = np.asarray(shadow.filter(ImageFilter.GaussianBlur(7 * SS)), np.float32) / 255
        color[ids == 0] *= (1 - 0.26 * soft[ids == 0])[:, None]
        hit = gid > 0
        color[hit] = color[hit] * (1 - galpha[hit, None]) + glass[hit] * galpha[hit, None]

        def edges(m):
            e = np.zeros(m.shape, bool)
            e[:, :-1] |= m[:, :-1] != m[:, 1:]
            e[:-1, :] |= m[:-1, :] != m[1:, :]
            return np.asarray(Image.fromarray((e * 255).astype(np.uint8)).filter(ImageFilter.MaxFilter(3)), np.float32) / 255

        line = np.maximum(0.55 * edges(ids), 0.35 * edges(gid))[:, :, None]
        color = color * (1 - line) + INK.astype(np.float32) * line
        return Image.fromarray((np.clip(color, 0, 1) * 255).astype(np.uint8)).resize((W, H), Image.LANCZOS)


# ------------------------------------------------------------------ scenes
def door_hand(ex):
    """The door is the ground here: x runs to the frame, y runs up the door, z stands out from it."""
    s = Scene(ground=rgb("#d9ccb4"), light=(-0.40, 0.45, 0.80))
    lift = lambda n: 46 * n * ex                              # exploded: each layer further off the door
    frame, steel, cad = rgb("#c3b497"), STEEL, ROOT / "projects" / "door-hand" / "cad"
    s.box((120, 700, 1.0), (122, 0, 0.5), frame, shadow=False)
    s.box((3, 700, 0.6), (61.5, 0, 0.3), rgb("#6f6552"), shadow=False)

    # the bolt that is already on the door, shown locked
    kx = 15
    s.box((140, 36, 2), (-15, 0, 1), steel)
    for x in (-52, 42):
        s.box((16, 28, 15), (x, 0, 9.5), steel * 0.93)
    s.box((20, 30, 17), (80, 0, 9.5), steel * 0.93)
    s.cyl(10, 160, (kx - 5, 0, 10), rgb("#cfd3d5"), rot=(0, 90, 0))
    s.cyl(10, 28, (kx, 0, 23), rgb("#cfd3d5"))

    sx, sy = -110, 24                                        # servo shaft
    theta = math.degrees(math.asin(12 / 125.7))
    s.part(cad / "link.stl", MADE, place((sx, sy - 36, 26 + lift(1)), (0, 0, theta)))
    s.part(cad / "crank_arm.stl", MADE, place((sx, sy, 33 + lift(2)), (0, 0, -90)))
    s.cyl(4, 22 + lift(1), (sx, sy - 36, 31 + lift(1.5)), steel)         # the M4 bolt the link swings on
    s.cyl(7.5, 3, (sx, sy - 36, 39.5 + lift(2)), steel, sections=6)
    for z in (21, 24.4):
        s.cyl(7.5, 3.2, (sx, sy - 36, z + lift(1) - 6 * ex), steel, sections=6)
    for lx, ly in ((-38, 26), (18, 26), (-38, -56.9), (18, -56.9)):
        s.cyl(21, 48, (sx + lx, sy + ly, 24 + lift(0.5)), PVC)
        s.cyl(15, 48.4, (sx + lx, sy + ly, 24 + lift(0.5)), rgb("#c9cfd1"))
        s.cyl(8.5, 2.6, (sx + lx, sy + ly, 54.3 + lift(3.4)), steel)
    s.part(cad / "bridge_plate.stl", MADE, place((sx, sy, 48 + lift(3))))
    top = lift(4.6)
    s.cyl(21, 2.5, (sx, sy, 39.3 + top), DARK)                           # horn
    s.cyl(12, 6, (sx, sy, 43.5 + top), rgb("#3a4145"))
    s.box((40.4, 20, 37), (sx - 10, sy, 64.5 + top), DARK)               # servo, shaft towards the door
    s.box((54.5, 20, 2.5), (sx - 10, sy, 54.3 + top), DARK)
    s.box((30, 14, 0.4), (sx - 10, sy, 83.2 + top), rgb("#3a4145"), shadow=False)
    if not ex:
        s.wire([(sx - 30, sy, 78), (sx - 46, sy - 6, 70), (sx - 64, sy - 40, 5), (sx - 64, sy - 330, 3)], rgb("#3b3f42"), 3.4)

    # the two sensors
    s.box((30, 13, 11), (kx, -33, 5.5), WHITE)
    s.box((24, 10, 9), (kx, -10.5, 20.5), WHITE)
    s.wire([(kx - 15, -33, 4), (kx - 60, -40, 2), (sx - 58, -60, 2)], WHITE, 2.2)
    s.box((14, 40, 12), (50, 96, 6), WHITE)                               # door sensor: one half on the door, one on the frame
    s.box((14, 40, 12), (72, 96, 6), WHITE)
    if ex:
        return s.render(eye=(330, 120, 520), target=(-62, -8, 105), up=(0, 1, 0), fov=33)
    return s.render(eye=(285, 215, 365), target=(-48, -2, 30), up=(0, 1, 0), fov=30)


# ------------------------------------------------------------------ boards and wires
def at(m, xyz=(0, 0, 0), rot=(0, 0, 0)):
    """A place inside a part that itself sits at `m`."""
    return m @ place(xyz, rot)


def pt(m, p):
    return (m[:3, :3] @ np.asarray(p, float) + m[:3, 3]).tolist()


def curve(p0, p1, p2, p3, n=16):
    """A smooth line from p0 to p3 that leaves towards p1 and arrives from p2."""
    t = np.linspace(0, 1, n)[:, None]
    p0, p1, p2, p3 = (np.asarray(p, float) for p in (p0, p1, p2, p3))
    return ((1 - t) ** 3 * p0 + 3 * (1 - t) ** 2 * t * p1 + 3 * (1 - t) * t ** 2 * p2 + t ** 3 * p3).tolist()


def pin_x(k):
    return -17.78 + 2.54 * k          # 15 pins in a row, 2.54 mm apart


def esp32(s, m, light=None):
    """An ESP32 DevKit board with 30 pins. `m` is the middle of its underside; the USB socket is at +x."""
    part = lambda size, xyz, color, **kw: s.add(trimesh.creation.box(extents=size), color, at(m, xyz), **kw)
    part((51.5, 28, 1.6), (0, 0, 0.8), PCB)
    part((7, 18, 0.5), (-22, 0, 1.85), DARK, shadow=False)                 # aerial
    part((18, 16, 3.1), (-9.5, 0, 3.15), STEEL)                            # the radio, under its metal lid
    part((7.5, 5.8, 2.7), (22.4, 0, 2.95), STEEL)                          # USB socket
    for y in (-9.6, 9.6):                                                  # the two buttons: EN and BOOT
        part((4.2, 3.4, 1.5), (20.5, y, 2.35), STEEL, shadow=False)
        s.add(trimesh.creation.cylinder(radius=1.0, height=0.8, sections=16), DARK, at(m, (20.5, y, 3.4)), shadow=False)
    part((5, 5, 1.2), (8.5, 0, 2.2), DARK, shadow=False)                   # USB chip
    part((6.5, 3.6, 1.6), (15, -5.2, 2.4), DARK, shadow=False)             # regulator
    part((1.8, 1.0, 0.7), (9.5, -8.2, 1.95), rgb("#d23c30"), shadow=False)  # power light
    part((1.8, 1.0, 0.7), (9.5, 8.2, 1.95), light if light is not None else rgb("#3b4850"), shadow=False)
    for y in (-12.7, 12.7):
        part((38.4, 2.5, 2.5), (0, y, -1.25), DARK, shadow=False)
        for k in range(15):
            part((0.64, 0.64, 6), (pin_x(k), y, -5.5), rgb("#c9a94a"), shadow=False)
            part((1.3, 1.3, 0.5), (pin_x(k), y, 1.85), STEEL, shadow=False)


def usb_cable(s, m, to, colour=None):
    """A cable from the board's USB socket to the point `to` on the ground."""
    colour = DARK if colour is None else colour
    s.add(trimesh.creation.box(extents=(17, 10.5, 6.5)), colour, at(m, (34.5, 0, 3)))
    s.add(trimesh.creation.box(extents=(4, 6.6, 2.0)), STEEL, at(m, (26.5, 0, 3)), shadow=False)
    a = pt(m, (43, 0, 3))
    s.wire(curve(a, pt(m, (95, 0, 2.2)), (to[0] + (a[0] - to[0]) * 0.2, to[1] - 70, 2.2), to), colour, 3.6)


def charger(s, xyz, rot=0):
    m = place(xyz, (0, 0, rot))
    s.add(extrude(rect(-19, -14, 19, 14).buffer(4, 10), 44), WHITE, at(m, (0, 44, 18), (90, 0, 0)))  # lying on its back
    for x in (-9.5, 9.5):
        s.add(trimesh.creation.cylinder(radius=2.0, height=19, sections=20), STEEL, at(m, (x, 53.5, 18), (90, 0, 0)))
    s.add(trimesh.creation.box(extents=(13, 0.6, 5.5)), DARK, at(m, (0, -0.3, 18)), shadow=False)   # USB socket
    return pt(m, (0, -2, 18))


def jumper_leg(s, m, k, y, colour, to, lean=(0, 0)):
    """A jumper wire pushed onto pin k of the row at y, from below, and running to `to`."""
    s.add(trimesh.creation.box(extents=(2.5, 2.5, 14)), DARK, at(m, (pin_x(k), y, -9.5)), shadow=False)
    a = pt(m, (pin_x(k), y, -16.5))
    down = (a[0] + lean[0], a[1] + lean[1], 1.0)
    s.wire(curve(a, (a[0], a[1], 1.0), down, down, 5)[:-1] + curve(down, (down[0] + lean[0] * 3, down[1] + lean[1] * 3, 1.0),
                                                                  (to[0], to[1] + 26, 1.2), to, 14), colour, 1.5)


def buzzer(s, m):
    """A buzzer module: a small board, the round buzzer, and three pins sticking out at +y."""
    s.add(trimesh.creation.box(extents=(13.5, 32, 1.6)), rgb("#1f3d6b"), at(m, (0, 0, 3.3)))
    s.add(trimesh.creation.cylinder(radius=6, height=8.5, sections=40), DARK, at(m, (0, -6, 8.35)))
    s.add(trimesh.creation.cylinder(radius=1.1, height=0.4, sections=16), rgb("#3a4145"), at(m, (0, -6, 12.7)), shadow=False)
    s.add(trimesh.creation.box(extents=(7.8, 2.5, 2.5)), DARK, at(m, (0, 13.5, 5.35)), shadow=False)
    for i in (-1, 0, 1):
        s.add(trimesh.creation.box(extents=(0.64, 7, 0.64)), rgb("#c9a94a"), at(m, (2.54 * i, 18, 5.35)), shadow=False)


def buzzer_plugs(s, m):
    """The three places where jumper wires end on a buzzer module, with their black plugs."""
    ends = []
    for i in (-1, 0, 1):
        s.add(trimesh.creation.box(extents=(2.5, 14, 2.5)), DARK, at(m, (2.54 * i, 22.5, 5.35)), shadow=False)
        ends.append(pt(m, (2.54 * i, 29.5, 5.35)))
    return ends


def power_page():
    im = Image.new("RGB", (640, 1380), "#f6f8f8")
    d = ImageDraw.Draw(im)
    d.text((40, 70), "Power Log", font=font(60, True), fill="#14191b")
    d.rounded_rectangle((32, 180, 608, 470), 18, fill="#ffffff", outline="#c3ccce", width=4)
    d.text((62, 205), "The power", font=font(92, True), fill="#14191b")
    d.text((62, 310), "is on", font=font(92, True), fill="#14191b")
    d.text((40, 520), "The last 7 days", font=font(44, True), fill="#14191b")
    d.rounded_rectangle((32, 590, 608, 960), 18, fill="#ffffff", outline="#c3ccce", width=4)
    for i, h in enumerate((36, 0, 250, 0, 90, 196, 0)):
        x = 62 + 76 * i
        d.rectangle((x, 900 - max(h, 5), x + 56, 900), fill="#a4322a" if h else "#dce2e3")
    d.text((40, 1010), "Every power cut", font=font(44, True), fill="#14191b")
    d.rounded_rectangle((32, 1080, 608, 1330), 18, fill="#ffffff", outline="#c3ccce", width=4)
    for i, (when, long) in enumerate((("Tue 21:33", "2 h 10"), ("Mon 22:43", "2 h 00"), ("Sat 16:43", "3 h 40"))):
        d.text((60, 1100 + 76 * i), when, font=font(44), fill="#14191b")
        d.text((580, 1100 + 76 * i), long, font=font(44, True), fill="#14191b", anchor="ra")
    return im


def power_log(ex):
    s = Scene()
    blue = rgb("#4f9dff")
    if ex:                                                   # the three things, side by side
        esp32(s, place((95, -10, 8.5), (0, 0, 90)))
        charger(s, (-104, -34, 0), -38)
        s.add(trimesh.creation.box(extents=(17, 10.5, 6.5)), DARK, place((-8, 42, 3.25), (0, 0, 90)))      # small plug
        s.add(trimesh.creation.box(extents=(4, 6.6, 2.0)), STEEL, place((-8, 52.5, 3.25), (0, 0, 90)), shadow=False)
        s.add(trimesh.creation.box(extents=(30, 16, 8)), DARK, place((-8, -62, 4), (0, 0, 90)))             # large plug
        s.add(trimesh.creation.box(extents=(12, 12, 4.5)), STEEL, place((-8, -83, 4), (0, 0, 90)), shadow=False)
        s.wire(curve((-8, 33, 2.2), (-8, -10, 2.2), (30, 10, 2.2), (26, -20, 2.2)) + curve((26, -20, 2.2), (22, -50, 2.2), (-8, -20, 2.2), (-8, -47, 2.2))[1:], DARK, 3.6)
        return s.render(eye=(0, -470, 420), target=(-6, -6, 8), fov=18.5)
    m = place((-52, -34, 8.5), (0, 0, 152))
    esp32(s, m, light=blue)
    socket = charger(s, (-82, 96, 0), 12)
    usb_cable(s, m, socket)
    s.slab(74, 154, 8.5, 10, (62, -8, 4.25), DARK, rot=(0, 0, -14))
    s.screen(66, 142, (62, -8, 8.6), power_page(), rot=(0, 0, -14))
    return s.render(eye=(40, -430, 330), target=(4, 12, 10), fov=24.5)


def call_bell(ex):
    s = Scene()
    red, black, yellow = rgb("#c8372d"), rgb("#2b2f31"), rgb("#e0b21c")
    if ex:                                                   # everything for both ends, side by side
        for x in (-118, -58):
            esp32(s, place((x, 6, 8.5), (0, 0, 90)))
        for x in (0, 34):
            buzzer(s, place((x, 4, 0)))
        for i, colour in enumerate((red, black, yellow, red, black, yellow)):
            x = 72 + 11 * i
            for y in (-38, 48):
                s.add(trimesh.creation.box(extents=(2.5, 14, 2.5)), DARK, place((x, y, 1.25)), shadow=False)
            s.wire([(x, -31, 1.25), (x, 41, 1.25)], colour, 1.5)
        return s.render(eye=(8, -480, 400), target=(8, 6, 8), fov=19)

    def unit(xyz, turn, ring):
        m = place((xyz[0], xyz[1], 19), (0, 0, turn))
        esp32(s, m, light=rgb("#4f9dff") if ring else None)
        b = place(pt(place((xyz[0], xyz[1], 0), (0, 0, turn)), (-4, -64, 0)), (0, 0, turn))
        buzzer(s, b)
        ends = buzzer_plugs(s, b)
        f = pt(place((0, 0, 0), (0, 0, turn)), (0, -1, 0))                # the way from the board to its buzzer
        jumper_leg(s, m, 14, -12.7, red, ends[2], (f[0] * 6, f[1] * 6))    # 3V3
        jumper_leg(s, m, 13, 12.7, black, ends[1], (f[0] * 6, f[1] * 6))   # GND
        jumper_leg(s, m, 8, 12.7, yellow, ends[0], (f[0] * 6, f[1] * 6))   # GPIO 26

    unit((-58, -6), 10, False)
    unit((62, 44), -12, True)
    for r in (44, 58, 72):                                   # the call going from one to the other
        arc = [(-56 + r * math.cos(a), -4 + r * math.sin(a), 1.3) for a in np.radians(np.linspace(3, 43, 14))]
        s.wire(arc, MADE, 2.6)
    return s.render(eye=(16, -400, 300), target=(2, -8, 10), fov=20.5)


# ---------------------------------------------------------------- projects that are one board and a page
OK_GREEN, BAD_RED, LINE, MUTED = "#1f6b52", "#a4322a", "#c3ccce", "#556064"


def phone_page(title, big, colour, *sections):
    """A phone page like the ones the boards serve: a title, one large line, then cards.
    A section is ("bars", heading, values 0..1, colours), ("rows", heading, [(left, right)]) or ("buttons", heading, [(left, label)])."""
    im = Image.new("RGB", (640, 1380), "#f6f8f8")
    d = ImageDraw.Draw(im)
    d.text((40, 70), title, font=font(60, True), fill="#14191b")
    y = 180
    d.rounded_rectangle((32, y, 608, y + 70 + 104 * len(big)), 18, fill="#ffffff", outline=LINE, width=4)
    for i, line in enumerate(big):
        d.text((62, y + 26 + 104 * i), line, font=font(84, True), fill=colour)
    y += 70 + 104 * len(big) + 50
    for kind, heading, rows, *more in sections:
        if y > 1250:
            break
        d.text((40, y), heading, font=font(44, True), fill="#14191b")
        y += 70
        if kind == "bars":
            d.rounded_rectangle((32, y, 608, y + 330), 18, fill="#ffffff", outline=LINE, width=4)
            step = 516 / len(rows)
            for i, v in enumerate(rows):
                x = 62 + step * i
                d.rectangle((x, y + 290 - max(v * 250, 5), x + step * 0.74, y + 290), fill=more[0][i] if more else BAD_RED)
            y += 330 + 50
            continue
        h = 76 * len(rows) + 30
        d.rounded_rectangle((32, y, 608, y + h), 18, fill="#ffffff", outline=LINE, width=4)
        for i, (left, right) in enumerate(rows):
            ry = y + 20 + 76 * i
            d.text((60, ry), left, font=font(44), fill="#14191b")
            if kind == "buttons":
                wide = d.textlength(right, font=font(38, True)) + 44
                d.rounded_rectangle((584 - wide, ry + 2, 584, ry + 60), 12, fill="#14191b")
                d.text((584 - wide / 2, ry + 31), right, font=font(38, True), fill="#ffffff", anchor="mm")
            else:
                d.text((580, ry), right, font=font(44, True), fill=BAD_RED if right.startswith("down") else OK_GREEN if right == "up" else "#14191b", anchor="ra")
        y += h + 50
    return im


def phone(s, xy, turn, image):
    s.slab(74, 154, 8.5, 10, (xy[0], xy[1], 4.25), DARK, rot=(0, 0, turn))
    s.screen(66, 142, (xy[0], xy[1], 8.6), image, rot=(0, 0, turn))


def three_things():
    return power_log(1)          # a charger, a cable and a board: the same three things for every one-board project


def board_on_charger(s, xy=(-52, -34), turn=152, plug=(-82, 96), plug_turn=12, light="#4f9dff"):
    m = place((xy[0], xy[1], 8.5), (0, 0, turn))
    esp32(s, m, light=rgb(light) if light else None)
    usb_cable(s, m, charger(s, (plug[0], plug[1], 0), plug_turn))
    return m


def router(s, xyz, turn=0, lights=("#35c46a", "#35c46a", "#35c46a")):
    """A home router: a flat white box with two aerials and a row of small lights on its front edge."""
    m = place(xyz, (0, 0, turn))
    s.add(extrude(rect(-62, -40, 62, 40).buffer(8, 10), 22), WHITE, m)
    for x in (-52, 52):
        s.add(trimesh.creation.cylinder(radius=4, height=86, sections=20), DARK, at(m, (x, 42, 50)))
        s.add(trimesh.creation.cylinder(radius=5.5, height=12, sections=20), DARK, at(m, (x, 42, 8)), shadow=False)
    for i, c in enumerate(lights):
        s.add(trimesh.creation.box(extents=(7, 3, 1.2)), rgb(c), at(m, (-30 + 14 * i, -40, 22.4)), shadow=False)
    return m


def tower(s, xyz, turn=0, on=True):
    """A desktop computer: a dark box with a power button that glows when it is on."""
    m = place(xyz, (0, 0, turn))
    s.add(trimesh.creation.box(extents=(74, 168, 158)), rgb("#2c3236"), at(m, (0, 0, 81)))
    for x in (-26, 26):
        s.add(trimesh.creation.box(extents=(12, 150, 3)), DARK, at(m, (x, 0, 1.5)), shadow=False)
    s.add(trimesh.creation.box(extents=(60, 1.2, 96)), rgb("#3a4146"), at(m, (0, -84.6, 62)), shadow=False)      # front grille
    s.add(trimesh.creation.cylinder(radius=7, height=1.6, sections=28), rgb("#35c46a") if on else rgb("#555c61"), at(m, (0, -84.8, 138), (90, 0, 0)), shadow=False)
    return m


def arcs(s, centre, radii, a0, a1, colour=None, z=1.3):
    for r in radii:
        s.wire([(centre[0] + r * math.cos(a), centre[1] + r * math.sin(a), z) for a in np.radians(np.linspace(a0, a1, 14))], MADE if colour is None else colour, 2.6)


def net_log(ex):
    if ex:
        return three_things()
    s = Scene()
    board_on_charger(s, light="#e0483c")
    router(s, (104, 150, 0), -10, lights=("#35c46a", "#35c46a", "#e0483c"))
    phone(s, (62, -22), -14, phone_page("Net Log", ["No internet", "for 12 min"], BAD_RED,
          ("bars", "The last 7 days", (0.1, 0, 0.55, 0.2, 0, 0.95, 0.3)), ("rows", "Every outage", [("Tue 21:33", "48 min"), ("Tue 14:02", "6 min"), ("Mon 09:15", "2 h 10")])))
    return s.render(eye=(40, -450, 350), target=(12, 34, 12), fov=27)


def speed_page():
    hours = (0.95, 0.98, 1, 0.97, 0.96, 0.99, 0.94, 0.97, 0.93, 0.95, 0.9, 0.92, 0.95, 0.94, 0.96, 0.93, 0.9, 0.88, 0.8, 0.34, 0.27, 0.3, 0.38, 0.86)
    return phone_page("Speed Log", ["4.1 Mbit/s"], BAD_RED,
                      ("bars", "By hour of the day", hours, [BAD_RED if h < 0.5 else OK_GREEN for h in hours]),
                      ("rows", "Slow and failed tests", [("Wed 21:40", "4.1 Mbit/s"), ("Wed 21:10", "3.7 Mbit/s"), ("Tue 22:10", "4.6 Mbit/s")]))


def speed_log(ex):
    if ex:
        return three_things()
    s = Scene()
    board_on_charger(s, light="#4f9dff")
    router(s, (104, 150, 0), -10)
    phone(s, (62, -22), -14, speed_page())
    return s.render(eye=(40, -450, 350), target=(12, 34, 12), fov=27)


def site_watch(ex):
    if ex:
        return three_things()
    s = Scene()
    board_on_charger(s, xy=(-58, -26), turn=160, light="#e0483c")
    phone(s, (52, -6), -10, phone_page("Site Watch", ["1 of 3", "is down"], BAD_RED,
          ("rows", "Addresses", [("My shop", "up"), ("Booking", "down 14 min"), ("Blog", "up")]), ("rows", "Outages", [("Booking  Sun", "22 min"), ("My shop  Fri", "4 min"), ("Blog  Wed", "1 h 05")])))
    for x, y, c in ((150, 60, "#35c46a"), (176, 4, "#e0483c"), (158, -52, "#35c46a")):      # the three addresses it asks
        s.cyl(26, 5, (x, y, 2.5), WHITE)
        s.cyl(13, 5.6, (x, y, 2.8), rgb(c), shadow=False)
    return s.render(eye=(60, -430, 330), target=(30, 14, 10), fov=25)


def wake_key(ex):
    if ex:
        return three_things()
    s = Scene()
    board_on_charger(s, xy=(-66, -40), turn=150, plug=(-112, 84), plug_turn=18)
    tower(s, (150, 210, 0), -16)
    arcs(s, (-66, -40), (56, 72, 88), 22, 58)
    phone(s, (50, -38), -12, phone_page("Wake Key", ["Sent to", "Desk PC"], OK_GREEN,
          ("buttons", "Computers", [("Desk PC", "Wake"), ("NAS", "Wake"), ("Media box", "Wake")]), ("rows", "Add a computer", [("Name", ""), ("Address", "")])))
    return s.render(eye=(30, -540, 430), target=(26, 62, 44), fov=28)


def air_map(ex):
    if ex:
        return three_things()
    s = Scene()
    board_on_charger(s, xy=(-56, -40), turn=150, plug=(-128, 60), plug_turn=30)
    router(s, (-34, 176, 0), 8)
    router(s, (146, 150, 0), -20)
    arcs(s, (-34, 130), (20, 34, 48), 232, 300, rgb("#8fa3a8"))
    arcs(s, (132, 106), (20, 34, 48), 215, 285, rgb("#8fa3a8"))
    grey, red, green = "#c3ccce", BAD_RED, OK_GREEN
    phone(s, (58, -34), -12, phone_page("Air Map", ["Move from", "6 to 11"], BAD_RED,
          ("bars", "Each channel", (0.5, 0.42, 0.34, 0.62, 0.86, 1.0, 0.84, 0.6, 0.3, 0.14, 0.06, 0.1, 0.12), [grey] * 5 + [red] + [grey] * 4 + [green] + [grey] * 2),
          ("rows", "Networks here", [("Flat 4B", "ch 6"), ("TP-Link_52", "ch 6"), ("Home", "ch 1")])))
    return s.render(eye=(40, -500, 390), target=(22, 46, 16), fov=28)


# ---------------------------------------------------------------- projects that are a Bluetooth keyboard
def laptop(s, xyz, turn, image, tilt=68):
    """An open laptop. `image` is what its screen shows. The hinge is at the back, +y."""
    m = place(xyz, (0, 0, turn))
    s.add(extrude(rect(-125, -85, 125, 85).buffer(6, 8), 9), SHELL, m)
    s.add(trimesh.creation.box(extents=(214, 88, 0.8)), rgb("#3a4146"), at(m, (0, 22, 9.4)), shadow=False)        # keys
    s.add(trimesh.creation.box(extents=(84, 46, 0.6)), rgb("#c3c9cb"), at(m, (0, -54, 9.3)), shadow=False)        # touchpad
    c, sn = math.cos(math.radians(tilt)), math.sin(math.radians(tilt))
    lid = extrude(rect(-125, -84, 125, 84).buffer(6, 8), 6)
    lid.apply_translation((0, 0, -3))
    s.add(lid, SHELL, at(m, (0, 91 + 90 * c, 9 + 90 * sn), (tilt, 0, 0)))
    v = np.array([[-118, -76, 0], [118, -76, 0], [118, 76, 0], [-118, 76, 0]], float)
    s.add(trimesh.Trimesh(v, [[0, 1, 2], [0, 2, 3]], process=False), WHITE, at(m, (0, 91 + 90 * c - 3.3 * sn, 9 + 90 * sn + 3.3 * c), (tilt, 0, 0)),
          shadow=False, uv=np.array([[0, 1], [1, 1], [1, 0], [0, 0]], float), tex=np.asarray(image.convert("RGB"), float) / 255)


def power_bank(s, xyz, turn=0):
    """A power bank lying flat. Returns the point of its USB socket, for a cable."""
    m = place(xyz, (0, 0, turn))
    s.add(extrude(rect(-30, -58, 30, 58).buffer(6, 8), 15), WHITE, m)
    for i in range(4):
        s.add(trimesh.creation.box(extents=(4, 4, 0.8)), rgb("#4f9dff") if i < 3 else rgb("#c3ccce"), at(m, (-12 + 8 * i, 40, 15.3)), shadow=False)
    s.add(trimesh.creation.box(extents=(13, 0.8, 5.5)), DARK, at(m, (0, -64.2, 8)), shadow=False)
    return pt(m, (0, -66, 8))


def screen_image(kind):
    im = Image.new("RGB", (944, 608), "#ffffff")
    d = ImageDraw.Draw(im)
    if kind == "slide":
        d.rectangle((0, 0, 944, 608), fill="#14191b")
        d.rectangle((60, 60, 884, 548), fill="#ffffff")
        d.text((110, 100), "Sales this year", font=font(64, True), fill="#14191b")
        for i, h in enumerate((120, 170, 150, 230, 290)):
            d.rectangle((130 + 140 * i, 500 - h, 230 + 140 * i, 500), fill=OK_GREEN if i == 4 else "#c3ccce")
        d.text((820, 490), "3 / 12", font=font(30), fill=MUTED, anchor="ra")
    elif kind == "type":
        d.rectangle((0, 0, 944, 70), fill="#e7ebec")
        d.text((40, 100), "New message", font=font(52, True), fill="#14191b")
        for i, (label, value) in enumerate((("To", "office@example.org"), ("Subject", "Invoice for December"))):
            d.text((40, 196 + 96 * i), label, font=font(30), fill=MUTED)
            d.rounded_rectangle((200, 180 + 96 * i, 900, 252 + 96 * i), 10, outline=LINE, width=3)
            d.text((222, 194 + 96 * i), value, font=font(34), fill="#14191b")
        d.rounded_rectangle((40, 384, 900, 570), 10, outline=OK_GREEN, width=4)
        d.text((62, 404), "Dear Sir or Madam,", font=font(34), fill="#14191b")
        d.text((62, 456), "please find the invoice attached.", font=font(34), fill="#14191b")
        d.rectangle((586, 458, 590, 500), fill="#14191b")
    else:
        d.rectangle((0, 0, 944, 70), fill="#e7ebec")
        d.text((60, 130), "Copying 1,204 files", font=font(58, True), fill="#14191b")
        d.text((60, 220), "About 3 hours left", font=font(36), fill=MUTED)
        d.rounded_rectangle((60, 320, 884, 380), 30, fill="#dce2e3")
        d.rounded_rectangle((60, 320, 420, 380), 30, fill=OK_GREEN)
        d.text((60, 420), "41 %", font=font(48, True), fill="#14191b")
    return im


def key_scene(kind, light, bank=True):
    s = Scene()
    laptop(s, (58, 96, 0), -10, screen_image(kind))
    m = place((-112, -52, 8.5), (0, 0, 118))
    esp32(s, m, light=rgb(light) if light else None)
    usb_cable(s, m, power_bank(s, (-150, 78, 0), 8) if bank else charger(s, (-150, 96, 0), 24))
    arcs(s, (-112, -52), (40, 54, 68), 8, 52, rgb("#2f6fd0"))
    return s.render(eye=(10, -560, 430), target=(0, 70, 46), fov=28)


def slide_key(ex):
    return three_things() if ex else key_scene("slide", "#4f9dff")


def type_key(ex):
    return three_things() if ex else key_scene("type", "#4f9dff", bank=False)


def stay_awake(ex):
    return three_things() if ex else key_scene("awake", "#35c46a", bank=False)


# ---------------------------------------------------------------- Tag Scan, Push Key, Clip Box
def tracker_tag(s, xy, colour=None):
    """A small round tracker, the size of a large coin."""
    s.cyl(32, 7, (xy[0], xy[1], 3.5), WHITE if colour is None else colour)
    s.cyl(20, 0.8, (xy[0], xy[1], 7.3), STEEL, shadow=False)


def tag_scan(ex):
    if ex:
        return three_things()
    s = Scene()
    m = place((-70, -52, 8.5), (0, 0, 150))
    esp32(s, m, light=rgb("#ff5a4f"))
    usb_cable(s, m, power_bank(s, (-118, 62, 0), 14))
    tracker_tag(s, (10, 150))
    arcs(s, (10, 150), (30, 44, 58), 205, 265, rgb("#2f6fd0"))
    tracker_tag(s, (150, 128), rgb("#3a4146"))
    phone(s, (64, -30), -12, phone_page("Tag Scan", ["1 tracker", "has stayed"], BAD_RED,
          ("rows", "Near you now", [("AirTag", "42 min"), ("Tile", "12 min")]),
          ("rows", "Heard earlier", [("SmartTag", "3 min")])))
    return s.render(eye=(40, -500, 390), target=(22, 40, 14), fov=28)


def push_key(ex):
    if ex:
        return three_things()
    s = Scene()
    board_on_charger(s, xy=(-56, -40), turn=150, plug=(-128, 60), plug_turn=30, light="#35c46a")
    arcs(s, (-56, -40), (46, 62, 78), 20, 70, rgb("#2f6fd0"))
    phone(s, (70, 2), -12, phone_page("Messages", ["Dinner", "is ready"], "#14191b",
          ("rows", "Earlier today", [("At the gate", "14:02"), ("Come down", "09:30")])))
    return s.render(eye=(40, -500, 390), target=(22, 30, 14), fov=27)


def clip_image():
    im = Image.new("RGB", (944, 608), "#f6f8f8")
    d = ImageDraw.Draw(im)
    d.text((60, 44), "Clip Box", font=font(46, True), fill="#14191b")
    d.rounded_rectangle((50, 130, 894, 330), 16, fill="#ffffff", outline=LINE, width=3)
    d.text((80, 156), "example.org/tickets?id=48213", font=font(36), fill="#14191b")
    d.text((80, 212), "just now", font=font(26), fill=MUTED)
    d.rounded_rectangle((80, 256, 220, 310), 10, fill="#14191b")
    d.text((150, 283), "Copy", font=font(28, True), fill="#ffffff", anchor="mm")
    d.rounded_rectangle((50, 350, 894, 500), 16, fill="#ffffff", outline=LINE, width=3)
    d.text((80, 376), "Meeting moved to 4 pm.", font=font(36), fill="#14191b")
    d.text((80, 432), "15 min ago", font=font(26), fill=MUTED)
    return im


def clip_box(ex):
    if ex:
        return three_things()
    s = Scene()
    laptop(s, (66, 104, 0), -8, clip_image())
    m = place((-118, -6, 8.5), (0, 0, 100))
    esp32(s, m, light=rgb("#4f9dff"))
    usb_cable(s, m, charger(s, (-150, 104, 0), 24))
    phone(s, (10, -78), 10, phone_page("Clip Box", ["In the box"], "#14191b",
          ("rows", "Newest first", [("example.org/tick…", "Copy"), ("Meeting moved…", "Copy")])))
    arcs(s, (-104, -20), (34, 48), 310, 360, rgb("#2f6fd0"))
    arcs(s, (-104, 0), (34, 48), 10, 60, rgb("#2f6fd0"))
    return s.render(eye=(10, -640, 500), target=(0, 56, 58), fov=30)


def luck_miner(ex):
    if ex:
        return three_things()
    s = Scene()
    board_on_charger(s, xy=(-58, -26), turn=160, light="#35c46a")
    phone(s, (56, -6), -10, phone_page("Luck Miner", ["41,280", "tries a second"], "#14191b",
          ("rows", "So far", [("Shares taken", "1"), ("Best try", "2.4"), ("A share needs", "1")]),
          ("rows", "One block takes about", [("444,000 million years", "")])))
    return s.render(eye=(60, -430, 330), target=(24, 14, 10), fov=25)


def find_image():
    """A laptop screen with a plain map: a few streets, one pin, and when the tag was heard."""
    im = Image.new("RGB", (944, 608), "#e9eef0")
    d = ImageDraw.Draw(im)
    for x0, y0, x1, y1, w in ((0, 150, 944, 230, 34), (0, 470, 944, 400, 26), (210, 0, 300, 608, 30), (640, 0, 600, 608, 22), (300, 230, 640, 420, 18)):
        d.line((x0, y0, x1, y1), fill="#ffffff", width=w)
    d.rounded_rectangle((36, 30, 470, 118), 14, fill="#ffffff", outline=LINE, width=3)
    d.text((60, 44), "Find Tag: my bike", font=font(34, True), fill="#14191b")
    d.text((60, 86), "heard 14:02, within 30 m", font=font(22), fill=MUTED)
    d.ellipse((470, 250, 600, 380), fill="#cfe0f5", outline="#2f6fd0", width=4)
    d.ellipse((519, 299, 551, 331), fill="#0b5cab")
    return im


def find_tag(ex):
    if ex:
        return three_things()
    s = Scene()
    laptop(s, (70, 104, 0), -8, find_image())
    m = place((-112, -30, 8.5), (0, 0, 120))
    esp32(s, m, light=rgb("#35c46a"))
    usb_cable(s, m, power_bank(s, (-160, 80, 0), 20))
    arcs(s, (-104, -40), (34, 50, 66), 300, 360, rgb("#2f6fd0"))
    phone(s, (30, -84), 14, phone_page("Any iPhone near it", ["shows", "nothing"], "#14191b",
          ("rows", "Out of sight, it", [("hears the tag", ""), ("reports where, sealed", "")])))
    return s.render(eye=(10, -640, 500), target=(0, 50, 58), fov=30)


# ---------------------------------------------------------------- parts for the projects with a relay
GREEN, SOIL, CLAY, TUBE, ORANGE = rgb("#3f8f5a"), rgb("#4a3628"), rgb("#b5653a"), rgb("#cdd6da"), rgb("#e8792b")


def relay(s, m):
    """A relay module. Three pins at -x, three screws at +x. Returns the ends for the plugs and the screws."""
    s.add(trimesh.creation.box(extents=(50, 26, 1.6)), rgb("#1f3d6b"), at(m, (0, 0, 3.3)))
    s.add(trimesh.creation.box(extents=(19, 15.5, 15.5)), BLUE, at(m, (2, 0, 11.85)))
    s.add(trimesh.creation.box(extents=(8, 15.5, 10)), GREEN, at(m, (19.5, 0, 9.1)))
    plugs, screws = [], []
    for i in (-1, 0, 1):
        s.add(trimesh.creation.cylinder(radius=1.5, height=0.5, sections=14), STEEL, at(m, (19.5, 5.08 * i, 14.3)), shadow=False)
        screws.append(pt(m, (25, 5.08 * i, 8)))
        s.add(trimesh.creation.box(extents=(7, 0.64, 0.64)), rgb("#c9a94a"), at(m, (-26, 2.54 * i, 5.35)), shadow=False)
        s.add(trimesh.creation.box(extents=(14, 2.5, 2.5)), DARK, at(m, (-31, 2.54 * i, 5.35)), shadow=False)
        plugs.append(pt(m, (-38, 2.54 * i, 5.35)))
    s.add(trimesh.creation.box(extents=(1.8, 1.0, 0.7)), rgb("#35c46a"), at(m, (-14, 8, 4.45)), shadow=False)
    return plugs, screws


def lever(s, xy, turn=0):
    """A lever connector with three holes. Returns a point in front of its holes."""
    m = place((xy[0], xy[1], 0), (0, 0, turn))
    s.add(trimesh.creation.box(extents=(17, 19, 8.5)), rgb("#dfe4e6"), at(m, (0, 0, 4.25)))
    for i in (-1, 0, 1):
        s.add(trimesh.creation.box(extents=(4, 12, 2.4)), ORANGE, at(m, (5.4 * i, 2.5, 9.6)), shadow=False)
    return [pt(m, (5.4 * i, -9.5, 3.5)) for i in (-1, 0, 1)]


def soil_sensor(s, m):
    """A soil sensor: a long thin board. `m` is the middle of its lower end; it points up along z."""
    s.add(trimesh.creation.box(extents=(23, 1.6, 68)), DARK, at(m, (0, 0, 34)))
    s.add(trimesh.creation.box(extents=(23, 1.6, 30)), rgb("#2b3336"), at(m, (0, 0, 83)))
    s.add(trimesh.creation.box(extents=(10, 5, 6)), WHITE, at(m, (0, -2.5, 93)), shadow=False)
    return pt(m, (0, -4, 96))


def pump_part(s, m):
    s.add(trimesh.creation.cylinder(radius=12, height=33, sections=40), WHITE, at(m, (0, 0, 16.5)))
    s.add(trimesh.creation.cylinder(radius=3.8, height=14, sections=20), WHITE, at(m, (17, 0, 27), (0, 90, 0)))


def pot(s, xy, sensor=True):
    x, y = xy
    s.cyl(96, 70, (x, y, 35), CLAY)
    s.cyl(104, 9, (x, y, 70.5), CLAY)
    s.cyl(88, 2, (x, y, 75.5), SOIL, shadow=False)
    s.cyl(4, 70, (x - 8, y + 6, 110), GREEN)
    for dx, dy, dz, r in ((-8, 6, 150, 17), (-26, 0, 128, 13), (8, 16, 132, 13), (-4, -10, 122, 11)):
        ball = trimesh.creation.icosphere(2, r)
        ball.apply_scale((1, 1, 0.55))
        s.add(ball, GREEN, place((x + dx, y + dy, dz)))
    return soil_sensor(s, place((x + 24, y - 14, 30))) if sensor else None


def jar(s, xy):
    x, y = xy
    pump_part(s, place((x, y, 3)))
    s.cyl(70, 52, (x, y, 28), rgb("#8fc4e8"), alpha=0.45)                     # the water
    s.cyl(76, 88, (x, y, 44), rgb("#dfeaf0"), alpha=0.25)                     # the glass
    return (x + 22, y, 30)


def plant_page():
    return phone_page("Plant Water", ["Soil: 48 %"], "#14191b",
                      ("rows", "Fine", [("Waters below", "35 %"), ("Pump runs", "5 seconds")]),
                      ("rows", "Waterings", [("6 hours ago", "at 34 %"), ("yesterday", "at 33 %")]))


def plant_water(ex):
    s = Scene()
    red, black, yellow, orange = rgb("#c8372d"), rgb("#2b2f31"), rgb("#e0b21c"), ORANGE
    if ex:                                                   # everything to buy, side by side
        esp32(s, place((-150, 10, 8.5), (0, 0, 90)))
        s.add(trimesh.creation.box(extents=(23, 98, 1.6)), DARK, place((-100, 10, 0.8)))
        s.add(trimesh.creation.box(extents=(10, 6, 5)), WHITE, place((-100, 56, 3.5)), shadow=False)
        relay(s, place((-50, 10, 0), (0, 0, 90)))
        pump_part(s, place((2, 0, 0)))
        ring = [(52 + 26 * math.cos(a), 8 + 26 * math.sin(a), 3) for a in np.radians(np.linspace(0, 340, 40))]
        s.wire(ring, TUBE, 6)
        for i in range(2):
            lever(s, (104 + 26 * i, 8), 0)
        for i, colour in enumerate((red, black, yellow, red, black, orange)):
            x = 152 + 9 * i
            for y in (-34, 52):
                s.add(trimesh.creation.box(extents=(2.5, 14, 2.5)), DARK, place((x, y, 1.25)), shadow=False)
            s.wire([(x, -27, 1.25), (x, 45, 1.25)], colour, 1.5)
        return s.render(eye=(14, -560, 470), target=(14, 8, 8), fov=24)

    m = place((-92, -52, 19), (0, 0, 8))
    esp32(s, m, light=rgb("#35c46a"))
    usb_cable(s, m, charger(s, (-196, 40, 0), 20))
    top = pot(s, (104, 96))
    out = jar(s, (-28, 122))
    s.wire(curve(out, (out[0] + 30, out[1], 110), (104 - 40, 96, 130), (104 - 18, 96 - 6, 80), 20), TUBE, 6)    # the tube, from the pump to the pot
    plugs, screws = relay(s, place((34, -44, 0), (0, 0, 0)))
    a, b = lever(s, (-30, -112), 180), lever(s, (2, -112), 180)
    for k, y, colour, dx, lean in ((3, 12.7, yellow, -2.5, (0, 8)), (14, -12.7, red, 0, (4, -8)), (13, -12.7, black, 2.5, (4, -8))):
        foot = (top[0] + dx * 2, top[1] - 52, 2)                                       # on the table, in front of the pot
        jumper_leg(s, m, k, y, colour, foot, lean)
        s.wire(curve(foot, (foot[0], foot[1] - 6, 96), (top[0] + dx, top[1] - 26, top[2] + 22), (top[0] + dx, top[1], top[2]), 14), colour, 1.5)
    jumper_leg(s, m, 8, 12.7, orange, plugs[2], (4, 8))                                # GPIO 26 to IN
    jumper_leg(s, m, 14, 12.7, red, a[0], (6, 6))                                      # VIN to connector A
    jumper_leg(s, m, 13, 12.7, black, b[0], (6, 6))                                    # GND to connector B
    s.wire(curve(a[1], (a[1][0], a[1][1] + 22, 2), (plugs[0][0] - 20, plugs[0][1], 4), plugs[0], 12), red, 1.5)
    s.wire(curve(b[1], (b[1][0], b[1][1] + 26, 2), (plugs[1][0] - 26, plugs[1][1], 4), plugs[1], 12), black, 1.5)
    s.wire(curve(a[2], (a[2][0] + 10, a[2][1] + 40, 2), (screws[1][0] + 40, screws[1][1] - 30, 4), screws[1], 14), red, 1.5)
    s.wire(curve(screws[2], (screws[2][0] + 40, screws[2][1] + 30, 4), (-28 + 60, 122 - 60, 2), (-28 + 10, 122 - 30, 6), 14), red, 1.5)     # relay to the pump
    s.wire(curve(b[2], (b[2][0] + 30, b[2][1] + 60, 2), (-28 - 10, 122 - 90, 2), (-28 - 6, 122 - 30, 6), 14), black, 1.5)                   # connector B to the pump
    phone(s, (150, -74), -14, plant_page())
    return s.render(eye=(30, -620, 480), target=(10, 20, 30), fov=28)


def switch_page():
    return phone_page("Time Switch", ["On"], "#1f6b52",
                      ("rows", "Next: off in 3 h 18 min", [("18:00 on", "every day"), ("23:00 off", "every day")]))


def time_switch(ex):
    s = Scene()
    red, black, yellow = rgb("#c8372d"), rgb("#2b2f31"), rgb("#e0b21c")
    if ex:                                                   # the three things to buy
        esp32(s, place((-70, 4, 8.5), (0, 0, 90)))
        relay(s, place((0, 4, 0), (0, 0, 90)))
        for i, colour in enumerate((red, black, yellow)):
            x = 58 + 10 * i
            for y in (-32, 50):
                s.add(trimesh.creation.box(extents=(2.5, 14, 2.5)), DARK, place((x, y, 1.25)), shadow=False)
            s.wire([(x, -25, 1.25), (x, 43, 1.25)], colour, 1.5)
        return s.render(eye=(0, -400, 340), target=(0, 6, 8), fov=20)

    m = place((-112, -40, 19), (0, 0, 8))
    esp32(s, m, light=rgb("#35c46a"))
    usb_cable(s, m, charger(s, (-205, 50, 0), 20))
    plugs, screws = relay(s, place((14, -34, 0)))
    jumper_leg(s, m, 8, 12.7, yellow, plugs[2], (4, 8))                               # GPIO 26 to IN
    jumper_leg(s, m, 14, 12.7, red, plugs[0], (6, 6))                                 # VIN to VCC
    jumper_leg(s, m, 13, 12.7, black, plugs[1], (6, 6))                               # GND
    s.add(extrude(rect(-24, -17, 24, 17).buffer(3, 8), 28), DARK, place((-70, 118, 0)))                     # the thing's own power adapter
    s.add(trimesh.creation.box(extents=(176, 11, 1.6)), WHITE, place((132, 124, 0.8)))                      # a strip of lights
    for i in range(8):
        s.add(trimesh.creation.box(extents=(6, 6, 2.2)), rgb("#ffd24a"), place((56 + 21.5 * i, 124, 2.7)), shadow=False)
    s.wire([(-45, 124, 2), (0, 128, 2), (44, 127, 2)], black, 2.2)                                          # one wire goes straight through
    s.wire(curve((-45, 112, 2), (-10, 100, 2), (screws[1][0] + 46, screws[1][1] + 6, 4), screws[1], 16), red, 2.2)     # the other one is cut: adapter to COM
    s.wire(curve(screws[2], (screws[2][0] + 60, screws[2][1] + 30, 4), (30, 96, 2), (44, 121, 2), 16), red, 2.2)      # NO to the lights
    phone(s, (150, -74), -14, switch_page())
    return s.render(eye=(30, -620, 480), target=(10, 20, 30), fov=28)


# ---------------------------------------------------------------- the two projects that listen to Bluetooth
def lcd(big, small):
    im = Image.new("RGB", (480, 300), "#cfd8c8")
    d = ImageDraw.Draw(im)
    d.text((240, 122), big, font=font(150, True), fill="#20262a", anchor="mm")
    d.text((240, 244), small, font=font(58, True), fill="#20262a", anchor="mm")
    return im


def thermometer(s, xy, turn, big="23.5", small="55 %"):
    """A small square Bluetooth thermometer with a screen, lying on its back."""
    s.slab(43, 43, 12, 9, (xy[0], xy[1], 6), WHITE, rot=(0, 0, turn))
    s.screen(33, 21, (xy[0], xy[1], 12.1), lcd(big, small), rot=(0, 0, turn))


def key_tag(s, xy, turn=0, colour=None):
    """A cheap Bluetooth key tag: a flat drop with a button, on a key ring."""
    c = rgb("#2f6fd0") if colour is None else colour
    s.slab(30, 40, 7, 14, (xy[0], xy[1], 3.5), c, rot=(0, 0, turn))
    s.cyl(11, 0.8, (xy[0], xy[1], 7.3), WHITE, shadow=False)
    a = math.radians(turn + 90)
    cx, cy = xy[0] + 30 * math.cos(a), xy[1] + 30 * math.sin(a)
    s.wire([(cx + 12 * math.cos(t), cy + 12 * math.sin(t), 1.2) for t in np.radians(np.linspace(0, 360, 28))], STEEL, 2.2)


def things_plus(extra):
    """The charger, the cable and the board, with one more thing to their right."""
    s = Scene()
    dx = -42
    esp32(s, place((95 + dx, -10, 8.5), (0, 0, 90)))
    charger(s, (-104 + dx, -34, 0), -38)
    s.add(trimesh.creation.box(extents=(17, 10.5, 6.5)), DARK, place((-8 + dx, 42, 3.25), (0, 0, 90)))
    s.add(trimesh.creation.box(extents=(4, 6.6, 2.0)), STEEL, place((-8 + dx, 52.5, 3.25), (0, 0, 90)), shadow=False)
    s.add(trimesh.creation.box(extents=(30, 16, 8)), DARK, place((-8 + dx, -62, 4), (0, 0, 90)))
    s.add(trimesh.creation.box(extents=(12, 12, 4.5)), STEEL, place((-8 + dx, -83, 4), (0, 0, 90)), shadow=False)
    s.wire(curve((-8 + dx, 33, 2.2), (-8 + dx, -10, 2.2), (30 + dx, 10, 2.2), (26 + dx, -20, 2.2)) + curve((26 + dx, -20, 2.2), (22 + dx, -50, 2.2), (-8 + dx, -20, 2.2), (-8 + dx, -47, 2.2))[1:], DARK, 3.6)
    extra(s, (136, -10))
    return s.render(eye=(0, -520, 470), target=(-4, -6, 8), fov=20.5)


def blue_bridge(ex):
    if ex:
        return things_plus(lambda s, xy: thermometer(s, xy, 0))
    s = Scene()
    board_on_charger(s, xy=(-62, -34), turn=155, plug=(-130, 60), plug_turn=28, light="#35c46a")
    thermometer(s, (-14, 128), 10)
    arcs(s, (-14, 128), (40, 54, 68), 225, 275, rgb("#2f6fd0"))
    thermometer(s, (120, 140), -12, "31.1", "71 %")
    arcs(s, (120, 140), (40, 54, 68), 195, 235, rgb("#2f6fd0"))
    phone(s, (70, -22), -10, phone_page("Blue Bridge", ["23.5 °C"], "#14191b",
          ("rows", "Bedroom", [("Humidity", "55 %"), ("Battery", "90 %")]),
          ("rows", "Balcony", [("31.1 °C", "71 %")])))
    return s.render(eye=(40, -500, 390), target=(22, 40, 14), fov=28)


def room_tell(ex):
    if ex:
        return things_plus(lambda s, xy: key_tag(s, (xy[0], xy[1] - 12)))
    s = Scene()
    s.add(trimesh.creation.box(extents=(7, 150, 62)), WHITE, place((6, 150, 31), (0, 0, 0)))           # the wall between two rooms
    board_on_charger(s, xy=(-112, 96), turn=170, plug=(-168, 176), plug_turn=20, light=None)           # the kitchen board hears it faintly
    board_on_charger(s, xy=(112, 110), turn=10, plug=(176, 186), plug_turn=-20, light="#35c46a")       # the bedroom board hears it loud
    key_tag(s, (86, 26), 24)
    arcs(s, (86, 26), (36, 50, 64), 50, 110, rgb("#2f6fd0"))
    phone(s, (-34, -60), 8, phone_page("Room Tell", ["Bedroom"], "#14191b",
          ("rows", "Keys are heard by", [("Bedroom", "loud"), ("Kitchen", "faint")]),
          ("rows", "Also", [("School bag", "Kitchen"), ("Bike", "not heard")])))
    return s.render(eye=(10, -600, 470), target=(0, 56, 22), fov=29)


# ---------------------------------------------------------------- the two bench tools
def side_pins(s, m, n, colours):
    """A row of n pins sticking out of the -x edge of a board at `m`, with a plug pushed on each. Returns the wire ends."""
    ends = []
    for i in range(n):
        y = 2.54 * (i - (n - 1) / 2)
        s.add(trimesh.creation.box(extents=(7, 0.64, 0.64)), rgb("#c9a94a"), at(m, (-3.5, y, 3.2)), shadow=False)
        if colours[i] is not None:
            s.add(trimesh.creation.box(extents=(14, 2.5, 2.5)), DARK, at(m, (-9, y, 3.2)), shadow=False)
        ends.append(pt(m, (-16, y, 3.2)))
    return ends


def small_module(s, m, n=4):
    """A small sensor board, the thing under test: a purple board with a chip and a row of pins on one edge."""
    s.add(trimesh.creation.box(extents=(30, 22, 1.6)), rgb("#5a3f8f"), at(m, (15, 0, 3.2)))
    s.add(trimesh.creation.box(extents=(9, 9, 1.6)), DARK, at(m, (18, 0, 4.8)), shadow=False)
    s.add(trimesh.creation.box(extents=(4, 6, 1.2)), STEEL, at(m, (7, 5, 4.6)), shadow=False)
    return side_pins(s, m, n, [1] * n)


def small_computer(s, m):
    """A single-board computer, the other device: a green board with sockets and a double row of pins along one edge."""
    s.add(trimesh.creation.box(extents=(85, 56, 1.6)), rgb("#1f7a4c"), at(m, (0, 0, 3.2)))
    for y in (-16, 4):
        s.add(trimesh.creation.box(extents=(17, 14, 15)), STEEL, at(m, (35, y, 11.5)))
    s.add(trimesh.creation.box(extents=(14, 14, 2.4)), DARK, at(m, (-8, 2, 5.2)), shadow=False)
    s.add(trimesh.creation.box(extents=(11, 11, 1.6)), STEEL, at(m, (-8, 2, 7.2)), shadow=False)
    s.add(trimesh.creation.box(extents=(51, 5, 2.5)), DARK, at(m, (-8, 24, 5.25)), shadow=False)
    ends = []
    for k in range(20):
        for row in (22.7, 25.3):
            s.add(trimesh.creation.box(extents=(0.64, 0.64, 6)), rgb("#c9a94a"), at(m, (-32.1 + 2.54 * k, row, 9.5)), shadow=False)
    for k in (2, 3, 4):                                               # three plugs, pushed on from above
        s.add(trimesh.creation.box(extents=(2.5, 2.5, 14)), DARK, at(m, (-32.1 + 2.54 * k, 25.3, 14)), shadow=False)
        ends.append(pt(m, (-32.1 + 2.54 * k, 25.3, 21)))
    return ends


def scope_page():
    im = Image.new("RGB", (640, 1380), "#f6f8f8")
    d = ImageDraw.Draw(im)
    d.text((40, 70), "Wire Scope", font=font(60, True), fill="#14191b")
    d.rounded_rectangle((32, 180, 608, 800), 18, fill="#ffffff", outline=LINE, width=4)
    d.text((62, 206), "100 ms, 338 changes", font=font(40), fill="#556064")
    for row, name in enumerate(("1", "2", "3")):
        top = 300 + 160 * row
        d.text((62, top + 28), name, font=font(48, True), fill="#556064")
        hi, lo, x0, x1 = top + 10, top + 100, 120, 580
        pts = [(x0, lo)]
        if row == 0:                                                  # a clock
            for i in range(12):
                a = x0 + (x1 - x0) * i / 12
                pts += [(a, lo), (a, hi), (a + 10, hi), (a + 10, lo)]
        elif row == 1:                                                # a text: two bursts on a wire that rests high
            pts = [(x0, hi)]
            for start in (150, 380):
                for i, w in enumerate((10, 6, 14, 8, 6, 12, 8, 10, 6, 14, 8)):
                    a = start + sum((10, 6, 14, 8, 6, 12, 8, 10, 6, 14, 8)[:i])
                    pts += [(a, lo if i % 2 == 0 else hi), (a + w, lo if i % 2 == 0 else hi)] if i else [(a, hi), (a, lo), (a + w, lo)]
                pts += [(pts[-1][0], hi)]
        else:                                                         # one step
            pts += [(410, lo), (410, hi)]
        pts.append((x1, pts[-1][1]))
        d.line(pts, fill="#14191b", width=5, joint="curve")
    d.text((40, 850), "Channel 2 as text", font=font(44, True), fill="#14191b")
    d.rounded_rectangle((32, 920, 608, 1090), 18, fill="#ffffff", outline=LINE, width=4)
    d.text((62, 960), "Wire Scope", font=font(64, True), fill="#14191b")
    d.rounded_rectangle((32, 1150, 608, 1250), 18, fill="#14191b")
    d.text((320, 1200), "Capture", font=font(48, True), fill="#ffffff", anchor="mm")
    return im


def terminal_page():
    im = Image.new("RGB", (640, 1380), "#f6f8f8")
    d = ImageDraw.Draw(im)
    d.text((40, 70), "Air Serial", font=font(60, True), fill="#14191b")
    d.rounded_rectangle((32, 180, 608, 980), 18, fill="#14191b")
    for i, line in enumerate(("boot: version 2.1", "sensor: found", "net: joined", "ready", "> status", "temp 23.4 C", "fan 40 %", "> ")):
        d.text((60, 214 + 84 * i), line, font=font(46), fill="#e9eef0")
    d.rectangle((108, 214 + 84 * 7 + 4, 134, 214 + 84 * 7 + 54), fill="#e9eef0")
    d.rounded_rectangle((32, 1040, 608, 1140), 18, fill="#ffffff", outline=LINE, width=4)
    d.text((62, 1066), "status", font=font(46), fill="#14191b")
    d.rounded_rectangle((32, 1190, 240, 1290), 18, fill="#14191b")
    d.text((136, 1240), "Send", font=font(48, True), fill="#ffffff", anchor="mm")
    return im


def loose_wires(s, x0, colours, y=(-25, 43)):
    for i, colour in enumerate(colours):
        x = x0 + 10 * i
        for end in (y[0] - 7, y[1] + 7):
            s.add(trimesh.creation.box(extents=(2.5, 14, 2.5)), DARK, place((x, end, 1.25)), shadow=False)
        s.wire([(x, y[0], 1.25), (x, y[1], 1.25)], colour, 1.5)


WIRE = {"red": "#c8372d", "black": "#2b2f31", "yellow": "#e0b21c", "green": "#2f9a4c", "blue": "#2f6fd0", "orange": "#e07a1c"}


def wire_scope(ex):
    s = Scene()
    c = {k: rgb(v) for k, v in WIRE.items()}
    if ex:                                                   # the two things to buy
        esp32(s, place((-52, 4, 8.5), (0, 0, 90)))
        loose_wires(s, 8, (c["black"], c["yellow"], c["green"], c["blue"], c["orange"], c["red"]))
        return s.render(eye=(0, -400, 340), target=(6, 6, 8), fov=20)
    m = place((-104, -30, 19), (0, 0, 6))
    esp32(s, m, light=rgb("#4f9dff"))
    usb_cable(s, m, charger(s, (-200, 60, 0), 20))
    ends = small_module(s, place((-2, 96, 0), (0, 0, -90)))
    jumper_leg(s, m, 13, 12.7, c["black"], ends[0], (4, 8))                           # GND
    jumper_leg(s, m, 9, 12.7, c["yellow"], ends[1], (4, 8))
    jumper_leg(s, m, 7, 12.7, c["green"], ends[2], (4, 8))
    jumper_leg(s, m, 5, 12.7, c["blue"], ends[3], (4, 8))
    phone(s, (124, -40), -12, scope_page())
    return s.render(eye=(30, -600, 460), target=(10, 22, 26), fov=28)


def air_serial(ex):
    s = Scene()
    c = {k: rgb(v) for k, v in WIRE.items()}
    if ex:
        esp32(s, place((-52, 4, 8.5), (0, 0, 90)))
        loose_wires(s, 22, (c["black"], c["yellow"], c["green"]))
        return s.render(eye=(0, -400, 340), target=(-6, 6, 8), fov=20)
    m = place((-112, -44, 19), (0, 0, 6))
    esp32(s, m, light=rgb("#35c46a"))
    usb_cable(s, m, charger(s, (-206, 44, 0), 20))
    ends = small_computer(s, place((-36, 108, 0), (0, 0, 180)))
    for k, colour, end in ((13, "black", ends[0]), (9, "yellow", ends[1]), (10, "green", ends[2])):
        a = pt(m, (pin_x(k), 12.7, -16.5))
        s.add(trimesh.creation.box(extents=(2.5, 2.5, 14)), DARK, at(m, (pin_x(k), 12.7, -9.5)), shadow=False)
        s.wire(curve(a, (a[0], a[1] + 6, 1.0), (a[0] + 4, a[1] + 26, 1.2), (a[0] + 6, a[1] + 34, 1.4), 8)[:-1]
               + curve((a[0] + 6, a[1] + 34, 1.4), (a[0] + 12, a[1] + 60, 2), (end[0], end[1] - 4, end[2] + 34), end, 16), c[colour], 1.5)
    phone(s, (126, -46), -12, terminal_page())
    return s.render(eye=(30, -620, 480), target=(8, 24, 28), fov=28)


def chat_page(mine_first):
    im = Image.new("RGB", (640, 1380), "#f6f8f8")
    d = ImageDraw.Draw(im)
    d.text((40, 70), "Far Chat", font=font(60, True), fill="#14191b")
    d.rounded_rectangle((32, 170, 608, 270), 18, fill="#ffffff", outline=LINE, width=4)
    d.text((60, 196), "1 other board in reach", font=font(40), fill=MUTED)
    talk = [("Mina", "Power is back", "on our side."), ("Tanu", "Good. Is the", "water still rising?"), ("Mina", "No. It is going", "down now.")]
    y = 320
    for i, (who, one, two) in enumerate(talk):
        mine = (i % 2 == 0) == mine_first
        wide = max(d.textlength(one, font=font(46)), d.textlength(two, font=font(46))) + 60
        x = 608 - wide if mine else 32
        d.rounded_rectangle((x, y, x + wide, y + 236), 30, fill="#14191b" if mine else "#ffffff", outline=None if mine else LINE, width=4)
        ink = "#ffffff" if mine else "#14191b"
        d.text((x + 30, y + 22), "You" if mine else who, font=font(36, True), fill=ink)
        d.text((x + 30, y + 78), one, font=font(46), fill=ink)
        d.text((x + 30, y + 140), two, font=font(46), fill=ink)
        y += 270
    d.rounded_rectangle((32, 1150, 608, 1250), 18, fill="#ffffff", outline=LINE, width=4)
    d.text((62, 1178), "Message", font=font(44), fill=MUTED)
    d.rounded_rectangle((32, 1280, 240, 1372), 18, fill="#14191b")
    d.text((136, 1326), "Send", font=font(46, True), fill="#ffffff", anchor="mm")
    return im


def far_chat(ex):
    s = Scene()
    if ex:                                                   # what you buy: two boards
        for x in (-34, 34):
            esp32(s, place((x, 4, 8.5), (0, 0, 90)))
        return s.render(eye=(0, -400, 340), target=(0, 6, 8), fov=17)
    for xy, turn, bank, bank_turn, ph, mine in (((-176, 8), 172, (-262, 96), 12, (-78, -92), True), ((150, 70), 8, (262, 132), 196, (8, 126), False)):
        m = place((xy[0], xy[1], 8.5), (0, 0, turn))
        esp32(s, m, light=rgb("#4f9dff"))
        usb_cable(s, m, power_bank(s, (bank[0], bank[1], 0), bank_turn))
        phone(s, ph, -8 if mine else 6, chat_page(mine))
    arcs(s, (-176, 8), (52, 68, 84), -4, 30)
    arcs(s, (150, 70), (52, 68, 84), 176, 210)
    return s.render(eye=(0, -700, 560), target=(0, 30, 10), fov=29)


def glow_page():
    im = Image.new("RGB", (640, 1380), "#f6f8f8")
    d = ImageDraw.Draw(im)
    d.text((40, 70), "Glow Strip", font=font(60, True), fill="#14191b")
    d.rounded_rectangle((32, 180, 608, 470), 18, fill="#ffffff", outline=LINE, width=4)
    d.text((62, 204), "On", font=font(84, True), fill="#14191b")
    d.text((62, 310), "30 lights", font=font(40), fill=MUTED)
    d.rounded_rectangle((62, 372, 200, 446), 12, fill="#14191b")
    d.text((131, 409), "On", font=font(40, True), fill="#ffffff", anchor="mm")
    d.rounded_rectangle((220, 372, 358, 446), 12, fill="#ffffff", outline=LINE, width=4)
    d.text((289, 409), "Off", font=font(40, True), fill="#14191b", anchor="mm")
    d.text((40, 520), "Colour", font=font(44, True), fill="#14191b")
    d.rounded_rectangle((32, 590, 608, 920), 18, fill="#ffffff", outline=LINE, width=4)
    for i, colour in enumerate(("#ff9329", "#ffffff", "#ff2a12", "#ffd400", "#22dd33", "#00c8ff", "#2244ff", "#b040ff")):
        x, y = 104 + 144 * (i % 4), 672 + 124 * (i // 4)
        if i == 0:
            d.ellipse((x - 54, y - 54, x + 54, y + 54), outline="#14191b", width=7)
        d.ellipse((x - 42, y - 42, x + 42, y + 42), fill=colour, outline=LINE, width=4)
    d.text((62, 862), "Brightness 40", font=font(36), fill=MUTED)
    d.text((40, 970), "Wake-up light", font=font(44, True), fill="#14191b")
    d.rounded_rectangle((32, 1040, 608, 1240), 18, fill="#ffffff", outline=LINE, width=4)
    d.text((62, 1066), "06:30", font=font(64, True), fill="#14191b")
    d.text((62, 1156), "Monday to Friday", font=font(40), fill=MUTED)
    return im


def light_strip(s, start, end, n, colours=None, plug=True):
    """A strip of lights lying flat from `start` to `end`. Returns where the three wires go in, at `start`."""
    a, b = np.array(start, float), np.array(end, float)
    turn = math.degrees(math.atan2(b[1] - a[1], b[0] - a[0]))
    long = float(np.linalg.norm(b - a))
    m = place(((a[0] + b[0]) / 2, (a[1] + b[1]) / 2, 0), (0, 0, turn))
    s.add(trimesh.creation.box(extents=(long, 10, 1.0)), WHITE, at(m, (0, 0, 0.5)))
    for i in range(n):
        x = -long / 2 + long * (i + 0.5) / n
        colour = rgb(colours[i % len(colours)]) if colours else rgb("#e8ecec")
        if colours:
            s.add(trimesh.creation.cylinder(radius=9.5, height=0.3, sections=24), colour, at(m, (x, 0, 1.15)), alpha=0.35, shadow=False)
        s.add(trimesh.creation.box(extents=(5, 5, 1.6)), colour, at(m, (x, 0, 1.8)), shadow=False)
        s.add(trimesh.creation.box(extents=(1.6, 8.6, 0.25)), rgb("#c9a94a"), at(m, (x + long / n / 2 - 0.9, 0, 1.1)), shadow=False)
    if not plug:
        return []
    s.add(trimesh.creation.box(extents=(11, 9, 6)), WHITE, at(m, (-long / 2 - 30, 0, 3)))                 # the plug on its short tail
    ends = []
    for i, colour in enumerate(("red", "green", "white")):
        y = -2.6 + 2.6 * i
        s.wire([pt(m, (-long / 2, y, 1.2)), pt(m, (-long / 2 - 12, y, 2.0)), pt(m, (-long / 2 - 25, y, 3))], rgb(WIRE.get(colour, "#f1f3f3")), 1.3)
        ends.append(pt(m, (-long / 2 - 36, y, 3)))
    return ends


def glow_strip(ex):
    s = Scene()
    c = {k: rgb(v) for k, v in WIRE.items()}
    if ex:
        esp32(s, place((-88, 4, 8.5), (0, 0, 90)))
        loose_wires(s, -40, (c["red"], c["green"], c["black"]))
        light_strip(s, (30, -32), (30, 60), 3)
        return s.render(eye=(-20, -400, 340), target=(-24, 6, 8), fov=20)
    m = place((-124, -52, 19), (0, 0, 8))
    esp32(s, m, light=rgb("#35c46a"))
    usb_cable(s, m, charger(s, (-222, 34, 0), 20))
    warm = ("#ffb05a", "#ffa648", "#ff9c3c")
    ends = light_strip(s, (-34, 96), (236, 132), 9, warm)
    light_strip(s, (236, 132), (290, 80), 2, warm, plug=False)
    for k, colour, end in ((14, "red", ends[0]), (12, "green", ends[1]), (13, "black", ends[2])):          # VIN, GPIO 13 and GND: three pins next to each other
        a = pt(m, (pin_x(k), -12.7, -16.5))
        s.add(trimesh.creation.box(extents=(2.5, 2.5, 14)), DARK, at(m, (pin_x(k), -12.7, -9.5)), shadow=False)
        s.add(trimesh.creation.box(extents=(9, 1.6, 1.6)), STEEL, place((end[0] - 4, end[1], end[2]), (0, 0, 7.6)), shadow=False)
        s.wire(curve(a, (a[0], a[1] - 4, 1.0), (a[0] - 30, a[1] - 26, 1.2), (a[0] - 44, a[1] - 6, 1.4), 10)[:-1]
               + curve((a[0] - 44, a[1] - 6, 1.4), (a[0] - 70, a[1] + 60, 2), (end[0] - 40, end[1] - 6, end[2]), (end[0] - 8, end[1], end[2]), 18), c[colour], 1.5)
    phone(s, (118, -44), -12, glow_page())
    return s.render(eye=(40, -640, 500), target=(20, 26, 20), fov=28)


# ---------------------------------------------------------------- Chip Probe, Login Key
def s3_pin(k):
    return -26.67 + 2.54 * k          # 22 pins in a row, 2.54 mm apart


def esp32s3(s, m, light=None):
    """An ESP32-S3 DevKitC-1 board. `m` is the middle of its underside; its two USB sockets are at +x."""
    part = lambda size, xyz, color, **kw: s.add(trimesh.creation.box(extents=size), color, at(m, xyz), **kw)
    part((63, 25.4, 1.6), (0, 0, 0.8), DARK)
    part((6, 18, 0.5), (-28, 0, 1.85), rgb("#3a4146"), shadow=False)       # aerial
    part((18, 18, 3.1), (-15.5, 0, 3.15), STEEL)                           # the radio, under its metal lid
    for y in (-6.4, 6.4):
        part((7.4, 9, 3.2), (28, y, 3.2), STEEL)                           # the two USB sockets
    for y in (-10.2, 10.2):                                                # the two buttons
        part((4.2, 3.4, 1.5), (17, y, 2.35), STEEL, shadow=False)
        s.add(trimesh.creation.cylinder(radius=1.0, height=0.8, sections=16), rgb("#101314"), at(m, (17, y, 3.4)), shadow=False)
    part((5, 5, 1.2), (8, -4, 2.2), rgb("#101314"), shadow=False)          # USB chip
    part((3.2, 3.2, 1.3), (3.5, 6, 2.25), light if light is not None else WHITE, shadow=False)   # the coloured light
    for y in (-11.43, 11.43):
        part((56, 2.5, 2.5), (0, y, -1.25), rgb("#101314"), shadow=False)
        for k in range(22):
            part((0.64, 0.64, 6), (s3_pin(k), y, -5.5), rgb("#c9a94a"), shadow=False)
            part((1.3, 1.3, 0.5), (s3_pin(k), y, 1.85), STEEL, shadow=False)


def plug_and_cable(s, m, xyz, to, colour=None):
    """A USB plug in the socket at `xyz` of the part at `m`, and its cable to the point `to` on the ground."""
    colour = DARK if colour is None else colour
    x, y, z = xyz
    s.add(trimesh.creation.box(extents=(17, 10.5, 6.5)), colour, at(m, (x + 12.5, y, z)))
    s.add(trimesh.creation.box(extents=(4, 6.6, 2.0)), STEEL, at(m, (x + 4, y, z)), shadow=False)
    a = pt(m, (x + 21, y, z))
    s.wire(curve(a, pt(m, (x + 70, y, 2.2)), (to[0] + (a[0] - to[0]) * 0.3, to[1] - 60, 2.2), to), colour, 3.6)


def jumper_from(s, m, x, y, colour, to, lean=(0, 0)):
    """A jumper wire pushed onto the pin at (x, y) of a board, from below, and running to `to`."""
    s.add(trimesh.creation.box(extents=(2.5, 2.5, 14)), DARK, at(m, (x, y, -9.5)), shadow=False)
    a = pt(m, (x, y, -16.5))
    down = (a[0] + lean[0], a[1] + lean[1], 1.0)
    s.wire(curve(a, (a[0], a[1], 1.0), down, down, 5)[:-1] + curve(down, (down[0] + lean[0] * 3, down[1] + lean[1] * 3, 1.0),
                                                                  (to[0], to[1] - 26, 1.2), to, 14), colour, 1.5)


def blue_pill(s, m):
    """The board under test: a small blue STM32 board with four debug pins sticking out of one end."""
    s.add(trimesh.creation.box(extents=(53, 22.5, 1.6)), rgb("#1f4fa8"), at(m, (26.5, 0, 3.2)))
    s.add(trimesh.creation.box(extents=(7, 7, 1.4)), DARK, at(m, (26, 0, 4.7), (0, 0, 45)), shadow=False)
    s.add(trimesh.creation.box(extents=(7.5, 6, 2.6)), STEEL, at(m, (50, 0, 5.3)), shadow=False)          # its own USB socket
    for y in (-3, 3):
        s.add(trimesh.creation.box(extents=(5, 2.4, 3)), rgb("#e0b21c"), at(m, (40, y, 5.5)), shadow=False)
    s.add(trimesh.creation.box(extents=(3.4, 3.4, 1.6)), STEEL, at(m, (12, 6, 4.8)), shadow=False)
    return side_pins(s, m, 4, [1, 1, 1, None])


def pico(s, m, ring=False):
    """A Raspberry Pi Pico with no pins fitted. `m` is the middle of its underside; the USB socket is at +x."""
    part = lambda size, xyz, color, **kw: s.add(trimesh.creation.box(extents=size), color, at(m, xyz), **kw)
    part((51, 21, 1.0), (0, 0, 0.5), rgb("#1f7a4c"))
    part((7.6, 5.6, 2.6), (23, 0, 2.3), STEEL)                              # USB socket
    part((7, 7, 0.9), (-3, 0, 1.45), DARK, shadow=False)                    # the chip
    part((5, 4, 0.8), (8, 3.5, 1.4), DARK, shadow=False)                    # its memory
    part((4.4, 3.4, 1.4), (12.5, -5, 1.7), STEEL, shadow=False)             # the button
    s.add(trimesh.creation.cylinder(radius=1.2, height=0.8, sections=18), WHITE, at(m, (12.5, -5, 2.7)), shadow=False)
    part((1.6, 0.9, 0.6), (19, -7.5, 1.3), rgb("#35c46a"), shadow=False)    # its light
    for y in (-9.6, 9.6):
        for k in range(20):
            s.add(trimesh.creation.cylinder(radius=0.75, height=0.15, sections=10), rgb("#c9a94a"), at(m, (-24.13 + 2.54 * k, y, 1.08)), shadow=False)
    if ring:                                                                # where to press
        outer = Point(0, 0).buffer(5.2, 24).difference(Point(0, 0).buffer(4.0, 24))
        s.add(extrude(outer, 0.5), rgb("#35c46a"), at(m, (12.5, -5, 3.3)), shadow=False)


def window(lines, title, dark=True):
    im = Image.new("RGB", (944, 608), "#14191b" if dark else "#ffffff")
    d = ImageDraw.Draw(im)
    d.rectangle((0, 0, 944, 62), fill="#2b3236" if dark else "#e7ebec")
    d.text((30, 14), title, font=font(28), fill="#c3ccce" if dark else MUTED)
    for i, (text, colour) in enumerate(lines):
        d.text((30, 96 + 62 * i), text, font=font(32), fill=colour)
    return im


def probe_screen():
    grey, green = "#c3ccce", "#62d98b"
    return window((("$ openocd -f interface/cmsis-dap.cfg", "#ffffff"), ("        -f target/stm32f1x.cfg", "#ffffff"),
                   ("Info : CMSIS-DAP: SWD supported", grey), ("Info : SWD DPIDR 0x1ba01477", grey),
                   ("Info : flash size = 64 KiB", grey), ("** Programming Finished **", green), ("** Verified OK **", green)), "Terminal")


def login_screen():
    im = Image.new("RGB", (944, 608), "#eef1f2")
    d = ImageDraw.Draw(im)
    d.rectangle((0, 0, 944, 62), fill="#e0e5e6")
    d.rounded_rectangle((150, 14, 800, 50), 18, fill="#ffffff")
    d.text((176, 18), "example.org / sign in", font=font(24), fill=MUTED)
    d.rounded_rectangle((212, 110, 732, 560), 22, fill="#ffffff", outline=LINE, width=3)
    d.text((472, 170), "One more step", font=font(46, True), fill="#14191b", anchor="mm")
    d.text((472, 236), "Use your security key", font=font(32), fill=MUTED, anchor="mm")
    d.ellipse((412, 290, 532, 410), outline=OK_GREEN, width=10)
    d.ellipse((452, 330, 492, 370), fill=OK_GREEN)
    d.text((472, 470), "Press the button on the key", font=font(30, True), fill="#14191b", anchor="mm")
    return im


def chip_probe(ex):
    s = Scene()
    c = {k: rgb(v) for k, v in WIRE.items()}
    if ex:                                                   # the two things to buy
        esp32s3(s, place((-52, 4, 8.5), (0, 0, 90)))
        loose_wires(s, 8, (c["black"], c["yellow"], c["green"], c["orange"], c["blue"]))
        return s.render(eye=(0, -400, 340), target=(2, 8, 8), fov=16)
    laptop(s, (62, 100, 0), -8, probe_screen())
    m = place((-128, -34, 19), (0, 0, 74))
    esp32s3(s, m, light=rgb("#35c46a"))
    plug_and_cable(s, m, (28, 6.4, 3.2), (-68, 92, 5))
    ends = blue_pill(s, place((-44, -104, 0), (0, 0, 6)))
    jumper_from(s, m, s3_pin(21), -11.43, c["black"], ends[3 - 3], (6, -6))      # GND
    jumper_from(s, m, s3_pin(3), -11.43, c["yellow"], ends[1], (6, -4))          # the clock
    jumper_from(s, m, s3_pin(4), -11.43, c["green"], ends[2], (6, -4))           # the data
    return s.render(eye=(10, -560, 430), target=(0, 62, 44), fov=28)


def login_key(ex):
    s = Scene()
    if ex:                                                   # the one thing to buy, and the cable from a drawer
        pico(s, place((34, 0, 0), (0, 0, 90)))
        s.add(trimesh.creation.box(extents=(17, 10.5, 6.5)), DARK, place((-40, 42, 3.25), (0, 0, 90)))
        s.add(trimesh.creation.box(extents=(4, 6.6, 2.0)), STEEL, place((-40, 52.5, 3.25), (0, 0, 90)), shadow=False)
        s.add(trimesh.creation.box(extents=(30, 16, 8)), DARK, place((-40, -52, 4), (0, 0, 90)))
        s.add(trimesh.creation.box(extents=(12, 12, 4.5)), STEEL, place((-40, -73, 4), (0, 0, 90)), shadow=False)
        s.wire(curve((-40, 33, 2.2), (-40, -10, 2.2), (-74, 10, 2.2), (-70, -16, 2.2)) + curve((-70, -16, 2.2), (-66, -44, 2.2), (-40, -14, 2.2), (-40, -37, 2.2))[1:], DARK, 3.6)
        return s.render(eye=(0, -400, 340), target=(-10, -8, 6), fov=14.5)
    laptop(s, (60, 100, 0), -8, login_screen())
    m = place((-112, -44, 0), (0, 0, 66))
    pico(s, m, ring=True)
    plug_and_cable(s, m, (23, 0, 2.6), (-70, 96, 5))
    return s.render(eye=(10, -560, 430), target=(0, 62, 44), fov=28)


def meeting_screen():
    """A meeting with four people. The one at the bottom right is you, with the microphone off."""
    im = Image.new("RGB", (944, 608), "#1b2124")
    d = ImageDraw.Draw(im)
    tiles = ((24, 20, 462, 258, "#3f6a8a"), (482, 20, 920, 258, "#8a5a3f"), (24, 276, 462, 514, "#5a7a4a"), (482, 276, 920, 514, "#6a4f86"))
    for i, (x0, y0, x1, y1, colour) in enumerate(tiles):
        d.rounded_rectangle((x0, y0, x1, y1), 14, fill="#2b3236")
        cx, cy = (x0 + x1) // 2, (y0 + y1) // 2
        d.ellipse((cx - 44, cy - 78, cx + 44, cy + 10), fill=colour)                       # a head
        d.pieslice((cx - 96, cy + 22, cx + 96, cy + 214), 180, 360, fill=colour)           # shoulders
        if i == 3:
            d.rounded_rectangle((x0 + 3, y0 + 3, x1 - 3, y1 - 3), 12, outline="#e0b21c", width=6)
            d.rounded_rectangle((x0 + 18, y1 - 58, x0 + 236, y1 - 16), 21, fill="#a4322a")
            d.text((x0 + 127, y1 - 37), "You are muted", font=font(24, True), fill="#ffffff", anchor="mm")
    for i, colour in enumerate(("#a4322a", "#3a4146", "#3a4146")):                            # microphone, camera, hand
        x = 388 + 84 * i
        d.ellipse((x - 30, 530, x + 30, 590), fill=colour)
    d.rounded_rectangle((398 - 9, 543, 398 + 9, 569), 9, fill="#ffffff")                    # the microphone, crossed out
    d.arc((398 - 16, 548, 398 + 16, 578), 0, 180, fill="#ffffff", width=4)
    d.line((376, 540, 420, 584), fill="#ffffff", width=6)
    d.rounded_rectangle((458, 548, 480, 572), 4, fill="#ffffff")                            # the camera
    d.polygon(((480, 560), (492, 550), (492, 570)), fill="#ffffff")
    d.rounded_rectangle((650, 536, 760, 584), 24, fill="#a4322a")
    d.text((705, 560), "Leave", font=font(24, True), fill="#ffffff", anchor="mm")
    return im


def mute_key(ex):
    s = Scene()
    if ex:                                                   # the one thing to buy, and the cable from a drawer
        pico(s, place((34, 0, 0), (0, 0, 90)))
        s.add(trimesh.creation.box(extents=(17, 10.5, 6.5)), DARK, place((-40, 42, 3.25), (0, 0, 90)))
        s.add(trimesh.creation.box(extents=(4, 6.6, 2.0)), STEEL, place((-40, 52.5, 3.25), (0, 0, 90)), shadow=False)
        s.add(trimesh.creation.box(extents=(30, 16, 8)), DARK, place((-40, -52, 4), (0, 0, 90)))
        s.add(trimesh.creation.box(extents=(12, 12, 4.5)), STEEL, place((-40, -73, 4), (0, 0, 90)), shadow=False)
        s.wire(curve((-40, 33, 2.2), (-40, -10, 2.2), (-74, 10, 2.2), (-70, -16, 2.2)) + curve((-70, -16, 2.2), (-66, -44, 2.2), (-40, -14, 2.2), (-40, -37, 2.2))[1:], DARK, 3.6)
        return s.render(eye=(0, -400, 340), target=(-10, -8, 6), fov=14.5)
    laptop(s, (-20, 100, 0), 8, meeting_screen())
    m = place((150, -58, 0), (0, 0, 104))
    pico(s, m, ring=True)
    plug_and_cable(s, m, (23, 0, 2.6), (112, 96, 5))
    return s.render(eye=(10, -560, 430), target=(22, 62, 58), fov=28)


def camera_screen():
    """A phone's camera, held upright: four people in the picture, and the round button below."""
    im = Image.new("RGB", (640, 1380), "#101416")
    d = ImageDraw.Draw(im)
    d.rectangle((0, 150, 640, 1040), fill="#cfe0ea")                                  # the wall behind them
    d.rectangle((0, 800, 640, 1040), fill="#b7a58c")                                  # the floor
    d.rounded_rectangle((40, 640, 600, 900), 40, fill="#7d8f9c")                      # a sofa
    people = ((150, 560, "#3f6a8a", 1.0), (330, 520, "#8a5a3f", 1.08), (500, 570, "#5a7a4a", 0.96), (245, 760, "#6a4f86", 0.8))
    for x, y, colour, k in people:
        d.pieslice((x - 100 * k, y + 20 * k, x + 100 * k, y + 250 * k), 180, 360, fill=colour)   # shoulders
        d.ellipse((x - 50 * k, y - 90 * k, x + 50 * k, y + 10 * k), fill="#e3b796")              # a head
        d.arc((x - 22 * k, y - 50 * k, x + 22 * k, y - 16 * k), 20, 160, fill="#7a4a34", width=5) # a smile
    for i, (x, y) in enumerate(((60, 210), (580, 210), (60, 980), (580, 980))):                   # the corners of the frame
        sx, sy = (1 if i % 2 == 0 else -1), (1 if i < 2 else -1)
        d.line((x, y, x + 44 * sx, y), fill="#ffffff", width=5)
        d.line((x, y, x, y + 44 * sy), fill="#ffffff", width=5)
    d.text((320, 86), "PHOTO", font=font(40, True), fill="#f0c23a", anchor="mm")
    d.ellipse((230, 1120, 410, 1300), outline="#ffffff", width=10)
    d.ellipse((250, 1140, 390, 1280), fill="#ffffff")
    d.rounded_rectangle((70, 1160, 170, 1260), 16, fill="#3a4146")                    # the last photo
    d.ellipse((480, 1170, 560, 1250), fill="#3a4146")                                 # turn the camera round
    return im


def standing_phone(s, xyz, turn, image, tilt=72):
    """A phone that stands upright on a small stand and leans back a little. Its screen faces the viewer."""
    high = 77 * math.sin(math.radians(tilt)) + 4
    m = place((xyz[0], xyz[1], xyz[2] + high), (tilt, 0, turn))
    body = extrude(rect(-27, -67, 27, 67).buffer(10, 12), 8.5)
    body.apply_translation((0, 0, -4.25))
    s.add(body, DARK, m)
    s.screen(66, 142, pt(m, (0, 0, 4.4)), image, rot=(tilt, 0, turn))
    stand = place((xyz[0], xyz[1], xyz[2]), (0, 0, turn))
    s.add(trimesh.creation.box(extents=(46, 44, 7)), rgb("#3a4146"), at(stand, (0, 14, 3.5)))                    # the foot of the stand
    s.add(trimesh.creation.box(extents=(46, 5, 9)), rgb("#3a4146"), at(stand, (0, -7, 4.5)))                     # the lip the phone leans on
    s.add(trimesh.creation.box(extents=(22, 6, 62)), rgb("#3a4146"), at(stand, (0, 30, 30), (-14, 0, 0)))        # the arm behind it


def shot_key(ex):
    if ex:
        return three_things()
    s = Scene()
    standing_phone(s, (62, 86, 0), -10, camera_screen())
    m = place((-104, -58, 8.5), (0, 0, 118))
    esp32(s, m, light=rgb("#4f9dff"))
    usb_cable(s, m, power_bank(s, (-150, 70, 0), 8))
    arcs(s, (-104, -58), (40, 54, 68), 10, 54, rgb("#2f6fd0"))
    return s.render(eye=(0, -560, 400), target=(-18, 40, 52), fov=27)


def voice_board(s, m, front=False, light=None):
    """The small purple voice board, 39 x 26 mm. `m` is the middle of what it lies on; its USB socket is at +x.
    It lies with the button and the light on top. With front=True it lies the other way up: the metal lid and the two sockets on top."""
    purple = rgb("#5a2d82")
    part = lambda size, xyz, color, **kw: s.add(trimesh.creation.box(extents=size), color, at(m, xyz), **kw)
    if front:
        part((39, 26, 1.6), (0, 0, 0.8), purple)
        part((25.5, 18, 0.8), (-6.8, 1.5, 2.0), DARK, shadow=False)                    # the radio and its aerial
        part((17.6, 15.8, 2.4), (-3.5, 1.5, 3.6), STEEL, shadow=False)                 # its metal lid
        part((7.4, 9, 3.2), (16.6, 3.2, 3.2), STEEL)                                   # USB socket
        part((6, 7.5, 5), (15, -8.6, 4.1), WHITE)                                      # the white socket for the speaker
        part((3.4, 3.6, 2.2), (15, -11.2, 3.6), DARK, shadow=False)                    # its opening, at the edge
        part((3.2, 2.4, 1.0), (-5, -10.6, 2.1), rgb("#d9c9a0"), shadow=False)          # microphone
        return pt(m, (15, -13.5, 3.6))
    up = 5.0                                                                           # it rests on its sockets
    part((39, 26, 1.6), (0, 0, up + 0.8), purple)
    part((7.4, 9, 3.2), (16.6, -3.2, up - 1.6), STEEL)                                 # USB socket, underneath
    part((6, 7.5, 5), (15, 8.6, 2.5), WHITE)                                           # speaker socket, underneath
    part((17.6, 15.8, 2.4), (-3.5, -1.5, up - 1.2), STEEL, shadow=False)
    top = up + 1.6
    part((20.4, 2.5, 8.5), (-3.3, -11.2, top + 4.25), rgb("#101314"))                  # the row of eight holes
    part((4.4, 3.4, 1.5), (15.5, -8.6, top + 0.75), STEEL, shadow=False)               # the button to hold
    s.add(trimesh.creation.cylinder(radius=1.1, height=0.9, sections=18), rgb("#101314"), at(m, (15.5, -8.6, top + 1.9)), shadow=False)
    part((4.4, 3.4, 1.5), (15.5, 9, top + 0.75), STEEL, shadow=False)                  # reset
    s.add(trimesh.creation.cylinder(radius=1.1, height=0.9, sections=18), rgb("#101314"), at(m, (15.5, 9, top + 1.9)), shadow=False)
    part((3.4, 3.4, 1.4), (10.4, -8.6, top + 0.7), light if light is not None else WHITE, shadow=False)   # the light
    part((5, 4, 1.4), (1.6, 8.6, top + 0.7), rgb("#101314"), shadow=False)             # amplifier
    part((3.4, 2, 1.6), (-9.4, 1.5, top + 0.8), rgb("#d98a2b"), shadow=False)          # a capacitor
    for y in (-12.4, 12.4):                                                            # louder and quieter, on the edge
        part((3.6, 1.8, 1.6), (-16.5, y, top + 0.8), rgb("#e9ecec"), shadow=False)
    return pt(m, (15, 13.5, 2.5))


def small_speaker(s, xyz, turn, plug):
    """The speaker that comes with the voice board: a small black box on a red and a black wire. `plug` is where its plug ends."""
    m = place(xyz, (0, 0, turn))
    s.add(extrude(rect(-11, -8, 11, 8).buffer(2.5, 6), 6.5), rgb("#17191a"), m)
    s.add(trimesh.creation.box(extents=(14, 4, 0.5)), rgb("#2c3033"), at(m, (0, 0, 6.6)), shadow=False)      # where the sound comes out
    a = pt(m, (13.5, 0, 2))
    s.add(trimesh.creation.box(extents=(5.5, 6.5, 4)), WHITE, place((plug[0], plug[1], plug[2]), (0, 0, 0)), shadow=False)
    mid = ((a[0] + plug[0]) / 2, (a[1] + plug[1]) / 2)
    for k, colour in ((-0.9, rgb(WIRE["red"])), (0.9, rgb(WIRE["black"]))):
        s.wire(curve((a[0], a[1] + k, 1.2), (a[0] + 30, a[1] + k - 26, 1.2), (mid[0] - 34 + k, mid[1] + 30, 1.2), (plug[0] + k, plug[1], 1.6), 22), colour, 1.3)


def ask_screen():
    """The parent's page on the computer at home: the questions as text."""
    im = Image.new("RGB", (944, 608), "#eef1f2")
    d = ImageDraw.Draw(im)
    d.rectangle((0, 0, 944, 62), fill="#e0e5e6")
    d.text((30, 14), "Ask Box, for parents", font=font(28), fill=MUTED)
    rows = (("16:42", "Why is the sky blue?", "Answered"), ("16:47", "Do fish sleep?", "Answered"), ("17:05", "I smell smoke", "Sent to a grown-up"))
    for i, (when, text, state) in enumerate(rows):
        y = 96 + 164 * i
        d.rounded_rectangle((40, y, 904, y + 140), 18, fill="#ffffff", outline=LINE, width=3)
        d.text((70, y + 22), text, font=font(40, True), fill="#14191b")
        d.text((70, y + 82), when, font=font(28), fill=MUTED)
        d.text((874, y + 82), state, font=font(28, True), fill=BAD_RED if i == 2 else OK_GREEN, anchor="ra")
    return im


def ask_box(ex):
    s = Scene()
    if ex:                                                   # the one thing to buy, with its speaker, and a cable from a drawer
        voice_board(s, place((22, 26, 0), (0, 0, 90)), front=True)
        small_speaker(s, (58, -34, 0), 200, (22, -52, 2))
        s.add(trimesh.creation.box(extents=(17, 10.5, 6.5)), DARK, place((-46, 42, 3.25), (0, 0, 90)))
        s.add(trimesh.creation.box(extents=(4, 6.6, 2.0)), STEEL, place((-46, 52.5, 3.25), (0, 0, 90)), shadow=False)
        s.add(trimesh.creation.box(extents=(30, 16, 8)), DARK, place((-46, -52, 4), (0, 0, 90)))
        s.add(trimesh.creation.box(extents=(12, 12, 4.5)), STEEL, place((-46, -73, 4), (0, 0, 90)), shadow=False)
        s.wire(curve((-46, 33, 2.2), (-46, -10, 2.2), (-80, 10, 2.2), (-76, -16, 2.2)) + curve((-76, -16, 2.2), (-72, -44, 2.2), (-46, -14, 2.2), (-46, -37, 2.2))[1:], DARK, 3.6)
        return s.render(eye=(0, -400, 340), target=(0, -8, 6), fov=15.5)
    laptop(s, (66, 104, 0), -8, ask_screen())
    m = place((-104, -58, 0), (0, 0, 118))
    socket = voice_board(s, m, light=rgb("#ff3b30"))
    plug_and_cable(s, m, (16.6, -3.2, 3.4), power_bank(s, (-168, 74, 0), 10))
    small_speaker(s, (-178, -96, 0), -24, (socket[0] - 3, socket[1] - 1, 2.5))
    arcs(s, (-104, -58), (38, 52, 66), 12, 58, rgb("#2f6fd0"))
    return s.render(eye=(10, -560, 430), target=(0, 62, 44), fov=28)


def ad_stop(ex):
    if ex:
        return three_things()
    s = Scene()
    board_on_charger(s, light=None)
    router(s, (104, 150, 0), -10)
    hours = (0.1, 0.04, 0.03, 0.05, 0.2, 0.45, 0.62, 0.7, 0.5, 0.55, 0.8, 0.66, 0.58, 0.6, 0.84, 1.0, 0.92, 0.7, 0.36, 0.14)
    phone(s, (62, -22), -14, phone_page("Ad Stop", ["Stopping", "ads"], OK_GREEN,
          ("bars", "Stopped, last 24 hours", hours), ("buttons", "The last names", [("doubleclick.net", "Allow"), ("ads.pubmatic.com", "Allow"), ("graph.facebook.com", "Allow")])))
    return s.render(eye=(40, -450, 350), target=(12, 34, 12), fov=27)


def meter_screen():
    im = Image.new("RGB", (640, 250), "#cfd8c8")
    d = ImageDraw.Draw(im)
    d.text((604, 112), "412.50", font=font(170, True), fill="#20262a", anchor="rm")
    d.text((36, 208), "BDT", font=font(54, True), fill="#20262a", anchor="lm")
    return im


def power_meter(s, xyz, turn=0):
    """A prepaid electricity meter, standing up. Its light has a sensor board taped over it.
    Returns the three places where the wires end, under the sensor board."""
    m = place(xyz, (0, 0, turn))
    s.add(extrude(rect(-56, -27, 56, 27).buffer(4, 8), 168), rgb("#eceff0"), m)
    s.add(trimesh.creation.box(extents=(124, 68, 44)), rgb("#c5ccd0"), at(m, (0, 0, 22)))               # the cover over the terminals
    v = np.array([[-36, -14, 0], [36, -14, 0], [36, 14, 0], [-36, 14, 0]], float)
    s.add(trimesh.creation.box(extents=(78, 1.0, 34)), rgb("#2c3236"), at(m, (-12, -31.3, 134)), shadow=False)
    s.add(trimesh.Trimesh(v, [[0, 1, 2], [0, 2, 3]], process=False), WHITE, at(m, (-12, -32.0, 134), (90, 0, 0)), shadow=False,
          uv=np.array([[0, 1], [1, 1], [1, 0], [0, 0]], float), tex=np.asarray(meter_screen().convert("RGB"), float) / 255)
    for r in range(4):                                                                                    # the keypad
        for c in range(3):
            s.add(trimesh.creation.box(extents=(12, 1.4, 8)), rgb("#59636a"), at(m, (-30 + 16 * c, -31.5, 104 - 12 * r)), shadow=False)
    x = 40
    s.add(trimesh.creation.box(extents=(14, 1.6, 34)), rgb("#1f3d6b"), at(m, (x, -33.4, 120)))           # the sensor board, face to the meter
    s.add(trimesh.creation.box(extents=(34, 0.5, 12)), rgb("#30363a"), at(m, (x, -34.5, 130)), shadow=False)   # dark tape over it
    s.add(trimesh.creation.box(extents=(34, 0.5, 8)), rgb("#30363a"), at(m, (x, -34.5, 111)), shadow=False)
    ends = []
    for i in (-1, 0, 1):
        s.add(trimesh.creation.box(extents=(0.64, 0.64, 7)), rgb("#c9a94a"), at(m, (x + 2.54 * i, -33.4, 99.5)), shadow=False)
        s.add(trimesh.creation.box(extents=(2.5, 2.5, 14)), DARK, at(m, (x + 2.54 * i, -33.4, 90)), shadow=False)
        ends.append(pt(m, (x + 2.54 * i, -33.4, 83)))
    return ends


def meter_page():
    hours = (0.9, 1.0, 0.95, 0.6, 0.25, 0.16, 0.15, 0.15, 0.16, 0.28, 0.46, 0.34, 0.25, 0.24, 0.26, 0.28, 0.44, 0.4, 0.28, 0.3, 0.52, 0.8, 0.62)
    return phone_page("Meter Eye", ["1,240 W"], "#14191b", ("bars", "The last 24 hours", hours, [OK_GREEN] * len(hours)),
                      ("rows", "Left on the meter", [("About", "Tk 413"), ("Lasts about", "5 days")]), ("rows", "Today", [("6.30 units", "Tk 54")]))


def meter_eye(ex):
    s = Scene()
    red, black, yellow = rgb("#c8372d"), rgb("#2b2f31"), rgb("#e0b21c")
    if ex:                                                   # everything you need, side by side
        dx = -46
        esp32(s, place((95 + dx, -10, 8.5), (0, 0, 90)))
        charger(s, (-104 + dx, -34, 0), -38)
        s.add(trimesh.creation.box(extents=(17, 10.5, 6.5)), DARK, place((-8 + dx, 42, 3.25), (0, 0, 90)))
        s.add(trimesh.creation.box(extents=(4, 6.6, 2.0)), STEEL, place((-8 + dx, 52.5, 3.25), (0, 0, 90)), shadow=False)
        s.add(trimesh.creation.box(extents=(30, 16, 8)), DARK, place((-8 + dx, -62, 4), (0, 0, 90)))
        s.add(trimesh.creation.box(extents=(12, 12, 4.5)), STEEL, place((-8 + dx, -83, 4), (0, 0, 90)), shadow=False)
        s.wire(curve((-8 + dx, 33, 2.2), (-8 + dx, -10, 2.2), (30 + dx, 10, 2.2), (26 + dx, -20, 2.2)) + curve((26 + dx, -20, 2.2), (22 + dx, -50, 2.2), (-8 + dx, -20, 2.2), (-8 + dx, -47, 2.2))[1:], DARK, 3.6)
        mx = 108                                             # the sensor board, lying on its back
        s.add(trimesh.creation.box(extents=(14, 34, 1.6)), rgb("#1f3d6b"), place((mx, -4, 0.8)))
        s.add(trimesh.creation.cylinder(radius=2.5, height=6, sections=20), rgb("#20262a"), place((mx, 9, 4.6)), shadow=False)      # the part that sees light
        s.add(trimesh.creation.box(extents=(6.6, 6.6, 4.6)), rgb("#2f6fd0"), place((mx, -2, 3.9)), shadow=False)                    # the screw that sets how much light it takes
        s.add(trimesh.creation.cylinder(radius=1.6, height=0.6, sections=16), rgb("#c9a94a"), place((mx, -2, 6.5)), shadow=False)
        for i in (-1, 0, 1):
            s.add(trimesh.creation.box(extents=(0.64, 7, 0.64)), rgb("#c9a94a"), place((mx + 2.54 * i, -24.5, 1.9)), shadow=False)
        for i, colour in enumerate((red, black, yellow)):
            x = 133 + 9 * i
            for y in (-46, 40):
                s.add(trimesh.creation.box(extents=(2.5, 14, 2.5)), DARK, place((x, y, 1.25)), shadow=False)
            s.wire([(x, -39, 1.25), (x, 33, 1.25)], colour, 1.5)
        return s.render(eye=(0, -520, 470), target=(-4, -6, 8), fov=20.5)

    m = place((-70, -44, 19), (0, 0, 8))
    esp32(s, m)
    usb_cable(s, m, charger(s, (-176, 44, 0), 20))
    ends = power_meter(s, (64, 138, 0), -6)
    for (k, y, colour, lean), end, dx in zip(((14, -12.7, red, (4, -8)), (13, -12.7, black, (4, -8)), (9, 12.7, yellow, (0, 8))), ends, (-5, 0, 5)):
        foot = (end[0] + dx, end[1] - 30, 2)                                           # on the table, in front of the meter
        jumper_leg(s, m, k, y, colour, foot, lean)
        s.wire(curve(foot, (foot[0], foot[1] + 10, 40), (end[0], end[1] - 8, end[2] - 30), end, 14), colour, 1.5)
    phone(s, (118, -66), -14, meter_page())
    return s.render(eye=(26, -590, 450), target=(10, 34, 46), fov=28)


SCENES = {"ad-stop": ad_stop, "meter-eye": meter_eye, "mute-key": mute_key, "shot-key": shot_key, "speed-log": speed_log, "ask-box": ask_box, "door-hand": door_hand, "power-log": power_log, "call-bell": call_bell,
          "net-log": net_log, "site-watch": site_watch, "wake-key": wake_key, "air-map": air_map,
          "slide-key": slide_key, "type-key": type_key, "stay-awake": stay_awake,
          "tag-scan": tag_scan, "push-key": push_key, "clip-box": clip_box,
          "luck-miner": luck_miner, "find-tag": find_tag,
          "plant-water": plant_water, "time-switch": time_switch,
          "blue-bridge": blue_bridge, "room-tell": room_tell,
          "wire-scope": wire_scope, "air-serial": air_serial,
          "far-chat": far_chat, "glow-strip": glow_strip,
          "chip-probe": chip_probe, "login-key": login_key}


def main():
    names = list(SCENES) if sys.argv[1:] == ["all"] else sys.argv[1:]
    out = None
    if "--to" in names:                         # --to FOLDER writes previews there instead of into the projects
        i = names.index("--to")
        out = Path(names[i + 1])
        names = names[:i] + names[i + 2:]
    for name in names:
        for view, ex in (("hero", 0), ("exploded", 1)):
            im = SCENES[name](ex)
            if out:
                im.save(out / f"{name}-{view}.png")
                continue
            folder = ROOT / "projects" / name / "images"
            folder.mkdir(parents=True, exist_ok=True)
            im.save(folder / f"{view}.webp", quality=88, method=6)
            im.resize((640, 480), Image.LANCZOS).save(folder / f"{view}-small.webp", quality=86, method=6)
            print(name, view)


if __name__ == "__main__":
    main()
