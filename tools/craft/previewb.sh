#!/bin/bash
# previewb.sh NAME SHOT... [options]: see previewb.py; pictures land in out/craftb
cd "$(dirname "$0")/../.."; nice -n 10 blender -b --python-exit-code 1 -P tools/craft/previewb.py -- "$@" 2>&1 | grep -E "Error|error|rendered|normals|Traceback|line [0-9]" | grep -v "Fra:"
