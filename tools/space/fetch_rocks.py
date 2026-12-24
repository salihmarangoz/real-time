#!/usr/bin/env python3
"""Download the 3D scans of Apollo rocks (NASA Astromaterials 3D, public domain) and regolith scans (Poly Haven, CC0).
Each archive goes into its own folder under work/space/src."""
import io, json, os, sys, urllib.request, zipfile
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../")

SRC = ROOT + "work/space/src"
S3 = "https://ares-a3d.s3.us-gov-east-1.amazonaws.com/samples/"
SAMPLES = """10017-15 10021-79 10022-53 12013-11 12019-0 12038-7 14305-18 14316-0 14321-1404 15016-0 15556-0 60019-4 60025-241
60639-0 65035-0 67016-2 70017-8 70175-0 70295-0 76535-0 78236-0 79115-0""".split()
GROUND = {"moon_meteor_01": "8k", "moon_meteor_02": "8k", "moon_01": "8k", "moon_02": "8k", "moon_03": "8k", "moon_04": "8k",
          "moon_dusted_03": "4k", "moon_dusted_05": "4k", "moon_macro_01": "4k", "moon_dusted_02": "4k"}


def get(u):
    return urllib.request.urlopen(urllib.request.Request(u, headers={"User-Agent": "asset-pipeline"}), timeout=300).read()


def rocks():
    for s in SAMPLES:
        d = f"{SRC}/apollo/{s}"
        if os.path.isdir(d) and os.listdir(d):
            continue
        try:
            m = json.loads(get(f"{S3}{s}/{s}_A3D_EXPLORER_metadata.json"))
            f = m["mesh_foldername"] + "/" + m["mesh_filename"].split(".")[0] + ".zip"
            b = get(f"{S3}{s}/{f}")
            os.makedirs(d, exist_ok=True)
            z = zipfile.ZipFile(io.BytesIO(b))
            for i in z.infolist():
                n = os.path.basename(i.filename)
                if n and not n.startswith("._"):
                    open(f"{d}/{n}", "wb").write(z.read(i))
            print("ok", s, len(b) // 1000000, "MB", os.listdir(d), flush=True)
        except Exception as e:
            print("FAILED", s, e, flush=True)


def ground():
    for a, r in GROUND.items():
        d = f"{SRC}/polyhaven/{a}"
        os.makedirs(d, exist_ok=True)
        f = json.loads(get(f"https://api.polyhaven.com/files/{a}"))
        for m in ("Displacement", "Diffuse"):
            u = f[m][r]["exr" if m == "Displacement" else "jpg"]["url"]
            p = f"{d}/{os.path.basename(u)}"
            if not os.path.exists(p):
                open(p, "wb").write(get(u))
        print("ok", a, os.listdir(d), flush=True)


if __name__ == "__main__":
    ground()
    rocks()
