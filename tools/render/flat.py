"""The same pictures as scene.py, as small flat vector drawings.

    python3 tools/render/flat.py pond-watch out.svg
"""
import math
import sys

import bpy
import cv2
import numpy as np
from mathutils import Vector

import scene as S

W, H, Z = 480, 360, 3                      # drawing size, and how much finer the visibility check is
LIGHT = Vector((-0.45, -0.5, 0.85)).normalized()
TONES = 4


def triangles(name):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    S.MATS.clear()
    colors = {}
    real = S.mat

    def remember(n, color, *a, **k):
        colors[n] = color
        return real(n, color, *a, **k)

    S.mat = remember
    view = S.SCENES[name](False)
    S.mat = real
    bpy.context.view_layer.update()
    out = []
    for o in bpy.context.scene.objects:
        if o.type not in ("MESH", "CURVE"):
            continue
        for m in list(o.modifiers):
            o.modifiers.remove(m)
        if o.type == "CURVE":
            o.data.bevel_resolution, o.data.resolution_u = 1, 8
        ev = o.evaluated_get(bpy.context.evaluated_depsgraph_get())
        me = ev.to_mesh()
        me.calc_loop_triangles()
        mw = ev.matrix_world
        n3 = mw.to_3x3().inverted().transposed()
        color = colors[o.data.materials[0].name.split(".")[0]]
        for t in me.loop_triangles:
            n = (n3 @ t.normal).normalized()
            out.append(([mw @ me.vertices[i].co for i in t.vertices], n, color, o.type))
    return out, view


def main(name, path):
    tris, view = triangles(name)
    t = Vector(view["target"]) * S.S
    az, el, r = math.radians(view["az"]), math.radians(view["el"]), view["dist"] * S.S
    eye = t + Vector((math.cos(az) * math.cos(el), math.sin(az) * math.cos(el), math.sin(el))) * r
    q = (t - eye).to_track_quat("-Z", "Y").inverted()
    f = view["lens"] / 36 * W * Z
    depth = np.full((H * Z, W * Z), 1e9)
    ids = np.full((H * Z, W * Z), -1, int)
    keys = {}
    for vs, n, color, kind in tris:
        p = [q @ (v - eye) for v in vs]
        if min(-c.z for c in p) < 0.1:
            continue
        pts = np.array([[W * Z / 2 + f * c.x / -c.z, H * Z / 2 - f * c.y / -c.z, 1 / -c.z] for c in p])
        lo, hi = np.floor(pts[:, :2].min(0)).astype(int), np.ceil(pts[:, :2].max(0)).astype(int) + 1
        lo, hi = np.maximum(lo, 0), np.minimum(hi, [W * Z, H * Z])
        if (hi <= lo).any():
            continue
        (x0, y0), (x1, y1), (x2, y2) = pts[:, :2]
        a = (y1 - y2) * (x0 - x2) + (x2 - x1) * (y0 - y2)
        if abs(a) < 1e-9:
            continue
        X, Y = np.meshgrid(np.arange(lo[0], hi[0]) + 0.5, np.arange(lo[1], hi[1]) + 0.5)
        l0 = ((y1 - y2) * (X - x2) + (x2 - x1) * (Y - y2)) / a
        l1 = ((y2 - y0) * (X - x2) + (x0 - x2) * (Y - y2)) / a
        l2 = 1 - l0 - l1
        d = 1 / np.maximum(l0 * pts[0, 2] + l1 * pts[1, 2] + l2 * pts[2, 2], 1e-9)
        w = depth[lo[1]:hi[1], lo[0]:hi[0]]
        ok = (l0 >= -1e-6) & (l1 >= -1e-6) & (l2 >= -1e-6) & (d < w)
        if n.dot(eye - vs[0]) < 0:
            n = -n
        shade = 0 if kind == "CURVE" else round((TONES - 1) * max(0, min(1, 0.5 + 0.5 * n.dot(LIGHT))))
        k = keys.setdefault((color, 2 if kind == "CURVE" else shade), len(keys))
        w[ok] = d[ok]
        ids[lo[1]:hi[1], lo[0]:hi[0]][ok] = k
    paths = []
    for (color, shade), k in keys.items():
        mask = cv2.morphologyEx((ids == k).astype(np.uint8), cv2.MORPH_CLOSE, np.ones((3, 3)))
        found, tree = cv2.findContours(mask, cv2.RETR_CCOMP, cv2.CHAIN_APPROX_NONE)
        g = 0.62 + 0.46 * shade / (TONES - 1)
        rgb = [min(255, int(int(color[i:i + 2], 16) * g)) for i in (1, 3, 5)]
        d, area = "", 0
        for i, c in enumerate(found):
            if cv2.contourArea(c) < 12 * Z * Z:
                continue
            s = np.round(cv2.approxPolyDP(c, 0.8 * Z, True)[:, 0] / Z).astype(int)
            if len(s) < 3:
                continue
            if tree[0][i][3] < 0:
                area += cv2.contourArea(c)
            prev = s[0]
            d += f"M{prev[0]} {prev[1]}l" + " ".join(f"{b[0]} {b[1]}" for b in np.diff(s, axis=0)) + "z"
        if d:
            paths.append((area, '<path fill="#%02x%02x%02x" d="%s"/>' % (*rgb, d.replace(" -", "-"))))
    paths.sort(key=lambda x: -x[0])
    svg = f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}" fill-rule="evenodd">' + "".join(p for _, p in paths) + "</svg>"
    open(path, "w").write(svg)
    print(name, len(paths), "paths", len(svg), "bytes")


main(sys.argv[1], sys.argv[2])
