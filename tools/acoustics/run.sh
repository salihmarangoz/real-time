#!/bin/bash
# The whole chain: build, trace and solve, synthesise, check: tools/acoustics/run.sh
# Needed again when the hall's geometry or the listener's place changes. Results: assets/acoustics/, pictures of the measurements in check/.
set -e; cd "$(dirname "$0")/../.."
make -s -f tools/acoustics/Makefile; mkdir -p out/acoustics
./build/acoustics/acoustics out/acoustics "$@"
python3 tools/acoustics/synth.py out/acoustics assets/acoustics
python3 tools/acoustics/check.py assets/acoustics
