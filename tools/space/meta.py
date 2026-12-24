#!/usr/bin/env python3
"""Writes assets/space/meta.json: what every file is, how to read it, where it comes from. Stops if a file's size does not fit its entry."""
import json, os, sys
import numpy as np
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../")

A = ROOT + "assets/space/"
FMT = {"r8": ("R8_UNORM", 1), "r16": ("R16_UNORM", 2), "rgba8": ("R8G8B8A8_SRGB", 4), "rgba16f": ("R16G16B16A16_SFLOAT", 8)}
bad, total = [], 0


def img(path, w, h, what, box=None, **kw):
    global total
    f, b = FMT[path.rsplit(".", 1)[1]]
    n = os.path.getsize(A + path) if os.path.exists(A + path) else -1
    total += max(n, 0)
    if n != w * h * b:
        bad.append(f"{path}: {n} bytes, expected {w * h * b}")
    return dict(file=path, width=w, height=h, format=f, what=what, **({"west_south_east_north": box} if box else {}), **kw)


def table(path, stride, what, **kw):
    global total
    n = os.path.getsize(A + path)
    total += n
    if n % stride:
        bad.append(path + ": broken record")
    return dict(file=path, record_bytes=stride, count=n // stride, what=what, **kw)


def rtm(path):
    global total
    n = os.path.getsize(A + path)
    total += n
    with open(A + path, "rb") as f:
        assert f.read(4) == b"RTM1"
        v, t, fl = (int(x) for x in np.fromfile(f, "<u4", 3))
        p = np.fromfile(f, "<f4", 3 * v).reshape(-1, 3)
    if n != 16 + 12 * v + 12 * v * (fl & 1) + 8 * v * (fl >> 1 & 1) + 12 * t + 4 * t * (fl >> 2 & 1):
        bad.append(path + ": size")
    return dict(file=path, vertices=v, triangles=t, flags=fl, min=p.min(0).round(4).tolist(), max=p.max(0).round(4).tolist())


W, R, I = [-180, -90, 180, 90], [10, 28, 50, 52], [23, 36.5, 35, 45.5]
NW = "nW / cm2 / sr = texel * 655.35 (band 0.5 to 0.9 um); villages about 1, a city's streets 20 to 60, its centre 100 to 300"
MET = "metres = texel * 65535 - 11000"
earth = [
    img("earth/night_world_lin.r16", 16384, 8192, "city lights, linear, black where nothing shines; lights at sea from Black Marble", W, scale=NW),
    img("earth/night_region_lin.r16", 9600, 5760, "city lights at 15 arc seconds (460 m)", R, scale=NW),
    img("earth/day_world.rgba8", 8192, 4096, "land and sea in December, sRGB, alpha unused", W),
    img("earth/day_region.rgba8", 9600, 5760, "the same at 15 arc seconds", R),
    img("earth/height_world_lin.r16", 8192, 4096, "ground, ice surface and sea floor", W, scale=MET),
    img("earth/height_region_lin.r16", 9600, 5760, "the same at 15 arc seconds", R, scale=MET),
    img("earth/water_world_lin.r8", 8192, 4096, "share of water, sea and lakes", W),
    img("earth/water_region_lin.r8", 9600, 5760, "share of water with rivers and reservoirs", R),
    img("earth/clouds_world_lin.r8", 16384, 8192, "cloud reflectance r from above, thin haze removed; optical depth = 13.3 * r / (1 - r); holds the storm below too", W)]
if os.path.exists(A + "earth/night_inner_lin.r16"):
    earth.insert(2, img("earth/night_inner_lin.r16", 8192, 8192, "city lights at 122 m: the same light, moved onto the streets of OpenStreetMap; ships", I, scale=NW))
    earth.append(img("earth/water_inner_lin.r8", 8192, 8192, "share of water at 122 m", I))
S = dict(center_lat_lon=[41.0, 28.98], size_km=1200, projection="azimuthal equidistant on a sphere of 6371 km",
         mapping="U, E, N = up, east, north at the centre, n = unit vector of the place: a = acos(dot(n, U)), k = 6371 * a / sin(a), "
                 "u = 0.5 + k * dot(n, E) / 1200, v = 0.5 - k * dot(n, N) / 1200",
         files=[img("storm/top_lin.r16", 8192, 8192, "height of the cloud top; means nothing where depth is 0", scale="metres = texel * 16383.75"),
                img("storm/base_lin.r8", 8192, 8192, "height of the cloud base: rain cores reach down to 1 km, anvils hang free", scale="metres = texel * 16000"),
                img("storm/depth_sqrt.r8", 8192, 8192, "vertical optical depth in the visible, 0 at the border of the map", scale="depth = 200 * texel * texel")],
         towers=dict(file="storm/cores.txt", what="places for strokes and sprites: km east, km north, top [km], height over the anvil [km]; tallest first"),
         source="NOAA-20 VIIRS I1 and I5, 14 August 2026 about 12:08 UTC, 9.3 N 23.4 E: a real storm system, moved to the Marmara, heights squeezed to a tropopause at 12 km")
sky = dict(frame="ICRS: x to right ascension 0h, y to 6h, z to the north celestial pole",
           stars=table("sky/stars.bin", 24, "float32 x y z (unit vector), r g b (linear sRGB flux, 1.0 = magnitude 0, the Sun's colour is white); brightest first, complete to V 10"),
           milky_way=img("sky/milkyway_lin.rgba16f", 8192, 4096, "glow of the stars that are not in stars.bin, linear",
                         mapping="right ascension 0h in the middle, growing to the left; u = 0.5 - ra / 360 (wrap), v = 0.5 - dec / 180"),
           icrs_to_east_up_south=dict(
               istanbul_2026_12_23_0000_utc=[[-.86439416, -.50280957, .00229434], [-.37774182, .65238476, .6570428], [-.3318642, .5670773, -.75384978]],
               note="rows of the matrix; 41.0 N 28.98 E. tools/space/sky.py frames(lat, lon, when) gives any other; the demo's night is in ephem.txt"))
moon = dict(mapping="Moon's mean Earth axes: u = 0.5 + lon / 360, v = 0.5 - lat / 180, east positive; the middle of the map faces the Earth",
            files=[img("moon/color.rgba8", 8192, 4096, "colour, sRGB, alpha unused; scaled for display: mean albedo of the real Moon is 0.12"),
                   img("moon/height_lin.r16", 11520, 5760, "height", scale="metres over the sphere of 1737400 m = (texel * 65535 - 20000) * 0.5")])
names = open(A + "moon_ground/variants.txt").read().split()
ground = dict(
    mesh=rtm("moon_ground.rtm"), uv="x: albedo (linear), y: openness to the sky (1 = open)", axes="metres; x east, y up, z south; the origin is the ground under the camera, the Moon's curvature is in the positions",
    place="82.338 S 4.017 E (mean Earth axes), 1311 m below the reference sphere, on a slope over a valley north of Malapert",
    camera=[0, 1.7, 0], earth_direction=[.01536927, .1347293, -.99076324], earth="18 November 2040, 19:11 UTC: 0.889 deg east of north, 7.743 deg high, 1.9 deg wide; cistern to camera 384475 km",
    detail="full detail for lenses at 0.5 to 1.7 m that look from 50 deg left to 41 deg right of the Earth, error half a pixel at 32 mm and 1920 wide; 8 times coarser behind",
    instances=table("moon_ground/instances.bin", 36, "float32 pos[3], scale, quaternion x y z w, uint32 variant; largest in the picture first"),
    variants=dict(list="moon_ground/variants.txt", what="line number = variant; every shape in three sizes a b c, diameter 1, centre of mass at 0; uv as above", files=[rtm("moon_ground/" + n) for n in names]))
credits = [
    "Night lights: annual composite 2025 from: Cheng, Zhou, Geng, Li (2026), The World's First Long-Term Global 500 m-Resolution Monthly VIIRS Nighttime Lights Dataset (1992-Present), HKU DataHub, doi 10.25442/hku.31321315.v4, CC BY 4.0",
    "Night lights at sea: Black Marble 2016, NASA Earth Observatory / NOAA NGDC (public domain)",
    "Land and sea: Blue Marble Next Generation, December 2004, NASA Earth Observatory, R. Stockli (public domain)",
    "Clouds: Blue Marble, NASA Goddard Space Flight Center, R. Stockli (public domain)",
    "Heights: ETOPO 2022, NOAA National Centers for Environmental Information, doi 10.25921/fd45-gt74 (public domain)",
    "Water: Global Surface Water, EC JRC / Google, Pekel et al. 2016, doi 10.1038/nature20584 (free, attribution: Source: EC JRC/Google)",
    "Ships in the regional maps: VIIRS day/night band on NOAA-20, 24 November 2025, NOAA Open Data Dissemination (public domain)",
    "Coast lines: Natural Earth (public domain)",
    "Streets under the lights (night_inner): (c) OpenStreetMap contributors, ODbL",
    "Storm: VIIRS on NOAA-20, NOAA / NASA, NOAA Open Data Dissemination (public domain)",
    "Stars: ESA Hipparcos and Tycho-2 catalogues, ESA Gaia archive, CC BY-NC 3.0 IGO",
    "Milky Way: Deep Star Maps 2020, NASA/Goddard Space Flight Center Scientific Visualization Studio, Gaia DR2: ESA/Gaia/DPAC (NASA's map: public domain; Gaia's data: CC BY-NC 3.0 IGO)",
    "Moon: CGI Moon Kit, NASA's Scientific Visualization Studio, LRO LROC and LOLA (public domain)",
    "Moon's terrain: LOLA south pole 20 m, Barker et al. 2023, doi 10.3847/PSJ/acf3e1, NASA PGDA (public domain)",
    "Rocks: NASA/These 3D reconstructed image data were produced at the Lunar Sample Laboratory Facility for Astromaterials 3D in NASA's Acquisition & Curation Office "
    "and were funded by NASA Planetary Data Archiving, Restoration, and Tools Program, Proposal No.: 15-PDART15_2-0041.",
    "Dust: regolith simulant scans by Poly Haven (CC0)"]
m = dict(read="Raw files: little endian, no header, row 0 = north, column 0 = west, no mipmaps: read and upload as they are. _lin: linear data. Lengths in metres unless said otherwise. "
              "Equirectangular maps: u = (lon - west) / (east - west), v = (north - lat) / (north - south)",
         earth=earth, storm=S, sky=sky, moon=moon, moon_ground=ground, credits=credits)
if bad:
    sys.exit("\n".join(bad))
json.dump(m, open(A + "meta.json.part", "w"), indent=1)
os.rename(A + "meta.json.part", A + "meta.json")
print(f"meta.json written, {total / 1e9:.2f} GB in all, {len(names)} rock variants, {ground['instances']['count']} stones, {sky['stars']['count']} stars")
