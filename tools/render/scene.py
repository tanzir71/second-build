"""Draws the project pictures from the CAD files with Blender's Python module.

    pip install bpy && python3 tools/render/scene.py pond-watch hero out.png

Green parts are the ones you make. Everything else is bought or salvaged.
"""
import math
import pathlib
import sys

import bpy
from mathutils import Euler, Vector

ROOT = pathlib.Path(__file__).resolve().parents[2] / "projects"
S = 0.01  # 1 mm in the CAD files = 0.01 scene units


def srgb(h):
    c = [int(h[i:i + 2], 16) / 255 for i in (1, 3, 5)]
    return [x / 12.92 if x <= 0.04045 else ((x + 0.055) / 1.055) ** 2.4 for x in c] + [1]


MATS = {}


def mat(name, color, rough=0.5, metal=0.0, alpha=1.0, emit=0.0):
    if name in MATS:
        return MATS[name]
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    b = m.node_tree.nodes["Principled BSDF"]
    b.inputs["Base Color"].default_value = srgb(color)
    b.inputs["Roughness"].default_value = rough
    b.inputs["Metallic"].default_value = metal
    if alpha < 1:
        b.inputs["Transmission Weight"].default_value = 1 - alpha
        b.inputs["IOR"].default_value = 1.2
    if emit:
        b.inputs["Emission Color"].default_value = srgb(color)
        b.inputs["Emission Strength"].default_value = emit
    MATS[name] = m
    return m


def made(): return mat("made", "#1f6b52", 0.55)
def shell(): return mat("shell", "#d9dedf", 0.45)
def dark(): return mat("dark", "#23282b", 0.5)
def steel(): return mat("steel", "#b9bec1", 0.28, 1.0)
def pcb(): return mat("pcb", "#1d3140", 0.45)
def relay_blue(): return mat("relay", "#2f5fa3", 0.4)
def white(): return mat("white", "#f1f2f1", 0.4)
def pvc(): return mat("pvc", "#eef0f0", 0.35)


def place(o, loc=(0, 0, 0), rot=(0, 0, 0), m=None, parent=None):
    o.location = Vector(loc) * S
    o.rotation_euler = Euler([math.radians(a) for a in rot])
    if m:
        o.data.materials.clear()
        o.data.materials.append(m)
    if parent:
        o.parent = parent
    return o


def soften(o, w=0.6, seg=3):
    b = o.modifiers.new("bevel", "BEVEL")
    b.width = w * S
    b.segments = seg
    b.limit_method = "ANGLE"
    b.harden_normals = False
    return o


def box(size, loc=(0, 0, 0), rot=(0, 0, 0), m=None, bevel=0.6, parent=None):
    bpy.ops.mesh.primitive_cube_add(size=1)
    o = bpy.context.object
    o.scale = Vector(size) * S
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    if bevel:
        soften(o, bevel)
    return place(o, loc, rot, m, parent)


def cyl(d, h, loc=(0, 0, 0), rot=(0, 0, 0), m=None, bevel=0.4, parent=None, verts=64):
    bpy.ops.mesh.primitive_cylinder_add(radius=d / 2 * S, depth=h * S, vertices=verts)
    o = bpy.context.object
    for p in o.data.polygons:
        p.use_smooth = len(p.vertices) == 4
    if bevel:
        soften(o, bevel)
    return place(o, loc, rot, m, parent)


def empty(loc=(0, 0, 0), rot=(0, 0, 0), parent=None):
    o = bpy.data.objects.new("group", None)
    bpy.context.collection.objects.link(o)
    return place(o, loc, rot, None, parent)


def stl(path, loc=(0, 0, 0), rot=(0, 0, 0), m=None, parent=None):
    bpy.ops.wm.stl_import(filepath=str(ROOT / path), global_scale=S)
    o = bpy.context.object
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    o.modifiers.new("weld", "WELD").merge_threshold = 0.01 * S
    soften(o, 0.35, 2)
    bpy.ops.object.shade_smooth_by_angle(angle=math.radians(35))
    return place(o, loc, rot, m or made(), parent)


def wire(points, color, d=1.6, parent=None):
    c = bpy.data.curves.new("wire", "CURVE")
    c.dimensions = "3D"
    c.bevel_depth = d / 2 * S
    c.bevel_resolution = 6
    s = c.splines.new("BEZIER")
    s.bezier_points.add(len(points) - 1)
    for p, xyz in zip(s.bezier_points, points):
        p.co = Vector(xyz) * S
        p.handle_left_type = p.handle_right_type = "AUTO"
    c.resolution_u = 24
    o = bpy.data.objects.new("wire", c)
    bpy.context.collection.objects.link(o)
    c.materials.append(mat("wire" + color, color, 0.5))
    if parent:
        o.parent = parent
    return o


def devboard(loc, rot=(0, 0, 0), parent=None, l=52, w=28):
    g = empty(loc, rot, parent)
    box((l, w, 1.6), (0, 0, 0), m=pcb(), bevel=0.3, parent=g)
    box((18, 16, 3), (l / 2 - 13, 0, 2.2), m=steel(), bevel=0.4, parent=g)
    box((7, 9, 3.2), (-l / 2 + 2.5, 0, 2.3), m=steel(), bevel=0.8, parent=g)
    for s in (-1, 1):
        box((l - 8, 2.4, 2.4), (0, s * (w / 2 - 1.6), 2), m=dark(), bevel=0.2, parent=g)
        for i in range(int((l - 8) / 2.54)):
            box((0.64, 0.64, 6), (-(l - 10) / 2 + i * 2.54, s * (w / 2 - 1.6), 3.4), m=mat("gold", "#c8a552", 0.3, 1), bevel=0, parent=g)
    for s in (-1, 1):
        box((3.4, 3.4, 1.8), (-l / 2 + 9, s * 7, 1.7), m=dark(), bevel=0.2, parent=g)
    return g


def module(size, loc, rot=(0, 0, 0), parent=None, parts=()):
    g = empty(loc, rot, parent)
    box((size[0], size[1], 1.6), m=pcb(), bevel=0.3, parent=g)
    for sz, at, material in parts:
        box(sz, (at[0], at[1], 0.8 + sz[2] / 2), m=material, bevel=0.5, parent=g)
    return g


def servo(loc, rot=(0, 0, 0), parent=None):
    """Origin on the shaft, at the underside of the mounting ears, shaft towards -z."""
    g = empty(loc, rot, parent)
    y = 20.3 - 10
    box((20.4, 40.4, 28), (0, y, 14), m=dark(), bevel=0.8, parent=g)
    box((20.4, 40.4, 10), (0, y, -5), m=dark(), bevel=0.8, parent=g)
    box((20, 55, 2.6), (0, y, 1.3), m=dark(), bevel=0.5, parent=g)
    box((20.8, 40.8, 6), (0, y, 12), m=steel(), bevel=0.5, parent=g)
    for sx in (-1, 1):
        for sy in (-1, 1):
            cyl(6.5, 3, (sx * 5, y + sy * 24.75, 4), m=steel(), parent=g)
    cyl(20, 4, (0, 0, -15), m=steel(), parent=g)
    return g


# --- scenes ------------------------------------------------------------------

def pond_watch(ex):
    up = 1 if ex else 0
    case = empty((0, 0, 0))
    # bought junction box, 150 x 110 x 70
    for (sz, at) in (((150, 110, 3), (0, 0, 1.5)), ((3, 110, 45), (-73.5, 0, 25.5)), ((3, 110, 45), (73.5, 0, 25.5)),
                     ((144.2, 3, 45), (0, -53.5, 25.5)), ((144.2, 3, 45), (0, 53.5, 25.5))):
        box(sz, at, m=shell(), bevel=0, parent=case)
    inner = empty((0, 0, 9 + 78 * up), parent=case)
    stl("pond-watch/cad/mount_plate.stl", parent=inner)
    lift = 5 + 34 * up
    devboard((-26, 14, lift + 2), parent=inner)
    module((50, 26), (32, 20, lift), parent=inner, parts=(((19, 15.5, 15.5), (-4, 0), relay_blue()), ((9, 22, 10), (18, 0), mat("term", "#3b6d52", 0.5)), ((4, 14, 8), (-22, 0), dark())))
    module((43, 21), (30, -20, lift), parent=inner, parts=(((13, 13, 7), (4, 0), dark()), ((8, 8, 10), (-14, 0), steel()), ((8, 8, 10), (16, 0), steel())))
    module((38, 22), (-32, -22, lift), parent=inner, parts=(((10, 8, 2.6), (8, 0), dark()),))
    cyl(20, 3.4, (-40, -22, lift + 2.6), m=steel(), parent=inner)
    if not ex:
        for a, b, c in (((-6, 2, 9), (8, 6, 16), "#b23a3a"), ((-10, 2, 9), (6, 12, 18), "#23282b"), ((-30, 2, 9), (-30, -12, 9), "#d0a93a"), ((-24, 2, 9), (-24, -12, 9), "#3c74b0")):
            mid = [(a[i] + b[i]) / 2 for i in range(3)]
            wire([a, (mid[0], mid[1], mid[2] + 10), b], c, 1.4, inner)
    # cable glands
    for y in (-26, 0, 26):
        cyl(17, 9, (79, y, 24), (0, 90, 0), dark(), parent=case, verts=6)
        cyl(12, 10, (87, y, 24), (0, 90, 0), dark(), parent=case)
    # lid leaning behind
    if ex:
        lid = empty((0, 0, 205), parent=case)
        box((150, 110, 10), m=mat("lid", "#d9dedf", 0.45), bevel=2, parent=lid)
    else:
        lid = empty((-12, 92, 53), (74, 0, 4))
        box((150, 110, 10), m=shell(), bevel=2, parent=lid)
        box((138, 98, 1), (0, 0, 5.2), m=mat("lidin", "#c9cfd1", 0.6), bevel=0.5, parent=lid)
    # two probes on pipe, lying in front
    for i, (x, y, r) in enumerate(((150, -70, 28), (172, -28, 28))):
        g = empty((x, y, 13), (0, 0, r))
        gap = 26 * up
        cyl(21.5, 120, (62 + gap, 0, 0), (0, 90, 0), pvc(), bevel=0.8, parent=g)
        stl("pond-watch/cad/probe_holder.stl", (13, 0, 0), (0, -90, 0), parent=g)
        cyl(6, 50, (-22 - gap * 0.4, 0, 0), (0, 90, 0), steel(), bevel=1.4, parent=g)
    wire([(92, -26, 24), (118, -30, 18), (150, -20, 4), (236, 8, 6), (262, -8, 13)], "#23282b", 4.4)
    wire([(92, 0, 24), (124, 6, 14), (170, 30, 4), (262, 48, 6), (284, 32, 13)], "#23282b", 4.4)
    # float switch
    f = empty((36, -108, 14), (0, 0, -14))
    cyl(27, 27, (0, 0, 0), (0, 90, 0), white(), bevel=2, parent=f)
    cyl(9, 58, (4, 0, 0), (0, 90, 0), white(), bevel=0.8, parent=f)
    cyl(18, 6, (30, 0, 0), (0, 90, 0), white(), bevel=0.8, parent=f, verts=6)
    wire([(92, 26, 24), (108, 30, 20), (122, 20, 6), (112, -60, 3), (92, -112, 6), (66, -115.5, 14)], "#5a6468", 3.6)
    return dict(target=(52, -2, 38 + 52 * up), dist=600 + 150 * up, az=-60, el=38 - 14 * up, lens=62)


def door_hand(ex):
    up = 1 if ex else 0
    # the door stands upright: build flat (z = out of the door), then stand it up
    door = empty((0, 0, 150), (90, 0, 0))
    paint = mat("door", "#8f9ba1", 0.6)
    box((300, 420, 36), (60, 0, -19.5), m=paint, bevel=1.5, parent=door)
    box((96, 132, 3), (0, 0, 0), m=steel(), bevel=2.2, parent=door)          # old rim lock plate
    for sx in (-1, 1):
        for sy in (-1, 1):
            cyl(8, 2, (sx * 40, sy * 57, 2.2), m=steel(), bevel=0.6, parent=door)
    box((34, 9, 16), (0, 0, 8), m=steel(), bevel=2, parent=door)             # thumb turn
    stl("door-hand/cad/hand_wheel.stl", (0, 0, 1 + 34 * up), (0, 0, 90 if ex else 0), parent=door)
    stl("door-hand/cad/fork.stl", (0, 0, 36.5 + 78 * up), (180, 0, 45), parent=door)
    stl("door-hand/cad/bridge.stl", (0, 0, 1.5 + 128 * up), parent=door)
    servo((0, 0, 52.6 + 182 * up), parent=door)
    if not ex:
        # control box beside it
        c = empty((128, 8, 0), parent=door)
        box((66, 98, 28), (0, 0, 15), m=shell(), bevel=4, parent=c)
        cyl(22, 4, (0, -26, 30), m=steel(), bevel=0.8, parent=c)
        cyl(17, 7, (0, -26, 31), m=white(), bevel=1.4, parent=c)
        cyl(4, 2, (0, 24, 29.4), m=mat("led", "#4fbf8f", 0.4, emit=2.0), bevel=0.5, parent=c)
        wire([(8, 34, 70), (34, 60, 52), (70, 62, 16), (98, 40, 14)], "#23282b", 4, door)
        # reed switch and cable by the wheel
        box((26, 9, 7), (-46, 0, 5.5), m=white(), bevel=1, parent=door)
        wire([(-46, 5, 5), (-54, 40, 4), (-40, 82, 4), (20, 90, 4), (90, 74, 5), (112, 58, 8)], "#e8eaea", 2.6, door)
        return dict(target=(48, -30, 150), dist=600, az=-62, el=16, lens=62)
    return dict(target=(10, -110, 156), dist=760, az=-28, el=20, lens=60)


def ask_box(ex):
    up = 1 if ex else 0
    g = empty((0, 0, 59), (90, 0, 0))         # stands on its base, front towards -y
    step = 56 * up
    f = empty((0, 0, 0), (0, 180, 0), g)
    stl("ask-box/cad/front.stl", (0, 0, -26 - 0.9 * step), parent=f)
    stl("ask-box/cad/back.stl", (0, 0, 23.6 + 1.5 * step), parent=f)
    # loudspeaker
    sp = empty((0, 20, 22 - 0.35 * step + 0.9 * step * 0), parent=g)
    off = 20 * up
    cyl(50, 5, (0, 0, off * 0 + 0), m=dark(), bevel=1, parent=sp)
    cyl(30, 14, (0, 0, -8), m=steel(), bevel=1, parent=sp)
    # button
    b = empty((0, -30, 26 + (1.75 * step)), parent=g)
    cyl(34, 5, (0, 0, 2), m=white(), bevel=1.6, parent=b)
    cyl(24, 9, (0, 0, 5), m=mat("btn", "#f4f5f4", 0.35), bevel=2.4, parent=b)
    if ex:
        cyl(27, 24, (0, 0, -12), m=white(), bevel=0.8, parent=b)
    # light and microphone
    cyl(5, 3, (32, -30, 26 + 0.9 * step), m=mat("ledr", "#d2453d", 0.35, emit=0.6 if not ex else 0), bevel=1, parent=g)
    module((14, 14), (-32, -30, 17 - 0.1 * step), parent=g, parts=(((5, 4, 1.4), (0, 0), steel()),))
    # boards
    devboard((8, -10, -8 - 0.55 * step), (0, 0, 90), g, l=64, w=26)
    module((18, 19), (-30, 6, -8 - 0.55 * step), parent=g, parts=(((4, 4, 1.4), (0, 0), dark()), ((8, 7, 8), (0, -10), mat("term", "#3b6d52", 0.5))))
    if not ex:
        wire([(0, 32, 4), (10, 70, 3), (60, 92, 2.4), (150, 70, 2.4), (210, 110, 2.4)], "#23282b", 4.2)
        # a pencil for scale, 7 mm across
        p = empty((86, -34, 3.6), (0, 0, 24))
        cyl(7, 120, (0, 0, 0), (0, 90, 0), mat("pencil", "#c9ced0", 0.5), bevel=0.3, parent=p, verts=6)
        bpy.ops.mesh.primitive_cone_add(radius1=3.5 * S, radius2=0.5 * S, depth=14 * S, vertices=32)
        place(bpy.context.object, (-67, 0, 0), (0, -90, 0), mat("wood", "#dcd5c8", 0.6), p)
        return dict(target=(18, 0, 56), dist=470, az=-66, el=18, lens=66)
    return dict(target=(0, 6, 60), dist=690, az=-32, el=22, lens=62)


SCENES = {"pond-watch": pond_watch, "door-hand": door_hand, "ask-box": ask_box}


def render(name, view, out, w=1600, h=1200, samples=96):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    MATS.clear()
    cam = SCENES[name](view == "exploded")
    floor_z = 0
    bpy.ops.mesh.primitive_plane_add(size=80, location=(0, 0, floor_z))
    place(bpy.context.object, (0, 0, floor_z), m=mat("floor", "#eceff0", 0.9))
    world = bpy.data.worlds.new("w")
    bpy.context.scene.world = world
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = srgb("#e9eef0")
    world.node_tree.nodes["Background"].inputs[1].default_value = 0.75

    def lamp(loc, size, power):
        d = bpy.data.lights.new("l", "AREA")
        d.size = size
        d.energy = power
        o = bpy.data.objects.new("l", d)
        o.location = loc
        o.rotation_euler = (Vector((0.4, 0, 0.6)) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
        bpy.context.collection.objects.link(o)

    lamp((-5, -3.5, 7), 4.5, 420)
    lamp((6, -5, 3.5), 5, 120)

    t = Vector(cam["target"]) * S
    az, el, r = math.radians(cam["az"]), math.radians(cam["el"]), cam["dist"] * S
    c = bpy.data.cameras.new("c")
    c.lens = cam["lens"]
    o = bpy.data.objects.new("c", c)
    o.location = t + Vector((math.cos(az) * math.cos(el), math.sin(az) * math.cos(el), math.sin(el))) * r
    o.rotation_euler = (t - o.location).to_track_quat("-Z", "Y").to_euler()
    bpy.context.collection.objects.link(o)
    sc = bpy.context.scene
    sc.camera = o
    sc.render.engine = "CYCLES"
    sc.cycles.samples = samples
    sc.cycles.use_denoising = True
    sc.view_settings.view_transform = "AgX"
    sc.view_settings.look = "AgX - Medium High Contrast"
    sc.view_settings.exposure = 0.55
    sc.render.resolution_x, sc.render.resolution_y = w, h
    sc.render.image_settings.file_format = "PNG"
    sc.render.filepath = str(pathlib.Path(out).resolve())
    bpy.ops.render.render(write_still=True)


if __name__ == "__main__":
    a = sys.argv
    small = len(a) > 4 and a[4] == "draft"
    render(a[1], a[2], a[3], *((640, 480, 24) if small else (1600, 1200, 96)))
