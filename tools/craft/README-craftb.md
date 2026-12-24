# Chandra, TDRS, GPS IIR-M, TESS

Four spacecraft for the countdown (bars 99 to 102), built by Python from measures in papers and from photographs. No part of a downloaded model is in them.

| file in `assets/craft/` | craft | triangles | size, m | orbit, km |
|---|---|---|---|---|
| `gps` | GPS Block IIR-M, launched 2005 to 2009 | 898 039 | 11.4 x 4.2 x 6.6 | 20 180 to 20 650 |
| `tdrs` | Tracking and Data Relay Satellite, first generation | 880 418 | 17.4 x 4.2 x 14.1 | 35 786 to 36 300 |
| `chandra` | Chandra X-ray Observatory, 1999 | 899 227 | 19.5 x 13.8 x 5.1 | 16 000 to 139 000 |
| `tess` | TESS, 2018 | 755 141 | 3.7 x 1.5 x 1.6 | 108 000 to 375 000 |
| `tess_eye` | camera 3 of TESS alone, looking along -y | 165 506 | .32 x .49 x .32 | |

Each is a `.rtm` (positions, normals, uv, material id per triangle) and a `.json` (what it is, materials, `points` to look at, `shots` with a camera each, sources). Metres, -y toward the Earth, x along the solar wings.

**Why a IIR-M and not a IIF:** a IIF hides its antennas under black covers. On a IIR-M they stand free.

## Build

```
python3 -m venv work/venv-craft && work/venv-craft/bin/pip install numpy scipy numba shapely mapbox_earcut manifold3d fast_simplification opencv-python-headless
cd tools/craft
../../work/venv-craft/bin/python chandra.py                      # also tdrs.py, gps.py, tess.py, and: tess.py eye
../../work/venv-craft/bin/python checkb.py gps tdrs chandra tess tess_eye
./previewb.sh chandra focus tube --spp 48 --dim .05              # needs Blender; pictures land in out/craftb/
```

- The same sources give the same bytes. `TOP=60` before `python` prints which part costs how many triangles.
- `python gps.py tower` builds two of the helices alone, `python chandra.py heart` the mirrors alone.
- **Material ids are fixed:** the film addresses them by number. New materials go at the end of the list.
- Files are replaced in one step, so the film can read them during a build.

## Files

- `kitb.py`: plates, turned parts, tubes, wires, cable bundles, screws, lettering; every hard edge has its bevel. `Craft` collects parts and writes the files.
- `foilb.py`: blankets of foil. A sheet with too much cloth is pressed down where tape and buttons hold it, so its folds run out from there.
- `chandra.py` (mirrors, collimators, spider) with `chandra_body.py` (bus, tube, door, instrument module, wings); `tdrs.py` (dishes) with `tdrs_body.py`; `gps.py`; `tess.py`.
- `checkb.py`: open edges, parts inside out, normals against their faces, needles, faces that lie in one plane and overlap.
- `previewb.py`, `previewb.sh`: Cycles on the CPU, one hard light and a dim warm one from the Earth.
- `ghosts.py`: what one sees in TESS's lens, from the table `lens` in `tess.json` alone.
- `testb.py`: every part of the kit once.

## For whoever draws them

- uv: `cells` in cells, `mesh` in units of 10 mm, `mirror` in tiles where its `look` says `tiles`, all else in metres (wires finer). `look` in a material says what differs from its kind.
- Chandra: `groups` names the material ids of the collimators (`pre`, `post`), the corner cube (`rrc`) and the gratings, so a shot can leave them out. The picture from the focus needs `post` gone.
- TESS: the lens is a real one, 7 glasses, 14 faces. The images of the Earth in it can't come from triangles; the table `lens` has the radii, places, refractive indices and coatings.
- Small screws, ties and foil sheets have no underside where they lie on another part.

## Sources

Measured and looked at; nothing was copied into the meshes.

| craft | source | licence |
|---|---|---|
| Chandra, TDRS, TESS | [NASA 3D Resources](https://github.com/nasa/NASA-3D-Resources): overall proportions | free and without copyright |
| Chandra | [Proposers' Observatory Guide, ch. 4](https://cxc.harvard.edu/proposer/POG/html/chap4.html), [HRMA notes](https://cxc.harvard.edu/cal/Hrma/rsrc/Publish/Optics/UsersGuide/hrma-notes.pdf), Chandra X-ray Center / SAO | public documents |
| Chandra | [NTRS 20000092095](https://ntrs.nasa.gov/citations/20000092095) (thermal design), [NTRS 20140011718](https://ntrs.nasa.gov/citations/20140011718) (mirror mounts) | US government reports |
| Chandra | [photographs of the mirrors being built](https://chandra.si.edu/resources/illustrations/), NASA/CXC/SAO | educational use; looked at only |
| Chandra | NASA photographs KSC-99pp0332, 0335, 0336, 0351, 0771, 0976, sts093-702-041 | public domain |
| TDRS | [NTRS 19830016274](https://ntrs.nasa.gov/citations/19830016274), appendix E by Harris (the umbrella dish), [NTRS 20180003065](https://ntrs.nasa.gov/citations/20180003065) (end of life) | US government reports |
| TDRS | [JPL quick look](https://space.jpl.nasa.gov/msl/QuickLooks/tdrssQL.html) | public |
| TDRS | NASA photographs S29-71-0AE, s26-31-011, s26-31-036, s43-72-020, S89-27382, S90-41340, 8893551 | public domain |
| GPS | [Marquis and Reigh, NAVIGATION 62 (2015)](https://www.ion.org/publications/upload/NAVI.123.pdf): the antenna panel | looked at only |
| GPS | [GPS-IIRM.jpg](https://commons.wikimedia.org/wiki/File:GPS-IIRM.jpg), [GPS-IIR.jpg](https://commons.wikimedia.org/wiki/File:GPS-IIR.jpg), US Air Force | public domain |
| TESS | NTRS [20160010628](https://ntrs.nasa.gov/citations/20160010628), [20150018419](https://ntrs.nasa.gov/citations/20150018419), [20150018293](https://ntrs.nasa.gov/citations/20150018293), MIT Lincoln Laboratory: section, glasses, mounts, hoods of the lens | public reports |
| TESS | [Instrument Handbook](https://archive.stsci.edu/missions/tess/doc/TESS_Instrument_Handbook_v0.1.pdf), MIT, NASA, STScI | public document |
| TESS | NASA Goddard SVS [12662](https://svs.gsfc.nasa.gov/12662), [12710](https://svs.gsfc.nasa.gov/12710), [12782](https://svs.gsfc.nasa.gov/12782) | free to use, with credit |
| TESS | NASA photographs KSC-20180221-PH_LCH01_0053, 0114 | public domain |
