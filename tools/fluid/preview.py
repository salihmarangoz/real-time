"""Render .rtm meshes with Cycles:
   blender -b -P preview.py -- MESH.rtm OUT.png [--mode water|mirror|clay|normal] [--cam x,y,z --at x,y,z --fov deg]
                               [--res 1920x1080] [--spp 256] [--light x,y,z] [--power W] [--fstop N --focus D] [--scale S]
   All positions and sizes are in scene units: the mesh's units times --scale. y is up in the mesh (converted to Blender's z up)."""
import bpy, sys, os, argparse, math, numpy as np
from mathutils import Vector
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from rtm import read_rtm

ap = argparse.ArgumentParser()
ap.add_argument("mesh"); ap.add_argument("out")
ap.add_argument("--mode", default="water"); ap.add_argument("--cam", default="0,1.6,5.5"); ap.add_argument("--at", default="0,0.5,0")
ap.add_argument("--fov", type=float, default=35); ap.add_argument("--res", default="1920x1080"); ap.add_argument("--spp", type=int, default=128)
ap.add_argument("--light", default="0,0.25,0"); ap.add_argument("--lsize", type=float, default=0.06); ap.add_argument("--power", type=float, default=40)
ap.add_argument("--studio", type=float, default=0.0); ap.add_argument("--rim", type=float, default=0.0); ap.add_argument("--fill", type=float, default=0.0)
ap.add_argument("--fstop", type=float, default=0); ap.add_argument("--focus", type=float, default=0); ap.add_argument("--scale", type=float, default=1.0)
ap.add_argument("--floor", type=float, default=0.4); ap.add_argument("--exposure", type=float, default=0.0); ap.add_argument("--flat", action="store_true")
ap.add_argument("--crop", default="", help="x0,y0,x1,y1 in pixels from the top left"); ap.add_argument("--noisy", action="store_true", help="no denoiser"); ap.add_argument("--cpu", action="store_true", help="12 threads instead of the card")
a = ap.parse_args(sys.argv[sys.argv.index("--") + 1:])
v3 = lambda s: Vector([float(x) for x in s.split(",")])
Y = lambda v: Vector((v.x, -v.z, v.y))                     # y up -> z up

bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene
m = read_rtm(a.mesh); P = m["pos"] * a.scale; N = m["nrm"]; T = m["tri"].astype(np.int32)
P = np.stack([P[:, 0], -P[:, 2], P[:, 1]], 1); N = np.stack([N[:, 0], -N[:, 2], N[:, 1]], 1)
me = bpy.data.meshes.new("water"); me.vertices.add(len(P)); me.vertices.foreach_set("co", P.astype(np.float32).ravel())
me.loops.add(T.size); me.loops.foreach_set("vertex_index", T.ravel())
me.polygons.add(len(T)); me.polygons.foreach_set("loop_start", np.arange(0, T.size, 3, dtype=np.int32))
me.update(calc_edges=True); me.validate()
if not a.flat:
    me.polygons.foreach_set("use_smooth", np.ones(len(T), bool)); me.normals_split_custom_set_from_vertices(N.tolist())
ob = bpy.data.objects.new("water", me); sc.collection.objects.link(ob)

def mat(name, build):
    mt = bpy.data.materials.new(name); mt.use_nodes = True; nt = mt.node_tree; nt.nodes.clear()
    o = nt.nodes.new("ShaderNodeOutputMaterial"); nt.links.new(build(nt), o.inputs["Surface"]); return mt
def simple(kind, **kw):
    def f(nt):
        n = nt.nodes.new(kind)
        for k, v in kw.items(): n.inputs[k.replace("_", " ")].default_value = v
        return n.outputs[0]
    return f
def normal_view(nt):
    g = nt.nodes.new("ShaderNodeNewGeometry"); s = nt.nodes.new("ShaderNodeVectorMath"); s.operation = "MULTIPLY_ADD"
    s.inputs[1].default_value = (0.5,) * 3; s.inputs[2].default_value = (0.5,) * 3; nt.links.new(g.outputs["Normal"], s.inputs[0])
    e = nt.nodes.new("ShaderNodeEmission"); nt.links.new(s.outputs[0], e.inputs["Color"]); return e.outputs[0]
def stripes(nt):                                            # zebra: reflect a striped environment, shows any normal noise
    n = nt.nodes.new("ShaderNodeBsdfGlossy"); n.inputs["Roughness"].default_value = 0; return n.outputs[0]

def wire(nt):
    w = nt.nodes.new("ShaderNodeWireframe"); w.use_pixel_size = True; w.inputs[0].default_value = 0.7; e = nt.nodes.new("ShaderNodeBsdfDiffuse"); m = nt.nodes.new("ShaderNodeMix"); m.data_type = "RGBA"
    m.inputs[6].default_value = (.7, .7, .7, 1); m.inputs[7].default_value = (0, 0, .1, 1); nt.links.new(w.outputs[0], m.inputs[0]); nt.links.new(m.outputs[2], e.inputs["Color"]); return e.outputs[0]
kinds = {"wire": wire, "water": simple("ShaderNodeBsdfGlass", IOR=1.333, Roughness=0.0, Color=(1, 1, 1, 1)), "clay": simple("ShaderNodeBsdfDiffuse", Color=(.6, .6, .6, 1)),
         "normal": normal_view, "mirror": stripes, "zebra": stripes}
ob.data.materials.append(mat("water", kinds[a.mode]))

w = bpy.data.worlds.new("w"); sc.world = w; w.use_nodes = True; nt = w.node_tree
bg = nt.nodes["Background"]; bg.inputs["Color"].default_value = (0, 0, 0, 1)
if a.mode == "zebra":
    tc = nt.nodes.new("ShaderNodeTexCoord"); sx = nt.nodes.new("ShaderNodeSeparateXYZ"); nt.links.new(tc.outputs["Generated"], sx.inputs[0])
    mu = nt.nodes.new("ShaderNodeMath"); mu.operation = "MULTIPLY"; mu.inputs[1].default_value = 60; nt.links.new(sx.outputs["Z"], mu.inputs[0])
    sn = nt.nodes.new("ShaderNodeMath"); sn.operation = "SINE"; nt.links.new(mu.outputs[0], sn.inputs[0])
    gt = nt.nodes.new("ShaderNodeMath"); gt.operation = "GREATER_THAN"; gt.inputs[1].default_value = 0; nt.links.new(sn.outputs[0], gt.inputs[0])
    nt.links.new(gt.outputs[0], bg.inputs["Color"])
elif a.mode in ("clay", "mirror", "wire") or a.fill:
    tc = nt.nodes.new("ShaderNodeTexCoord"); sx = nt.nodes.new("ShaderNodeSeparateXYZ"); nt.links.new(tc.outputs["Generated"], sx.inputs[0])
    cr = nt.nodes.new("ShaderNodeValToRGB"); cr.color_ramp.elements[0].color = (.02, .02, .025, 1); cr.color_ramp.elements[1].color = (1, 1, 1, 1)
    mr = nt.nodes.new("ShaderNodeMapRange"); mr.inputs["From Min"].default_value = -0.2; mr.inputs["From Max"].default_value = 1; nt.links.new(sx.outputs["Z"], mr.inputs["Value"])
    nt.links.new(mr.outputs["Result"], cr.inputs["Fac"]); nt.links.new(cr.outputs["Color"], bg.inputs["Color"]); bg.inputs["Strength"].default_value = a.fill or 0.5

def light(p, size, power, col=(1, 1, 1)):
    l = bpy.data.lights.new("l", "POINT"); l.energy = power; l.shadow_soft_size = size; l.color = col
    o = bpy.data.objects.new("l", l); o.location = Y(p); sc.collection.objects.link(o); return o
if a.mode in ("water",) and a.power:
    bpy.ops.mesh.primitive_uv_sphere_add(radius=a.lsize, location=Y(v3(a.light)), segments=48, ring_count=24)
    s = bpy.context.object; bpy.ops.object.shade_smooth()
    s.data.materials.append(mat("lamp", simple("ShaderNodeEmission", Color=(1, .86, .68, 1), Strength=a.power / (4 * math.pi ** 2 * a.lsize ** 2))))
if a.mode in ("clay", "wire"):
    sun = bpy.data.lights.new("s", "SUN"); sun.energy = 2.5; sun.angle = 0.02; so = bpy.data.objects.new("s", sun); so.rotation_euler = (0.9, 0.2, 0.7); sc.collection.objects.link(so)
if a.studio:                                                # dark field: long strips behind the glass, black in front
    def strip(p, size, col, k):
        bpy.ops.mesh.primitive_plane_add(size=1, location=Y(Vector(p))); o = bpy.context.object; o.scale = (size[0], size[1], 1)
        o.rotation_euler = (Y(Vector((0, 1.5, 0))) - o.location).to_track_quat("Z", "Y").to_euler(); o.data.materials.append(mat("strip", simple("ShaderNodeEmission", Color=(*col, 1), Strength=k * a.studio)))
    strip((-11, 5, -9), (2.2, 14), (.75, .87, 1), 2.0); strip((12, 4, -7), (1.6, 12), (1, .52, .25), 3.0); strip((0, 17, -3), (9, 5), (.8, .9, 1), .35)
if a.rim:
    ar = bpy.data.lights.new("r", "AREA"); ar.energy = a.rim; ar.size = 3; ro = bpy.data.objects.new("r", ar)
    ro.location = Vector((-6, 9, 7)); ro.rotation_euler = (Vector((0, 0, .5)) - ro.location).to_track_quat("-Z", "Y").to_euler(); sc.collection.objects.link(ro)
if a.floor and a.mode == "water":                          # dark stone under the film
    bpy.ops.mesh.primitive_plane_add(size=60, location=(0, 0, -a.floor)); f = bpy.context.object
    f.data.materials.append(mat("floor", simple("ShaderNodeBsdfDiffuse", Color=(.10, .085, .07, 1))))

cam = bpy.data.cameras.new("c"); co = bpy.data.objects.new("c", cam); sc.collection.objects.link(co); sc.camera = co
co.location = Y(v3(a.cam)); tgt = Y(v3(a.at))
co.rotation_euler = (tgt - co.location).to_track_quat("-Z", "Y").to_euler(); cam.angle = math.radians(a.fov); cam.clip_start = 1e-4
if a.fstop: cam.dof.use_dof = True; cam.dof.aperture_fstop = a.fstop; cam.dof.focus_distance = a.focus or (v3(a.cam) - v3(a.at)).length
sc.render.engine = "CYCLES"; c = sc.cycles; c.samples = a.spp; c.use_denoising = True; c.device = "GPU"
c.max_bounces = 24; c.transmission_bounces = 24; c.glossy_bounces = 12; c.caustics_refractive = True; c.caustics_reflective = True; c.blur_glossy = 0.2; c.sample_clamp_indirect = 20
pr = bpy.context.preferences.addons["cycles"].preferences; pr.compute_device_type = "OPTIX"; pr.get_devices()
for d in pr.devices: d.use = d.type == "OPTIX"
sc.render.resolution_x, sc.render.resolution_y = [int(x) for x in a.res.split("x")]
if a.crop:
    x0, y0, x1, y1 = [int(x) for x in a.crop.split(",")]; W, H = sc.render.resolution_x, sc.render.resolution_y; r = sc.render; r.use_border = r.use_crop_to_border = True
    r.border_min_x = x0 / W; r.border_max_x = x1 / W; r.border_min_y = 1 - y1 / H; r.border_max_y = 1 - y0 / H
if a.noisy: c.use_denoising = False
if a.cpu: c.device = "CPU"; sc.render.threads_mode = "FIXED"; sc.render.threads = 12
sc.view_settings.view_transform = "AgX" if a.mode == "water" else "Standard"; sc.view_settings.exposure = a.exposure
sc.render.filepath = os.path.abspath(a.out); bpy.ops.render.render(write_still=True)
