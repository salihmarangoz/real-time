#!/bin/bash
# Download the public sources into $SRC, each into its own folder. Usage: fetch.sh GROUP...   (resumes, skips finished files)
# Groups: earth lights coast region sky moon ground osm. Needs aria2 (the lunar and terrain servers are slow per connection).
SRC=${SRC:-$(readlink -f "$(dirname "$0")/../..")/work/space/src}
EO=https://assets.science.nasa.gov/content/dam/science/esd/eo/images
SVS=https://assets.science.nasa.gov/content/dam/science/cds/svs/a000000
WB=https://web.archive.org/web/2020id_/https://eoimages.gsfc.nasa.gov/images/imagerecords/57000/57747
ETOPO=https://www.ngdc.noaa.gov/mgg/global/relief/ETOPO2022/data
PGDA=https://pgda.gsfc.nasa.gov/data

get() { # DIR URL [NAME]
  local d=$SRC/$1 n=${3:-$(basename "$2")}
  mkdir -p "$d"; [ -e "$d/$n" ] && return
  aria2c -q -x8 -s8 -k8M --file-allocation=none --max-tries=20 --retry-wait=5 --auto-file-renaming=false -c -d "$d" -o "$n.part" "$2" \
    && mv "$d/$n.part" "$d/$n" && echo "ok $1/$n $(du -h "$d/$n" | cut -f1)" || echo "FAILED $1/$n $2"
}

earth() {
  get bmng $EO/bmng/bmng-base/december/world.200412.3x21600x10800.jpg
  get bmng $EO/bmng/bmng-base/december/world.200412.3x21600x21600.C1.jpg
  get clouds $WB/cloud.E.2001210.21600x21600.png
  get clouds $WB/cloud.W.2001210.21600x21600.png
  get etopo $ETOPO/60s/60s_surface_elev_gtif/ETOPO_2022_v1_60s_N90W180_surface.tif
}
lights() {
  get blackmarble $EO/imagerecords/144000/144897/BlackMarble_2016_3km_gray_geo.tif
  get blackmarble $EO/imagerecords/144000/144897/BlackMarble_2016_C1_geo_gray.tif
  local m=$SRC/mvnl/SVDNB_npp_2025.tif; mkdir -p "$SRC/mvnl"      # with curl: figshare turns aria2 away
  [ -e "$m" ] || { curl -fsSL --retry 5 -C - -o "$m.part" https://ndownloader.figshare.com/files/65759673 && mv "$m.part" "$m" && echo "ok mvnl"; } || echo "FAILED mvnl"
}
coast() { # Natural Earth, unpacked next to the archive
  for n in land lakes minor_islands; do
    get ne_10m_$n https://naciscdn.org/naturalearth/10m/physical/ne_10m_$n.zip
    unzip -qn "$SRC/ne_10m_$n/ne_10m_$n.zip" -d "$SRC/ne_10m_$n"; done
}
region() {
  for lat in N30 N45 N60; do for lon in E000 E015 E030 E045; do
    get etopo15 $ETOPO/15s/15s_surface_elev_gtif/ETOPO_2022_v1_15s_$lat${lon}_surface.tif; done; done
  for lat in 30N 40N 50N 60N; do for lon in 10E 20E 30E 40E; do
    get gsw https://storage.googleapis.com/global-surface-water/downloads2021/occurrence/occurrence_${lon}_${lat}v1_4_2021.tif; done; done
}
sky() { get starmap $SVS/a004800/a004851/milkyway_2020_8k.exr; }
moon() {
  get moonkit $SVS/a004700/a004720/lroc_color_16bit_srgb_8k.tif
  get moonkit $SVS/a004700/a004720/ldem_64_uint.tif
}
ground() {
  get lola $PGDA/LOLA_20mpp/LDEM_80S_20MPP_ADJ.TIF
}
osm() {
  for c in turkey bulgaria greece romania; do get osm https://download.geofabrik.de/europe/$c-latest.osm.pbf; done
}
for g in "$@"; do "$g"; done
echo finished "$@"
