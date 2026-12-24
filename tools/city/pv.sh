#!/bin/bash
# Preview: pv.sh VIEW[+VIEW..] [preview.py options] [-- post.py options]; PNGs land in out/city/pv_*.png
cd "$(dirname "$0")/../.."; mkdir -p out/city; rm -f out/city/pv_*.exr
P=(); Q=(); q=0; for a in "$@"; do if [ "$a" = "--" ]; then q=1; elif [ $q = 1 ]; then Q+=("$a"); else P+=("$a"); fi; done
blender -b --python-exit-code 1 -P tools/city/preview.py -- "${P[@]}" 2>&1 | grep -E "Error|ERROR|rendered|triangles|line " 
for f in out/city/pv_*.exr; do work/venv-city/bin/python tools/city/post.py $f ${f%.exr}.png "${Q[@]}"; done
