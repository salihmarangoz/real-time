# The sound of the cistern

Impulse responses of the hall in the picture: the same modules (`cis::build`), traced on the same GPU. One command from the
project folder makes everything again, for example after a change of the hall or of the listener's place:

    tools/acoustics/run.sh        # 10 minutes on the graphics card, 2 on the processor; Python with numpy, scipy, soundfile and matplotlib

Results are in `assets/acoustics/` (48 kHz, 32 bit float, stereo, 12.6 s):

| file | source | listener |
|---|---|---|
| `drop_far.wav` | the drop's impact point (0, 0.03, 0) | 17.5 m away, at (-17.5, 0.55, 1.1) |
| `drop_close.wav` | the same | 2.5 m away, on the same line |
| `row_e01` ... `row_e14.wav` | the feet of the column pair n = 1 ... 14 at x = +(n - ½) bays | as `drop_far`: these are ahead |
| `row_w01` ... `row_w14.wav` | the same at x = -(n - ½) bays | w01 to w03 ahead, w04 a metre beside the listener, the rest behind |
| `index.json` | gains, delays, positions, the bay they were made with | |
| `check/` | pictures of the measurements | |

The listener is a pair of cardioids (ORTF: 17 cm, 110°) that looks at the drop. `listeners()` and `rows()` in `hall.h` hold all positions.

## Use

The track reads them with `hall()` (`music/track/kit.cpp`): 88 bytes of header, then 604800 frames L R.

- Convolve a mono sound with both channels. The direct sound is in the file, so the result is the whole sound, not a send. For a send drop
  the first 2.5 ms after the onset.
- The first arrival is at sample 16. The travel time before it was cut off: `delay_ms`.
- Every file has unit energy from 250 to 4000 Hz. For the real balance between files multiply by 10^(-`gain_db`/20).
- Shorter hall: multiply by 10^(-3 t (1/T - 1/6.5)), T = new T60 at 1 kHz.
- Below 120 Hz the hall rings for 11 s: cut the bass of what should stay short.
- With the full hall only the first five of 14 thuds in a row stand out, the others drown in it; with its first .3 s alone one can follow all of them.

## How it is made

1. `grains.comp`, 63 Hz to 16 kHz, octave by octave: 6 to 32 million paths from the listener, each bounce connected to the source and to its
   image in the water. Every arrival is one grain with a random sign at its own sample and with its own gain in each ear, so level, density,
   direction and the ears' correlation of the noise are the hall's.
2. `paths.comp`: the mirror reflections of the first 500 ms exactly (Newton's method on the direction, spreading and focusing from ray
   tubes), 4915 of them for `drop_far`, each with its own time, colour and phase. They are left out of the grains.
3. `wave.cpp`, below 220 Hz: the wave equation on a 10 cm grid of the whole hall, 90 000 m³ of air.
4. `synth.py` joins the three.

Brick and stone scatter by the relief of the demo's own height maps. Marble, water and air absorb by textbook values. The brick is set so
that the hall rings as the music asks: it absorbs 6 % at 63 Hz, 10 % at 1 kHz, 26 % at 8 kHz.

## Checked

T60 in s, from -5 to -35 dB, in the finished files (`check.py`):

| | 63 | 125 | 250 | 500 | 1 k | 2 k | 4 k | 8 k | 16 k Hz |
|---|---|---|---|---|---|---|---|---|---|
| wanted | | 11 | 10 | 8 | 6.5 | 4.5 | 2.5 | 1.2 | |
| `drop_far` | 11.5 | 11.0 | 10.0 | 8.0 | 6.5 | 4.5 | 2.5 | 1.2 | 0.5 |
| `drop_close` | 10.8 | 10.4 | 9.5 | 7.4 | 5.8 | 3.8 | 2.0 | 0.9 | 0.4 |
| `row_e01-14` | 11.4-12.3 | 11.1-11.6 | 9.9-10.7 | 8.2-8.5 | 6.5-7.1 | 4.4-5.0 | 2.5-3.1 | 1.2-1.7 | 0.5-0.7 |

- Times by hand: 13 reflections off columns within 5.5 mm of way, 5 off vaults within 0.5 mm (a sample is 7.1 mm). The echo of the end wall
  comes 419.03 ms after the direct sound, by hand 419.01; that is almost a beat (427.4 ms). The other walls are hidden by columns: no
  distinct echo.
- Energy of the listed reflections against what the rays of step 1 find for the same ones: within 4 % in every band at `drop_far`.
- Waves: 1 % off theory in the open at 2.5 m; the way there and back agree to 0.1 %; the late level is within 4.2 dB of the rays'.
- The noise is dense after 65 ms (far) and 95 ms (close). No DC (70 dB below the middle), nothing earlier than 16 samples before the
  first arrival.

## Limits

- The T60 are the music's, not a prediction: the brick is tuned to them. Times, directions, density and colour are the geometry's.
- The hall is perfectly symmetric about the drop, so close to the drop the bass is almost mono.
- No diffraction above 220 Hz: behind a column the treble is darker than in reality.
- The hall is closed where the demo's mesh is open: under the arches along the walls (84 gaps of 0.9 x 0.46 m), the 8 mm hole at the crown of
  every vault, the ragged edge of the well. If a new gap lets the air out, the tool stops and says so; `wave.cpp` has the plug for the well,
  `acoustics.cpp` the caps for the arches.
- One fixed listener. The pictures cut; the hall doesn't.
