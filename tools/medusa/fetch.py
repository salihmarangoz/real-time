# Downloads the scan the Medusa is made from, and one that was only looked at (LICENSES.md); both CC BY 4.0, no account needed.
#   fetch.py DIR      (each scan gets a folder of its own in DIR)
import gzip, hashlib, json, os, sys, urllib.request, zipfile
H = {'User-Agent': 'Mozilla/5.0 (asset script)'}; D = sys.argv[1]
get = lambda u: urllib.request.urlopen(urllib.request.Request(u, headers=H), timeout=300).read()
UID, MD5 = '8aa718b0f8524cee99f2e56326b14988', '119c3c5aa9438c17d8595e0c6f1a13dd'          # the MD5 is the one of zenodo.org/records/10349291, a second copy
HF = 'https://huggingface.co/datasets/allenai/objaverse/resolve/main/'
p = f'{D}/pillar/pillar.glb'; os.makedirs(os.path.dirname(p), exist_ok=True)
if not os.path.exists(p) or hashlib.md5(open(p, 'rb').read()).hexdigest() != MD5:
    path = json.loads(gzip.decompress(get(HF + 'object-paths.json.gz')))[UID]; b = get(HF + path)
    meta = json.loads(gzip.decompress(get(HF + 'metadata/' + path.split('/')[1] + '.json.gz')))[UID]
    print(path, len(b), 'md5', hashlib.md5(b).hexdigest(), '(expected', MD5 + ')'); print('licence', meta['license'], '| by', meta['user']['username'], '|', meta['name'], '|', meta['viewerUrl'])
    assert meta['license'] == 'by'; open(p, 'wb').write(b)
p = f'{D}/rondanini/r.zip'; os.makedirs(os.path.dirname(p), exist_ok=True)
if not os.path.exists(p): open(p, 'wb').write(get('https://archive.org/download/thingiverse-196047/The_Medusa_Rondanini_196047.zip'))
z = zipfile.ZipFile(p); n = 'files/20141017_1_MedusaRondanini_SmthPt1x100_by_CosmoWenman.obj'
if not os.path.exists(f'{D}/rondanini/medusa.obj'): open(f'{D}/rondanini/medusa.obj', 'wb').write(z.read(n))
print(z.read('README.txt')[:600].decode('utf8', 'replace')); print(z.read('attribution_card.html')[:0].decode(), 'licence file:', z.read('LICENSE.txt')[:120].decode('utf8', 'replace'))
