# space: the Earth at night, the sky, the Moon

Data for bars 88 to 120. Output: `assets/space` (2.4 GB). What each file is, its size, scale and mapping: `assets/space/meta.json`, written by `meta.py`
(the release doesn't have it: the program doesn't ask for it).

- `earth/` city lights (16 bit, linear), land and sea, heights, water, clouds: whole globe; 10-50 E 28-52 N at 460 m; 23-35 E 36.5-45.5 N at 122 m
- `storm/` top, base and optical depth of a thunderstorm system over the Marmara, 1200 x 1200 km at 146 m; `cores.txt`: its towers, tallest first
- `sky/` 337 456 stars, Milky Way without them
- `moon/` the whole Moon: colour and height
- `moon_ground.rtm`, `moon_ground/` 5.95 M triangles around one camera spot, 30 rock shapes in three sizes, 37 289 stones

`cat_*` and `ephem.txt` in the same folder come from `tools/orbit`.

## Make it again

From the folder `tools/space`. Intermediates: `work/space` in the project folder (up to 25 GB). Video memory: at most 6.6 GB.

    sudo apt install aria2 unzip
    python3 -m venv ../../work/venv-space
    ../../work/venv-space/bin/pip install torch numpy scipy pillow rasterio pyshp h5py boto3 s3fs osmium openexr tifffile imagecodecs fast-simplification skyfield
    export PATH=$PWD/../../work/venv-space/bin:$PATH

    ./fetch.sh earth lights coast region sky moon ground osm    # about 8 GB
    python fetch_rocks.py
    python ../orbit/catalogues.py stars                         # star tables

    python storm_get.py car 2026-08-14 9.3 23.4 n20             # found with storm_scout.py
    python storm.py
    python earth.py water_inner
    python boats.py get 2025-11-24                              # found with boats.py scan
    for c in turkey bulgaria greece romania; do python streets.py extract $c; done
    python streets.py weight
    python -W ignore earth.py world region inner clouds

    python sky.py stars milkyway moon

    python rocks.py scans
    python rocks.py boulders
    python ground_scout.py dem                                  # the spot was found with: search, render N
    python ground.py all                                        # 10 min
    python ridge.py ../../assets/space/moon_ridge.rtm           # the mountains behind it, for the long lens

    python meta.py                                              # also checks every file's size
    python check.py                                             # reads the files back: brightness, storm, stars, meshes, stones

Every random number has a fixed seed. The streets of OpenStreetMap change daily, so `night_inner_lin.r16` comes out slightly different.

Pictures to look at (Cycles):

    blender -b --python preview_moon.py -- OUT.jpg wide flash   # wide low tele left back; flash copper
    blender -b --python preview_rocks.py -- OUT.jpg rock_03_a boulder_2_a
    python preview_earth.py textures
    blender -b --python preview_earth.py -- OUT.jpg 330 2       # camera height in km: 172 330 620 1500 8000, or moon; exposure

## What is real, what is made

- **City lights**: measured (VIIRS, mean of 2025). In the 122 m map every quarter keeps its measured light, but its place inside the satellite's 460 m
  spot comes from the streets of OpenStreetMap, with random differences from lamp to lamp. Streets are known for Turkey, Bulgaria, Greece and Romania only.
  Ships: 320 lights at sea, found in the night of 24 November 2025; outside the regional maps only the few in Black Marble.
- **Storm**: a real one (Central African Republic, 14 August 2026). Heights follow from its temperatures, squeezed to a November tropopause at 12 km;
  small relief from its shading. The satellite can't see the base: it is estimated.
- **World clouds**: July 2001, thinned, seam and poles repaired, the storm set in.
- **Stars**: positions of 1991, no proper motion.
- **Moon ground**: LOLA's 20 m terrain is real (82.338 S 4.017 E). No finer model covers this spot. Below about 50 m the craters are simulated in the
  observed equilibrium, the skin is from scans of regolith simulant, the rocks are 22 Apollo samples scanned by NASA; the eight large boulders are made from
  the same scans. The mesh is made for lenses 0.5 to 1.7 m above the origin that look from 50 degrees left to 41 degrees right of the Earth.

## Sources

| What | Source | Licence, credit |
|---|---|---|
| Night lights 2025 | Cheng, Zhou, Geng, Li 2026, HKU DataHub, [10.25442/hku.31321315.v4](https://doi.org/10.25442/hku.31321315.v4) | CC BY 4.0, cite |
| Lights at sea | Black Marble 2016, NASA Earth Observatory / NOAA | public domain |
| Ships, storm | VIIRS on NOAA-20, NOAA Open Data Dissemination (S3 `noaa-nesdis-n20-pds`) | public domain |
| Streets | OpenStreetMap, Geofabrik extracts | ODbL: "(c) OpenStreetMap contributors" |
| Land and sea, clouds | Blue Marble Next Generation (December 2004), Blue Marble clouds, NASA, R. Stockli | public domain |
| Heights | ETOPO 2022, NOAA NCEI, [10.25921/fd45-gt74](https://doi.org/10.25921/fd45-gt74) | public domain |
| Water | Global Surface Water, Pekel et al. 2016, [10.1038/nature20584](https://doi.org/10.1038/nature20584) | free: "Source: EC JRC/Google" |
| Coast lines | Natural Earth 1:10m | public domain |
| Stars | Hipparcos and Tycho-2, ESA | CC BY-NC 3.0 IGO, not for commercial use: "Credit: ESA"; cite ESA 1997, Hog et al. 2000 |
| Milky Way | Deep Star Maps 2020, NASA/GSFC Scientific Visualization Studio, made from Gaia DR2 | NASA's map: public domain; Gaia's data: CC BY-NC 3.0 IGO, not for commercial use, "Credit: ESA/Gaia/DPAC" |
| Moon | CGI Moon Kit, NASA SVS; LRO LROC and LOLA | public domain |
| Moon's terrain | LOLA south pole 20 m, Barker et al. 2023, [10.3847/PSJ/acf3e1](https://doi.org/10.3847/PSJ/acf3e1) | public domain |
| Rocks | Astromaterials 3D, NASA Lunar Sample Laboratory | public domain; full credit line in `CREDITS.md` |
| Regolith skin | Poly Haven | CC0 |
