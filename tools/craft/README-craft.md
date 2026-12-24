# Five spacecraft for the countdown (bars 94 to 98)

Built from Python, seen from a few centimetres to a few metres. Results: `assets/craft/NAME.rtm` and `NAME.json`, not in git. The release has the JSON
files and what the engine baked for each shot (`shot_NN.bin`), not the models.

| Name | What | Triangles | Size, m | Orbit, km | Best shot in the file |
|---|---|---|---|---|---|
| `starlink` | flat internet satellite, no marks, own design | 895 310 | 32.6 x 0.71 x 4.1 | 525 x 530 | `belly`, `front` |
| `sentinel6` | Sentinel-6 Michael Freilich | 899 467 | 5.1 x 2.3 x 4.3 | 1339 x 1356 | `under`, `laser` |
| `vanguard1` | Vanguard 1 (1958) | 506 736 | ball 0.164, rods 0.78 tip to tip | 650 x 3800 | `whole`, `plug` |
| `lageos` | LAGEOS-1 (1976) | 890 308 | ball 0.60 | 5837 x 5945 | `whole`, `macro` |
| `stage` | spent Centaur III, one RL10C-1 | 882 387 | 12.7 long, 3.2 wide | 7470 x 34 970 | `chamber`, `into` |

LAGEOS comes with `lageos_cubes.f32`: 426 rows of 12 float32: middle of the face (x, y, z, metres), germanium 0/1; axis (x, y, z), ring of latitude 0 to 19 from the north;
direction of the first back edge (x, y, z, at right angles to the axis), its turn in degrees. How ids name cube and facet: `retro` in the JSON. And, for a renderer that can instance, `lageos_shell.rtm` (once) and `lageos_cell.rtm` (426 times): rounder rims, for cameras closer than 0.6 m.

## Build again

    python3 -m venv work/venv-craft && work/venv-craft/bin/pip install numpy scipy numba shapely mapbox_earcut manifold3d fast_simplification pillow
    cd tools/craft && ../../work/venv-craft/bin/python stage.py; cd ../..     # or any other name; less than a minute each
    tools/craft/test.sh stage                                                # every test; needs Blender, as the pictures do
    tools/craft/look.sh stage chamber aft --spp 64                           # pictures into out/craft/

A shot is a name from the JSON or `eye/at/mm/f/light/up/roll`. Useful options: `--room .35 --flash .7` (a workshop, to compare with
photographs), `--lights 30 --earth .02` (towns below), `--clay`. The film's own cameras stand in `src/space/witness.cpp`; the engine has the last word, not these previews.

## Files

| File | What |
|---|---|
| `kit.py` | bevelled prisms, lathe, loft, tubes, screws, rivets, `Craft` with `save()` |
| `parts.py` | flanges, struts, valves, connectors, boxes, wire bundles with ties |
| `cloth.py` | blankets: a sheet longer than its seat finds its own folds, then becomes flat pieces between creases; tape, wraps, tabs |
| `lageos.py` `vanguard1.py` `starlink.py` `sentinel6.py` `stage.py` | one craft each |
| `look.py` `look.sh` | previews (Cycles on the CPU) |
| `test.sh` = `check.py` `thin.py` `rays.py` `floaters.py` | rules of the file; triangles without area; faces turned inside out; pieces that hang free |
| `away.py` `weigh.py` `pick.py` `test_kit.py` | triangles against their normals; which source line made what; what is at a pixel; the building blocks alone (writes a sample `kit.rtm`: delete it) |

## The JSON

`title, what, why_still_there, size_m, orbit_km, triangles, box, frame, note`, `materials` (id to name, kind, color linear, rough, metal, notes, and hints), `points` (places worth looking at),
`shots` (eye, at, mm, f, `light` = direction from the craft to the flash, idea), `sources`, for LAGEOS `retro` and `instancing`. Hints per material:

- `grain`: fine lines. `turned` (round `axis`), `disc` (round uv 0,0), `uv` (along u), `swirl` (hand polish, no direction); `scratches`, `depth`, `stretch`.
- `tint`: colours along uv.y in metres (heat on the engine's tubes). `soot`: uv.x is 0 clean to 1 sooty.
- `look`: foil `crinkle`, `haze` [share, roughness] of a second, dull highlight, `coat` (index of the clear film on top), `perforation`; cells `busbars, buswidth, gap, corner, aspect, tilt`;
  mirror `gap, tilt`; ablative `weave`; metal `scuff`, `haze`; paint and black `mottle` (clouds of colour and gloss), `patch` (round antenna elements, one per uv cell), `grid` (cells seen from behind).

To know when drawing:

- Foil, tape and the stage's covers are open sheets with a turned-down rim: two-sided. Everything else is closed or cannot be seen from behind.
- Foil mirrors nearly everything. In a hard flash a wall is dark unless its mirror direction falls near the lens; the shots' `light` is chosen for that.
- LAGEOS sends the flash back to where it came from: its cubes blaze only for a camera close to the line to Istanbul.
- Vanguard's polished rods light up along their whole length only if the flash is mirrored about one of their three axes: the formula is in its `note`.
- `deck` (starlink), `roof` (sentinel6) and `museum` (vanguard1) need light from above, so not the lightning's.

## What is true and what is not

- **LAGEOS**: from the flight unit's drawings and its table of 426 cube corners. The plaque inside is not modelled: nobody can see it.
- **Vanguard**: places of rods and windows from a camera fit to a photograph of the flight spare, sizes from NASA TN D-495. The tube under the museum's ball stayed on the rocket and is left out.
  The 1300 craters are a guess, larger and more than likely, so that one sees them.
- **Sentinel-6**: photographs, and NASA's model for proportions. **It may be gone by 2040**: its builders planned a re-entry at the end of its life. Its predecessor Jason-1 is certain to be there
  (JPL: no re-entry for at least 1000 years), on nearly the same orbit.
- **Internet satellite**: own design after public pictures and filings. Each lives about five years, so in 2040 it is a successor.
- **Stage**: the Centaur of GOES-16, launched 19 November 2016, catalogue number 41867. The equipment on the tank's end follows a photograph of another Centaur (2005); behind it much is a guess.

Known and left: a few flakes of foil (up to 15 mm) hang free behind the lower rear edge of Sentinel-6; no ray from outside reaches them.

## Sources

No geometry or picture of others is in the files. "Reference" means looked at and measured only.

| Craft | Source | Author | Licence, use |
|---|---|---|---|
| lageos | [NASA TP-3400](https://ilrs.gsfc.nasa.gov/docs/nasa_tp3400.pdf) (1993) | Minott, Zagwodzki, Varghese, Seldon | US government work: drawings, table of cubes |
| lageos | [NASA image 7667283](https://images.nasa.gov/details/7667283) | NASA MSFC | public domain: look |
| lageos | [ILRS page](https://ilrs.gsfc.nasa.gov/missions/satellite_missions/current_missions/lag1_general.html) | ILRS | reference: orbit, 8.4 million years |
| vanguard1 | [flight spare](https://airandspace.si.edu/collection-objects/satellite-vanguard-1-backup/nasm_A19761019000) | National Air and Space Museum | reference only |
| vanguard1 | [NASA TN D-495](https://ntrs.nasa.gov/citations/19980228199) | Shea, Baumann | US government work: sizes, weights |
| vanguard1 | [Wikipedia](https://en.wikipedia.org/wiki/Vanguard_1), citing NASA's catalogue | | facts: about 240 years in orbit, silent since May 1964 |
| starlink | [Second Generation Satellites](https://starlink.com/public-files/Gen2StarlinkSatellites.pdf), [Progress 2024](https://starlink.com/public-files/starlinkProgressReport_2024.pdf) | SpaceX | copyrighted, reference only |
| starlink | FCC file SAT-LOA-20200526-00055, letter of 4 October 2022 | SpaceX | public filing: sizes |
| sentinel6 | [NASA 3D model](https://science.nasa.gov/3d-resources/jason-continuity-of-service-sentinel-6/) | NASA / Matthew J. Garcia | public domain: proportions only |
| sentinel6 | [Precise Orbit Context](https://user.eumetsat.int/s3/ope-eup-strapi-media/Sentinel_6_Michael_Freilich_POD_Context_e636b265fa.pdf) | ESA, EUMETSAT | reference: sizes, places, photographs |
| sentinel6 | [PIA23549](https://science.nasa.gov/photojournal/sentinel-6a-in-its-clean-room), [PIA24131](https://science.nasa.gov/photojournal/sentinel-6-michael-freilich-processing) | IABG; ESA/Bill Simpson | reference only |
| sentinel6 | [press kit](https://www.jpl.nasa.gov/news/press_kits/sentinel-6/facts), [end of Jason-1](https://www.jpl.nasa.gov/news/long-running-jason-1-ocean-satellite-takes-final-bow/) | NASA/JPL | US government work: facts |
| sentinel6 | [eoPortal](https://www.eoportal.org/satellite-missions/copernicus-sentinel-6-michael-freilich) | eoPortal | facts: re-entry planned, lifetime |
| stage | [KSC-20160812-PH_DNG01_0078](https://images.nasa.gov/details/KSC-20160812-PH_DNG01_0078), [_0258](https://images.nasa.gov/details/KSC-20160812-PH_DNG01_0258) | NASA/Dimitri Gerondidakis | NASA media guidelines: engine |
| stage | [Centaur being lifted](https://commons.wikimedia.org/wiki/File:Centaur_upper_stage_being_lifted.jpg) (2005) | NASA | public domain: tank's end |
| stage | [RL10](http://l3harris.com/all-capabilities/rl10-engine), [ABC users' guide](https://ulalaunch.com/docs/default-source/rockets/abc_users_guide_2014.pdf) | L3Harris; ULA | reference: sizes |
| stage | [Wikipedia](https://en.wikipedia.org/wiki/Centaur_(rocket_stage)), [Satcat 41867](https://www.satcat.com/sats/41867) | | facts: tank, today's orbit |
