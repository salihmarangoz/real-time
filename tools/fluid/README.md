# fluid: a drop falls into still water

Water surfaces from our own 3D free-surface simulation, in `assets/fluid`:

| File | What |
|---|---|
| `crown.rts` | a splash crown in a shallow film: the drop before contact, the crown, its droplets, the collapse |
| `jet.rts` | deep water, a drop into what the crown has left: contact, crater, collapse, Worthington jet, the drop it throws up; one mesh for each picture of bars 60 to 62 |
| `crown_hero.rtm`, `crown_hero.rts` | the crown's best moment (t* 7.5) as one finer mesh |
| `info.json` | what happens when: hero frame and its free drops, tallest crown, first droplets, cavity, jet, its drop's speed; height and radius per frame (the jet's frames there are moments of the run, not the pictures in `jet.rts`) |

Metres, seconds, y up, origin at the impact point on the still surface, time 0 at the contact. The mesh is the water's surface only, normals point into the
air, free drops are closed bodies in the same mesh. It covers a square of 14.4 cm; towards its border the water is exactly flat (y = 0).
Read sequences with `src/core/meshseq.h`; `work/fluid/bin/pack -get FILE.rts FRAME OUT.rtm` takes out one frame.

Times below are in units of D/U (drop diameter 8.5 mm over impact speed): 2.944 ms for the crown, 2.403 ms for the jet.
The engine shows one mesh per picture. The crown's are evenly spaced from t* 10 on: 0.53 ms (1 : 31.4 at 60 Hz). The jet's begin with that step on the contact, and in 42 pictures it grows to 1.04 ms (1 : 16.1): TIME comes back.

## Make them again

    tools/fluid/build.sh                 # simulator, mesher, packer -> work/fluid/bin
    tools/fluid/make.sh crown            # steps: sim mesh hero join pack; name some to do only those
    tools/fluid/make.sh jet              # after the crown: it goes on from crown.rts
    work/venv-fluid/bin/python tools/fluid/info.py work/fluid 8.5 assets/fluid/info.json

`build.sh` says what it needs, an NVIDIA card with it. The crown takes an hour of computing and the jet half an hour, with up to 8 GB of
video memory; with `LOCK=FILE` they hold a lock on that file and let go of it for a moment every few minutes, for whoever shares the card. Meshing takes 7 minutes for the
crown and four for the jet (all its fields), joining one. After a crash
`RESUME=1 make.sh crown sim` goes on from the last checkpoint. Parameters are in `params.sh`, the sampling in `times.py`.

The raw volumes stay in `work/fluid/{crown,jet}/v_*.vof` (fill level of every cell near the surface, zstd; read them with `vof.py`; 5 GB),
twice as dense in time as the crown's frames: change `times.py` and run the steps `mesh pack` (the jet: `join pack`) again without simulating. A new hero moment: set `HERO` in
`params.sh` (the times of the fields v_NNNN are in `times.txt`), then `make.sh crown hero`.
`small.sh crown|jet` runs everything on a coarse grid in a few minutes.

## How it works

- `sim.cu`: lattice Boltzmann (D3Q27, cumulant collision, populations in 16 bit), only the water, in 8x8x8 bricks that follow it.
  The surface is a volume of fluid with a plane in every cell; mass crosses a link in proportion to the wet part of its cross-section;
  curvature from a paraboloid through the planes of the 5x5x5 cells around. A little random, divergence-free disturbance around the
  point of contact makes the fingers irregular; `symmetry.py` finds no pattern of the grid in the rim. The crown run goes through three stages (`-then`):
  176 cells per drop up to its best moment, then 140, then 100 in ever wider pools, so that the collapse and its waves have room in 8 GB.
- `mesh.cu`: planes -> quadric patches by least squares (exact volume, no grid noise) -> topology from the smoothed fill level
  (sheets of one cell stay whole) -> every vertex projected onto the blend of the patches that face its way; position and
  normal come from there, never from faces. `coarsen.h` then sets the triangles' size by the curvature; vertices stay
  where they are. Small drops become spheres of the same volume. Toward the edge the pool's waves fade out to exactly y = 0.
- `join.py`: the jet's frames, each at its own time between two fields: every vertex of the nearer mesh goes its share of the way to the other surface, along the normal. The crown's last surface is a map of heights and speeds that runs on as waves on deep water
  (Fourier, exact for small waves, with the runs' viscosity), added outside the crater's rim; triangles are split where the waves need it. The crown's free drops fly on, and each that falls in starts a ring. After the last field (t* 66.1) the free drop's shape is a sum of
  spherical harmonics that swing on at the rates they had (the slowest at 227/s, theory says 240), its centre on its parabola.
- `pack.cpp`: 12-byte vertices and meshoptimizer's codecs; `-check` decodes every frame and compares it with the .rtm.
- `preview.py` (Blender, Cycles): water, clay, mirror, zebra stripes, normals, wireframe.
- Tests: `flight.py`, do free drops fly as they should (those over half a millimetre keep their sideways speed within a few percent and fall with g);
  `jumps.py`, is the motion even from frame to frame (nothing to see at the changes of grid).

Checked: volume and momentum are kept to better than 0.1 % through a run, also where the cell size changes. Not true: air is a constant pressure (no air cushion under
the drop, no drag), the water is about ten times as viscous as real water
(Re 2500), the crown's surface tension is that of water (We 1000) but the jet's is four times as strong (We 350), sheets tear when they get thinner than a cell.

## Sources and licences

- meshoptimizer 1.3, Arseny Kapoulkine, MIT, in `third_party/meshoptimizer` (unchanged, only the files needed).
- zstd (BSD), Blender (GPL, tool only), CUDA compiler (NVIDIA's EULA, tool only).
- Methods: cumulant collision after Geier et al. 2015; planes in cells after Scardovelli & Zaleski 2000; in-place streaming
  ("esoteric pull") after Lehmann 2022.
- FluidX3D (Moritz Lehmann, non-commercial licence) served only for a first look at parameters; nothing in the assets comes from it.
