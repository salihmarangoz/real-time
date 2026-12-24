#!/bin/bash
# Renders sounds of the kit alone (lab.cpp): lab.sh [what]   -> out/track/sounds/
cd "$(dirname "$(readlink -f "$0")")/../.."; mkdir -p out/track/sounds build/track
( flock 9; make -s -k -j4 -C music/track 2>&1 | grep -E "error|Error" | head; make -s -C music/track lab ) 9> build/track/lock; nice -n 5 build/track/lab "$@"
