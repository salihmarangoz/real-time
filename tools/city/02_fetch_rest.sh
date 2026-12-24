#!/bin/bash
# Elevation (Copernicus GLO-30), building height prior (GHS-BUILT-H 100 m) and the OSM extract of Istanbul.
set -e; cd "$(dirname "$0")/../.."
T=$PWD/work/city
mkdir -p $T/dem $T/ghs $T/osm
cd $T/dem
for n in 40 41; do for e in 028 029; do
  f=Copernicus_DSM_COG_10_N${n}_00_E${e}_00_DEM
  [ -s $f.tif ] || curl -sS --fail -o $f.tif https://copernicus-dem-30m.s3.amazonaws.com/$f/$f.tif
done; done
cd $T/osm
[ -s Istanbul.osm.pbf ] || curl -sS --fail -O https://download.bbbike.org/osm/bbbike/Istanbul/Istanbul.osm.pbf
cd $T/ghs
B=https://jeodpp.jrc.ec.europa.eu/ftp/jrc-opendata/GHSL/GHS_BUILT_H_GLOBE_R2023A/GHS_BUILT_H_ANBH_E2018_GLOBE_R2023A_54009_100/V1-0/tiles
F=GHS_BUILT_H_ANBH_E2018_GLOBE_R2023A_54009_100_V1_0_R5_C21
[ -s $F.tif ] || { curl -sS --fail -O $B/$F.zip && unzip -qo $F.zip '*.tif'; } || { rm -f $F.zip; echo "$B/$F.zip didn't come: the server is sometimes closed for maintenance and sends an empty file. Try again later."; exit 1; }
ls -la $T/dem $T/ghs $T/osm
