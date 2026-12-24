#!/bin/bash
# The whole pipeline on a coarse run (a third of the cells per drop, memory to match), to test it: small.sh crown|jet [steps]. Results in work/fluid/small.
cd "$(dirname "$(readlink -f "$0")")"; export WORK=$(readlink -f ../..)/work/fluid/small; export OUT=$WORK/assets PARAMS=$WORK/params.sh; mkdir -p $WORK
sed -e 's/-D 176/-D 60/; s/-gb 7.6 -surface 0.47/-gb 0.55 -surface 0.6/; s/:140:4.6:5.4:10:7.6,/:48:4.6:5.4:10:.55,/; s/:100:7:4:12:7 /:36:7:4:12:.55 /; s/-D 58 -U/-D 22 -U/; s/-gb 6 -surface 0.15/-gb 0.7 -surface 0.3/; s/-target 3000000/-target 600000/' params.sh > $PARAMS
./make.sh "$@"
