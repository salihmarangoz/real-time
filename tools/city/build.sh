#!/bin/bash
# Runs the city pipeline from step $1 to step $2 (names below). Without arguments: everything after the downloads.
set -e; cd "$(dirname "$0")/../.."; T=work/city; P=work/venv-city/bin/python; S=tools/city; export OMP_NUM_THREADS=12; mkdir -p out/city assets/city
all=(tools osm dtm ground terrain buildings blocks landmarks ships trees lamps light meta)
from=${1:-tools}; to=${2:-meta}; on=0
for s in "${all[@]}"; do
  [ $s = $from ] && on=1; [ $on = 1 ] || continue; echo "== $s $(date +%T)"
  case $s in
    tools) g++ -O2 -std=c++17 $S/cdt.cpp -o $T/cdt -lgmp -lmpfr; g++ -O2 -std=c++17 -Wno-deprecated-declarations $S/mkbuildings.cpp -o $T/mkbuildings -lgmp -lmpfr -lpthread ;;
    osm) $P $S/03_osm.py ;;  dtm) $P $S/10_dtm.py ;;  ground) $P $S/11_ground.py ;;  terrain) $P $S/12_terrain.py ;;
    buildings) $P $S/20_buildings.py; $T/mkbuildings $T/buildings.in assets/city/buildings_ ;;
    blocks) $P $S/21_blocks.py ;;  landmarks) $P $S/30_landmarks.py ;;  ships) $P $S/45_ships.py ;;  trees) $P $S/40_trees.py ;;  lamps) $P $S/50_lamps.py ;;
    light) $P $S/51_groundlight.py ;;  meta) $P $S/60_meta.py ;;
  esac
  [ $s = $to ] && break
done; echo "== done $(date +%T)"
