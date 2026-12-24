#!/bin/bash
# Renders bars FROM to TO:   music/track/render.sh 32 40        -> out/track/bars32-40.wav, .events.txt, stems/bars32-40_NAME.wav
#   NAME=v2 ...         another name instead of barsFROM-TO          STEMS=0   without stems        ALONE=1   without the neighbours' tails
#   GAINS=growl:-3,hats:2 ...      trial levels; every knob("X", ..) in the code is X=value          render.sh all    the whole piece, also as music/out/ for the demo
cd "$(dirname "$(readlink -f "$0")")/../.."; 
[ "$1" = all ] && set -- 0 120 && FULL=1; N=${NAME:-bars$1-$2}; O=out/track; mkdir -p $O/stems build/track
( flock 9; make -s -k -j4 -C music/track 2>&1 | grep -E "error|Error" | head -20; make -s -C music/track link; cp build/track/track build/track/run.$$ ) 9> build/track/lock
trap 'rm -f build/track/run.$$' EXIT; rm -f $O/stems/${N}_*.wav; S=; [ "${STEMS:-1}" = 0 ] || S=$O/stems/${N}_
nice -n 5 build/track/run.$$ $1 $2 $O/$N.wav $O/$N.events.txt $S || exit 1
[ -z "$FULL" ] || { mkdir -p music/out; cp $O/$N.wav music/out/music.wav; cp $O/$N.events.txt music/out/events.txt; }
