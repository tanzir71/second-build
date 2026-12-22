"""Draws the project pictures without Blender.

    python tools/render/draw.py door-hand        hero and exploded view, large and small
    python tools/render/draw.py all              door-hand, dry-jar, power-log, call-bell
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
from shapely.geometry import box as rect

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


def grains(s, n, spot, seed=4):
    """Paddy grains: small long blobs scattered by `spot(i, rng)`, which gives a place and a tilt."""
    rng = np.random.default_rng(seed)
    blob = trimesh.creation.icosphere(1, 1.0)
    blob.apply_scale((3.6, 1.35, 1.15))
    for i in range(n):
        at, rot = spot(i, rng)
        shade = 0.88 + 0.2 * rng.random()
        s.add(blob, np.clip(rgb("#c9a24c") * shade, 0, 1), place(at, rot), shadow=False)


def lcd(humidity="63", temp="24.8"):
    im = Image.new("RGB", (340, 280), "#cdd5cb")
    d = ImageDraw.Draw(im)
    d.text((24, 6), temp, font=font(150, True), fill="#20262a")
    d.text((262, 26), "°C", font=font(40, True), fill="#20262a")
    d.text((24, 176), humidity + " %", font=font(80, True), fill="#20262a")
    return im


def phone_page():
    im = Image.new("RGB", (640, 1380), "#f6f8f8")
    d = ImageDraw.Draw(im)
    d.text((40, 80), "Dry Jar", font=font(84, True), fill="#14191b")
    d.rounded_rectangle((32, 240, 608, 800), 18, fill="#e7f0ec", outline="#1f6b52", width=8)
    for i, word in enumerate(("Dry", "enough", "to store")):
        d.text((320, 350 + 124 * i), word, font=font(118, True), fill="#1f6b52", anchor="mm")
    d.text((320, 720), "Air in the jar: 63 %", font=font(50), fill="#14191b", anchor="mm")
    d.rounded_rectangle((32, 860, 608, 1010), 18, fill="#ffffff", outline="#c3ccce", width=4)
    d.text((320, 935), "About 11.7 % water", font=font(52), fill="#14191b", anchor="mm")
    d.rounded_rectangle((32, 1080, 608, 1230), 18, fill="#1f6b52")
    d.text((320, 1155), "Add a reading", font=font(58, True), fill="#ffffff", anchor="mm")
    return im


def dry_jar(ex):
    s = Scene()
    glass, paddy, lid = rgb("#bfe1e8"), rgb("#c9a24c"), rgb("#c5cbce")
    jx = -70 if ex else -40
    s.cyl(92, 125, (jx, 0, 62.5), glass, alpha=0.24)
    s.cyl(93, 5, (jx, 0, 124), rgb("#9fc6ce"), alpha=0.45)
    s.cyl(96, 4, (jx, 0, 2), rgb("#a9cdd4"), shadow=True)
    if ex:
        s.cyl(98, 14, (jx + 96, -92, 7), lid)                              # lid lying next to the jar
        s.slab(43, 43, 12.5, 7, (40, -10, 6.25), WHITE, rot=(0, 0, 14))
        s.screen(33, 27, (40, -10, 12.6), lcd(), rot=(0, 0, 14))
        s.cone(120, 34, (150, 30, 0), paddy)
        grains(s, 260, lambda i, r: ((lambda a, q: (150 + 60 * q * math.cos(a), 30 + 60 * q * math.sin(a), 34 * (1 - q) + 0.8))(
            r.random() * 6.283, math.sqrt(r.random())), (r.random() * 30, r.random() * 30, r.random() * 360)))
        s.cyl(31, 12, (150, -105, 6), BLUE)                                 # bottle cap with wet salt
        s.cyl(26, 12.6, (150, -105, 6.3), rgb("#f7f8f8"), shadow=False)
        return s.render(eye=(95, -640, 430), target=(44, -28, 34), fov=21.5)
    s.cyl(98, 14, (jx, 0, 131), lid)
    s.cyl(89, 62, (jx, 0, 34), paddy, shadow=False)
    grains(s, 170, lambda i, r: ((lambda a, q: (jx + 40 * q * math.cos(a), 40 * q * math.sin(a), 65.6))(
        r.random() * 6.283, math.sqrt(r.random())), (r.random() * 14, r.random() * 14, r.random() * 360)))
    s.slab(43, 43, 12.5, 7, (jx + 2, -6, 72.5), WHITE, rot=(4, -3, 18))
    s.screen(33, 27, (jx + 2.4, -6.4, 78.9), lcd(), rot=(4, -3, 18))
    s.slab(74, 154, 8.5, 10, (88, -36, 4.25), DARK, rot=(0, 0, -16))
    s.screen(66, 142, (88, -36, 8.6), phone_page(), rot=(0, 0, -16))
    return s.render(eye=(110, -560, 400), target=(30, -26, 44), fov=23.5)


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


SCENES = {"door-hand": door_hand, "dry-jar": dry_jar, "power-log": power_log, "call-bell": call_bell}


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
