#!/usr/bin/env python3
# The Earth's night side with the storm, from the camera places of src/space. Lengths in km.
# python preview_earth.py textures                       small copies of the maps for Blender
# blender -b --python preview_earth.py -- OUT.jpg SHOT [EXPOSURE]    SHOT: 172 330 620 1500 8000 moon
import math, os, sys
import numpy as np
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../")

A = ROOT + "assets/space/"
T = ROOT + "work/space/preview/"


def textures():
    from PIL import Image
    Image.MAX_IMAGE_PIXELS = None
    os.makedirs(T, exist_ok=True)
    g = lambda f, w, h, dt="<u2": np.fromfile(A + f, dt).reshape(h, w)
    for n, w, h in (("night_world", 16384, 8192), ("night_region", 9600, 5760), ("night_inner", 8192, 8192)):
        v = g(f"earth/{n}_lin.r16", w, h) / 65535 * 655.35
        i = Image.fromarray((np.clip(np.sqrt(v / 250), 0, 1) * 255 + .5).astype(np.uint8))
        (i if n == "night_world" else i.convert("RGB")).save(T + n + ".png")         # Blender: outside a clipped picture alpha is 0 only with 3 channels
    Image.fromarray(g("earth/clouds_world_lin.r8", 16384, 8192, "u1")).save(T + "clouds.png")
    Image.fromarray(g("earth/day_world.rgba8", 8192 * 4, 4096, "u1").reshape(4096, 8192, 4)[..., :3]).save(T + "day.png")
    Image.fromarray(g("moon/color.rgba8", 8192 * 4, 4096, "u1").reshape(4096, 8192, 4)[..., :3]).save(T + "moon.png")
    Image.fromarray(g("storm/depth_sqrt.r8", 8192, 8192, "u1")).save(T + "depth.png")


def render(out, shot, exposure=0.0):
    import bpy
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import bl
    from mathutils import Vector
    RE = 6371.0
    sc = bl.setup(96, exposure=exposure)
    sc.cycles.max_bounces, sc.cycles.transparent_max_bounces = 3, 16
    geo = lambda la, lo, h=0.0: (RE + h) * np.array([math.cos(math.radians(la)) * math.cos(math.radians(lo)), math.cos(math.radians(la)) * math.sin(math.radians(lo)), math.sin(math.radians(la))])

    def grid(name, P, U, mat):
        h, w = P.shape[:2]
        q = np.arange(h * w).reshape(h, w)
        f = np.stack([q[:-1, :-1], q[1:, :-1], q[1:, 1:], q[:-1, 1:]], -1).reshape(-1, 4).astype(np.int32)
        m = bpy.data.meshes.new(name)
        m.vertices.add(h * w)
        m.vertices.foreach_set("co", P.reshape(-1, 3).astype(np.float32).reshape(-1))
        m.loops.add(f.size)
        m.loops.foreach_set("vertex_index", f.reshape(-1))
        m.polygons.add(len(f))
        m.polygons.foreach_set("loop_start", np.arange(0, f.size, 4, dtype=np.int32))
        m.polygons.foreach_set("use_smooth", np.ones(len(f), bool))
        m.uv_layers.new(name="uv").data.foreach_set("uv", U.reshape(-1, 2)[f.reshape(-1)].astype(np.float32).reshape(-1))
        m.update()
        m.validate()
        m.materials.append(mat)
        o = bpy.data.objects.new(name, m)
        sc.collection.objects.link(o)
        return o

    def globe(name, h, mat, n=1440, c=(0, 0, 0), R=RE):
        la, lo = np.radians(np.linspace(90, -90, n // 2 + 1))[:, None], np.radians(np.linspace(-180, 180, n + 1))[None, :]
        P = (R + h) * np.stack([np.cos(la) * np.cos(lo), np.cos(la) * np.sin(lo), np.sin(la) * np.ones_like(lo)], -1) + np.array(c)
        U = np.stack(np.broadcast_arrays(lo / (2 * np.pi) + .5, la / np.pi + .5), -1)
        return grid(name, P, U, mat)

    def tree(name):
        m = bpy.data.materials.new(name)
        m.use_nodes = True
        t = m.node_tree
        t.nodes.clear()
        N = lambda k, **kw: (lambda n: [setattr(n, a, v) for a, v in kw.items()] and n or n)(t.nodes.new(k))
        return m, t, N, t.links.new

    def image(N, L, t, f, box=None, color=False):
        n = N("ShaderNodeTexImage", interpolation="Linear", extension="CLIP" if box else "EXTEND")
        n.image = bpy.data.images.load(T + f)
        n.image.colorspace_settings.name = "sRGB" if color else "Non-Color"
        if box:
            m = N("ShaderNodeMapping")
            u = N("ShaderNodeUVMap")
            w, s, e, no = box
            m.inputs["Scale"].default_value = (360 / (e - w), 180 / (no - s), 1)
            m.inputs["Location"].default_value = (-(w + 180) / (e - w), -(s + 90) / (no - s), 0)
            L(u.outputs[0], m.inputs[0])
            L(m.outputs[0], n.inputs[0])
        return n
    if shot == "moon":
        m, t, N, L = tree("moon")
        d, o, i = N("ShaderNodeBsdfDiffuse"), N("ShaderNodeOutputMaterial"), image(N, L, t, "moon.png", color=True)
        L(i.outputs[0], d.inputs[0])
        L(d.outputs[0], o.inputs[0])
        h = np.fromfile(A + "moon/height_lin.r16", "<u2").reshape(5760, 11520).astype(np.float32)
        h = (h.reshape(1440, 4, 2880, 4).mean((1, 3)) - 20000) * .5e-3
        la, lo = np.radians(90 - (np.arange(1440) + .5) / 8)[:, None], np.radians((np.arange(2881) + .5) / 8 - 180)[None, :]
        h = np.concatenate([h, h[:, :1]], 1)
        P = (1737.4 + h)[..., None] * np.stack([np.cos(la) * np.cos(lo), np.cos(la) * np.sin(lo), np.sin(la) * np.ones_like(lo)], -1)
        grid("moon", P, np.stack(np.broadcast_arrays(lo / (2 * np.pi) + .5, la / np.pi + .5), -1), m)
        for x, dirv, e, c in ((1, (.35, .85, .35), 6, (1, 1, 1)), (2, (1, 0, .1), .35, (1, .3, .1))):
            l = bpy.data.lights.new("s", "SUN")
            l.energy, l.angle, l.color = e, .009, c
            ob = bpy.data.objects.new("s", l)
            ob.rotation_euler = Vector(dirv).to_track_quat("Z", "Y").to_euler()
            sc.collection.objects.link(ob)
        bl.camera((30000, 0, 0), (0, 0, 0), 2 * math.degrees(math.atan(18 / 135)), (10, 1e6))
        c = sc.camera
        c.rotation_euler = Vector((1, 0, 0)).to_track_quat("Z", "Y").to_euler()
        return bl.render(out, 1080, 1080)
    # ground: lights of three maps over dark land
    m, t, N, L = tree("ground")
    em, df, add, o = N("ShaderNodeEmission"), N("ShaderNodeBsdfDiffuse"), N("ShaderNodeAddShader"), N("ShaderNodeOutputMaterial")
    a, b, c = image(N, L, t, "night_world.png"), image(N, L, t, "night_region.png", (10, 28, 50, 52)), image(N, L, t, "night_inner.png", (23, 36.5, 35, 45.5))
    x = N("ShaderNodeMix")
    y = N("ShaderNodeMix")
    for mix, fac, p, q in ((x, b.outputs["Alpha"], a.outputs[0], b.outputs[0]), (y, c.outputs["Alpha"], x.outputs[0], c.outputs[0])):
        L(fac, mix.inputs[0])
        L(p, mix.inputs[2])
        L(q, mix.inputs[3])
    sq = N("ShaderNodeMath", operation="POWER")
    sq.inputs[1].default_value = 2
    L(y.outputs[0], sq.inputs[0])
    st = N("ShaderNodeMath", operation="MULTIPLY")
    st.inputs[1].default_value = 5
    L(sq.outputs[0], st.inputs[0])
    em.inputs[0].default_value = (1, .60, .27, 1)
    L(st.outputs[0], em.inputs[1])
    L(image(N, L, t, "day.png", color=True).outputs[0], df.inputs[0])
    L(em.outputs[0], add.inputs[0])
    L(df.outputs[0], add.inputs[1])
    L(add.outputs[0], o.inputs[0])
    globe("ground", 0, m)

    def cloud(name, tex, k, scale):          # white, as thick as the map says
        m, t, N, L = tree(name)
        i = image(N, L, t, tex)
        q, e, s = N("ShaderNodeMath", operation="POWER"), N("ShaderNodeMath", operation="POWER"), N("ShaderNodeMath", operation="MULTIPLY")
        q.inputs[1].default_value = k
        s.inputs[1].default_value = -scale
        e.inputs[0].default_value = math.e
        d, tr, mx, o = N("ShaderNodeBsdfDiffuse"), N("ShaderNodeBsdfTransparent"), N("ShaderNodeMixShader"), N("ShaderNodeOutputMaterial")
        d.inputs[0].default_value = (.8, .8, .8, 1)
        L(i.outputs[0], q.inputs[0])
        L(q.outputs[0], s.inputs[0])
        L(s.outputs[0], e.inputs[1])
        L(e.outputs[0], mx.inputs[0])
        L(d.outputs[0], mx.inputs[1])
        L(tr.outputs[0], mx.inputs[2])
        L(mx.outputs[0], o.inputs[0])
        return m
    U = geo(41.0, 28.98, 0) / RE
    E = np.cross([0, 0, 1], U)
    E /= np.linalg.norm(E)
    Nn = np.cross(U, E)
    if int(shot) < 5000:
        z = np.fromfile(A + "storm/top_lin.r16", "<u2").reshape(8192, 8192)[1::3, 1::3] / 4000.0
        n = len(z)
        s = ((np.arange(n) * 3 + 1.5) / 8192 - .5) * 1200
        e, no = s[None, :], -s[:, None]
        k = np.hypot(e, no)
        g = k / RE
        P = (RE + z)[..., None] * (np.cos(g)[..., None] * U + (np.sin(g) / np.maximum(k, 1e-6))[..., None] * (e[..., None] * E + no[..., None] * Nn))
        grid("storm", P, np.stack(np.broadcast_arrays(e / 1200 + .5, no / 1200 + .5), -1), cloud("storm", "depth.png", 2, 200 / 5))
    else:
        globe("clouds", 8, cloud("clouds", "clouds.png", 1.6, 5))
    # a low blueish light to judge the relief by, and lightning over Istanbul
    l = bpy.data.lights.new("low", "SUN")
    l.energy, l.angle, l.color = .16, .02, (.55, .7, 1)
    ob = bpy.data.objects.new("low", l)
    ob.rotation_euler = Vector((E * .85 + Nn * .30 + U * .26).tolist()).to_track_quat("Z", "Y").to_euler()
    sc.collection.objects.link(ob)
    CAM = {"172": (39.35, 27.3, 172, 41.6, 29.4, 28), "330": (44.6, 32.2, 330, 39.6, 28.2, 28), "620": (33.6, 21.5, 620, 41, 30, 28), "1500": (26, 14, 1500, 44, 22, 28), "8000": (10, 20, 8000, 30, 30, 28)}
    la, lo, h, tla, tlo, mm = CAM[shot]
    p, q = geo(la, lo, h), geo(tla, tlo)
    bl.camera(p.tolist(), q.tolist(), 2 * math.degrees(math.atan(18 / mm)), (1, 1e5))
    f = Vector((q - p).tolist()).normalized()
    r = f.cross(Vector((p / np.linalg.norm(p)).tolist())).normalized()
    from mathutils import Matrix
    sc.camera.rotation_euler = Matrix((r, r.cross(f), -f)).transposed().to_euler()
    bl.render(out, 1920, 1080)


if __name__ == "__main__":
    if "--" in sys.argv:
        a = sys.argv[sys.argv.index("--") + 1:]
        render(a[0], a[1], float(a[2]) if len(a) > 2 else 0.0)
    else:
        textures()
