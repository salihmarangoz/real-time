"""frames.py crown|jet RUNDIR DROP_MM: which fields are wanted as meshes. Prints "SECONDS NAME" lines: the crown's frames (those before contact are written as meshes here), and every field of the jet, from which join.py makes its frames."""
import sys, os, re, math, subprocess
here = os.path.dirname(os.path.abspath(__file__)); name, run, mm = sys.argv[1], sys.argv[2], float(sys.argv[3])
fields = [float(x) for x in open(os.path.join(run, "times.txt"))]
frames = [float(x) for x in subprocess.run([sys.executable, os.path.join(here, "times.py"), name, "frames" if name == "crown" else "fields"], capture_output=True, text=True, check=True).stdout.split()]
par = dict(re.findall(r"-(\w+) ([\d.]+)", re.search(r'SIM_%s="(.*)"' % name, open(os.environ.get("PARAMS", os.path.join(here, "params.sh"))).read())[1]))
D, U = mm / 1000, math.sqrt(float(par["Fr"]) * 9.81 * mm / 1000); unit = D / U                # seconds in one D/U
before = {"crown": 30, "jet": 0}[name]; pre = [-(before - i) * .1 for i in range(before)]
subprocess.run([sys.executable, os.path.join(here, "falling.py"), os.path.join(run, "rtm"), str(mm), str(U), str(3 * mm / float(par["D"]))] + [repr(t * unit) for t in pre], check=True)
for i, t in enumerate(pre): print("%.7f f_%04d" % (t * unit, i))
index = {round(t, 3): i for i, t in enumerate(fields)}
for t in frames: print("%.7f v_%04d" % (t * unit, index[round(t, 3)]))
