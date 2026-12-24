#!/bin/bash
# test.sh NAME...: every test on finished crafts: rules, empty triangles, holes and faces turned inside out, pieces that hang free
cd "$(dirname "$0")/../.."; P="nice -n 10 work/venv-craft/bin/python"; B="nice -n 10 blender -b --python-exit-code 1 -P"
for n in "$@"; do $P tools/craft/check.py $n | grep "^==" || echo "$n: BREAKS A RULE"; $P tools/craft/thin.py $n | grep "no area"; $B tools/craft/rays.py -- $n 2>&1 | grep "hits," || echo "$n: rays.py FAILED"; $B tools/craft/floaters.py -- $n 2>&1 | grep -A3 "pieces," | grep -v "^Blender\|^$" || echo "$n: floaters.py FAILED"; done
