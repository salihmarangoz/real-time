#!/bin/bash
# look.sh NAME SHOT... [options]: see look.py; pictures land in out/craft
cd "$(dirname "$0")/../.."; nice -n 10 blender -b --python-exit-code 1 -P tools/craft/look.py -- "$@" 2>&1 | grep -E "Error|error|rendered|Traceback|line [0-9]" | grep -v "Fra:"
