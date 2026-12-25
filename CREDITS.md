# Credits

Code, pictures, music: Opus 5.6. Visual check: Astra 6.3. Supervisor: Salih Marangoz.

What was made for this film is © 2026 Salih Marangoz: the code in `src`, `shaders` and `tools` under the [MIT License](LICENSE); the music, with everything in
`music`, the models and the simulations under the [PolyForm Noncommercial License 1.0.0](LICENSE-NC.md).
What came from others, and on what terms, follows; [DATA.md](DATA.md) says for every file of the release what is in it.

## Must be named

| What | Whose | Licence |
|---|---|---|
| Medusa's face | "The Medusa Rondanini", scan by Cosmo Wenman of the cast in the Skulpturhalle Basel, https://www.thingiverse.com/thing:196047 | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). Modified: cut, weathered and turned into a column base |
| Streets, buildings, trees, lamps of Istanbul; the street lights seen from space | © OpenStreetMap contributors, https://www.openstreetmap.org/copyright (extracts by BBBike and Geofabrik) | [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/) |
| More buildings, coast, water and land use | Overture Maps Foundation, https://overturemaps.org; includes Microsoft ML Buildings | ODbL 1.0 |
| Land cover inside Overture | © ESA WorldCover project 2020 / Contains modified Copernicus Sentinel data (2020) processed by ESA WorldCover consortium | CC BY 4.0. Modified: the woods and grass of the farther ground, on a grid of 10 m |
| Istanbul's terrain | Produced using Copernicus WorldDEM-30 © DLR e.V. 2010-2014 and © Airbus Defence and Space GmbH 2014-2018, provided under COPERNICUS by the European Union and ESA; all rights reserved | free licence of the Copernicus DEM, with this sentence and the next: The organisations in charge of the Copernicus programme by law or by delegation do not incur any liability for any use of the Copernicus WorldDEM-30 |
| Heights of the buildings nobody has measured | © European Union. Pesaresi, M.; Politis, P. (2023): GHS-BUILT-H R2023A, European Commission, Joint Research Centre, doi 10.2905/85005901-3A49-48DD-9D19-6261354F56FE; see also Pesaresi et al. 2024, doi 10.1080/17538947.2024.2390454 | CC BY 4.0. Modified: read at each building's place |
| Night lights of the Earth | Cheng, Zhou, Geng, Li (2026), The World's First Long-Term Global 500 m-Resolution Monthly VIIRS Nighttime Lights Dataset (1992-Present), HKU DataHub, doi 10.25442/hku.31321315.v4 | CC BY 4.0. Modified: brought on to the street map near Istanbul |
| Water surfaces | Source: EC JRC/Google. Pekel et al. 2016, doi 10.1038/nature20584 | free with attribution |
| Stars | Credit: ESA. The Hipparcos and Tycho Catalogues (ESA 1997, SP-1200) and Tycho-2 (Høg et al. 2000), read from ESA's Gaia archive | [CC BY-NC 3.0 IGO](https://creativecommons.org/licenses/by-nc/3.0/igo/): not for commercial use. Modified: turned to the sky of that night, brightness and colour worked out anew |
| The Milky Way | Deep Star Maps 2020, NASA/Goddard Space Flight Center Scientific Visualization Studio, made from Gaia DR2. Credit: ESA/Gaia/DPAC | NASA's map is free; ESA gives Gaia's data under CC BY-NC 3.0 IGO: not for commercial use. Modified: made smaller |
| Rocks on the Moon | NASA. These 3D reconstructed image data were produced at the Lunar Sample Laboratory Facility for Astromaterials 3D in NASA's Acquisition & Curation Office and were funded by NASA Planetary Data Archiving, Restoration, and Tools Program, Proposal No.: 15-PDART15_2-0041 | with this sentence |

The ODbL asks that a database made from its data stays under the same licence. That holds for the files in `assets/city` and `assets/city_dev` (buildings, ground,
streets, trees, lamps, cars, the map of their light) and for `assets/space/earth/night_inner_lin.r16`.

## Free of conditions, named with thanks

- **NASA Earth Observatory / Goddard Space Flight Center:** Blue Marble Next Generation and Blue Marble clouds (R. Stockli), Black Marble 2016.
- **NASA/Goddard Space Flight Center Scientific Visualization Studio:** CGI Moon Kit (after LRO's LROC and LOLA).
- **NASA PGDA:** LOLA south pole terrain, 20 m (Barker et al. 2023, doi 10.3847/PSJ/acf3e1).
- **NASA/JPL NAIF:** where Sun, Moon and planets stand on that night, and how the Moon is turned (DE440).
- **NOAA:** ETOPO 2022 (CC0, doi 10.25921/fd45-gt74); VIIRS on NOAA-20 for the storm and the ships, changed.
- **Natural Earth:** coast lines.
- **Poly Haven** (CC0): church_bricks_03, medieval_red_brick, grey_plaster_02 in the cistern; white_stucco, wood_floor, oak_wood_planks, oak_veneer_01,
  wood_cabinet_worn_long, rough_linen and the model wicker_basket_01 in the storeroom; japanese_cedar_planks, clay_roof_tiles_02, cobblestone_pavement,
  old_stone_wall_02 and the models covered_car, exterior_aircon_unit, street_lamp_01 before its house; moon_02, moon_03, moon_04, moon_meteor_01, moon_meteor_02
  on the Moon.
- **Fonts:** IBM Plex Mono and Sans, © IBM Corp., SIL Open Font License 1.1 (`third_party/fonts/OFL.txt`).
- **Code:** meshoptimizer by Arseny Kapoulkine (MIT, `third_party/meshoptimizer/LICENSE.md`); the film curve AgX by Troy Sobotka, in the fit of Benjamin
  Wrensch (MIT, `third_party/agx/LICENSE.md`); stb_image, stb_image_write and stb_truetype by Sean Barrett (public domain); SDL3 (zlib; in the package
  for Windows with its licence, `third_party/SDL3/LICENSE.txt`; on Linux the system's library); glslang to compile the shaders.

The satellites and telescopes are modelled after public photographs and drawings, most of them NASA's; `assets/craft/*.json` in the release lists them. None of
their makers or operators has to do with this film.
