# Scanned materials for the cistern from PolyHaven (CC0). Run it from the project folder.
import json, os, sys, urllib.request
H = {'User-Agent': 'Mozilla/5.0'}
get = lambda u: urllib.request.urlopen(urllib.request.Request(u, headers=H), timeout=60).read()
IDS = ['church_bricks_03', 'medieval_red_brick', 'grey_plaster_02']
MAPS = {'Diffuse': ('col', ['jpg', 'png']), 'Rough': ('rough_lin', ['jpg', 'png']), 'Displacement': ('height_lin', ['png']), 'nor_gl': ('nor_lin', ['png', 'jpg']), 'AO': ('ao_lin', ['jpg', 'png'])}
os.makedirs('assets/cistern', exist_ok=True)
for k in IDS:
    f = json.loads(get(f'https://api.polyhaven.com/files/{k}')); info = json.loads(get(f'https://api.polyhaven.com/info/{k}'))
    print(k, 'mm', info.get('dimensions'), list(f))
    for m, (name, fmts) in MAPS.items():
        if m not in f: print('  no', m); continue
        r = f[m].get('4k') or f[m].get('2k')
        for e in fmts:
            if e in r:
                p = f'assets/cistern/{k}_{name}.{e}'
                if not os.path.exists(p): open(p, 'wb').write(get(r[e]['url']))
                print('  ', p, os.path.getsize(p) >> 10, 'KB'); break
