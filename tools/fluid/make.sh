#!/bin/bash
# The whole way: make.sh crown|jet [sim] [mesh] [hero] [join] [pack]   (no step named: all of them; the jet needs crown.rts, whose last water it goes on from)
# Other parameters, work and output folders: PARAMS=FILE WORK=DIR OUT=DIR. KEEP=1: mesh only the frames that are missing. Intermediates in work/fluid/{crown,jet}: v_*.vof fill levels (the raw volumes, keep them to change the sampling), rtm/ frames as meshes.
set -e -o pipefail
cd "$(dirname "$(readlink -f "$0")")"; R=$(readlink -f ../..); B=$R/work/fluid/bin; W=${WORK:-$R/work/fluid}; A=${OUT:-$(readlink -f ../../assets)/fluid}; export PARAMS=${PARAMS:-$PWD/params.sh}; N=$1; shift; S=${*:-sim mesh hero join pack}; D=$W/$N
mkdir -p $D/rtm $A; . $PARAMS                      # SIM_crown, MESH_crown, DROP_MM, ...
do_() { [[ " $S " == *" $1 "* ]]; }
if do_ sim; then
  python3 times.py $N fields > $D/times.txt; v=SIM_$N; [ -n "$RESUME" ] || rm -f $D/v_*.vof $D/stage?.bin
  $B/sim ${!v} -times $D/times.txt ${LOCK:+-lock $LOCK} -o $D -save $D/stage ${RESUME:+-load $D/stage$RESUME.bin} | tee -a $D/log.txt
fi
python3 frames.py $N $D $DROP_MM > $D/frames.txt        # "seconds v_NNNN" for every mesh: the crown's frames, those before contact made here; all fields of the jet
if do_ mesh; then v=MESH_$N; grep -o 'v_[0-9]*$' $D/frames.txt | while read f; do [ -n "$KEEP" ] && [ $D/rtm/$f.rtm -nt $D/$f.vof ] || echo $D/$f.vof; done | xargs -r $B/mesh ${!v} -metres $(python3 -c "print($DROP_MM / 1000)") -j ${JOBS:-10} -o $D/rtm > $D/mesh.txt; sort $D/mesh.txt | tail -2; fi
if do_ hero && [ $N = crown ]; then mkdir -p $D/hero; $B/mesh $MESH_crown $MESH_hero -metres $(python3 -c "print($DROP_MM / 1000)") -o $D/hero $D/$HERO.vof; echo "0 $D/hero/$HERO.rtm" > $D/hero.txt; $B/pack $A/crown_hero.rts $D/hero.txt; $B/pack -check $A/crown_hero.rts $D/hero.txt; cp $D/hero/$HERO.rtm $A/crown_hero.rtm; fi
if do_ join && [ $N = jet ]; then $R/work/venv-fluid/bin/python join.py $A/crown.rts $D $D/join; fi
if do_ pack; then if [ $N = jet ]; then cp $D/join/list.txt $D/list.txt; else sed "s|\(.*\) \(.*\)$|\1 $D/rtm/\2.rtm|" $D/frames.txt > $D/list.txt; fi; $B/pack $A/$N.rts $D/list.txt; $B/pack -check $A/$N.rts $D/list.txt; fi
