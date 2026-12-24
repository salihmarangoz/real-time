# Making the film's data again

`get-data` downloads the finished data. This folder, together with `music/track`, makes them: the simulations, the models, the maps, the rooms' echoes and the
music. Nobody needs it to play the film.

Run everything from the project folder, on Linux, with an NVIDIA card. Downloads and intermediates go to `work/`, results to `assets/` and `music/out/`: **into
the place of the downloaded data, so work in a second copy of the project if you want to keep those.** Made on Ubuntu 26.04 with an RTX 5080.

| What | How | Needs | Takes |
|---|---|---|---|
| Water: two splashes | [fluid](fluid/README.md) | CUDA, 8 GB of video memory | 1.5 hours |
| Echoes of the cistern, for the music | [acoustics](acoustics/README.md) | the program's Vulkan | 12 minutes |
| Music | [music/track](../music/track/README.md): `music/track/render.sh all` | the echoes; g++ | a minute |
| The storm's cloud | [sky](sky/README.md) | PyTorch | 5 minutes |
| Istanbul | [city](city/README.md) | 330 MB of downloads | 6 minutes |
| Spacecraft | [craft](craft/README-craft.md), [craft, b](craft/README-craftb.md) | Python | less than a minute each |
| Earth, sky, Moon | [space](space/README.md); then `work/venv-space/bin/python tools/orbit/catalogues.py ephem stars maps` | 8 GB of downloads, 25 GB of disk | an hour or more |
| Medusa, brick and stone, storeroom, foil | below | Python | minutes |

What is missing in this list, the program works out by itself when it starts and a file isn't there: the light that bounces through the cistern
(`cistern/echo_*`, `laser_echo*`, `medusa_bake`), what the splashes do to light (`crown_*`, `splash_*`), the light in the storeroom (`room/light_*`) and what the
camera sees of each spacecraft (`craft/shot_*`). It doesn't always notice that data are new: **delete these files after making something again.** The next start then
takes some minutes longer.

## Does it come out the same?

Tried on 24 December 2026 from a fresh clone, on Ubuntu 26.04 with the same kind of card:

| | |
|---|---|
| Spacecraft, foil, scratches, storeroom with its house, brick and stone, storm cloud | the same, byte for byte |
| Medusa | the same statue: its surface is 0.04 mm off in the median, up to 17 mm at a few edges, most of them at the back |
| Istanbul | ships, trees: the same. The rest follows OpenStreetMap and Overture, which change; the height map of the European Commission's JRC was offline that day, so the heights of the houses are untried |
| Water | the same splashes, less than 0.001 mm apart at the crown's best moment, about 0.01 mm at the end. The order in which the card adds up differs from run to run, so late drops fly a little differently, and the lines of light that the water throws far into the hall are a little displaced |
| Echoes | the same levels and decay, other single reflections: the film's were computed shortly before the hall's vaults and walls were changed for the last time |
| Music | every note at the same moment. With the film's echoes, the same file but for the last of 24 bits in 0.06 % of the samples; with the new ones the reverberation differs a little, the loudness doesn't |
| Stars, Milky Way, Moon from afar, places of the planets | the same; stars of equal brightness may stand in another order |
| Earth, the thunderstorm from above, the ground of the Moon | not tried again: 7 GB of downloads. The addresses answered, with a pause now and then |

## The small ones

    python3 -m venv work/venv && work/venv/bin/pip install numpy scipy numba edt opencv-python-headless meshoptimizer etcpak pillow
    P=work/venv/bin/python

    # brick, stone, plaster of the cistern (Poly Haven)
    $P tools/cistern/fetch.py && $P tools/cistern/prep.py assets/cistern/

    # Medusa: the scan, then the block it is cut into, then 1500 years of water
    mkdir -p work/medusa && $P tools/medusa/fetch.py work/medusa && $P tools/medusa/check.py work/medusa
    $P tools/medusa/block.py work/medusa work/medusa/block && $P tools/medusa/mesh.py work/medusa/block assets/cistern/medusa

    # the storeroom, and the house from outside (house.py needs the city's terrain)
    $P tools/room/fetch.py && $P tools/room/models.py && $P tools/room/textures.py
    $P tools/room/room.py && $P tools/room/house.py

    # foil and scratches on the spacecraft; the Moon they mirror (needs the maps of tools/space)
    mkdir -p assets/craft && $P tools/witness/foil.py && $P tools/witness/scratch.py && $P tools/witness/moonface.py

`setup/picture.sh` makes the picture behind the window in which one chooses the card, `icon.py` the program's icon; both need the finished program.

## Searches

Three programs looked for numbers that now stand in the source: `laser/stage.cpp` for the ways of the three lasers through the hall, `trio/stars.cpp` for the
ways inside the drop, `music/track/forks.cc` for the moments at which the lightning passes its forks. Their first lines say how to start them.

