![Light passing through a splash paints the vault of a cistern](docs/img/splash.jpg)

# REAL TIME

**A film that your graphics card computes live.** A demoscene production, 3 minutes and 25 seconds long: every frame is computed while you watch, nearly all of it
by ray tracing. No footage, no video editing.

**[Watch the film](https://youtu.be/WR2WoEsL8gY)** (4K, 60 fps) · **[Watch it in VR](https://youtu.be/_a0_SgvPWes)** (VR180, 3D, 8K, 60 fps)

**Warning: flashing lights.** This demo can trigger seizures in people with photosensitive epilepsy.

Slow time down by a factor of 13 million, and you can watch a pulse of light travel from column to column in the Basilica Cistern beneath Istanbul. From there it
goes through a tear, a splash, a thunderstorm and a dark room to the edge of space. There the slow motion ends, and the light crosses to the Moon at its true speed.

## What it needs

- a graphics card with ray tracing (Vulkan 1.4 and ray queries) and **16 GB of video memory**. While it plays, the program holds 12.3 GB of it at 1920 x 1080, and
  more at a higher quality, so close games, browsers with many tabs and AI tools first. If there isn't enough video memory, the program tells you and quits
- NVIDIA driver 570 or newer. Nobody has tried a card by AMD yet; Intel's Arc cards can't play it
- a processor with AVX2
- 8 GB of free disk space during the installation, 6 GB afterwards
- Windows 10 or 11, or a Linux as new as Ubuntu 26.04

## Run it

**On Windows 10 or 11.** The Windows version has played the whole film on Windows with an RTX 5080.

1. Download [real-time-program-windows.zip](https://github.com/salihmarangoz/real-time/releases/latest/download/real-time-program-windows.zip) (7 MB).
   Right-click it and choose *Extract All*.
2. In the folder `real-time`, start `get-data.bat`. It downloads the film's data, 3.4 GB, once. Wait until it says "All is here". If it is interrupted, start it
   again: it goes on where it was.
3. Start `real-time.exe`. A small window opens: choose the graphics card and the monitor, leave the quality at 1920 x 1080 for the first time (1280 x 720 on a slower
   card; 3840 x 2160 is too much even for an RTX 5080), then START.

Neither file is signed, so Windows may show "Windows protected your PC": *More info*, then *Run anyway*.

**On Ubuntu 26.04**, in a terminal (if NVIDIA's driver isn't there yet: `sudo ubuntu-drivers install` and a restart):

    sudo apt install curl unzip libsdl3-0 libvulkan1
    curl -LO https://github.com/salihmarangoz/real-time/releases/latest/download/real-time-program-linux.zip
    unzip real-time-program-linux.zip
    real-time/get-data.sh                  # downloads the film's data, 3.4 GB, once
    real-time/real-time.sh                 # opens a small window: card, monitor, quality, START

Loading takes 20 to 30 seconds; the first time it may take a minute more, while the driver compiles the shaders for your card. Best in a dark room, with good
headphones or a subwoofer.

| Key | |
|---|---|
| Esc | leave |
| F | full screen or window |
| Space | pause |
| Left, Right | jump four bars |
| Up, Down | brighter, darker |
| I | frames per second, and the time the graphics card needs for one |
| `.` `,` | picture 10 ms later or earlier, for sound that is late |

Bluetooth headphones are late: press `.` until picture and sound meet. Started with `--av 180`, the program holds the picture back by 180 ms from the beginning.
Options like this one skip the small window; `--help` lists the main ones.

## Tested on

- **Desktop:** GeForce RTX 5080 (16 GB), AMD Ryzen 9 9950X3D, 64 GB of memory
- **Laptop:** GeForce RTX 3080 Laptop (16 GB), 64 GB of memory

Both with Ubuntu 26.04 and NVIDIA driver 595, at 1920 x 1080. At 60 frames per second, each frame has 16.7 ms:

| Time per frame | Median | 95th percentile | Slowest |
|---|---:|---:|---:|
| RTX 5080 | 5.0 ms | 10.5 ms | 13.7 ms |
| RTX 3080 Laptop | 19 ms | 37 ms | 53 ms |

## What is real time and what isn't

**Live, for every frame:** the camera, where the light has got to and how late it arrives, reflections, refraction and shadows, the lightning, the light inside the
tear and the drops. The film contains no prepared video.

**Computed beforehand**, about half of the data you download:

- the water: two splashes, simulated for an hour and a half on an RTX 5080. Their shapes are stored; how they look is computed live
- part of the light: how a splash bends the light of the lamp in it, what bounces through the cistern and the dark room, the light on the satellites
- the shape of the storm cloud
- the music

**The other half** is models, textures and real data: the map of Istanbul, the surfaces of the Earth and the Moon, the stars, the scan of Medusa.

None of it is a finished picture: with the camera in another place, the same data would give another one.

The programs that made all of this are here, too: the simulations, the models, the maps and the echoes in [tools](tools/README.md), the music in
[music/track](music/track/README.md).

## Made with

| | Claude Opus 5.6<br>(max + Ultracode) | Astra 6.3<br>(medium) |
|---|---|---|
| Did | code, shaders, simulations, music | visual check |
| Sessions | 1 main session, 144 subagents | about 200 questions |
| Tokens written | 40 million | 0.12 million |
| Tokens read | 7 billion, 96% from the cache | 5 million, 62% from the cache |
| At API prices | about $3,500 | about $25 |

## Credits and licence

Code, pictures and music: Opus 5.6. Visual check: Astra 6.3. Supervisor: Salih Marangoz.

The code, everything in `src`, `shaders` and `tools`, is under the [MIT License](LICENSE).

The music, with the programs in `music` that contain it, and the models and simulations made for this film are under the
[PolyForm Noncommercial License 1.0.0](LICENSE-NC.md): use, change and share them for anything that isn't commercial. Whoever gets them from you must also get the
licence, or its link, and the notice with the name.

The data that came from others keep their own licences, also when you pass them on. [CREDITS.md](CREDITS.md) names everybody, [DATA.md](DATA.md) has the terms for every
folder of the release. Three of them matter most:

- Istanbul is made from map data © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright): those files stay under the ODbL.
- The stars and the Milky Way come from ESA's catalogues (Hipparcos, Tycho-2, Gaia), CC BY-NC 3.0 IGO: not for commercial use.
- Medusa's face is a [scan by Cosmo Wenman](https://www.thingiverse.com/thing:196047), CC BY 4.0, modified.

## Building

On Ubuntu 26.04, with NVIDIA's driver installed:

    sudo apt install git curl unzip g++ make glslang-tools libvulkan-dev libsdl3-dev
    git clone https://github.com/salihmarangoz/real-time.git
    cd real-time
    ./get-data.sh
    make -j$(nproc)
    ./build/rt --window

`make windows` builds the program for Windows; it needs `g++-mingw-w64-x86-64-posix` and `curl`, too.
