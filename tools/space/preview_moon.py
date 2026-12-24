# blender -b --python preview_moon.py -- OUT.jpg SHOT LIGHT [WIDTH] [EXPOSURE]
# moon_ground from the camera spot, in the framings of src/space. SHOT: wide low tele left back; LIGHT: flash copper
import math, os, sys, time
import bpy
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bl
import rtm

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../")
A = ROOT + "assets/space"
a = sys.argv[sys.argv.index("--") + 1:]
out, shot, light = a[:3]
W = int(a[3]) if len(a) > 3 else 1920
E = (0.01536927, 0.1347293, -0.99076324)
AZ, EL = math.atan2(E[0], -E[2]), math.asin(E[1])
#        eye height, pan, tilt, lens (mm, 36 mm wide)
SHOT = {"wide": (1.7, -13, -5, 28), "low": (.5, 10, 3, 35), "tele": (1.7, -1.4, 6, 150), "left": (1.7, -27, -3, 85), "back": (1.7, 180, -5, 28), "down": (1.7, -5, -24, 50), "right": (1.7, 14, -4, 100)}
h, pan, tilt, mm = SHOT[shot]
t = time.time()
sc = bl.setup(int(os.environ.get("SPP", 96)), exposure=float(a[4]) if len(a) > 4 else 0)
sc.cycles.max_bounces = 3
mat = bl.surface("dust", None)
bl.mesh("ground", rtm.read(A + "/moon_ground.rtm"), mat)
print("ground", round(time.time() - t, 1))
names = open(A + "/moon_ground/variants.txt").read().split()
I = np.fromfile(A + "/moon_ground/instances.bin", np.dtype([("p", "<f4", 3), ("s", "<f4"), ("q", "<f4", 4), ("v", "<u4")]))
from mathutils import Matrix, Quaternion, Vector
B = Matrix(((1, 0, 0, 0), (0, 0, -1, 0), (0, 1, 0, 0), (0, 0, 0, 1)))          # project axes -> Blender axes
me = {}
for i in I[:int(os.environ.get("ROCKS", 30000))]:
    v = int(i["v"])
    if v not in me:
        o = bl.mesh(names[v], rtm.read(f"{A}/moon_ground/{names[v]}"), mat, link=False)
        me[v] = o.data
    o = bpy.data.objects.new("r", me[v])
    q = i["q"]
    M = Matrix.Translation(Vector(i["p"].tolist())) @ Quaternion((q[3], q[0], q[1], q[2])).to_matrix().to_4x4() @ Matrix.Scale(float(i["s"]), 4)
    o.matrix_world = B @ M @ B.inverted()
    sc.collection.objects.link(o)
print("rocks", round(time.time() - t, 1))
if light == "flash":
    bl.sun((AZ, EL), 10, .05, (.8, .9, 1))
else:
    bl.sun((AZ, EL), 10, 1.9, (1, .36, .13))
p, e = AZ + math.radians(pan), math.radians(tilt)
bl.camera((0, 0, h), (math.sin(p) * math.cos(e), math.cos(p) * math.cos(e), h + math.sin(e)), math.degrees(2 * math.atan(18 / mm)))
# the Earth as a black disc with a ring, only to judge the composition
m = bpy.data.materials.new("ring")
m.use_nodes = True
nt = m.node_tree
nt.nodes.clear()
em, o = nt.nodes.new("ShaderNodeEmission"), nt.nodes.new("ShaderNodeOutputMaterial")
em.inputs[0].default_value, em.inputs[1].default_value = (1, .3, .08, 1), 1
nt.links.new(em.outputs[0], o.inputs[0])
d = 2e5
bpy.ops.mesh.primitive_torus_add(major_radius=d * math.tan(math.radians(.95)), minor_radius=d * 3e-4, major_segments=256)
r = bpy.context.object
r.data.materials.append(m)
v = Vector((E[0], -E[2], E[1]))
r.location, r.rotation_euler = v * d, v.to_track_quat("Z", "Y").to_euler()
r.visible_diffuse = r.visible_glossy = r.visible_shadow = False
bl.render(out, W, W * 9 // 16)
print("done", round(time.time() - t, 1))
