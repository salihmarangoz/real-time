#!/bin/bash
# picture.sh COPY: the setup window's picture, assets/setup/setup.jpg and way.png: the splash of bar 33.9 without words, and for every pixel the way of its light, lamp to thing to eye, in 5 mm.
# COPY is a throwaway copy of the project folder: the program in it is changed so that it leaves out the words and writes the distances and the camera
set -e; here=$(realpath "$(dirname "$0")"); cd "$1"
python3 - <<'P'
import re
p='src/post/post.cpp'; s=open(p).read(); a='rule(c, ldr, k.rule[0]'; assert s.count(a)==1; s=s.replace(a,'txt.clear(); '+a); open(p,'w').write(s)
p='src/core/main.cpp'; s=open(p).read()
a='if (w) w->render(f); else {'; assert s.count(a)==1; s=s.replace(a,'if (w) w->render(f), theCam = f.cam; else {')
a='static void draw(VkCommandBuffer c, int slot, double t, float shutter) {'; assert s.count(a)==1; s=s.replace(a,'static Cam theCam; '+a)
a='collect(i & 1); std::string f = out;'; assert s.count(a)==1
s=s.replace(a,'collect(i & 1); std::string f = out; { std::vector<float> z(size_t(W) * H); read(depthImg, z.data(), z.size() * 4); FILE* q = fopen((out + ".depth").c_str(), "wb"); fwrite(z.data(), 4, z.size(), q); fclose(q); const Cam& c = theCam; f3 a = c.fwd(), b = c.right(), d = c.upv(); q = fopen((out + ".cam").c_str(), "w"); fprintf(q, "%g %g %g  %g %g %g  %g %g %g  %g %g %g  %g\\n", c.pos.x, c.pos.y, c.pos.z, a.x, a.y, a.z, b.x, b.y, b.z, d.x, d.y, d.z, c.fov); fclose(q); }')
open(p,'w').write(s)
P
make -j14 build/rt; CLEAN=1 ./build/rt --world 0 --size 3840 2160 --shot b33.9 --out out/s.png; cd out; python3 "$here/way.py" 0 590 2780; mkdir -p ../assets/setup; cp setup.jpg way.png ../assets/setup/
