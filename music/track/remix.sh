#!/bin/bash
# The stems of an earlier render once more through the master, with other levels, in a second:   remix.sh NAME NEW "growl:-3,hats:2"   -> out/track/NEW.wav
cd "$(dirname "$(readlink -f "$0")")/../.."; GAINS="$3" nice -n 5 build/track/track mix out/track/$2.wav out/track/stems/$1_
