"""way.py X Y WIDTH: s.png, its depth and camera -> setup.jpg and way.png, 1920x1080, of the part that begins at X, Y (picture.sh)"""
import numpy as np, sys
from PIL import Image
x0, y0, w = (int(a) for a in sys.argv[1:4]); h = w * 9 // 16
im = Image.open('s.png').convert('RGB'); W, H = im.size
z = np.fromfile('s.png.depth', np.float32).reshape(H, W); c = [float(v) for v in open('s.png.cam').read().split()]
pos, f, r, u, fov = np.array(c[0:3]), np.array(c[3:6]), np.array(c[6:9]), np.array(c[9:12]), c[12]
ty = np.tan(np.radians(fov) / 2); tx = ty * W / H
X = ((np.arange(W) + .5) / W * 2 - 1) * tx; Y = (1 - (np.arange(H) + .5) / H * 2) * ty
rel = z[..., None] * (f + X[None, :, None] * r + Y[:, None, None] * u)
P = pos + rel; lamp = np.array([0, 0, 0.]); way = np.linalg.norm(rel, axis=2) + np.linalg.norm(P - lamp, axis=2)
way -= np.linalg.norm(pos - lamp)          # the lamp itself: 0
print('way: 1, 10, 25, 50, 75, 90, 99 %:', np.percentile(way[y0:y0 + h, x0:x0 + w], [1, 10, 25, 50, 75, 90, 99]).round(1), 'crop', w, h)
im.crop((x0, y0, x0 + w, y0 + h)).resize((1920, 1080), Image.LANCZOS).save('setup.jpg', quality=90, subsampling=0)
v = np.clip(way[y0:y0 + h, x0:x0 + w] * 200, 0, 65535).astype(np.uint16); yi = ((np.arange(1080) + .5) * h / 1080).astype(int); xi = ((np.arange(1920) + .5) * w / 1920).astype(int)
Image.fromarray(v[yi][:, xi]).save('way.png', optimize=True)
Image.fromarray(np.uint8(np.clip(way / 80, 0, 1) * 255)).resize((960, 540)).save('way_look.jpg')
