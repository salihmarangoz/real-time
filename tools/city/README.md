# City: Istanbul for the storm

Builds `assets/city/`: buildings, terrain with streets, landmarks, ships, trees, lamps and their light on the ground, from open data.
Local frame: metres, x east, y up (0 = the sea), z south; origin 41.00836 N, 28.97793 E, the entrance of the Basilica Cistern, where the well is.

## Build

From the project folder; downloads and intermediates go to `work/city`:

```
sudo apt install libcgal-dev osmium-tool libeigen3-dev
python3 -m venv work/venv-city && work/venv-city/bin/pip install torch numpy scipy shapely pyproj duckdb pyarrow rasterio osmium mapbox_earcut opencv-python-headless OpenEXR
work/venv-city/bin/python tools/city/01_fetch_overture.py && tools/city/02_fetch_rest.sh     # downloads, 330 MB
tools/city/build.sh                                                                          # all steps, about 6 minutes on 12 threads
tools/city/build.sh landmarks meta                                                           # from one step to another
```

The maps are of December 2026. OpenStreetMap changes daily and Overture keeps a release for some weeks only (`REL` in `01_fetch_overture.py`), so a city built
later differs in small things, and the cameras and strokes of the film stand where they fit this one.

Every file is written beside its place and swapped in with one rename, so the engine can load while a build runs.

| step | script | makes |
|---|---|---|
| osm | 03_osm.py | the OSM objects we use, in local metres |
| dtm | 10_dtm.py | bare ground (5 m grid) from the surface model: buildings and woods filtered out, shore at the sea; mean building heights |
| ground | 11_ground.py | polygons of land, streets, paving, green, still water |
| terrain | 12_terrain.py, cdt.cpp | terrain.rtm |
| buildings | 20_buildings.py, infill.py, mkbuildings.cpp | buildings_0..2.rtm: footprints cleaned, heights, roofs, facades. Detail follows the distance from the camera areas (FOCUS in sites.py) |
| blocks | 21_blocks.py | buildings_far.rtm: 8.6 to 15.5 km, joined blocks |
| landmarks | 30_landmarks.py (geo.py, hagia.py, mosques.py, towers.py, bridges.py, historic.py) | landmarks.rtm, historic.rtm, numbers.json |
| ships | 45_ships.py | ships.rtm |
| trees | 40_trees.py | trees.bin and the tree models |
| lamps | 50_lamps.py | lamps.bin, floods.bin, traffic.bin, street.rtm |
| light | 51_groundlight.py, groundlight.cpp | groundlight_lin.png, groundlight.png |
| meta | 60_meta.py, cameras.json | meta.json |

## Files

`.rtm` as `loadRtm` in `src/core/main.cpp` reads it, all with normals, uv and ids. Id = number << 4 | type:
0 wall with windows, 1 tile roof, 2 flat roof, 3 clutter, 4 stone, 5 lead, 6 metal, 7 gold, 8 glass, 9 asphalt, 10 paving, 11 grass, 12 bare ground,
13 still water, 14 foliage, 15 wall without windows.

Numbers: ordinary buildings from 1, roofs of the bazaar from 900000, landmarks from 1048576; `numbers.json` has name, albedo (linear) and, where something
glows, emission (kcd/m2) of each landmark number; `numbers.bin` is the same as float32 r g b er eg eb, record = number - 1048576.

uv: on walls (type 0) and on the glass (8) of ordinary buildings one bay is 2.5 of u and one floor 3 of v, always whole, v = 0 at the ground; glass with v
between -2 and -1 is a lit sign or a lit restaurant front. On landmarks uv is in metres: stone courses 0.42 of v, seams of the lead every 0.62 of u, laps
every 2.6 of v; their glass wants a lattice of about 0.42 m, drawn by the shader.

- `lamps.bin`: float32 x y z r g b strength, nearest first. Point lights; strength * luminance(rgb) in kcd: 1 kcd gives 40 lux at 5 m.
- `floods.bin`: float32 x y z dx dy dz r g b strength cosInner cosOuter. The landmarks' floodlights, in the same unit on the axis, no light from cosOuter on;
  sorted into groups by place, which meta.json lists with first, count and bounds.
- `traffic.bin`: float32 x y z dirx dirz speed (m/s). Cars on streets and bridges, driving on the right.
- `trees.bin`: float32 x y z height radius yaw kind tint; kind 0 broad, 1 pine, 2 cypress. Instances of `tree_broad/pine/cypress.rtm`, which are 1 m high
  with crown radius .36, .26, .11; `_1` (about 1800 triangles, from 250 m on) and `_2` (about 50, from 1200 m on) are lighter. Not part of any other file.
- `groundlight_lin.png`: 8192 x 8192 over 16 x 16 km; column = (x + 8000) / 16000 * 8192, row = (z + 8000) / 16000 * 8192, row 0 north. 16 bit, linear;
  1.0 = 400 lux, exact up to 150 lux, softly bent above. Streets, squares and bridge decks with the shadows of houses and trees; the edge of a footprint
  carries the light in front of the wall. `groundlight.png`: the same in 8 bit sRGB.
- `meta.json`: scale of the light map, bounds, landmarks with ground and top, bridges, good cameras, units, credits.

## Looking at it

- `tools/city/pv.sh VIEW [--cpu] [--day] [--spp N] [--size WxH] [-- --exp STOPS]`: Blender preview to `out/city/pv_*.png`; VIEW is a name from preview.py or
  `x,y,z/tx,ty,tz/fov`. facade.osl is a reference for the materials.
- `sheet.py OUT.png [WORD]`: contact sheet of the cameras in cameras.json.
- `check.py`: checks the finished files: numbers, winding, empty and doubled triangles, houses over the ground, lamps and trees in wrong places, budget.
- `dev_map.py X Z HALF PIXELS OUT.png`: what OSM knows around a point.

## Sources and credits

| data | licence and credit |
|---|---|
| OpenStreetMap, extract of 2026-12-19 by BBBike | ODbL 1.0, "© OpenStreetMap contributors" |
| Overture Maps 2026-12-16.0: buildings, base | ODbL 1.0, "© OpenStreetMap contributors, Overture Maps Foundation"; buildings include Microsoft ML Buildings (ODbL) |
| land cover in Overture base | from ESA WorldCover 2020, CC BY 4.0, "© ESA WorldCover project 2020 / Contains modified Copernicus Sentinel data (2020) processed by ESA WorldCover consortium" |
| Copernicus DEM GLO-30 | free licence, "produced using Copernicus WorldDEM-30 © DLR e.V. 2010-2014 and © Airbus Defence and Space GmbH 2014-2018 provided under COPERNICUS by the European Union and ESA; all rights reserved", and "The organisations in charge of the Copernicus programme by law or by delegation do not incur any liability for any use of the Copernicus WorldDEM-30" |
| GHSL GHS-BUILT-H R2023A | CC BY 4.0, European Commission, Joint Research Centre |

What is not data: heights without a tag (from the district's mean height, footprint size, use and noise; the surface model where it shows a clearly taller house), roofs, facades and clutter, houses in blocks the
map leaves empty (infill.py), most trees and lamps (placed by street class and land use), ships and cars. The landmarks are modelled by hand from the OSM
outlines and published dimensions; the domes and minarets of the New Mosque, Nuruosmaniye and Fatih and the
parts of Sultan Ahmed's tomb were placed by eye from aerial photographs, and madrasas the map shows without a courtyard got one (historic.py, with_court).
