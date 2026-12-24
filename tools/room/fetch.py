"""Scanned walls and planks from Poly Haven (CC0) for the dark room, into work/room. Run it from the project folder, as everything here"""
import concurrent.futures as cf, json, os, urllib.request
H = {'User-Agent': 'Mozilla/5.0'}; D = 'work/room/'
IDS = ['white_stucco', 'wood_floor', 'oak_wood_planks', 'oak_veneer_01', 'wood_cabinet_worn_long', 'rough_linen',
       'japanese_cedar_planks', 'clay_roof_tiles_02', 'cobblestone_pavement', 'old_stone_wall_02']      # the house from outside
MAPS = {'Diffuse': ('col', '4k', 'jpg'), 'Displacement': ('height', '4k', 'png'), 'nor_gl': ('nor', '4k', 'jpg'), 'Rough': ('rough', '2k', 'jpg')}
get = lambda u: urllib.request.urlopen(urllib.request.Request(u, headers=H), timeout=120).read()


def one(k):
    f = json.loads(get(f'https://api.polyhaven.com/files/{k}'))
    for m, (name, res, e) in MAPS.items():
        p = f'{D}{k}_{name}.{e}'
        if not os.path.exists(p): open(p + '.part', 'wb').write(get(f[m][res][e]['url'])); os.replace(p + '.part', p)
    return k


os.makedirs(D, exist_ok=True)
with cf.ThreadPoolExecutor(6) as ex:
    for k in ex.map(one, IDS): print(k)
