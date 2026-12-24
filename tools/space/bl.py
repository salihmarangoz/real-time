"""Small Blender helpers for the previews. Project axes are y up; Blender is z up, so (x, y, z) -> (x, -z, y)."""
import math
import bpy
import numpy as np


def setup(samples=128, exposure=0.0, transform="Standard"):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    s = bpy.context.scene
    s.render.engine = "CYCLES"
    p = bpy.context.preferences.addons["cycles"].preferences
    p.compute_device_type = "OPTIX"
    p.get_devices()
    for d in p.devices:
        d.use = d.type == "OPTIX"
    s.cycles.device = "GPU"
    s.cycles.samples = samples
    s.cycles.use_denoising = False
    s.cycles.denoiser = "OPENIMAGEDENOISE"
    s.view_settings.view_transform = transform
    s.view_settings.exposure = exposure
    w = bpy.data.worlds.new("w")
    w.use_nodes = True
    w.node_tree.nodes["Background"].inputs[0].default_value = (0, 0, 0, 1)
    s.world = w
    return s


def z_up(p):
    p = np.asarray(p, np.float32).reshape(-1, 3)
    return np.stack([p[:, 0], -p[:, 2], p[:, 1]], 1)


def mesh(name, m, mat=None, link=True):
    """object from an rtm dict; uv.x (albedo) and uv.y (openness) become point attributes"""
    v, t = z_up(m["pos"]), m["idx"].astype(np.int32)
    me = bpy.data.meshes.new(name)
    me.vertices.add(len(v))
    me.vertices.foreach_set("co", v.reshape(-1))
    me.loops.add(t.size)
    me.loops.foreach_set("vertex_index", t.reshape(-1))
    me.polygons.add(len(t))
    me.polygons.foreach_set("loop_start", np.arange(0, t.size, 3, dtype=np.int32))
    me.polygons.foreach_set("use_smooth", np.ones(len(t), bool))
    if "uv" in m:
        for k, n in enumerate(("albedo", "open")):
            me.attributes.new(n, "FLOAT", "POINT").data.foreach_set("value", m["uv"][:, k])
    me.update()
    me.validate()
    if "nrm" in m:
        me.normals_split_custom_set_from_vertices(z_up(m["nrm"]).tolist())
    if mat:
        me.materials.append(mat)
    o = bpy.data.objects.new(name, me)
    if link:
        bpy.context.scene.collection.objects.link(o)
    return o


def surface(name, color=None, attr="albedo", rough=0.0):
    """plain Lambert: against the light the Moon is about 0.6 of it (Lommel-Seeliger), while Blender's rough diffuse goes black there"""
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    t = m.node_tree
    t.nodes.clear()
    d = t.nodes.new("ShaderNodeBsdfDiffuse")
    d.inputs["Roughness"].default_value = rough
    o = t.nodes.new("ShaderNodeOutputMaterial")
    t.links.new(d.outputs[0], o.inputs[0])
    if color is not None:
        d.inputs[0].default_value = (*color, 1)
    else:
        a = t.nodes.new("ShaderNodeAttribute")
        a.attribute_name = attr
        t.links.new(a.outputs["Fac"], d.inputs[0])
    return m


def sun(dir_az_el, strength, angle_deg, color=(1, 1, 1)):
    """light that comes from azimuth (from the -z axis of the project towards +x) and elevation, radians"""
    from mathutils import Vector
    az, el = dir_az_el
    d = Vector((math.sin(az) * math.cos(el), math.cos(az) * math.cos(el), math.sin(el)))   # Blender: -z of the project is +y
    l = bpy.data.lights.new("sun", "SUN")
    l.energy, l.angle, l.color = strength, math.radians(angle_deg), color
    o = bpy.data.objects.new("sun", l)
    o.rotation_euler = d.to_track_quat("Z", "Y").to_euler()
    bpy.context.scene.collection.objects.link(o)
    return o


def camera(pos, target, hfov, clip=(0.02, 5e5)):
    """positions in Blender axes"""
    from mathutils import Vector
    c = bpy.data.cameras.new("c")
    c.sensor_fit = "HORIZONTAL"
    c.angle_x = math.radians(hfov)
    c.clip_start, c.clip_end = clip
    o = bpy.data.objects.new("c", c)
    o.location = pos
    o.rotation_euler = (Vector(target) - Vector(pos)).to_track_quat("-Z", "Y").to_euler()
    s = bpy.context.scene
    s.collection.objects.link(o)
    s.camera = o
    return o


def render(path, w, h, fmt=None):
    r = bpy.context.scene.render
    r.resolution_x, r.resolution_y, r.resolution_percentage = w, h, 100
    r.image_settings.file_format = fmt or ("PNG" if path.endswith("png") else "JPEG")
    if r.image_settings.file_format == "JPEG":
        r.image_settings.quality = 93
    r.filepath = path
    bpy.ops.render.render(write_still=True)
