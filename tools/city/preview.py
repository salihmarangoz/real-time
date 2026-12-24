"""Blender/Cycles preview: blender -b -P preview.py -- VIEW[,VIEW..] [--day] [--spp N] [--size WxH] [--out PREFIX] [--files a.rtm,b.rtm] [--cpu]
VIEW is a name from VIEWS or x,y,z/tx,ty,tz/fov (our frame: y up, z south)."""
import bpy, sys, os, struct, json, math, time
import numpy as np
from mathutils import Vector, Matrix
A = sys.argv[sys.argv.index("--") + 1:]
def opt(n, d=None): return A[A.index(n) + 1] if n in A else d
HERE = os.path.dirname(os.path.abspath(__file__)); ASSET = opt("--assets", f"{HERE}/../../assets/city")
VIEWS = dict(
    hagia=(( -75, 95, 95), (178, 62, -18), 50), origin60=((-12, 95, 25), (178, 58, -18), 62), street=((10, 38.2, 40), (170, 62, -18), 55),
    sarayburnu=((560, 230, -620), (4300, 90, -4700), 48), high=((700, 2500, 2600), (-900, 0, -900), 55), high5=((3500, 5000, 6500), (-600, 0, -2200), 55),
    roofs=((-700, 105, 350), (-1200, 45, -900), 55), eminonu=((250, 140, -1500), (-700, 40, -700), 50), galata=((-150, 95, -900), (-330, 60, -1950), 45),
    skyline=((600, 25, -2300), (-600, 60, -300), 40), bridge=((3300, 60, -3300), (4700, 70, -4500), 50), bluemosque=((60, 80, 130), (-100, 60, 340), 55))
S = bpy.context.scene
bpy.ops.wm.read_factory_settings(use_empty=True); S = bpy.context.scene
day = "--day" in A; spp = int(opt("--spp", "96")); w, h = map(int, opt("--size", "1600x900").split("x"))
S.render.engine = "CYCLES"; C = S.cycles; C.device = "GPU"; C.samples = spp; C.use_denoising = True; C.denoiser = "OPENIMAGEDENOISE"; C.denoising_use_gpu = True
C.max_bounces = 4; C.diffuse_bounces = 2; C.glossy_bounces = 3; C.shading_system = True; C.sample_clamp_indirect = 8
if "--cpu" in A: C.device = "CPU"; C.denoising_use_gpu = False; S.render.threads_mode = "FIXED"; S.render.threads = 12      # quick looks while the GPU is taken
else:
    pr = bpy.context.preferences.addons["cycles"].preferences; pr.compute_device_type = "OPTIX"; pr.get_devices()
    for d in pr.devices: d.use = d.type == "OPTIX"
S.render.resolution_x, S.render.resolution_y = w, h
S.view_settings.view_transform = "AgX"; S.view_settings.exposure = float(opt("--exp", "0"))

def tob(p): p = np.asarray(p); return np.stack([p[..., 0], -p[..., 2], p[..., 1]], -1)      # y up, z south -> Blender z up, y north
def load(path):
    with open(path, "rb") as f:
        f.read(4); v, t, fl = struct.unpack("<III", f.read(12)); pos = np.fromfile(f, np.float32, 3 * v).reshape(-1, 3)
        nrm = np.fromfile(f, np.float32, 3 * v).reshape(-1, 3) if fl & 1 else None; uv = np.fromfile(f, np.float32, 2 * v).reshape(-1, 2) if fl & 2 else None
        idx = np.fromfile(f, np.uint32, 3 * t).reshape(-1, 3); tid = np.fromfile(f, np.uint32, t) if fl & 4 else np.zeros(t, np.uint32)
    return pos, nrm, uv, idx, tid
txt = bpy.data.texts.load(f"{HERE}/facade.osl")
gl = f"{HERE}/../../work/city/groundlight_lin.exr"; gl = gl if os.path.exists(gl) else ""
def material():
    m = bpy.data.materials.new("city"); m.use_nodes = True; nt = m.node_tree; nt.nodes.clear()
    o = nt.nodes.new("ShaderNodeOutputMaterial"); s = nt.nodes.new("ShaderNodeScript"); s.mode = "INTERNAL"; s.script = txt; s.update()
    for name in ("num", "type"):
        a = nt.nodes.new("ShaderNodeAttribute"); a.attribute_name = name; nt.links.new(a.outputs["Fac"], s.inputs[name])
    for q in ("alb", "em"): a = nt.nodes.new("ShaderNodeAttribute"); a.attribute_name = q; nt.links.new(a.outputs["Color"], s.inputs[q])
    u = nt.nodes.new("ShaderNodeUVMap"); nt.links.new(u.outputs[0], s.inputs["UVW"])
    s.inputs["glmap"].default_value = gl; s.inputs["glscale"].default_value = float(opt("--gl", "1")); s.inputs["day"].default_value = 1.0 if day else 0.0
    s.inputs["litness"].default_value = 0.0 if day else float(opt("--lit", ".3"))
    nt.links.new(s.outputs[0], o.inputs[0]); m.cycles.emission_sampling = "NONE"; return m
mat = material(); tot = 0
NUM = json.load(open(f"{ASSET}/numbers.json")) if os.path.exists(f"{ASSET}/numbers.json") else {}; ALB = np.ones((1 + max([v["num"] - (1 << 20) for v in NUM.values()] or [0]), 4), np.float32)
for v in NUM.values(): ALB[v["num"] - (1 << 20), :3] = v["albedo"]
EMI = np.zeros_like(ALB)
for v in NUM.values(): EMI[v["num"] - (1 << 20), :3] = v.get("emit", (0, 0, 0))
files = opt("--files"); files = files.split(",") if files else sorted(f for f in os.listdir(ASSET) if f.endswith(".rtm") and not f.startswith("tree"))
def mesh(name, pos, nrm, uv, idx, tid):
    me = bpy.data.meshes.new(name); T = len(idx)
    me.vertices.add(len(pos)); me.vertices.foreach_set("co", tob(pos).ravel()); me.loops.add(3 * T); me.loops.foreach_set("vertex_index", idx.astype(np.int32).ravel())
    me.polygons.add(T); me.polygons.foreach_set("loop_start", np.arange(0, 3 * T, 3, dtype=np.int32))
    if uv is not None: me.uv_layers.new(name="UVMap").uv.foreach_set("vector", uv[idx.ravel()].ravel())
    for n, a in (("num", tid >> 4), ("type", tid & 15)): me.attributes.new(n, "INT", "FACE").data.foreach_set("value", a.astype(np.int32))
    if (tid >> 4 >= 1 << 20).any(): [me.attributes.new(q, "FLOAT_COLOR", "FACE").data.foreach_set("color", (A_[np.clip((tid >> 4).astype(np.int64) - (1 << 20), 0, len(ALB) - 1)] * (tid >> 4 >= 1 << 20)[:, None]).astype(np.float32).ravel()) for q, A_ in (("alb", ALB), ("em", EMI))]
    me.update(calc_edges=False)
    if nrm is not None: me.normals_split_custom_set_from_vertices(tob(nrm))
    me.materials.append(mat); return me
for f in files: q = load(f"{ASSET}/{f}"); tot += len(q[3]); S.collection.objects.link(bpy.data.objects.new(f, mesh(f, *q)))
print("triangles", tot)
def trees(cam):
    """instances of the three models as the engine makes them; the light models and the farthest ones, baked, only here"""
    f = f"{ASSET}/trees.bin"
    if "--notrees" in A or not os.path.exists(f): return
    q = np.fromfile(f, np.float32).reshape(-1, 8); lod = np.digitize(np.hypot(q[:, 0] - cam[0], q[:, 2] - cam[2]), (260, 1200)); RAD = (.36, .26, .11)
    for k, n in enumerate(("broad", "pine", "cypress")):
        for l in range(3):
            j = np.flatnonzero((q[:, 6] == k) & (lod == l)); g = f"{ASSET}/tree_{n}{('', '_1', '_2')[l]}.rtm"
            if not len(j) or not os.path.exists(g): continue
            pos, nrm, uv, idx, tid = load(g); s = q[j, 4] / RAD[k]; c, a = np.cos(q[j, 5]), np.sin(q[j, 5])
            if l < 2:
                me = mesh(g, pos, nrm, uv, idx, tid)
                for t, si, ci, ai in zip(q[j].tolist(), s.tolist(), c.tolist(), a.tolist()): ob = bpy.data.objects.new("tree", me); ob.matrix_world = Matrix(((ci * si, ai * si, 0, t[0]), (-ai * si, ci * si, 0, -t[2]), (0, 0, t[3], t[1]), (0, 0, 0, 1))); S.collection.objects.link(ob)
            else:
                X, Y, Z = (pos[None, :, i] for i in range(3)); s, c, a, h = (v[:, None] for v in (s, c, a, q[j, 3])); W_ = np.stack([c * s * X - a * s * Z + q[j, 0, None], h * Y + q[j, 1, None], a * s * X + c * s * Z + q[j, 2, None]], -1); X, Y, Z = (nrm[None, :, i] for i in range(3)); Nn = np.stack([c * X - a * Z, np.repeat(Y, len(j), 0), a * X + c * Z], -1); S.collection.objects.link(bpy.data.objects.new("trees", mesh("trees", W_.reshape(-1, 3), Nn.reshape(-1, 3), np.tile(uv, (len(j), 1)), (idx[None].astype(np.int64) + len(pos) * np.arange(len(j))[:, None, None]).reshape(-1, 3), np.tile(tid, len(j)))))
# sea
def simple(name, base, rough=.5, metal=0, emit=None, strength=0):
    m = bpy.data.materials.new(name); m.use_nodes = True; b = m.node_tree.nodes["Principled BSDF"]
    b.inputs["Base Color"].default_value = (*base, 1); b.inputs["Roughness"].default_value = rough; b.inputs["Metallic"].default_value = metal
    if emit: b.inputs["Emission Color"].default_value = (*emit, 1); b.inputs["Emission Strength"].default_value = strength; m.cycles.emission_sampling = "NONE"
    return m
sea = bpy.data.meshes.new("sea"); r = 6e4; sea.from_pydata([(-r, -r, 0), (r, -r, 0), (r, r, 0), (-r, r, 0)], [], [(0, 1, 2, 3)]); sm = simple("sea", (.012, .02, .028), .12)
nt = sm.node_tree; nz = nt.nodes.new("ShaderNodeTexNoise"); nz.inputs["Scale"].default_value = .12; nz.inputs["Detail"].default_value = 6
tc = nt.nodes.new("ShaderNodeTexCoord"); bp = nt.nodes.new("ShaderNodeBump"); bp.inputs["Strength"].default_value = .25; bp.inputs["Distance"].default_value = 1.2
nt.links.new(tc.outputs["Object"], nz.inputs["Vector"]); nt.links.new(nz.outputs[0], bp.inputs["Height"]); nt.links.new(bp.outputs[0], nt.nodes["Principled BSDF"].inputs["Normal"])
sea.materials.append(sm); S.collection.objects.link(bpy.data.objects.new("sea", sea))
# lamps as small glowing octahedra, larger with distance so they stay visible
def lamps(cam):
    f = f"{ASSET}/lamps.bin"
    if day or not os.path.exists(f): return None
    L = np.fromfile(f, np.float32).reshape(-1, 7); p = tob(L[:, :3]); d = np.linalg.norm(p - cam, axis=1)
    s = np.clip(d * .00055, .12, 14); o = np.array([(1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0), (0, 0, 1), (0, 0, -1)], np.float32)
    v = (p[:, None] + o[None] * s[:, None, None]).reshape(-1, 3); fc = np.array([(0, 2, 4), (2, 1, 4), (1, 3, 4), (3, 0, 4), (2, 0, 5), (1, 2, 5), (3, 1, 5), (0, 3, 5)])
    idx = (fc[None] + 6 * np.arange(len(p))[:, None, None]).reshape(-1, 3); me = bpy.data.meshes.new("lamps"); T = len(idx)
    me.vertices.add(len(v)); me.vertices.foreach_set("co", v.ravel()); me.loops.add(3 * T); me.loops.foreach_set("vertex_index", idx.astype(np.int32).ravel())
    me.polygons.add(T); me.polygons.foreach_set("loop_start", np.arange(0, 3 * T, 3, dtype=np.int32))
    c = np.repeat(np.concatenate([L[:, 3:6] * (L[:, 6:7] * 1000 / (2.0 * s[:, None] ** 2)), np.ones((len(L), 1))], 1), 8, 0).astype(np.float32)
    me.attributes.new("col", "FLOAT_COLOR", "FACE").data.foreach_set("color", c.ravel()); me.update(calc_edges=False)
    m = bpy.data.materials.new("lamp"); m.use_nodes = True; nt = m.node_tree; nt.nodes.clear(); e = nt.nodes.new("ShaderNodeEmission"); a = nt.nodes.new("ShaderNodeAttribute"); a.attribute_name = "col"
    out = nt.nodes.new("ShaderNodeOutputMaterial"); nt.links.new(a.outputs["Color"], e.inputs[0]); e.inputs[1].default_value = float(opt("--lamp", "1.0")); nt.links.new(e.outputs[0], out.inputs[0]); m.cycles.emission_sampling = "NONE"
    me.materials.append(m); ob = bpy.data.objects.new("lamps", me); ob.visible_shadow = False; ob.visible_diffuse = False; S.collection.objects.link(ob); return ob
def floods(cam, reach=float(opt("--reach", "5000"))):
    f = f"{ASSET}/floods.bin"
    if day or not os.path.exists(f): return
    for q in np.fromfile(f, np.float32).reshape(-1, 12):
        if np.linalg.norm(q[[0, 2]] - np.array([cam[0], cam[2]])) > reach: continue
        li = bpy.data.lights.new("flood", "SPOT"); li.energy = 4 * math.pi * 1000 * float(q[9]); li.color = q[6:9].tolist(); li.shadow_soft_size = .15; o = math.acos(max(-1, min(1, float(q[11])))); li.spot_size = 2 * o; li.spot_blend = max(0, min(1, 1 - math.tan(math.acos(float(q[10]))) / max(1e-3, math.tan(min(o, 1.5)))))
        ob = bpy.data.objects.new("flood", li); ob.location = tob(q[:3]).tolist(); ob.rotation_euler = Vector(tob(q[3:6]).tolist()).to_track_quat("-Z", "Y").to_euler(); S.collection.objects.link(ob)
W = bpy.data.worlds.new("w"); S.world = W; W.use_nodes = True; bg = W.node_tree.nodes["Background"]
if day:
    sk = W.node_tree.nodes.new("ShaderNodeTexSky"); sk.sun_elevation = math.radians(float(opt("--sun", "38"))); sk.sun_rotation = math.radians(float(opt("--az", "215"))); sk.sun_intensity = .6
    W.node_tree.links.new(sk.outputs[0], bg.inputs[0]); bg.inputs[1].default_value = .12
else:
    bg.inputs[0].default_value = (1.0, .66, .46, 1); bg.inputs[1].default_value = float(opt("--sky", ".10"))      # cloud base lit by the city, cd/m2
    bolt = [float(q) for q in opt("--bolt", "1500,900,-2600").split(",")]; en = float(opt("--flash", "1.0"))
    for k in range(5) if en > 0 else ():
        li = bpy.data.lights.new("bolt", "POINT"); li.energy = 4 * math.pi * en * 1.0e9 / 5; li.color = (.72, .78, 1.0); li.shadow_soft_size = 25; ob = bpy.data.objects.new("bolt", li)
        ob.location = tob([bolt[0] + 60 * math.sin(k * 2.1), bolt[1] * (k + .6) / 5, bolt[2] + 50 * math.cos(k * 1.7)]); S.collection.objects.link(ob)
cam = bpy.data.cameras.new("c"); co = bpy.data.objects.new("c", cam); S.collection.objects.link(co); S.camera = co; cam.clip_end = 1.2e5; cam.clip_start = .5
S.view_layers[0].use_pass_z = True
lo = None; t0 = time.time(); v0 = A[0].split("+")[0]; v0 = VIEWS[v0][0] if v0 in VIEWS else [float(q) for q in v0.split("/")[0].split(",")]; floods(v0); trees(v0)

for i_, v in enumerate(A[0].split("+")):
    p, t, fov = VIEWS[v] if v in VIEWS else [[float(q) for q in s.split(",")] if "," in s else float(s) for s in v.split("/")]
    P = Vector(tob(p).tolist()); T = Vector(tob(t).tolist()); co.location = P; co.rotation_euler = (T - P).to_track_quat("-Z", "Y").to_euler(); cam.lens_unit = "FOV"; cam.angle = math.radians(fov)
    if lo: bpy.data.objects.remove(lo)
    lo = lamps(np.array(P)); n = v if v in VIEWS else f"view{i_ or ''}"
    hz = float(opt("--haze", "0.00006" if not day else "0.00003"))
    # haze: composited from depth afterwards
    S.render.image_settings.media_type = "MULTI_LAYER_IMAGE"; S.render.image_settings.color_depth = "16"
    fp = f"{opt('--out', f'{HERE}/../../out/city/pv_')}{n}"; S.render.filepath = fp + ".exr"
    cam.show_mist = False; W.mist_settings.start = 0; W.mist_settings.depth = 40000; W.mist_settings.falloff = "LINEAR"; S.view_layers[0].use_pass_mist = True
    bpy.ops.render.render(write_still=True); print("rendered", n, round(time.time() - t0, 1), flush=True)
