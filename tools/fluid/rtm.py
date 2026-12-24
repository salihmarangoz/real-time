"""Read and write .rtm meshes (as loadRtm in src/core/main.cpp reads them)."""
import numpy as np


def write_rtm(path, pos, nrm, tri):
    pos, nrm, tri = np.asarray(pos, "<f4"), np.asarray(nrm, "<f4"), np.asarray(tri, "<u4")
    with open(path, "wb") as f:
        f.write(b"RTM1")
        f.write(np.array([len(pos), len(tri), 1], "<u4").tobytes())
        f.write(pos.tobytes()); f.write(nrm.tobytes()); f.write(tri.tobytes())


def read_rtm(path):
    b = np.fromfile(path, np.uint8)
    assert bytes(b[:4]) == b"RTM1", path
    nv, nt, flags = np.frombuffer(b[4:16], "<u4")
    nv, nt = int(nv), int(nt)
    o, out = 16, {}
    for name, bit, dt, n, k in (("pos", None, "<f4", nv, 3), ("nrm", 1, "<f4", nv, 3), ("uv", 2, "<f4", nv, 2), ("tri", None, "<u4", nt, 3), ("id", 4, "<u4", nt, 1)):
        if bit is None or flags & bit:
            out[name] = np.frombuffer(b[o:o + 4 * n * k], dt).reshape(n, k); o += 4 * n * k
    return out
