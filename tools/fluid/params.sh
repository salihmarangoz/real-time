# Parameters of the two runs. Lengths in drop diameters D, times in D/U.
DROP_MM=8.5                                             # sets the scale: the crown is 5 cm wide when it is at its best
SIM_crown="-D 176 -h 0.4 -We 1000 -Re 2500 -Fr 100 -noise 0.05 -seed 3 -R 3.3 -side 6.7 -top 10 -gb 7.6 -surface 0.47 -then 9.2:140:4.6:5.4:10:7.6,20.5:100:7:4:12:7 -slice 420"
MESH_crown="-pool 9.2:2.95:3.25,10.5:4.1:4.5,20.5:4.1:4.5,24:5.6:6.7 -keep 9.7"   # -pool: how far out the waves are kept follows the stages of the run
MESH_hero="-target 3000000 -finest 0.5"
HERO=v_0180                                             # t* 7.5; the crown shots (src/cistern/crown.cpp) freeze this moment
SIM_jet="-D 58 -U 0.075 -h 3.2 -We 350 -Re 2500 -Fr 150 -noise 0.01 -R 6.6 -side 0.4 -top 12 -gb 6 -surface 0.15"
MESH_jet="-r0 5.2 -r1 6.35 -keep 14 -target 260000"
