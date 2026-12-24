#!/bin/bash
# The whole piece in four renders with stems (p0 p32 p64 p88), and who is how loud where:   parts.sh [FROM TO]...
cd "$(dirname "$(readlink -f "$0")")/../.."; [ -n "$1" ] || set -- 0 32 32 64 64 88 88 120
while [ -n "$1" ]; do NAME=p$1 music/track/render.sh $1 $2 | tail -1; python3 music/track/buses.py p$1 --start $1 --every ${EVERY:-2}; shift 2; done
