# Tape gestures in the sound

What `needle()` in `src/core/sync.cpp` has to know, in sixteenths: `{b, len, x, r0, r1}`; x is where the tape is when the gesture begins, seen from b; its speed goes from r0 to r1. Its table is the same, except 17.3. Bars are the score's.

| Where | Row | What one hears |
|---|---|---|
| 11.1 | `{at(11, 1), 2, 0, 0, 0}` | the tape stands for an eighth |
| 11.1.2 | `{at(11, 1) + 2, 10, -2, -2, -2}` | everything runs back into the lamp at twice the speed, from where the tape stood |
| 17.3 | `{at(17, 3), 4, 0, 1, 0}` | the beat gets slower and stands on 18.0. Never in `needle()`, not in the film either |
| 35.3 | `{at(35, 3) + i, 1, -i, 1, 1}`, i = 0 to 3 | the first sixteenth of the beat, four times |
| 38.2 | a sway of a tenth of a sixteenth, dying away over half a bar | not in `needle()`: too small to see |
| 39.1 | lengths 2 3 2 2 3 at speeds -1 1 -2 2 -1, each from where the one before ended | there and back |
| 43.3 | as 35.3 for i = 0 and 1, then `{at(43, 3) + 2 + i / 2., .5, -2 - i / 2., 1, 1}`, i = 0 to 3 | the same, then in 32nds |

None after 44.0. In 21.3 the glass slows down by itself (`braked` in `sec_00.cpp`).
