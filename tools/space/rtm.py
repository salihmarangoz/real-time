"""Read and write the project's mesh format .rtm (as loadRtm in src/core/main.cpp reads it), and read OBJ files."""
import numpy as np


def write(path, pos, idx, nrm=None, uv=None, ids=None):
    pos, idx = np.asarray(pos, "<f4"), np.asarray(idx, "<u4")
    fl = (nrm is not None) | (uv is not None) << 1 | (ids is not None) << 2
    with open(path, "wb") as f:
        f.write(b"RTM1")
        np.array([len(pos), len(idx), fl], "<u4").tofile(f)
        pos.tofile(f)
        if nrm is not None:
            np.asarray(nrm, "<f4").tofile(f)
        if uv is not None:
            np.asarray(uv, "<f4").tofile(f)
        idx.tofile(f)
        if ids is not None:
            np.asarray(ids, "<u4").tofile(f)


def read(path):
    """-> dict pos, idx and nrm, uv, ids if present"""
    with open(path, "rb") as f:
        assert f.read(4) == b"RTM1"
        v, t, fl = np.fromfile(f, "<u4", 3)
        r = {"pos": np.fromfile(f, "<f4", 3 * v).reshape(-1, 3)}
        if fl & 1:
            r["nrm"] = np.fromfile(f, "<f4", 3 * v).reshape(-1, 3)
        if fl & 2:
            r["uv"] = np.fromfile(f, "<f4", 2 * v).reshape(-1, 2)
        r["idx"] = np.fromfile(f, "<u4", 3 * t).reshape(-1, 3)
        if fl & 4:
            r["ids"] = np.fromfile(f, "<u4", t)
    return r


def normals(pos, idx):
    """area weighted vertex normals"""
    p = pos[idx].astype(np.float64)
    n = np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0])
    out = np.zeros((len(pos), 3))
    for k in range(3):
        for c in range(3):
            out[:, c] += np.bincount(idx[:, k], n[:, c], len(pos))
    return (out / np.maximum(np.linalg.norm(out, axis=1, keepdims=True), 1e-30)).astype(np.float32)


def read_obj(path):
    """-> pos, tri (position indices), uv, tri (uv indices)"""
    v, vt, f = [], [], []
    for ln in open(path, errors="replace"):
        if ln.startswith("v "):
            v.append(ln.split()[1:4])
        elif ln.startswith("vt "):
            vt.append(ln.split()[1:3])
        elif ln.startswith("f "):
            q = [w.split("/") for w in ln.split()[1:]]
            for k in range(1, len(q) - 1):
                f.append([int(q[i][j] or 0) if len(q[i]) > j else 0 for i in (0, k, k + 1) for j in (0, 1)])
    f = np.array(f)
    return np.array(v, np.float64), f[:, 0::2] - 1, np.array(vt, np.float64), f[:, 1::2] - 1
