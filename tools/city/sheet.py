"""Contact sheet of the cameras in cameras.json, or of those whose name contains WORD: sheet.py OUT.png [WORD] [preview.py options]; night, CPU"""
import glob, json, os, subprocess, sys, cv2, numpy as np
here = os.path.dirname(os.path.abspath(__file__)); C = json.load(open(f"{here}/cameras.json")); w = sys.argv[2] if len(sys.argv) > 2 else ""; C = {k: v for k, v in C.items() if w in k}; j = lambda p: ",".join(map(str, p))
subprocess.run([f"{here}/pv.sh", "+".join(f"{j(v['eye'])}/{j(v['at'])}/{v['hfov']}" for v in C.values()), "--cpu", *(sys.argv[3:] or ["--spp", "24", "--size", "960x540", "--flash", "0", "--", "--exp", "-2.9", "--haze", ".0001"])], check=True)
im = []
for i, k in enumerate(C): p = cv2.imread(f"out/city/pv_view{i or ''}.png"); cv2.putText(p, k, (12, p.shape[0] - 14), 0, .55, (255, 255, 255), 1, cv2.LINE_AA); im.append(p)
n = 2 if len(im) < 7 else 3; im += [np.zeros_like(im[0])] * (-len(im) % n); cv2.imwrite(sys.argv[1], np.vstack([np.hstack(im[i:i + n]) for i in range(0, len(im), n)])); [os.remove(f) for f in glob.glob("out/city/pv_view*")]
