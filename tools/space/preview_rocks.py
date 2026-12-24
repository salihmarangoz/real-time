# blender -b --python preview_rocks.py -- OUT.jpg NAME... : the rock variants side by side under a low light
import glob, math, os, sys
import bpy
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bl
import rtm
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../")

A = ROOT + "assets/space/moon_ground"
a = sys.argv[sys.argv.index("--") + 1:]
names = a[1:] or sorted(os.path.basename(f)[:-4] for f in glob.glob(A + "/*_a.rtm"))
sc = bl.setup(128, exposure=0.9)
m = bl.surface("rock", None)
cols = 7
for i, n in enumerate(names):
    ob = bl.mesh(n, rtm.read(f"{A}/{n}.rtm"), m)
    ob.location = (i % cols * 1.15, i // cols * 1.25, 0)
rows = (len(names) + cols - 1) // cols
bl.sun((math.radians(-140), math.radians(28)), 3, 0.5)
bl.camera((3.45, -3.2 - rows * .4, 2.6 + rows * .6), (3.45, (rows - 1) * .62, 0), 60)
bl.render(a[0], 2100, 300 * rows + 200)
