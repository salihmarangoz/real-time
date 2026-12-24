"""Pictures of a finished craft, to be judged beside photographs. Runs in Blender (Cycles):
  blender -b -P tools/craft/look.py -- NAME SHOT [SHOT ...] [--spp 48] [--size 1280x720] [--gpu] [--flash 1] [--earth .3] [--exp 0] [--clay] [--out out/craft]
SHOT is the name of a shot in NAME.json, or  eye/at/mm[/f-number[/light[/up[/roll]]]]  with x,y,z triples; light: direction to the hard light; roll: degrees.
Materials are drawn by kind the way the demo's shaders should: foil gets its fine crinkle here, cells their grid."""
import bpy, json, math, os, sys, time
import numpy as np
from mathutils import Matrix, Vector

A = sys.argv[sys.argv.index("--") + 1:]
def opt(n, d=None): return A[A.index(n) + 1] if n in A else d
HERE = os.path.dirname(os.path.abspath(__file__)); ASSET = opt("--assets", os.path.join(HERE, "../../assets/craft")); OUT = opt("--out", os.path.join(HERE, "../../out/craft"))
name, shots, k = A[0], [], 1
while k < len(A):
    if A[k].startswith("--"): k += 1 if A[k] in ("--gpu", "--clay", "--nodof") else 2
    else: shots.append(A[k]); k += 1
info = json.load(open(f"{ASSET}/{name}.json"))
b = lambda p: Vector((p[0], -p[2], p[1]))                     # y up -> Blender's z up

bpy.ops.wm.read_factory_settings(use_empty=True); S = bpy.context.scene; S.render.engine = "CYCLES"; C = S.cycles
C.samples = int(opt("--spp", "48")); C.use_denoising = True; C.denoiser = "OPENIMAGEDENOISE"; C.denoising_input_passes = "RGB_ALBEDO_NORMAL"; C.max_bounces = 14; C.glossy_bounces = 6; C.transmission_bounces = 12; C.diffuse_bounces = 3; C.transparent_max_bounces = 12; C.sample_clamp_indirect = 6; C.caustics_refractive = True; C.caustics_reflective = True; C.blur_glossy = .2
if "--gpu" in A:
    pr = bpy.context.preferences.addons["cycles"].preferences; pr.compute_device_type = "OPTIX"; pr.get_devices(); C.device = "GPU"
    for d in pr.devices: d.use = d.type == "OPTIX"
else: C.device = "CPU"; S.render.threads_mode = "FIXED"; S.render.threads = 12
w, h = map(int, opt("--size", "1280x720").split("x")); S.render.resolution_x, S.render.resolution_y = w, h; S.view_settings.view_transform = "AgX"; S.view_settings.look = "AgX - Medium High Contrast"; S.view_settings.exposure = float(opt("--exp", "0")); S.render.image_settings.file_format = "PNG"


# ---- materials
class Nodes:
    def __init__(s, name): s.m = bpy.data.materials.new(name); s.m.use_nodes = True; s.t = s.m.node_tree; s.t.nodes.clear(); s.out = s.t.nodes.new("ShaderNodeOutputMaterial")
    def n(s, kind, ins=None, **kw):
        o = s.t.nodes.new("ShaderNode" + kind)
        for a, v in kw.items(): setattr(o, a, v)
        for a, v in (ins or {}).items():
            i = o.inputs[a]
            if isinstance(v, bpy.types.NodeSocket): s.t.links.new(v, i)
            else: i.default_value = v
        return o
    def math(s, op, a, b=0., c=0.): o = s.n("Math", operation=op); [s.link(v, o.inputs[i]) for i, v in enumerate((a, b, c))]; return o.outputs[0]
    def vec(s, op, a, b=(0, 0, 0), scale=None): o = s.n("VectorMath", operation=op); s.link(a, o.inputs[0]); s.link(b, o.inputs[1]); scale is not None and s.link(scale, o.inputs["Scale"]); return o.outputs["Value" if op in ("LENGTH", "DOT_PRODUCT") else "Vector"]
    def link(s, v, i):
        if isinstance(v, bpy.types.NodeSocket): s.t.links.new(v, i)
        else: i.default_value = v
    def mix(s, f, a, b): o = s.n("Mix", data_type="RGBA"); s.link(f, o.inputs[0]); s.link(a, o.inputs[6]); s.link(b, o.inputs[7]); return o.outputs[2]

def rgba(c): return (*c, 1)
def crinkle(N, amount, sizes):
    """foil is not wavy, it is faceted: every cell of a warped Voronoi pattern gets its own tilt, on several scales"""
    P, G = N.n("TexCoord").outputs["Object"], N.n("NewGeometry"); v = G.outputs["Normal"]
    for k, (size, amt) in enumerate(sizes):
        warp = N.n("TexNoise", {"Vector": P, "Scale": .6 / size, "Detail": 2}).outputs["Color"]; q = N.vec("ADD", P, N.vec("SCALE", N.vec("SUBTRACT", warp, (.5, .5, .5)), scale=size * 1.6)); q = N.vec("ADD", q, (3.1 * k, 1.7 * k, .3))
        c = N.n("TexVoronoi", {"Vector": N.vec("MULTIPLY", q, (1, 1, 1)), "Scale": 1 / size}, feature="F1").outputs["Color"]; v = N.vec("ADD", v, N.vec("SCALE", N.vec("SUBTRACT", c, (.5, .5, .5)), scale=amt * amount))
    return N.vec("NORMALIZE", v)
def tint(N, m):
    """colour that runs along uv.y, given as [[metres, colour], ...]"""
    if m.get("soot"): return N.mix(N.n("SeparateXYZ", {"Vector": N.n("UVMap").outputs[0]}).outputs[0], rgba(m["color"]), (.02, .018, .016, 1))
    if "tint" not in m: return rgba(m["color"])
    q = m["tint"]; lo, hi = q[0][0], q[-1][0]; y = N.n("SeparateXYZ", {"Vector": N.n("UVMap").outputs[0]}).outputs[1]; r = N.n("ValToRGB", {"Fac": N.n("MapRange", {"Value": y, "From Min": lo, "From Max": hi}).outputs[0]}); e = r.color_ramp.elements
    while len(e) < len(q): e.new(.5)
    for k, (z, col) in enumerate(q): e[k].position = (z - lo) / (hi - lo); e[k].color = (*col, 1)
    return r.outputs[0]
def principled(N, m, **ins):
    d = {"Base Color": tint(N, m), "Roughness": m["rough"], "Metallic": m["metal"], "IOR": 1.5}; d.update({k.replace("_", " "): v for k, v in ins.items()}); return N.n("BsdfPrincipled", d).outputs[0]

def holes(N, uv, q):
    """rows of tiny holes in a foil: 1 inside a hole. uv in metres, or times q['scale']"""
    if "scale" in q: uv = N.vec("MULTIPLY", uv, (*q["scale"], 1))
    s = N.n("SeparateXYZ", {"Vector": uv}); d = [N.math("MULTIPLY", N.math("SUBTRACT", N.math("FRACT", N.math("DIVIDE", s.outputs[i], q["pitch"])), .5), q["pitch"]) for i in (0, 1)]; return N.math("LESS_THAN", N.math("SQRT", N.math("ADD", N.math("MULTIPLY", d[0], d[0]), N.math("MULTIPLY", d[1], d[1]))), q["size"])

def material(id_, m):
    N = Nodes(f"{id_} {m['name']}"); k = m["kind"]; uv = N.n("UVMap").outputs[0]; x = m.get("look", {})
    if "--clay" in A: sh = principled(N, dict(color=(.5, .5, .5), rough=.5, metal=0))
    elif k == "foil":
        ins = dict(Normal=crinkle(N, x.get("crinkle", 1.), [(.034, .16), (.013, .10), (.005, .03)]))
        if "perforation" in x: h_ = holes(N, uv, x["perforation"]); ins.update(Base_Color=N.mix(h_, tint(N, m), (.04, .03, .02, 1)), Roughness=N.math("ADD", m["rough"], N.math("MULTIPLY", h_, .5)))
        if "coat" in x: ins.update(Coat_Weight=1., Coat_IOR=x["coat"], Coat_Roughness=min(m["rough"], .07), Coat_Normal=ins["Normal"])      # the clear film over the metal mirrors a little by itself, without colour
        sh = principled(N, m, **ins)
        if "haze" in x: sh = N.n("MixShader", {0: x["haze"][0], 1: sh, 2: principled(N, {**m, "rough": x["haze"][1]}, **{k_: v for k_, v in ins.items() if k_ != "Roughness"})}).outputs[0]      # a second, wide lobe: scuffs and tiny wrinkles
    elif k == "cells":
        s = N.n("SeparateXYZ", {"Vector": uv}); fx, fy = (N.math("FRACT", s.outputs[i]) for i in (0, 1)); ex, ey = (N.math("ABSOLUTE", N.math("SUBTRACT", f, .5)) for f in (fx, fy)); g = x.get("gap", .012); n = x.get("busbars", 3)
        gap = N.math("MAXIMUM", N.math("GREATER_THAN", ex, .5 - g), N.math("GREATER_THAN", ey, .5 - g * x.get("aspect", 1))); gap = N.math("MAXIMUM", gap, N.math("GREATER_THAN", N.math("ADD", ex, ey), 1 - x.get("corner", .06)))
        bus = N.math("LESS_THAN", N.math("ABSOLUTE", N.math("SUBTRACT", N.math("FRACT", N.math("MULTIPLY", fx, n)), .5)), x.get("buswidth", .02)); cell = N.vec("FLOOR", uv); r = N.n("TexWhiteNoise", {"Vector": cell}, noise_dimensions="3D").outputs["Color"]
        G = N.n("NewGeometry").outputs["Normal"]; nn = N.vec("NORMALIZE", N.vec("ADD", G, N.vec("SCALE", N.vec("SUBTRACT", r, (.5, .5, .5)), scale=x.get("tilt", .012)))); col = N.mix(bus, rgba(m["color"]), rgba((.55, .56, .58))); col = N.mix(gap, col, rgba(x.get("gapcolor", (.03, .03, .035))))
        if "mark" in x: col = N.mix(N.math("LESS_THAN", N.math("ADD", N.math("DIVIDE", fx, x["mark"]["size"][0]), N.math("DIVIDE", fy, x["mark"]["size"][1])), 1.), col, rgba(x["mark"]["color"]))
        sh = principled(N, m, Base_Color=col, Coat_Weight=1., Coat_Roughness=.03, Coat_Normal=nn, Normal=nn, Roughness=.35)
    elif k == "mirror":
        s = N.n("SeparateXYZ", {"Vector": uv}); e = [N.math("ABSOLUTE", N.math("SUBTRACT", N.math("FRACT", s.outputs[i]), .5)) for i in (0, 1)]; gap = N.math("GREATER_THAN", N.math("MAXIMUM", *e), .5 - x.get("gap", .006)); r = N.n("TexWhiteNoise", {"Vector": N.vec("FLOOR", uv)}, noise_dimensions="3D").outputs["Color"]
        nn = N.vec("NORMALIZE", N.vec("ADD", N.n("NewGeometry").outputs["Normal"], N.vec("SCALE", N.vec("SUBTRACT", r, (.5, .5, .5)), scale=x.get("tilt", .006)))); col = N.mix(gap, rgba(m["color"]), rgba(x.get("gapcolor", (.05, .05, .05)))); col = N.mix(holes(N, uv, x["perforation"]), col, (.05, .05, .05, 1)) if "perforation" in x else col; sh = principled(N, m, Base_Color=col, Normal=nn)
    elif k == "metal":
        ins, g = {}, m.get("grain")
        if g:                                             # fine lathe or brush lines: stretched highlight along the tangent, and thin lines one can see
            if g["type"] == "turned":
                ax = {0: "X", 1: "Z", 2: "Y"}[int(np.argmax(np.abs(g["axis"])))]; tan = N.n("Tangent", direction_type="RADIAL", axis=ax).outputs[0]; o = N.n("SeparateXYZ", {"Vector": N.n("TexCoord").outputs["Object"]}); i, j, l = {"Z": (0, 1, 2), "X": (1, 2, 0), "Y": (0, 2, 1)}[ax]; along, across = N.math("ARCTAN2", o.outputs[i], o.outputs[j]), o.outputs[l]
            elif g["type"] == "disc":                     # circles around uv = 0, uv in metres on a flat face: exact on every triangle
                tu = N.n("Tangent", direction_type="UV_MAP", uv_map="UVMap").outputs[0]; bi = N.vec("CROSS_PRODUCT", N.n("NewGeometry").outputs["Normal"], tu); o = N.n("SeparateXYZ", {"Vector": uv}); tan = N.vec("ADD", N.vec("SCALE", tu, scale=N.math("MULTIPLY", o.outputs[1], -1.)), N.vec("SCALE", bi, scale=o.outputs[0])); along, across = N.math("ARCTAN2", o.outputs[1], o.outputs[0]), N.vec("LENGTH", uv)
            elif g["type"] == "swirl": tan = None; o = N.n("SeparateXYZ", {"Vector": N.n("TexCoord").outputs["Object"]}); along, across = o.outputs[0], N.math("ADD", o.outputs[1], o.outputs[2])
            else: tan = N.n("Tangent", direction_type="UV_MAP", uv_map="UVMap").outputs[0]; o = N.n("SeparateXYZ", {"Vector": uv}); along, across = o.outputs[0], o.outputs[1]
            ln = N.n("TexNoise", {"Vector": N.n("CombineXYZ", {"X": N.math("MULTIPLY", along, 2.), "Y": N.math("MULTIPLY", across, g.get("lines", 2500.))}).outputs[0], "Scale": 1., "Detail": 3}).outputs[0]; P = N.n("TexCoord").outputs["Object"]; pat = N.n("TexNoise", {"Vector": P, "Scale": g.get("patch", 14.), "Detail": 5}).outputs[0]
            bump = N.n("Bump", {"Height": ln, "Strength": .22 if tan else .0, "Distance": .0001}).outputs[0]
            for k in range(g.get("scratches", 0)):        # hand scratches: short thin noise in turned coordinates, many directions
                v = N.n("Mapping", {"Vector": P if g["type"] != "swirl" else N.vec("ADD", P, N.vec("SCALE", N.n("TexNoise", {"Vector": P, "Scale": 9.}).outputs["Color"], scale=.05)), "Rotation": (1.3 * k, 2.1 * k + .4, .7 * k), "Scale": (45, 45, g.get("fine", 2600))}).outputs[0]; q = N.n("TexNoise", {"Vector": v, "Scale": 1., "Detail": 1}).outputs[0]; q = N.n("MapRange", {"Value": q, "From Min": .60, "From Max": .75}).outputs[0]; bump = N.n("Bump", {"Height": q, "Strength": g.get("depth", .16), "Distance": -.0001, "Normal": bump}).outputs[0]
            ins = dict(Normal=bump, Roughness=N.math("ADD", m["rough"] * .7, N.math("MULTIPLY", pat, m["rough"] * .6)), **(dict(Tangent=tan, Anisotropic=g.get("stretch", .75)) if tan else {}))
        elif x.get("scuff"):
            ns = N.n("TexNoise", {"Vector": N.n("TexCoord").outputs["Object"], "Scale": x.get("scale", 60.), "Detail": 6}).outputs[0]; ins = dict(Roughness=N.math("ADD", m["rough"] - .1 * x["scuff"], N.math("MULTIPLY", ns, .2 * x["scuff"])))
        sh = principled(N, m, **ins)
        if "haze" in x: sh = N.n("MixShader", {0: x["haze"][0], 1: sh, 2: principled(N, {**m, "rough": x["haze"][1]}, **{k_: v for k_, v in ins.items() if k_ != "Roughness"})}).outputs[0]      # a second, wide lobe: scuffs and tiny wrinkles
    elif k == "glass": sh = principled(N, m, Transmission_Weight=x.get("clear", 1.), IOR=x.get("ior", 1.46))
    elif k == "retro":
        part = m.get("part", "facet"); sh = N.n("BsdfGlass", {"Roughness": 0., "IOR": 1.457, "Color": rgba(m["color"])}).outputs[0]
        if part == "ground": sh = N.n("MixShader", {0: .55, 1: N.n("BsdfGlass", {"Roughness": .5, "IOR": 1.457}).outputs[0], 2: N.n("BsdfDiffuse", {"Color": (.8, .8, .8, 1)}).outputs[0]}).outputs[0]
        if m.get("germanium"): sh = principled(N, dict(color=(.42, .42, .45), rough=.02, metal=1))
    elif k == "mesh":
        s = N.n("SeparateXYZ", {"Vector": uv}); e = [N.math("ABSOLUTE", N.math("SUBTRACT", N.math("FRACT", s.outputs[i]), .5)) for i in (0, 1)]; wire = N.math("GREATER_THAN", N.math("MAXIMUM", *e), .5 - x.get("wire", .02)); sh = N.n("MixShader", {0: wire, 1: N.n("BsdfTransparent").outputs[0], 2: principled(N, m)}).outputs[0]
    elif k == "ablative" and x.get("weave"):
        s = N.n("SeparateXYZ", {"Vector": uv}); a = [N.math("SINE", N.math("MULTIPLY", s.outputs[i], 2 * math.pi / x["weave"])) for i in (0, 1)]; hh = N.math("MULTIPLY", *a); ns = N.n("TexNoise", {"Vector": N.n("TexCoord").outputs["Object"], "Scale": 9., "Detail": 5}).outputs[0]
        sh = principled(N, m, Normal=N.n("Bump", {"Height": hh, "Strength": .35, "Distance": .0004}).outputs[0], Roughness=N.math("ADD", m["rough"] - .12, N.math("MULTIPLY", ns, .24)))
    else:
        ins = {}
        if "patch" in x:                                      # antenna elements: a round metal patch in every uv cell
            s = N.n("SeparateXYZ", {"Vector": uv}); d = [N.math("SUBTRACT", N.math("FRACT", s.outputs[i]), .5) for i in (0, 1)]; on = N.math("LESS_THAN", N.math("SQRT", N.math("ADD", N.math("MULTIPLY", d[0], d[0]), N.math("MULTIPLY", d[1], d[1]))), x["patch"]["radius"]); ins = dict(Base_Color=N.mix(on, rgba(m["color"]), rgba(x["patch"]["color"])), Metallic=N.math("MULTIPLY", on, .8))
        if "mottle" in x:                                     # paint is never even: slow clouds in colour and gloss, finer specks and wiped marks
            if "grid" in x:                                   # cells seen from behind: lines and slightly different tones, uv in cells
                y = x["grid"]; s = N.n("SeparateXYZ", {"Vector": uv}); e = [N.math("ABSOLUTE", N.math("SUBTRACT", N.math("FRACT", s.outputs[i]), .5)) for i in (0, 1)]; gap = N.math("MAXIMUM", N.math("GREATER_THAN", e[0], .5 - y["gap"]), N.math("GREATER_THAN", e[1], .5 - y["gap"] * y.get("aspect", 1))); r = N.n("TexWhiteNoise", {"Vector": N.vec("FLOOR", uv)}, noise_dimensions="3D").outputs["Value"]
                col = N.vec("SCALE", tuple(m["color"]), scale=N.math("ADD", 1 - y["tone"] / 2, N.math("MULTIPLY", r, y["tone"]))); ins["Base_Color"] = N.mix(gap, col, rgba(y["gapcolor"]))
            q = x["mottle"]; P = N.n("TexCoord").outputs["Object"]; a = N.n("TexNoise", {"Vector": P, "Scale": 1 / q["size"], "Detail": 6, "Roughness": .62}).outputs[0]; b = N.n("TexNoise", {"Vector": N.vec("MULTIPLY", P, (1, 7, 1)), "Scale": .35 / q["size"], "Detail": 4}).outputs[0]
            k_ = N.math("ADD", 1 - q["color"], N.math("MULTIPLY", a, 2 * q["color"])); base = tint(N, m); col = N.vec("SCALE", base[:3] if isinstance(base, tuple) else base, scale=k_); ins = {**dict(Base_Color=col), **ins, "Roughness": N.math("ADD", m["rough"] - q["rough"], N.math("MULTIPLY", b, 2 * q["rough"]))}
        sh = principled(N, m, **ins)
    N.t.links.new(sh, N.out.inputs[0]); return N.m


# ---- the mesh, one Blender material per id
with open(f"{ASSET}/{name}.rtm", "rb") as f:
    f.read(4); nv, nt, fl = (int(v) for v in np.fromfile(f, "<u4", 3)); P = np.fromfile(f, "<f4", 3 * nv).reshape(-1, 3); NR = np.fromfile(f, "<f4", 3 * nv).reshape(-1, 3); UV = np.fromfile(f, "<f4", 2 * nv).reshape(-1, 2); I = np.fromfile(f, "<u4", 3 * nt).reshape(-1, 3); K = np.fromfile(f, "<u4", nt)
zup = lambda p: np.stack([p[:, 0], -p[:, 2], p[:, 1]], 1)
rule = info.get("retro")                                      # ids of corner cubes: base + cube * 8 + part
mats = {int(i): m for i, m in info["materials"].items()}; slot, index = {}, np.zeros(nt, np.int32); me = bpy.data.meshes.new(name)
def use(key, m):
    if key not in slot: slot[key] = len(slot); me.materials.append(material(key, m))
    return slot[key]
if rule:
    q = K >= rule["id_base"]; part = (K - rule["id_base"]) & 7; ge = np.isin((K - rule["id_base"]) >> 3, rule["germanium"]); base = mats[int(rule["material"])]
    for sel, key, extra in ((q & ~ge & (part < 4), "glass", {}), (q & ~ge & (part >= 4), "ground", dict(part="ground")), (q & ge, "germanium", dict(germanium=True))): index[sel] = use(key, {**base, **extra, "name": key})
else: q = np.zeros(nt, bool)
for i in np.unique(K[~q]): index[(K == i) & ~q] = use(int(i), mats[int(i)])
me.vertices.add(nv); me.vertices.foreach_set("co", zup(P).ravel()); me.loops.add(3 * nt); me.loops.foreach_set("vertex_index", I.astype(np.int32).ravel()); me.polygons.add(nt); me.polygons.foreach_set("loop_start", np.arange(0, 3 * nt, 3, dtype=np.int32)); me.polygons.foreach_set("material_index", index); me.polygons.foreach_set("use_smooth", np.ones(nt, bool))
me.uv_layers.new(name="UVMap").uv.foreach_set("vector", UV[I.ravel()].ravel()); me.update(calc_edges=False); me.normals_split_custom_set_from_vertices(zup(NR).tolist()); S.collection.objects.link(bpy.data.objects.new(name, me))

# ---- light: one hard lamp, a dim warm glow from below (the Earth's city lights), stars don't matter here
W = bpy.data.worlds.new("w"); S.world = W; W.use_nodes = True; t = W.node_tree; bg = t.nodes["Background"]; tc = t.nodes.new("ShaderNodeTexCoord"); sp = t.nodes.new("ShaderNodeSeparateXYZ"); t.links.new(tc.outputs["Generated"], sp.inputs[0]); mr = t.nodes.new("ShaderNodeMapRange"); t.links.new(sp.outputs[2], mr.inputs[0]); mr.inputs[1].default_value = .05; mr.inputs[2].default_value = -.35; bg.inputs[0].default_value = (1., .62, .30, 1)
e = t.nodes.new("ShaderNodeMath"); e.operation = "MULTIPLY"; t.links.new(mr.outputs[0], e.inputs[0]); e.inputs[1].default_value = float(opt("--earth", ".02")); t.links.new(e.outputs[0], bg.inputs[1])
if opt("--lights"):                                           # a rough night side with towns, for silhouettes and bokeh
    vo = t.nodes.new("ShaderNodeTexVoronoi"); vo.inputs["Scale"].default_value = 90; t.links.new(tc.outputs["Generated"], vo.inputs["Vector"]); nz = t.nodes.new("ShaderNodeTexNoise"); nz.inputs["Scale"].default_value = 5; nz.inputs["Detail"].default_value = 5; t.links.new(tc.outputs["Generated"], nz.inputs["Vector"])
    r1 = t.nodes.new("ShaderNodeMapRange"); t.links.new(vo.outputs["Distance"], r1.inputs[0]); r1.inputs[1].default_value = .22; r1.inputs[2].default_value = 0; r2 = t.nodes.new("ShaderNodeMapRange"); t.links.new(nz.outputs[0], r2.inputs[0]); r2.inputs[1].default_value = .5; r2.inputs[2].default_value = .72
    m1 = t.nodes.new("ShaderNodeMath"); m1.operation = "MULTIPLY"; t.links.new(r1.outputs[0], m1.inputs[0]); t.links.new(r2.outputs[0], m1.inputs[1]); m2 = t.nodes.new("ShaderNodeMath"); m2.operation = "MULTIPLY_ADD"; t.links.new(m1.outputs[0], m2.inputs[0]); m2.inputs[1].default_value = float(opt("--lights")); m2.inputs[2].default_value = float(opt("--earth", ".02")); t.links.new(m2.outputs[0], e.inputs[1])
if opt("--room"):                                             # a workshop: big soft lamps on grey walls, to compare with photographs taken on the ground
    vo = t.nodes.new("ShaderNodeTexNoise"); vo.inputs["Scale"].default_value = 2.2; vo.inputs["Detail"].default_value = 1; t.links.new(tc.outputs["Generated"], vo.inputs["Vector"]); r1 = t.nodes.new("ShaderNodeMapRange"); t.links.new(vo.outputs[0], r1.inputs[0]); r1.inputs[1].default_value = .42; r1.inputs[2].default_value = .62; r1.inputs[3].default_value = .12; r1.inputs[4].default_value = 1.8; m1 = t.nodes.new("ShaderNodeMath"); m1.operation = "MULTIPLY"; m1.inputs[1].default_value = float(opt("--room")); t.links.new(r1.outputs[0], m1.inputs[0]); t.links.new(m1.outputs[0], bg.inputs[1]); bg.inputs[0].default_value = (1, .97, .93, 1)
sun = bpy.data.lights.new("flash", "SUN"); sun.energy = 6 * float(opt("--flash", "1")); sun.angle = math.radians(float(opt("--soft", ".6"))); sun.color = (.93, .96, 1.); so = bpy.data.objects.new("flash", sun); S.collection.objects.link(so)
def turned(w, u, deg):
    r = w.cross(u).normalized(); u = r.cross(w); a = math.radians(deg); u = u * math.cos(a) + r * math.sin(a); r = w.cross(u); return Matrix((r, u, -w)).transposed().to_euler()
cam = bpy.data.cameras.new("c"); co = bpy.data.objects.new("c", cam); S.collection.objects.link(co); S.camera = co; cam.sensor_width = 36; cam.clip_start = .001; os.makedirs(OUT, exist_ok=True); t0 = time.time()
for n, s in enumerate(shots):
    up, roll = None, 0.
    if s in info.get("shots", {}): q = info["shots"][s]; eye, at, mm, fn, light, tag = q["eye"], q["at"], q["mm"], q.get("f", 4), q.get("light"), s
    else: q = s.split("/"); v = lambda a: [float(z) for z in a.split(",")]; eye, at, mm, fn, light, tag = v(q[0]), v(q[1]), float(q[2]), float(q[3]) if len(q) > 3 else 11, v(q[4]) if len(q) > 4 else None, f"view{n}"; up, roll = v(q[5]) if len(q) > 5 else None, float(q[6]) if len(q) > 6 else 0.
    E, D = b(eye), b(at); co.location = E; co.rotation_euler = (D - E).to_track_quat("-Z", "Y").to_euler() if up is None else turned((D - E).normalized(), b(up), roll); cam.lens = mm; cam.dof.use_dof = "--nodof" not in A; cam.dof.focus_distance = (D - E).length; cam.dof.aperture_fstop = fn; cam.dof.aperture_blades = 9
    if light is None: r = (D - E).normalized(); r = r.cross(Vector((0, 0, 1))).normalized(); light_ = r * .8 - Vector((0, 0, .35)) - (D - E).normalized() * .45
    else: light_ = b(light)
    so.rotation_euler = light_.normalized().to_track_quat("Z", "Y").to_euler(); S.render.filepath = f"{OUT}/{name}_{tag}{opt('--tag', '')}.png"; bpy.ops.render.render(write_still=True); print(f"rendered {name}_{tag}{opt('--tag', '')} {time.time() - t0:.0f} s", flush=True)
