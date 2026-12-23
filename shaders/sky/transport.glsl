// Light transport through the cloud round one stroke, over path length. At load time (first.comp, stream.comp, store.comp) a
// grid of cells learns how the light of the whole channel arrives: from the ground up at c / 3, then scattered on its way with
// a transport length of 1 / (SIGMA (1 - g)) = 150 m. That is an impulse response: per frame it only has to be convolved with
// what the stroke emits (echo.comp makes the weights, light.comp applies them).
const float STAR = .0067;                                    // transport extinction inside the cloud, 1 / 150 m
const int TENTS = 16; const float TENT0 = 90, TENTG = .35;   // tents over path length after the first arrival: 0, 90, 211, 375 ... 22900 m
float tentAt(int i) { return TENT0 * (pow(1 + TENTG, float(max(i, 0))) - 1) / TENTG; }
float tentOf(float x) { return log(1 + max(x, 0.) * TENTG / TENT0) / log(1 + TENTG); }
const float ECHO_MAX = 36000; const int ECHO_ROWS = 4096;    // the table of echo.comp: ages of light in metres
const float LIFT = 1e5;                                      // the light is this much brighter while it is traced, for half floats
const int GROUND = 64; const float GROUND_WIDE = 1.6;        // cells of the map of light on the ground, and how much wider than the box it is
