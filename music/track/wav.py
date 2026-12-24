"""Sound files for the tools here: load(path) gives float32 (samples, 2) and the rate. A mono file is doubled."""
import numpy as np, soundfile as sf

def load(path):
    x, r = sf.read(path, dtype="float32", always_2d=True)
    return np.repeat(x, 2, 1) if x.shape[1] == 1 else x[:, :2], r
