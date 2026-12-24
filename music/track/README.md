# The track: one engine, one file per section

`kit.h` is the interface (read it, it is short), this file says how to use it and
what sounds good. The character: **dry and very close; rooms open and shut on the grid; the weapon is emptiness.**

| file | |
|---|---|
| `sec_NN.cpp` | the music, one function per section: `sec_00 sec_12 sec_24 sec_32 sec_48 sec_63 sec_88 sec_104` (`sec_12` stands in `sec_00.cpp`, `sec_63` in `sec_64.cpp`) |
| `kit.h kit.cpp mix.cpp dsp.h beast.h` | instruments and rooms; placing, ducking, tape, master; filters, FFT, the generator; the beast's throat. A change here is heard everywhere |
| `song.cpp Makefile render.sh` | the section table, build, rendering |
| `remix.sh parts.sh` | stems once more through the master; the whole piece in four parts, and who is how loud where |
| `lab.cpp lab.sh` | every sound of the kit alone, `out/track/sounds/*.wav`: a dictionary |
| `*.py` | tools that measure and draw, see "Checking" |

## Start

It needs g++ and make, and the impulse responses of the hall in `assets/acoustics`. They are not in the release, because the demo itself doesn't need them:
`tools/acoustics/run.sh` makes them. From the project folder:

```
music/track/render.sh 48 52                      bars 48-52 in seconds -> out/track/bars48-52.wav, .events.txt, stems/bars48-52_BUS.wav
NAME=v2 STEMS=0 ONLY=sec_48 ... render.sh 48 52  another name, no stems, only this section (without the neighbours' tails)
GAINS=growl:-3,hats:2 ... render.sh 48 52        trial levels; every knob("X", 1.5) in the code is X=value here
music/track/remix.sh v2 v2b "hats:2"             the stems of v2 once more through the master, one second
music/track/render.sh all                        the whole piece, also as music/out/{music.wav,events.txt} for the demo
```

```cpp
#include "kit.h"
void sec_48(Part& p) {                                   // bars 48-63; p.tail bars more for what still rings
  p.level(48, 0, 0);                                     // dB from here on, see "Loudness"
  p.drums(50, "9.....7....8....", "........9.......", "...1...2......1.", "7.5.5.7..6.5.7..");   // kick, snare, ghosts, hats: 16 digits (velocity / 9) or dots
  p.say(50, "0+4gaO9|h 6+3gaO8h 9+2duo5!c");             // the bass speaks: position + length, consonant, two vowels, strength, marks, room
  p.strikeIron(50, 0, 4, {"F3", "C4", "F4"});            // bar, sixteenth, length, notes
  p.call(49, 4);                                         // X: a point of light in the picture. It makes no sound
  p.put("bell", 50, 0, -9, [] { return strike(gate(), 2.5, 7, .3); });     // any sound on any bus: bus, bar, sixteenth, dB, how to make it, pan
  p.play();                                              // makes everything that was put; after it p.bus("bell") holds it and may be processed
  p.scratch(51, 12, 4, 8, -1);                           // from 51.3 on, for 4 sixteenths, the tape plays from sixteenth 8 backwards
  p.zero(51, 15, 52, 0); }                               // digital zero in the finished track
```

**Clock.** Positions are `(bar, s)`: bars from 0, s in sixteenths from the bar's start, fractions allowed. In the program's comments 31.1 is bar 31, beat 1: here `(31, 4)`,
its 24.25 is `(24, 4)`. `S16` = 5129 samples, `BAR` = 82064.
Instruments start exactly on their first sample: what you put on the grid hits on the grid.

**A sound of your own** is a function in your file that returns `St` (stereo) or `V` (mono): `St x(n)`, then `ring()`, noise, filters from `dsp.h`; everything
nonlinear through `at8()` (8x oversampled). Lambdas given to `put` run later and in parallel: capture by value (`[=]`), no statics inside, a seed of its own.
`-ffast-math` is on: a rounding error below zero in `std::pow(x, 1.3)` is a NaN that silences the whole bus: `clamp` first. `S16 / SR` is an integer division: `double(S16) / SR`.
Use `par(n, f)` for heavy loops, never more than 6 threads.

## Pitch

Hicaz on F in just ratios: `hz("F2")` = 87.35; notes F Gb A Bb C Db Eb E, octaves count from C, `Gb5` = 745.3 is the call. `motif(bar, s)` is M as the bass plays it:
F2 (s 0) C3 (6) Db3 (9) A2 (13) | Bb2 (0) Gb2 (4), in bars 34-35, 38-39 ... with M2's endings. X = G flat on beat 1 of odd bars, three beats long; Y = F on the downbeat of even bars.
The rhythm under everything is 2-2-2-3-2-2-3 sixteenths (0 2 4 6 9 11 13).

## Instruments

Peaks near 1 unless noted. "dB" is what `put` got in bars 24-48.

| call | what it is | sounds good | dB |
|---|---|---|---|
| `p.say(bar, line)`, `growl(Syl, seed)` | the beast: one train of pulses through a mouth three times a man's | F2 to Bb2; C3, Db3 pulse an octave lower by themselves; syllables of 1-5 sixteenths, gaps between them | by `say` |
| `p.say(bar, Syl)` | the same with everything you can set: `p` envelope exponent (.04 a wall, .28 a syllable), `talk`, `drops` | `drops = melt(f, 1.6, 4, {5, 7, 9, 11})`: the tone falls apart into single drops on these sixteenths; `melt(.., wind, end)` winds up again | |
| `=REAL9h`, `=TIME9h` in a line | the two words in the growl | not in the track: nobody says a word | |
| `throat(...)` | the generator itself: rate, tone, light and mouth as functions of time | `Throat{}.calm()` and `size` .8 for a drone, a narrow `v.f[6]` whistles an overtone (sec_24) | |
| `voice(notes, s, seed)` | one deep man, legato | F2-Bb3, phrases of 2-6 s, in a big hall, `rough` 0-.3. Alone and dry it is a synthesizer | -7 |
| `choir(line, s, men, seed)` | men who shout in chorus ("Hah!", 99 % heard as such); `v0` = `R`/`T` shouts REAL/TIME | 12-16 men, F3-Gb4, notes of 2-5 sixteenths with a gap after them, vowels a and O. Not in the track any more but for the white burst, 56.2 | -5 |
| `breath(s, in, seed)` | a giant breathes in or out | not in the track any more: where one was, the hall of what comes sounds backwards | |
| `p.kick`, `p.sub`, `lows()` | one oscillator, starts anew with every kick: they can't cancel. The growl brings its own sub notes | vel 1 and .7-.9; `f` the sub note under it. Kick and snare also run crushed under themselves (bus `smash`) | -6.4 / -10.8 |
| `boom(s, seed, dark)` | one low stroke on F1, the iron gate over it | dark .12-.3; 1.2-3.4 s | -5 .. -9 |
| `p.snare(bar, s, vel, open, in)`, `snare()` | a crack, a slab that breaks; vel 1 opens the hall and shuts it after `open` sixteenths; `in`: other walls | open 3, 7.8 for half a bar; vel < 1 for fills | -.4 |
| `hat(tau, vel, seed)`, `splash`, `ghost`, `grit` | spray on iron; water slapped on stone; a knuckle on a column; sand after a blow | tau .018-.03, open .1; ghosts at vel .1-.3 | -3.5, -.5, -11, -20 |
| `rain(s, seed)`, `drops(s, count, r0, r1, pw, decay, seed)` | rain on an iron sheet; a splash | drops: 900-4000, .4-9 mm, pw 2.4, decay .1-.35 s | -6, -3 |
| `knock(vel, seed, click)` | a slab is struck: the kick's front without its bottom | click 1 in a kick, .1 for a row of dull pulses | -11 |
| `plink()`, `p.call(bar, s)` | the call X | `call` is silent, it only writes the event for the picture | |
| `strike(slab() or gate(), s, seed, hard)` | a stone column; the iron door | scale the modes' `f` and `tau` for smaller or duller ones; hard .2-1 | -6 .. -20 |
| `p.strikeIron`, `iron`, `semantron`, `stab` | struck iron bar, the hall behind it until the grid shuts it: the drop's stab. `strikeIron` turns every partial into the growl's phase at that moment, so the two can only add up | F3 C4 F4; octaves of the theme; 3-12 sixteenths | -4.5 |

Syntax of a line: `0+4gaO9|h` = from sixteenth 0, 4 long, consonant `g` (`b d g`, `-` none), mouth from `a` to `O` (`u o O a A e I`), strength 9, marks, room.
Marks: `|` plateau with a hard end, `!` very short, `/` half as many pulses, `^` they double, `\` they fall apart, `<` breathing in, `>` swells and is cut, `*` a second throat 16/15 above.
**Not every syllable gets a room**: about every third, or the mouth blurs. Loud ones (8, 9) open their mouth wider by themselves.
Rooms: `c` coffin, `p` well (rings on the note), `k` corridor (answers in 64ths), `h` the hall between its columns; none = bone dry.
`p.say(bar, line, false, [](double s) { return hz("F2"); })` sets the notes yourself.

**Nothing small may have a pitch.** A short high sound that rings longer than five cycles is a blip, and blips are a video game. `tones.py` finds them.
**No short sound may slide either.** Pulses, blows or a room's tail that glide by octaves in less than half a second were heard as laser guns (75-96 %; without them 2 %). `zoom` over noise or over a dying tail is safe, over a row of pulses it is not.

## Rooms

| | |
|---|---|
| `wet(x, ir, lowcut, n)` | x in a room, n samples |
| `hall(name, t60, seconds)` | the real one, traced in the demo's own geometry: `drop_far`, `drop_close`, `row_e01` .. `row_w14` (tools/acoustics). t60 6.5 is the truth, 3 for the kit in 12-24, 5 with a cut for effects |
| `cistern(seconds, stretch, seed, bright)` | the same hall from noise, for sends that are gated or short (.09-.42) |
| `walls('c' 'p' 'k' 'h', f, seed)` | the rooms of one syllable |
| `room(x, size, t60, damp, seed)` | its size changes while sound is in it: shrinking lifts every wave inside, growing lets them fall. The signature of the piece |
| `underwater`, `openAir`, `deepSpace` | 18-22 and 48-58; 63-88 (only the slaps, add the dry sound yourself); 88-120 |
| `ownHalls(x, starts, ir, 8)` | every sung note rings in a hall of its own, which steps back 8 dB when the next one enters: 48-62 |

## Time and emptiness

Every phrase has one true hole, two sixteenths or more of nothing, **but never more than a beat**: then something of the scene goes on in it, dark and very soft. Only 31.0-32.0 is longer. `p.hole(bar, s, len, "buses")`: 4 ms to close, 1 ms to open, so what comes after it begins hard. A few long ones on musical places are the style; a rain of short ones over everything sounds broken.
41 ms before every full kick and snare (vel 1) growl, rooms and iron are taken away by themselves: that is what makes the drums hit. Don't fill it with a bus of your own.
`p.narrow(...)` the mix closes to a third of its width, under X. `p.fade(bus, bar, s0, s1, dB0, dB1)`. `p.scratch(...)` tape, constant or changing speed; must match `needle()` in `src/core/sync.cpp`.
`p.bend(bar, s, len, needle)` free tape (17.3: the beat stops; 38.2: the whole mix sways). All that is left of it: `TAPE.md`. `p.free(bus)` takes a bus off the tape.
`zoom(world, land, in, ratio, leave, out)` the fall into a drop: what sounds there is first tiny, fast and high and grows into its place; later it grows past us and sinks away (24-31). For tails and noise only, see "No short sound may slide".
`p.later(bar, s, bar2, s2, delay, dB, lowpass)` a stretch once more, `delay` sixteenths later, darker, left and right exchanged: the canon in the mirror (14-16, 68-70).

## Buses

Known buses are treated; any other name passes untouched, or `p.like("mine", "stones")` gives it the treatment of a known one.

| bus | owner of | equaliser | steps back for |
|---|---|---|---|
| kick, sub | below 110 Hz | 275 Hz -3.5 (kick) | sub: snare to .45 |
| growl, rooms | 250 Hz - 3 kHz | 240 -6.5, 540 -3, above 1.2k +2.2, above 3.5k +3/+1, above 6.5k -6/-10; growl 2 dB wider at 900 | kick to .6 (its lows to .22), snare to .16 |
| iron | 300 Hz - 4 kHz on its hits | 270 -5, above 1.8k +2.5; 1 dB wider | as growl |
| space, impact | what the hall gives back | as growl, more air | kick .45, snare .4 |
| snare, hall | 180 Hz and 1-6 kHz on beat 3 | hall: 260 -3 | nobody |
| smash | made by itself: kick and snare, crushed | above 110, below 9k | - |
| hats, water, ghosts, debris | above 5 kHz | hats: above 11k -3 | - |
| rain, bed, stones | air and floor | - | kick .45, snare .4 |
| voice, choir | a voice | choir: 800 -3 |  the same, a third as deep |
| build | - | not touched by `narrow` | - |

## Loudness

One master for the whole track: slow glue above -11 dB, a hand on 2.5-5 kHz, soft clip from -3 dBFS, limiter at -1 dBTP. A quiet section passes it untouched; `p.level` decides how hard a loud one leans on it.
`render.sh` prints each section's loudness before the master. Aim, short-term LUFS of the finished track: 0-4 -34, 4-12 -24 with hits at -14, 12-24 -16, 24-31 -16 rising to -9, 32-40 -9.3, 40-46 -8.5,
48-63 -20 rising to -15, 63-88 -8.5, from 80 -7.5, 88-104 -13 rising to -10, 104-120: the canon -7.5, the Moon 13 dB under it, the rest -20 to -30. 32.0 is the hardest and the deepest beat, by a full dB (`top.py`). `loud(x, LUFS, a, b)` brings a buffer to a loudness. In the drops 4 dB over the master's edge is the most (glue 4.3 dB, limiter 3.4 dB).
Octave bands of a drop, dB of 31+63 Hz, 125 Hz to 16 kHz: between -4.1 -4.3 -8.2 -9.5 -9.6 -13.6 -14.9 -17.9 and -5 -7 -8.5 -11 -13 -15.5 -16 -20. Crest about 10.

## Events: light for the picture

Whatever goes through `kick snare drums say strikeIron call scratch` reports itself. For anything else: `p.event(track, bar, s, vel, hz, len)`.
The picture reads `kick` and `snare` (warm and cold flashes 12-66; `snare` 28.0-30.5 are the landings), `wob` (32-48, one swell per syllable), `pad` (18-22), `strike kick snare stab call answer plink thud` (the canon 108-114: the Moon plays the Earth's three beats back by itself),
the curves `growl` and `level`. Events stand on the groove, before the tape: the picture bends them itself. Hits you want seen but not made by an instrument: give them an event all the same.

## Checking

The model that wrote this can't hear, so everything was looked at and measured, and a model that can listen was asked what it hears. The tools need Python with numpy, scipy, soundfile and matplotlib; run them from the project folder.
`python3 music/track/check.py NAME --start BAR` first, on a render with stems: is the tune the strongest pitch, is there air before the drums, how hard do they begin, do the events stand where the sound does, what gets lost in mono (on a phone).
`grid.py FILE --start BAR` the level of every sixteenth: where are the holes, where is a wall that just goes on. `flow.py FILE`: where the music lets go of the listener. `tones.py FILE 2000`: lonely tones that ring like a beep.
`top.py FILE`: the loudest and the deepest beats; `bars.py FILE`: the loudness of every bar; `buses.py NAME --start BAR`: of every bus. `events.py`: does the picture get what it reads?
`look.py OUT.png --grid --t 0 7 FILE...` close-ups, `gallery.py OUT.png FILE...` many short sounds, `map.py OUT.png FILE` the whole piece.

## What exists by now

### 24-48: the climb and the drop (`sec_24.cpp`, `sec_32.cpp`)

| bar | what one hears | how it is made |
|---|---|---|
| 24.0 25.0 26.0 26.2 27.0 27.2 | six weights, each in a hall that opens and is shut before the next one lands | `weight` |
| 24-26 | over them, softly, two voices a hair apart: they swell together and cancel to nothing on every other beat | `lanes`: F and C once more, 1.2 Hz higher |
| 26.0 26.2 27.0 | each weight brings one voice more, low, middle, high; on 27.2 they are F C G flat | `pane` |
| 28-30.2 | twenty doors, each nearer, with less room behind it; the ground is taken away | `door` |
| 30.2-31.0 | everything stops: its echo in the real hall, and a roar backwards | `roar` with `y.in` |
| 31.0-32.0 | nothing; from 31.1.2 two threads of air, one sinks, one climbs; 67 ms of zero | |
| 32.0 | the hardest and deepest beat of the piece, then a true hole: only the floor stays | `wall` |
| 32-44 | even bars: a blow, nothing, a few words. Odd bars: three beats on G flat that sink into the next downbeat, each time in another way | the head of `sec_32.cpp` |
| 35.3, 39.1, 43.3 | tape | `scratch` |
| 44.2, 45.0, 45.2 | three lasers over the groove: red is the beast, green struck iron, blue the beast with its mouth wide open, an octave higher. Each flies in backwards, strikes, runs out | `colour`, `coming`, `hit` |
| 46 | they strike in turn on 0 2 4 6 9 11 13, each in another room | `shoot` |
| 47.0-48.0 | all three as one chord, white; from 47.2 on that sound backwards, from the whole width into one point | `white`, bus `back` |
| 48.0-49.2 | the iron door far away, what the hall still has of the white chord, thuds down the hall | bus `end` |

### 0-24: rain, the four laws of light, the first beat, inside a drop (`sec_00.cpp`, the functions `sec_00` and `sec_12`)

The theme M (F C D flat A | B flat G flat) is there from the first second, and it is light that plays it.

| bar | what one hears | how it is made |
|---|---|---|
| 0-2 | rain in the cistern, single drops at first; five heavy ones fall in the rhythm of M (0.0.0, 0.1.2, 0.2.1, 0.3.1, 1.0.0) | `shower`, `opening`: every drop a tap and a bubble, near and far, in `drop_close` |
| 2.0-2.2 | **time is stopped**: the rain slows down on the picture's own curve, exp(16.4 u^1.6), until its last six drops are blows on a drum (2.0 + 3.7, 4.2, 4.8, 5.6, 6.6, 8 sixteenths). The last one does not end: its tone, a low dark F, hangs on until 3.3 and leans to G flat from 3.1 on | `water`: rings in matter's own seconds; what lay above hearing comes down into it; `hangs` |
| 3.3-4.0 | the light falls: it strikes every drop that hangs in the well, and the air under it is a pipe that gets shorter. 24 ms of nothing | `falling` |
| 4.0 | an iron door on stone, dry. A row of columns on every eighth, 4.0.2-4.2.2, the fourth one passes us; 4.3 the end wall, and the whole hall rings, until 5.3. Then nothing until 6.0 | `slam`, `clunk` in `row_w01`-`w05` |
| 6.0 | the same from the left; on every eighth from 6.0.2 to 6.3 a row of columns lights up and stays: F3 C3 Db3 A2 Bb2 Gb3, bowed iron, from left to right | `pillar` |
| 8.0 | it is taken away: the low air on 8.0, then the six tones in the same order, 8.0.2-8.3. Their reflection in the water stays, sides exchanged, and sinks until 9.3; the last of them, G flat, thins out into one thread, up to the knocks of 10.0 | bus `mirror`, `thread` |
| 10.0 | four knocks on the door, a sixteenth apart; they run out through the grid of columns, a row on every eighth, over a very quiet ground of singing iron. 11.1 the tape stands for an eighth and runs back at double speed: the four knocks return just before 12.0 | `ram`, `ground`, `scratch` |
| 12-14 | the first kick is a gate: a bolt, a slab on its hinge, a room that grows from .06 to 1.6. The beast hums M behind its teeth. 13.3 for one beat nothing but the first column of the canon, backwards | `gateOpens`, `hum`, `murmur`, `drawnIn` |
| 14-16 | **canon**: the six columns play M, and everything comes back two beats later, darker, sides exchanged. The first voice stops at 15.2: until 16.0 only the water plays | `Part::later`: it works |
| 16-18 | Medusa: dry shells go once around the head, in 64ths, a burst on every stroke of 0 2 4 6 9 11 13. 17.1 a beat of nothing. From 17.0 on water closes over everything; 17.3 the tape loses its speed and stands on 18.0 | `rattle`, `dive`, `bend` |
| 18-22 | **inside the drop**: a front of white light on every bar is one note with all its harmonics; each harmonic bends to the nearest tone of a dark chord (F A Db, B flat minor). At the far wall, three beats later, every tone opens like a fan. 20.0-21.1 the colours are M. Low tones stand in the middle, the higher ones cross from left to right; under them iron holds F and D flat, the two tones that both chords have | `prism`, `glass`, `ground` |
| 21.1-22.0 | the fan closes into one F, and time brakes: the glass slows down by itself to a quarter of its speed, sinks two octaves and falls apart into crests | `braked` |
| 22-24 | **light is a wave**: one long low crest on every beat, from far, over us, away; nearly nothing between them. F, from 23.1 on G flat | `waves`: the floor, the beast's hum and the iron of bar 6 on one clock, `sea` |
| 12-18 | under all of it, hardly to be heard: the columns of bar 6 sing on, F1 F2 C2 | `ground` |

Levels: rain -35 LUFS, the slow blows of bar 2 up to -24, 4-12 -22 with hits at -14, 12-24 -15. The first kick on 12.0 is louder than everything before it; the loudest beat, 17.2, has -11.7.

Borders: nothing of this section sounds after 24.0, which belongs to `sec_24`. The picture reads `kick` and `snare` in 12-18, `pad` on 18.0, 19.0, 20.0, 21.0 (A3 warm, B flat 3 cold) and one on every crest of 22-24; `boom` 8.0 with strength 0 is the light that goes off.

### 48-63: the slow, black heart (`sec_48.cpp`)

One being, one throat. No drums. -20 LUFS rising to -16, the well up to -9 a beat. Nothing before 49.1, nothing rings into 63.

| bar | what one hears | how it is made |
|---|---|---|
| 48.0-49.2 | only the hall (`sec_32`); from 49.1 on the hall of the coming voice, backwards | `ahead` |
| 49.2-51.0.2 | the light comes on: one blow of the beast, and it can sing. F C D flat, half as fast as in the drop, alone in the hall; 50.3.2 the light touches the crown and glass answers. The D flat holds, opens its mouth over a rising low G flat, and slides into the first note of 52.0 | `roar`, gone within .3 s, over `sing()`, whose cords begin hoarse and calm down in half a second |
| 52.0-55.0 | **the whole theme**, half as fast: F3 52.0, C 52.3, D flat 53.0.2, A 53.2.2, B flat 54.0, G flat 54.2. A low stroke under every note (the heart), every note in a hall of its own. With every laser two men more, low 52.0, middle 53.0, high 54.0: their mouths open and close with the light between two walls, and every hit is a knock, 12, 9 and 5 of them. 54.2 all of them, and the ground stays | `WHOLE`, `LASERS`, `ownHalls` |
| 55.0-56.0 | white: the chord, then only its hall, a door that opens on 55.1, .1½, .1¾, .2, .2½, .3 and .3½, each time farther away | `DOOR`, bus `doors` |
| 56.0-56.3.2 | Y, very low, and the hall of the burst, backwards. 56.2 the white burst: every colour at once, held, cut. An eighth of nothing | `ahead`, `burst()` |
| 57.0-58.0 | **the trick.** The call's tone, but it stays, in a hall where it has been ringing for long. Under it, one an eighth: D flat, G flat, G flat; above it twenty-eight more, one by one, each from its own side. 57.2.1 one tremor seizes them, 57.3 they are one voice, and it had been one all the time | `colours()`: a sung note taken apart into its partials; when all have come back the sum is the voice, to the sample |
| 58.0-60.1 | the voice alone, dry; 58.1 the whole hall opens at once; from 58.1.2 water, 31 times too slow, the crown is down on 59.2; F C D flat G flat F, each note farther away | `LAST`, `slowWater()` |
| 60.1.2-61.542 | the jet: the drop's own sound, sixteen times slower, and the voice is thrown up to G flat; 61.0 the drop lets go, it breaks into the octave | `warp(plink())` |
| 61.542-61.3.2 | the column of water breaks: every partial of the voice is gone but the second, G flat 5, the call. It lies far away in the hall, sinks with the lamp and is cut. An eighth of nothing | `colours()` once more |
| 62.0-63.0 | the well is a pipe, and the rain plays the drop's bass line on it, F C D flat A, up and louder; the city's lightning at 62.30, .36, .47, .62, .68, .75, .88, .94. Cut by the open air | `pipe()`, `crack()` |

`sing(Act, seconds, seed)` is a throat of its own: Fant's glottal pulse, one by one at 8x, breath in step with it, a mouth of fifteen resonances that moves with every sample; `perform(notes, seed)` sings a line with it (glides, catches, tremor, vowels `m u o O a A`, a leading `h`).
Alone in the hall the listening model says "a real voice" (90-97 %), in the mix 45-93 %, least while it gathers in 57; **dry it says "a cartoon"** (87 %): never without a room. `throaty(act, 0..1)` lets the second pair of cords swing along: the same tune with its lower octave.
What made it worse: vowels that travel far (wah), an overtone whistled out of it, the drop's tap at 57.0, cracks blown through the pipe (all "a video game").
Events: `lead` every sung note, `thud` every hit of a laser, `boom` 58.1 and 60.1.2, `flash` the burst and each lightning (strength as in the picture), `colour` every partial from the moment it comes (57), `last` the lone one (61.542), `letgo` 61.0, `pipe`, `breath`, `call`, `answer`.

### 63-88: the storm (`sec_64.cpp`)

Bar by bar in the head of the file. Some of it: `gold` (63), the strokes of the dark room and the flight to its hole (68-71), the theme from four sides (76), one wave a beat (77, `poured`), the power failure over a ground and two knocks of a slow pulse (78, `shutOff`), the theme from far away (79). In the montage one stroke through the hole stands for the dark room (86.1, 87.0.2, `muffled`).

### 88-104, the edge of space and the countdown (`sec_88.cpp`)

One stroke of lightning and what its light meets on its way to the Moon. Between the hits it is dark; a hit is a kick, the body that is struck, its roar, the chord that lights up,
a space of ten seconds behind it. Every cut of the picture cuts all of it off dead, except that space, which goes on 4 dB lower: the ear keeps an after-image like the eye.
**Without it the cuts sound like a broken file**, and with it the first true nothing is 104.0. Everything that is not a hit pulls towards the next one and bows into it as the kit's beast does.

| bar | what one hears | how it is made |
|---|---|---|
| 88.0 | the storm is cut off: one deep blow, and its last chord on its way through a space without walls | `boom` of its own, bus `ghost` in `deepSpace` |
| 88.0-92.3 | dull blows under the ice, exactly the picture's cells, each with a breath of frost | `under`, `frost` |
| 88.3, 90.0, 92.0 | **the red ring**: a chord without a beginning; every band starts when the ring gets to its place in the sky (low overhead and in the middle, high at the horizon and at the sides), and it is one step higher each time | `ringOfFire` |
| 89.1, 91.1, 93.1 | a cable as thick as an arm is struck: the bass steps down, Db2 Bb1 Gb1 | `cable` |
| 91.0-92.2 | sprites: thin air tears, far away, 1 2 3 rest, 1 2 3 rest | `sprite` |
| 93.0, 93.1 | the stroke whose light we follow; the towers of the storm answer on 93.1.2, 93.2, 93.2.2, 93.3, 93.3.2 | `crack` |
| 94.2 a sheet of metal, 95.2.2 a box in foil, 96.2 a hollow ball, 97.2.2 a solid ball of brass, 98.2 the bell of a rocket engine, 99.2 twelve wires, 100.1 100.3 a golden net, 101 four rings, 102 a lens | every witness is struck, and as long as the blow is fresh **the beast's voice comes out of it**: its pulses go through the body as if that were its mouth, so all of them roar and no two alike | modes with the ratios of real plates, shells, spheres, bells, stiff strings, membranes, rings; `roar` |
| 94-103 | the note that comes out climbs, Db3 Eb3 Gb3 Bb3 C4 Eb4 F4 Gb4, and the last one wants to go to F | `Witness::line`, `halo`, the singers |
| 95.1, 97.1, 99.1 | the call's place in the rhythm: the ground gives way, falls a third by s = t^2 and lands with the light | `haul`, `PATH` |
| 94-100 | between the hits the beast hauls, hand over hand: in quarters, eighths, from 96 in sixteenths, in 100 in 32nds; louder, lower, wider and with its mouth a little more open every bar | `haul`, `Pull` |
| 95.0, 97.0 | nothing but the after-image, a whole beat: -29 and -34 dB, and the hit after it comes at -9 | bus `void` |
| the hits | **always the same stroke**, eight times slower in 94, faster on every cut, and in 103 as it really is | `stroke(bar)` |
| 97.1-103.0 | sixteen men, the only thing no cut can stop; only the light shows them; 99.0 they are alone and swell | `singer` |
| 100.1, 100.3 | the only two snares: they come in when time is almost real again | |
| 101 | four strokes, each draws one ring more, larger and lower; the beast counts down with them, 46, 39, 33, 27 pulses a second. From here to 103.0 a floor lies under the strokes and rises | `rings`, `amp` |
| 102 | eighths on one low note, strong and weak; more of the glass flies away each time | `glass` |
| 103.0 | the last chord, F C Gb C Gb, sung alone; 103.0.3 a hole; 103.1 only a room behind a shut door (below 600 Hz) | |
| 103.2-104.0 | eight strokes stay on the grid, **everything else falls**: choir (its mouths close), beast and sub sink an octave and a half by s = t^2 and are falling fastest when 104.0 cuts them off | `falling`, `theLast`, `blow` |

Events: `strike` with every stroke, cell, sprite and arrival (Hz is the note of the line), `pad` with the rings and the glow, `wob` with pulls and roars, `thud` with the towers, `boom` 88.0, `kick`, `snare`, `call`; the curve `growl` is the light of the roars and pulls.
`LAB88=all` or `LAB88=panel,r98,fall` instead of a render writes the sounds of this section alone to `out/s88/one/`.

### 104-120: the Moon hears it, and the end (`sec_104.cpp`)

Light needs three beats to the Moon: whatever the Earth plays is heard once more up there, small, dark and wide. Nothing stops meanwhile: one soft pulse a beat goes on, and one can count.

| bar | what one hears | how it is made |
|---|---|---|
| 104.0-106.0 | the last chord of the countdown, F C G flat, was cut off and rings on, very soft, in a room without walls | `glow` in `deepSpace` |
| 105.1 | the light sets out: a blow on G flat, the size of a hand; on 106.0 the Moon has it, and the chord opens once more | `blow`, `fromMoon` |
| 106.2-108.0 | six far thuds of the storm on the Earth, closer and closer together; 106.3.2 one voice in the chord climbs from C to D flat; from 107.1 on the beast draws breath on G flat; a breath of nothing | bus `storm`, `glow` |
| 108.0 | **canon 1: as the drop says it**, a gallop, dry, out in the storm | `canon`, `bolt()`: lightning ten metres off, every half metre of its crooked channel one short wave |
| 109.2 | **canon 2: three pillars**, long, short, long, in the real hall | `wall()`, `hall("drop_close")` |
| 111.0 | **canon 3: the whole theme in three beats**, one, two, then four strokes to the beat, while the hall closes around them. It ends on G flat, one stroke before the F that everybody expects | `Men`, `room()` |
| 108.3, 110.1, 111.3 | after each its echo on the Moon | `fromMoon`: sides exchanged, low-pass, allpasses |
| 112.2-115.1 | one low tone where the drop lands, on G flat; it stays as the ground, iron under a bow, softer and softer, and the pulses with it | bus `ground` |
| 115.1 | **REAL**: the blow of 105.1 grown up; one, two, three, the last half beat of them nothing | `blow` |
| 116.0 | **TIME**: the F the canon owes, everything at once, and out of it the men. One voice still hangs on G flat and comes home on 117.0. Then only the room goes on; nothing from 119.0 on | `Men`, buses `last`, `men`, `beyond` |

`canon` is a `Part` of its own with the bars of the film (112-116), because the Moon has to hear all of it.
