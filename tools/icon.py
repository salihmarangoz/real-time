# icon.py PICTURE.png OUT.ico: the icon of the program for Windows out of the film itself, the ring of fire round the black Earth:
#   ./build/rt --world 2 --shot b111.9 --out out/earth.png && python3 tools/icon.py out/earth.png src/windows/real-time.ico
# Needs numpy, Pillow and ImageMagick. In the film the ring is a hundredth as wide as the Earth: in a small icon nothing would be left of it, so it is drawn wider there
import subprocess, sys, tempfile, numpy as np
from PIL import Image
X, Y, R = 1181.5, 455.5, 175.                                               # where the Earth is at bar 111.9, in 1920 x 1080
FIRE = 1, .47, .13                                                          # sunset
src = np.asarray(Image.open(sys.argv[1]).convert('RGB')) / 255.
def polar(r, a):
    x, y = X + r * np.cos(a), Y + r * np.sin(a); i, j = np.floor(x).astype(int), np.floor(y).astype(int); u, v = (x - i)[..., None], (y - j)[..., None]
    return (src[j, i] * (1 - u) + src[j, i + 1] * u) * (1 - v) + (src[j + 1, i] * (1 - u) + src[j + 1, i + 1] * u) * v
names = []; folder = tempfile.mkdtemp()
for size in 16, 20, 24, 32, 40, 48, 64, 128, 256:
    k = 8; n = size * k; g = (np.arange(n) + .5 - n / 2) / (n / 2); x, y = np.meshgrid(g, g); disc = .80 if size > 48 else .86      # how much of the icon the Earth fills
    r, a = np.hypot(x, y) / disc, np.arctan2(y, x); wide = max(.012, .7 / size); line = lambda w: np.exp(-((r - 1) / w) ** 2)[..., None]      # 1 is the Earth's radius
    c = polar(R * np.minimum(r, 1.6), a) * np.where(r < 1, 1, np.clip((1 / disc - r) / (1 / disc - 1), 0, 1) ** 2)[..., None]; c = np.maximum(c, np.maximum(line(wide * 2.4) * FIRE, line(wide * .7)))
    c = np.concatenate([c, np.where(r < 1, 1, c.max(-1))[..., None]], -1).reshape(size, k, size, k, 4).mean((1, 3)); c[..., :3] /= np.maximum(c[..., 3:], 1e-4)
    names.append(f'{folder}/{size}.png'); Image.fromarray((np.clip(c, 0, 1) * 255 + .5).astype(np.uint8), 'RGBA').save(names[-1])
subprocess.run(['convert', *names, sys.argv[2]], check=True)
