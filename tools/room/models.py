"""Fruit and basket from Poly Haven (CC0): fetches glTF models into work/room/models and hands their triangles to room.py. Run it by itself to fetch them and to make their textures"""
import json, os, sys, urllib.request
import numpy as np
D = 'work/room/models/'; H = {'User-Agent': 'Mozilla/5.0'}
IDS = ['wicker_basket_01',
       'covered_car', 'exterior_aircon_unit', 'street_lamp_01']      # outside
RES = '2k'; get = lambda u: urllib.request.urlopen(urllib.request.Request(u, headers=H), timeout=120).read()


def fetch(k):
    f = json.loads(get(f'https://api.polyhaven.com/files/{k}'))['gltf'][RES]['gltf']; os.makedirs(D + k, exist_ok=True)
    for name, url in [(k + '.gltf', f['url'])] + [(n, q['url']) for n, q in f['include'].items()]:
        p = os.path.normpath(os.path.join(D, k, name)); assert p.startswith(os.path.join(D, k)); os.makedirs(os.path.dirname(p), exist_ok=True)
        if not os.path.exists(p): open(p + '.part', 'wb').write(get(url)); os.replace(p + '.part', p)


def load(k):
    """[(points, normals, uv, triangles, material)], metres, y up; and the materials' texture files"""
    g = json.load(open(f'{D}{k}/{k}.gltf')); buf = [open(f'{D}{k}/{b["uri"]}', 'rb').read() for b in g['buffers']]; out = []
    def acc(i):
        a = g['accessors'][i]; v = g['bufferViews'][a['bufferView']]; t = {5121: 'u1', 5123: '<u2', 5125: '<u4', 5126: '<f4'}[a['componentType']]; n = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4}[a['type']]; s = v.get('byteStride', 0) or n * np.dtype(t).itemsize
        raw = np.frombuffer(buf[v['buffer']], 'u1', offset=v.get('byteOffset', 0) + a.get('byteOffset', 0), count=s * (a['count'] - 1) + n * np.dtype(t).itemsize); ix = np.arange(a['count'])[:, None] * s + np.arange(n * np.dtype(t).itemsize); return raw[ix].copy().view(t).reshape(a['count'], n)
    def node(i, M):
        n = g['nodes'][i]; T = np.eye(4)
        if 'matrix' in n: T = np.array(n['matrix']).reshape(4, 4).T
        else:
            x, y, z, w = n.get('rotation', [0, 0, 0, 1]); R = np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)], [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)], [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]]); T[:3, :3] = R * np.array(n.get('scale', [1, 1, 1])); T[:3, 3] = n.get('translation', [0, 0, 0])
        M = M @ T
        if 'mesh' in n:
            for p in g['meshes'][n['mesh']]['primitives']:
                a = p['attributes']; P = acc(a['POSITION']) @ M[:3, :3].T + M[:3, 3]; N = acc(a['NORMAL']) @ np.linalg.inv(M[:3, :3]); out.append((P, N, acc(a['TEXCOORD_0']), acc(p['indices']).reshape(-1, 3).astype(int), p.get('material', 0)))
        for c in n.get('children', []): node(c, M)
    for i in g['scenes'][g.get('scene', 0)]['nodes']: node(i, np.eye(4))
    img = lambda t: None if t is None else f'{D}{k}/' + g['images'][g['textures'][t['index']]['source']]['uri']
    return out, [dict(col=img(m.get('pbrMetallicRoughness', {}).get('baseColorTexture')), nor=img(m.get('normalTexture')), arm=img(m.get('pbrMetallicRoughness', {}).get('metallicRoughnessTexture'))) for m in g['materials']]


if __name__ == '__main__':
    for k in IDS:
        fetch(k); parts, mats = load(k); p = np.concatenate([q[0] for q in parts]); print(k, len(parts), 'parts', sum(len(q[3]) for q in parts), 'triangles, size', np.ptp(p, 0).round(3), 'from', p.min(0).round(3), [{a: b and os.path.basename(b) for a, b in m.items()} for m in mats])
