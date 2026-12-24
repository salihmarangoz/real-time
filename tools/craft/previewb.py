"""Pictures of a craft to be judged beside photographs, in Blender's Cycles on the CPU:
  tools/craft/previewb.sh NAME SHOT [SHOT ...] [--spp 40] [--size 1280x720] [--flash 1] [--earth DEGREES] [--dim .02] [--exp 0] [--hide PREFIX,PREFIX (materials)] [--clay] [--nodof] [--room .6]
SHOT: a shot of NAME.json, or  eye/at/mm[/f-number[/light[/earth[/up]]]]  with x,y,z triples; light: where the hard light comes from; earth: where the Earth stands (0,-1,0 unless told); up: what is up in the picture (0,1,0).
--earth: radius of the Earth in degrees, a dark ball with towns and a thin ring of twilight at -y. --flash 0: only the dim light, the silhouette.
Materials are drawn by kind as the demo's shaders should draw them: foil gets its fine crinkle here, cells their grid, mesh its wires."""
import bpy, json, math, os, sys, time
import numpy as np
from mathutils import Matrix, Vector

A = sys.argv[sys.argv.index("--") + 1:]; FLAG = ("--clay", "--nodof", "--gpu")
def opt(n, d=None): return A[A.index(n) + 1] if n in A else d
HERE = os.path.dirname(os.path.abspath(__file__)); ASSET = opt("--assets", os.path.join(HERE, "../../assets/craft")); OUT = opt("--out", os.path.join(HERE, "../../out/craftb"))
name, shots, k = A[0], [], 1
while k < len(A):
    if A[k].startswith("--"): k += 1 if A[k] in FLAG else 2
    else: shots.append(A[k]); k += 1
info = json.load(open(f"{ASSET}/{name}.json")); hide = set(opt("--hide", "").split(",")); b = lambda p: Vector((p[0], -p[2], p[1]))

bpy.ops.wm.read_factory_settings(use_empty=True); S = bpy.context.scene; S.render.engine = "CYCLES"; C = S.cycles
C.samples = int(opt("--spp", "40")); C.use_denoising = True; C.denoiser = "OPENIMAGEDENOISE"; C.denoising_input_passes = "RGB_ALBEDO_NORMAL"; C.max_bounces = int(opt("--bounces", "16")); C.glossy_bounces = int(opt("--bounces", "10")); C.transmission_bounces = int(opt("--bounces", "16")); C.diffuse_bounces = 2; C.transparent_max_bounces = 16; C.sample_clamp_indirect = float(opt("--clamp", "8")); C.blur_glossy = .1; C.caustics_reflective = True; C.caustics_refractive = True
if "--gpu" in A:
    pr = bpy.context.preferences.addons["cycles"].preferences; pr.compute_device_type = "OPTIX"; pr.get_devices(); C.device = "GPU"
    for d in pr.devices: d.use = d.type == "OPTIX"
else: C.device = "CPU"; S.render.threads_mode = "FIXED"; S.render.threads = int(opt("--threads", "12"))
w, h = map(int, opt("--size", "1280x720").split("x")); S.render.resolution_x, S.render.resolution_y = w, h; S.view_settings.view_transform = "AgX"; S.view_settings.look = "AgX - Medium High Contrast"; S.view_settings.exposure = float(opt("--exp", "0")); S.render.image_settings.file_format = "PNG"

class Nodes:
    def __init__(s, name): s.m = bpy.data.materials.new(name); s.m.use_nodes = True; s.t = s.m.node_tree; s.t.nodes.clear(); s.out = s.t.nodes.new("ShaderNodeOutputMaterial")
    def n(s, kind, ins=None, **kw):
        o = s.t.nodes.new("ShaderNode" + kind)
        for a, v in kw.items(): setattr(o, a, v)
        for a, v in (ins or {}).items(): s.link(v, o.inputs[a])
        return o
    def link(s, v, i):
        if isinstance(v, bpy.types.NodeSocket): s.t.links.new(v, i)
        else: i.default_value = v
    def math(s, op, a, b=0., c=0.): o = s.n("Math", operation=op); [s.link(v, o.inputs[i]) for i, v in enumerate((a, b, c))]; return o.outputs[0]
    def vec(s, op, a, b=(0, 0, 0), scale=None):
        o = s.n("VectorMath", operation=op); s.link(a, o.inputs[0]); s.link(b, o.inputs[1])
        if scale is not None: s.link(scale, o.inputs["Scale"])
        return o.outputs[0]
    def mix(s, f, a, b): o = s.n("Mix", data_type="RGBA"); s.link(f, o.inputs[0]); s.link(a, o.inputs[6]); s.link(b, o.inputs[7]); return o.outputs[2]
    def grid(s, uv, g, corner=0.):
        """1 on the lines between unit squares of uv; -> line, square"""
        q = s.n("SeparateXYZ", {"Vector": uv}); e = [s.math("ABSOLUTE", s.math("SUBTRACT", s.math("FRACT", q.outputs[i]), .5)) for i in (0, 1)]; l = s.math("MAXIMUM", *(s.math("GREATER_THAN", x, .5 - y) for x, y in zip(e, g if isinstance(g, (tuple, list)) else (g, g)))); l = s.math("MAXIMUM", l, s.math("GREATER_THAN", s.math("ADD", *e), 1 - corner)) if corner else l; return l, s.vec("FLOOR", uv), q
    def tilt(s, cell, amt, nrm): r = s.n("TexWhiteNoise", {"Vector": cell}, noise_dimensions="3D").outputs["Color"]; return s.vec("NORMALIZE", s.vec("ADD", nrm, s.vec("SCALE", s.vec("SUBTRACT", r, (.5, .5, .5)), scale=amt)))
def rgba(c): return (*c, 1)
def threads(N, m):
    """a knit of thin round wires at 45 degrees to u and v: each scatters light in a cone round itself, forward and back"""
    u = N.n("Tangent", direction_type="UV_MAP").outputs[0]; n = N.n("NewGeometry").outputs["Normal"]; v = N.vec("CROSS_PRODUCT", n, u); out = []
    for s in (1, -1):
        t = N.vec("NORMALIZE", N.vec("ADD", u, N.vec("SCALE", v, scale=s))); out += [N.n("BsdfHair", {"Color": rgba(m["color"]), "RoughnessU": .42, "RoughnessV": 1., "Tangent": t}, component=k).outputs[0] for k in ("Reflection", "Transmission")]
    a, b, c, d = out; return N.n("MixShader", {0: .5, 1: N.n("MixShader", {0: .4, 1: a, 2: b}).outputs[0], 2: N.n("MixShader", {0: .4, 1: c, 2: d}).outputs[0]}).outputs[0]
def crinkle(N, amount, sizes):
    """fine creases of foil: facets with a tilt of their own on several scales, not waves"""
    P, v = N.n("TexCoord").outputs["Object"], N.n("NewGeometry").outputs["Normal"]
    for k, (size, amt) in enumerate(sizes): warp = N.n("TexNoise", {"Vector": P, "Scale": .6 / size, "Detail": 2}).outputs["Color"]; q = N.vec("ADD", N.vec("ADD", P, N.vec("SCALE", N.vec("SUBTRACT", warp, (.5, .5, .5)), scale=size * 1.6)), (3.1 * k, 1.7 * k, .3)); c = N.n("TexVoronoi", {"Vector": q, "Scale": 1 / size}, feature="F1").outputs["Color"]; v = N.vec("ADD", v, N.vec("SCALE", N.vec("SUBTRACT", c, (.5, .5, .5)), scale=amt * amount))
    return N.vec("NORMALIZE", v)
def pbr(N, m, **ins): d = {"Base Color": rgba(m["color"]), "Roughness": m["rough"], "Metallic": m["metal"], "IOR": 1.5}; d.update({a.replace("_", " "): v for a, v in ins.items()}); return N.n("BsdfPrincipled", d).outputs[0]

def material(i, m):
    N = Nodes(f"{i} {m['name']}"); kind = m["kind"]; uv = N.n("UVMap").outputs[0]; x = m.get("look", {}); G = N.n("NewGeometry").outputs["Normal"]
    if "--clay" in A: sh = pbr(N, dict(color=(.5, .5, .5), rough=.5, metal=0))
    elif kind == "foil": nn = crinkle(N, float(opt("--crinkle", ".12")) * x.get("crinkle", 1.), [(.022, .16), (.008, .16), (.003, .10)]); d = x.get("dots"); q = N.vec("SUBTRACT", N.vec("FRACTION", N.vec("SCALE", N.vec("MULTIPLY", uv, (1, 1, 0)), scale=1000 / d)), (.5, .5, 0)) if d else 0; k = N.math("LESS_THAN", N.n("VectorMath", {0: q}, operation="LENGTH").outputs["Value"], .24) if d else 0; sh = pbr(N, m, Normal=nn, **(dict(Roughness=N.math("ADD", m["rough"], N.math("MULTIPLY", k, .35)), Base_Color=N.mix(k, rgba(m["color"]), rgba([v * .35 for v in m["color"]]))) if d else {}))
    elif kind == "cells":
        line, cell, q = N.grid(uv, x.get("gap", (.012, .012)), x.get("corner", .06)); f = N.math("FRACT", q.outputs[0]); bus = N.math("LESS_THAN", N.math("ABSOLUTE", N.math("SUBTRACT", N.math("FRACT", N.math("MULTIPLY", f, x.get("busbars", 3))), .5)), x.get("buswidth", .02)); nn = N.tilt(cell, x.get("tilt", .012), G)
        col = N.mix(line, N.mix(bus, rgba(m["color"]), rgba((.5, .5, .52))), rgba(x.get("gapcolor", (.03, .03, .035)))); sh = pbr(N, m, Base_Color=col, Coat_Weight=1., Coat_Roughness=.03, Coat_Normal=nn, Normal=nn, Roughness=.35)
    elif kind == "mirror" and x.get("tiles"): line, cell, q = N.grid(uv, x.get("gap", .008)); nn = N.tilt(cell, x.get("tilt", .0016), G); sh = pbr(N, m, Base_Color=N.mix(line, rgba(m["color"]), rgba((.05, .05, .05))), Normal=nn)
    elif kind == "glass":                                                       # a coated face: what the coating mirrors in each colour, more at a slant; the rest goes through
        n0 = x.get("ior", 1.5); f0 = ((n0 - 1) / (n0 + 1)) ** 2; fr = N.n("Fresnel", {"IOR": n0}).outputs[0]; k = N.math("MAXIMUM", N.math("DIVIDE", N.math("SUBTRACT", fr, f0), 1 - f0), 0.); r = N.mix(k, rgba(x.get("coat", (f0,) * 3)), (1, 1, 1, 1)); inv = N.n("Invert", {"Color": r}).outputs[0]
        sh = N.n("AddShader", {0: N.n("BsdfRefraction", {"Color": inv, "Roughness": 0., "IOR": n0}).outputs[0], 1: N.n("BsdfGlossy", {"Color": r, "Roughness": 0.}).outputs[0]}).outputs[0]
    elif kind == "mesh": k = 10 / x.get("pitch", 10) / 2 ** .5; line, cell, q = N.grid(N.vec("ADD", N.vec("SCALE", N.vec("MULTIPLY", uv, (1, 1, 0)), scale=k), N.vec("MULTIPLY", N.n("CombineXYZ", {0: q0[1], 1: q0[0]}).outputs[0], (-k, k, 0))) if (q0 := N.n("SeparateXYZ", {"Vector": uv}).outputs) else uv, x.get("wire", .05)); sh = N.n("MixShader", {0: line, 1: N.n("BsdfTransparent").outputs[0], 2: threads(N, m)}).outputs[0]     # round wires throw light forward too
    elif kind in ("metal", "paint", "black", "ablative") and not x.get("clean"):  # nothing is uniform: roughness and shade vary a little on the scale of a hand
        ns = N.n("TexNoise", {"Vector": N.n("TexCoord").outputs["Object"], "Scale": x.get("scale", 160.), "Detail": 6}).outputs[0]; r = N.math("ADD", m["rough"] * .8, N.math("MULTIPLY", ns, m["rough"] * .4)); f = N.math("ADD", .92, N.math("MULTIPLY", ns, .16)); hsv = N.n("HueSaturation", {"Value": f, "Color": rgba(m["color"])}).outputs[0]; sh = pbr(N, m, Roughness=r, Base_Color=hsv)
    else: sh = pbr(N, m)
    N.t.links.new(sh, N.out.inputs[0]); return N.m

with open(f"{ASSET}/{name}.rtm", "rb") as f:
    f.read(4); nv, nt, fl = (int(v) for v in np.fromfile(f, "<u4", 3)); P = np.fromfile(f, "<f4", 3 * nv).reshape(-1, 3); NR = np.fromfile(f, "<f4", 3 * nv).reshape(-1, 3); UV = np.fromfile(f, "<f4", 2 * nv).reshape(-1, 2); I = np.fromfile(f, "<u4", 3 * nt).reshape(-1, 3); K = np.fromfile(f, "<u4", nt)
mats = {int(i): m for i, m in info["materials"].items()}; gone = [i for i, m in mats.items() if any(h and m["name"].startswith(h) for h in hide)]
if gone: q = ~np.isin(K, gone); I, K = I[q], K[q]; nt = len(I)
zup = lambda p: np.stack([p[:, 0], -p[:, 2], p[:, 1]], 1); me = bpy.data.meshes.new(name); index = np.zeros(nt, np.int32)
for j, i in enumerate(np.unique(K)): me.materials.append(material(int(i), mats[int(i)])); index[K == i] = j
me.vertices.add(nv); me.vertices.foreach_set("co", zup(P).ravel()); me.loops.add(3 * nt); me.loops.foreach_set("vertex_index", I.astype(np.int32).ravel()); me.polygons.add(nt); me.polygons.foreach_set("loop_start", np.arange(0, 3 * nt, 3, dtype=np.int32)); me.polygons.foreach_set("material_index", index); me.polygons.foreach_set("use_smooth", np.ones(nt, bool))
me.uv_layers.new(name="UVMap").uv.foreach_set("vector", UV[I.ravel()].ravel()); me.update(calc_edges=False); at_ = me.attributes.new("custom_normal", "FLOAT_VECTOR", "POINT"); at_.data.foreach_set("vector", zup(NR).ravel()); print("normals", me.has_custom_normals, me.normals_domain); S.collection.objects.link(bpy.data.objects.new(name, me))

def disc(R, D):
    """the night side of the Earth, far below: towns, a storm, a ring of twilight"""
    N = Nodes("earth"); p = N.n("TexCoord").outputs["Object"]; r = N.math("DIVIDE", N.vec("LENGTH", p) if False else N.n("VectorMath", {0: p}, operation="LENGTH").outputs["Value"], R); vo = N.n("TexVoronoi", {"Vector": p, "Scale": 60 / R}).outputs["Distance"]; nz = N.n("TexNoise", {"Vector": p, "Scale": 3 / R, "Detail": 6}).outputs[0]
    pt = N.math("MAXIMUM", N.math("SUBTRACT", .2, vo)); land = N.math("MAXIMUM", N.math("SUBTRACT", nz, .52)); town = N.math("MULTIPLY", N.math("MULTIPLY", pt, land), 60.); rim = N.math("POWER", N.math("MINIMUM", r, 1.), 60.)
    e = N.n("AddShader", {0: N.n("Emission", {"Color": (1, .62, .28, 1), "Strength": town}).outputs[0], 1: N.n("Emission", {"Color": (.25, .5, 1, 1), "Strength": N.math("MULTIPLY", rim, .8)}).outputs[0]}).outputs[0]; N.t.links.new(e, N.out.inputs[0])
    bpy.ops.mesh.primitive_circle_add(vertices=256, radius=R, fill_type="NGON"); o = bpy.context.object; o.data.materials.append(N.m); o["far"] = D; return o
def spot(D):
    """the lightning as what it is: a tiny, very bright place in front of the Earth; mirrors and lenses can focus it"""
    a = math.radians(float(opt("--spot", ".12"))); N = Nodes("lightning"); N.t.links.new(N.n("Emission", {"Color": (.93, .96, 1., 1), "Strength": 6 * float(opt("--flash", "1")) / (math.pi * a * a)}).outputs[0], N.out.inputs[0]); bpy.ops.mesh.primitive_circle_add(vertices=48, radius=math.tan(a) * D, fill_type="NGON"); o = bpy.context.object; o.data.materials.append(N.m); o["far"] = D; return o
if opt("--earth"): D = 2000.; disc(math.tan(math.radians(float(opt("--earth")))) * D, D)

W = bpy.data.worlds.new("w"); S.world = W; W.use_nodes = True; t = W.node_tree; bg = t.nodes["Background"]; dim = float(opt("--dim", ".015")); tc = t.nodes.new("ShaderNodeTexCoord"); sp = t.nodes.new("ShaderNodeVectorMath"); sp.operation = "DOT_PRODUCT"; t.links.new(tc.outputs["Generated"], sp.inputs[0]); mr = t.nodes.new("ShaderNodeMapRange"); t.links.new(sp.outputs["Value"], mr.inputs[0]); mr.inputs[1].default_value = .05; mr.inputs[2].default_value = -.35; e = t.nodes.new("ShaderNodeMath"); e.operation = "MULTIPLY"; t.links.new(mr.outputs[0], e.inputs[0]); e.inputs[1].default_value = dim; lp = t.nodes.new("ShaderNodeLightPath"); e2 = t.nodes.new("ShaderNodeMath"); e2.operation = "MULTIPLY"; inv = t.nodes.new("ShaderNodeMath"); inv.operation = "SUBTRACT"; inv.inputs[0].default_value = 1.; t.links.new(lp.outputs["Is Camera Ray"], inv.inputs[1]); t.links.new(e.outputs[0], e2.inputs[0]); t.links.new(inv.outputs[0], e2.inputs[1]); t.links.new(e2.outputs[0], bg.inputs[1]); bg.inputs[0].default_value = (1., .66, .36, 1)
if opt("--room"):                                             # a clean room full of lamps, to compare folds with photographs taken there
    nz = t.nodes.new("ShaderNodeTexBrick"); nz.inputs["Color1"].default_value = (1, 1, 1, 1); nz.inputs["Color2"].default_value = (.10, .11, .12, 1); nz.inputs["Mortar"].default_value = (.02, .02, .02, 1); nz.inputs["Scale"].default_value = 3.; nz.inputs["Mortar Size"].default_value = .05; t.links.new(tc.outputs["Generated"], nz.inputs["Vector"]); t.links.new(nz.outputs[0], bg.inputs[0]); [t.links.remove(l) for l in list(bg.inputs[1].links)]; bg.inputs[1].default_value = float(opt("--room"))
fl_ = float(opt("--flash", "1")); sun = bpy.data.lights.new("flash", "SUN"); sun.energy = 6 * fl_; sun.angle = math.radians(float(opt("--soft", ".5"))); sun.color = (.93, .96, 1.); so = bpy.data.objects.new("flash", sun)
if fl_ > 0: S.collection.objects.link(so)
cam = bpy.data.cameras.new("c"); co = bpy.data.objects.new("c", cam); S.collection.objects.link(co); S.camera = co; cam.sensor_width = 36; cam.clip_start = .001; cam.clip_end = 1e5; os.makedirs(OUT, exist_ok=True); t0 = time.time()
for n, s in enumerate(shots):
    if s in info.get("shots", {}): q = info["shots"][s]; eye, at, mm, fn, light, tag = q["eye"], q["at"], q["mm"], q.get("f", 4), q.get("light"), s; earth, up = q.get("earth"), q.get("up")
    else: q = s.split("/"); v = lambda a: [float(z) for z in a.split(",")]; eye, at, mm, fn, light, tag = v(q[0]), v(q[1]), float(q[2]), float(q[3]) if len(q) > 3 else 11, v(q[4]) if len(q) > 4 else None, f"view{n}"; earth, up = v(q[5]) if len(q) > 5 else None, v(q[6]) if len(q) > 6 else None
    E, D = b(eye), b(at); co.location = E; fw = (D - E).normalized(); rt = fw.cross(b(up)).normalized() if up else 0; co.rotation_euler = Matrix((rt, rt.cross(fw), -fw)).transposed().to_euler() if up else fw.to_track_quat("-Z", "Y").to_euler(); ed = b(earth or (0, -1, 0)).normalized(); sp.inputs[1].default_value = -ed; cam.lens = mm; cam.dof.use_dof = "--nodof" not in A; cam.dof.focus_distance = (D - E).length; cam.dof.aperture_fstop = fn; cam.dof.aperture_blades = 9
    if light is None: r = (D - E).normalized(); u = r.cross(Vector((0, 0, 1))) if abs(r.z) < .95 else Vector((1, 0, 0)); light_ = u.normalized() * .8 + Vector((0, 0, -.25)) - r * .4
    else: light_ = b(light)
    below = light is not None and light_.normalized().dot(ed) > .99999                          # straight from the Earth: the spot, not the lamp
    if below and fl_ > 0 and "lightning" not in bpy.data.materials: spot(1900.)
    so.hide_render = below
    for o in bpy.data.objects:
        if o.data and getattr(o.data, "materials", None) and o.data.materials[0].name == "lightning": o.hide_render = not below
    for o in bpy.data.objects:
        if "far" in o: o.location = ed * o["far"]; o.rotation_euler = (-ed).to_track_quat("Z", "Y").to_euler()
    so.rotation_euler = light_.normalized().to_track_quat("Z", "Y").to_euler(); S.render.filepath = f"{OUT}/{name}_{opt('--tag', '')}{tag}.png"; bpy.ops.render.render(write_still=True); print(f"rendered {name}_{tag} {time.time() - t0:.0f} s", flush=True)
