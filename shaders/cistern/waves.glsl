// Light as a wave, bars 22.0-30.5. One unit is the way light goes in water in one beat: the length of a wave of the yellow light, .00044 mm. Light flies along +x through dark water in which nothing moves, as a flat beam:
// brightest in the plane y = 0, fading above and below, so that every crest is an upright sheet. It passes three rooms: the open water (x < 0), the room behind the wall with
// two openings, and, behind a low wall that stands askew and has a pane of red, green and blue glass in its three windows, the last room, which ends at x = end. Below the plane the world is the mirror image of what is above it.
// Nothing here is sampled at random and nothing is remembered: crests, their blur by pixel and shutter, and the light a ray collects from them are formulas.
#include "bindless.glsl"
struct Group { float k; vec3 col, fore, aft; vec3 amp, start; float phase; int layer; };      // light of one colour. k: radians per unit; col: in the glow, fore, aft: of the line's two edges, its middle is what is left; amp, start: per opening, how strong and when its head is there; phase: that of the source now
struct WavesP {
  vec3 pos, fwd, right, up, pos0, fwd0, right0, up0; float tx, ty; int w, h;             // the camera when the shutter closes and (0) when it opened
  // walls. slab: the second one's direction across (x, z), how far its lee side is along that, its height; deep: how far its panes sit behind that side; side: distance of the openings from the middle, first and second wall, along it; size: width of the openings in both walls, height of the first ones, of the second ones;
  // at: the second wall's openings (x, z), and how far the light of each is behind, so that all three meet in step in the middle of the last wall; 3 to 5: where the last wall takes them to be, side by side
  vec4 slab, size; vec2 side; float end, thick, deep; vec3 at[6];
  float t, open, eye, focus, lens;                                                       // t: how far the light has come since 22.0; open: how far it goes while the shutter is open; eye: over what way the eye still blurs it, when it is fast
  // thin: width of the bright line on a crest, in radians, line: how strong; body: how steep the front of the glow is, back: how far it reaches back, glow: how strong, tall: half the height of the beam, ember: how much redder it is
  // at its upper and lower end; dark: what the water swallows per unit; split: how far apart the colours of a bent crest lie; lane: how much darker than true the dark lanes are; even: how much slower than true light falls off;
  // wall, lee, edge: how bright walls are where light meets them, behind them, at the rims of the openings; below: how much one sees of what is under the plane; wisp: how uneven the water is
  // bands, on the wall at the end: join: 0 the openings' lights just add up, 1 they interfere; white: 0 three colours, 1 all of them; narrow: how much narrower than true the bands are; grey: how much of their colour is gone; stone, whole, lift: how far they have turned into the hall (waves.comp), and how much brighter that is made; high: how high up the wall the light reaches. words: the corner where the caption stands is darker; dawn, before: how far the waves have come out of the drop's picture, and its exposure (waves.comp); mute: how much paler the glow is than the line
  float line, glow, thin, body, back, tall, ember, dark, split, lane, even, wall, lee, edge, below, wisp, dust, join, white, narrow, grey, stone, whole, lift, high, words, mute, dawn, before; int table, bands, skin, relief;      // skin, relief: the stone of the walls
  Group g[4]; vec3 pane[3]; float shine, core, exposure, meet;                                  // pane: what each glass swallows; shine: how much light stays in the glass; core: how white the middle of a coloured crest is; meet: how much brighter light is for every further colour in it
};
layout(buffer_reference, scalar, buffer_reference_align = 8) readonly buffer WavesBuf { WavesP p; };
layout(push_constant, scalar) uniform PC { WavesBuf b; int hdr, depth, air; } pc;
WavesP P; float pxAngle;
float thin, wake, split, fuzz = 0; vec2 drift = vec2(0); int row = 0;      // the width of a crest that light() uses now; how far its glow reaches back, 0: only the line; how far its colours lie apart; blur along the ray; how far the ray itself moved there while the shutter was open; 3: the openings as the last wall takes them to be
float young = 1;                                          // 1: the crest at the head of a train, 0: far behind it
float hy, hd, hm;                                         // for the glow: height of the piece's middle in the beam, its change per unit, the beam's mean strength over the piece

vec2 mul(vec2 a, vec2 b) { return vec2(a.x * b.x - a.y * b.y, a.x * b.y + a.y * b.x); }
vec2 cis(float a) { return vec2(cos(a), sin(a)); }
float sinc(float x) { return abs(x) < 1e-3 ? 1 : sin(x) / x; }
float beam(float y) { return 1 / sq(cosh(clamp(y, -20., 20.))); }                     // the beam's strength at a height; its integral is tanh
float spot(float t) { return pxAngle * t * .35; }                                       // blur of what is t away by the pixel, standard deviation

// A train of narrow crests at multiples of 2 pi, mean 1, seen at the phase f: blurred by a bell of the width s and by a box of the width a (the way through the water), all in radians
float foot(float x) { return 1 - .5 * exp(min(x - P.end, 0) / 2.5); }                    // the light in the water, weaker before the last wall, so that one sees where that begins
float bell(float x) { return 1 / (1 + exp(-clamp(x * (1.5976 + .07056 * x * x), -40., 40.))); }      // its integral
float crests(float f, float a, float s) {
  a = abs(a); if (s > 1) { float e = exp(-.5 * s * s), q = e * e * e; return max(0., 1 + 2 * (e * cos(f) * sinc(.5 * a) + e * q * cos(2 * f) * sinc(a) + e * q * q * e * e * cos(3 * f) * sinc(1.5 * a))); }
  if (a < .4 * s) { s = sqrt(s * s + a * a / 12); f -= TAU * round(f / TAU); return 2.5066 / s * exp(-.5 * sq(f / s)); }
  float u = f + .5 * a, v = f - .5 * a, m = round(u / TAU), n = round(v / TAU); return TAU / a * (m - n + bell((u - TAU * m) / s) - bell((v - TAU * n) / s));
}
// The same for what a crest leaves behind: steep in front, falling off with exp(-f / tau) at its back; f counts from the crest backwards
float left(float f, float s, float t) { return bell(f / s) - exp(clamp(.5 * s * s / (t * t) - f / t, -40., 40.)) * bell(f / s - s / t); }
float lefts(float f, float s, float t) { float n = floor(f / TAU), r = f - TAU * n; return n + left(r, s, t) + left(r + TAU, s, t) - 1 + left(r - TAU, s, t); }
float wakes(float f, float a, float s, float t) {
  a = max(abs(a), .02); if (s > 1.2) { float q = 1 / (1 + t * t), e = 2 * exp(-.5 * s * s) * q * sinc(.5 * a); return max(0., 1 + e * (cos(f) + t * sin(f))); }
  return TAU / a * (lefts(f + .5 * a, s, t) - lefts(f - .5 * a, s, t));
}
// The wave of one colour that comes from opening j, as a complex number, at q from the opening. Light falls off slower than it should: near and far stay on one film, and the partners of a dark lane are equal
vec2 source(Group g, int j, vec2 q, float r, float late) {
  float x = P.t - g.start[j] - r, on = g.amp[j] * smoothstep(0., .9 + P.eye, x); if (on <= 0) return vec2(0); if (g.layer > 0) on *= 1 + .5 * exp(-x);
  return mul(tex2al(P.table, CLAMP, vec3(r / (r + 2), abs(q.y) / r, g.layer), 0).rg, cis(g.k * (r + late))) * (on * pow(r + .25, P.even - .5)); }
// and before the first wall: one train, a little uneven, as light is that has come through moving water
vec2 swell(Group g, vec2 p) {
  float on = smoothstep(0., .9, P.t - g.start.x - p.x); if (on <= 0) return vec2(0); vec2 F = vec2(1, 0); const vec3 W[5] = vec3[5](vec3(.09, .21, 1.1), vec3(-.13, .17, 4.0), vec3(.2, .13, 2.6), vec3(-.05, .2, 5.2), vec3(-.24, .1, .4));
  for (int i = 0; i < 5; i++) F += W[i].y * cis(g.k * (p.x * (cos(W[i].x) - 1) + p.y * sin(W[i].x)) + W[i].z);
  return mul(F, cis(g.k * p.x)) * on; }
// Walls: 0 with two openings, 1 with three, 2 at the end. How far p is behind the lee side of one, the same for a direction, and how far sideways from its middle
float past(int k, vec2 p) { return k == 1 ? dot(p, P.slab.xy) - P.slab.z : k == 0 ? p.x : p.x - P.end; }
float toward(int k, vec2 v) { return k == 1 ? dot(v, P.slab.xy) : v.x; }
float along(int k, vec2 p) { return k == 1 ? dot(p - P.at[1].xy, vec2(-P.slab.y, P.slab.x)) : p.y; }
bool early(vec2 p) { return past(1, p) < -P.deep; }       // on the side of the panes the light comes from
// run: the phase that went by while the shutter was open. Whoever flies along with a crest sees it sharp
vec3 bright(Group g, vec2 F, float I, float bend, float kap, float ds, float s, float run) {
  if (I < 1e-6) return vec3(0); float f = atan(F.y, F.x) - g.phase, blur = length(vec4(g.k * s, .3 * run, .3 * g.k * P.eye, kap * fuzz)), w = length(vec2(thin, blur)), a = kap * ds;
  if (wake > 0) {      // a crest shines as strongly as the beam is at the height where this ray meets it; several crests in one piece: as the beam's mean there
    float e = -f - .7 * wake; e -= TAU * round(e / TAU); float one = smoothstep(1.4, .7, abs(a) / TAU) * smoothstep(.3, 1.2, abs(a) / max(w, wake)), u = abs(e) / TAU; vec2 y = hy + hd * clamp(vec2(e, e - sign(e) * TAU) / (abs(kap) < 1e-3 ? 1e-3 : kap), -.5 * ds, .5 * ds);      // the nearest crest and the next one, or there would be an edge halfway between them
    return mix(g.col, vec3(.8 * dot(g.col, vec3(.36, .44, .2))), P.mute) * (I * wakes(-f, a, w, wake) * mix(hm, mix(beam(y.x), beam(y.y), 2 * u * u), one)); }
  float c = crests(f, a, w); if (split <= 0) return g.col * (I * c); bend = (bend + .3) * split * .55;
  if (g.layer == 0) { vec2 far = vec2(crests(f - bend, a, w), crests(f + bend, a, w)), near = vec2(crests(f - .5 * bend, a, w), crests(f + .5 * bend, a, w)); return g.col * (I * vec3(dot(vec3(far.x, near.x, c), vec3(.5, .35, .15)), dot(vec3(near, c), vec3(.25, .25, .5)), dot(vec3(far.y, near.y, c), vec3(.5, .35, .15)))); }      // five steps through the spectrum
  vec3 l = max(vec3(0), (g.col - g.fore - g.aft) * c + g.fore * crests(f - bend, a, w) + g.aft * crests(f + bend, a, w));
  if (g.layer > 0) l = (.8 * l + P.core * mix(.3, 1.6, young) * crests(f, a, length(vec2(.35 * thin, blur)))) * mix(.6, 1.1, young);      // light on its way has a nearly white front, whatever its colour; what follows it has the colour, so that one sees how colours mix
  return I * l; }

// The light at p, averaged over a piece ds of a ray in direction d and over the blur s
vec3 light(vec2 p, vec2 d, float ds, float s) {
  if (p.x > P.end) return vec3(0); if (p.x < 0) { Group g = P.g[0]; vec2 F = swell(g, p); return bright(g, F, dot(F, F), 0, g.k * d.x, ds, s, g.k * (drift.x - P.open)); }
  vec3 L = vec3(0); bool two = early(p); int n = two ? 2 : 3, a = two ? 0 : 1, b = two ? 1 : 4; float sum = 0, sq2 = 0;
  for (int i = a; i < b; i++) { Group g = P.g[i]; vec2 A[3]; float K[3], I = 0, kap = 0, run = 0, all = 0, bend = 0; vec2 F = vec2(0); int m = 0; young = 0;
    for (int j = 0; j < n; j++) { if (g.amp[j] <= 0) continue; vec3 w = two ? vec3(0, (j * 2 - 1) * P.side.x, 0) : P.at[row + j]; vec2 q = vec2(max(p.x - w.x, 1e-3), p.y - w.y); float r = length(q); vec2 v = source(g, j, q, r, w.z) * smoothstep(-.5, .25, (p.x - w.x) / r); float e = dot(v, v); if (e < 1e-8) continue; A[m] = v; K[m] = g.k * dot(q, d) / r; F += v; I += e; all += sqrt(e); bend += e * abs(q.y) / r; kap += e * K[m]; run += e * g.k * dot(q, drift) / r; young += e * exp(-1.5 * max(P.t - g.start[j] - r - 1, 0)); m++; }
    if (I < 1e-7) continue; kap /= I; bend /= I; young /= I; run = run / I - g.k * P.open; for (int j = 0; j < m; j++) for (int l = j + 1; l < m; l++) I += 2 * P.join * dot(A[j], A[l]) * sinc(.5 * (K[j] - K[l]) * ds);
    if (m > 1) I = max(I, 0.) * pow(clamp(I / (all * all), 0., 1.), two ? P.lane : 1); if (split > 0 && !two) I *= smoothstep(.08, .55, past(1, p) + P.deep);      // the line grows out of the glass: right at it the whole pane would be one crest
    vec3 l = bright(g, F, I, bend, kap, ds, s, run); L += l; float e = l.r + l.g + l.b; sum += e; sq2 += e * e; }
  if (sq2 > 0) L *= 1 + P.meet * (sum * sum / sq2 - 1);      // where different colours meet, their mixture lights up
  return L;
}

// Light in the water and solid things are kept apart. What shines in the water is blurred by the lens and by its motion right here, in closed form; walls and glass go through the picture's own motion blur and focus (post.cpp)
vec3 o, d, D0, D1, T, V; float ahead;                     // the ray; how far it moved while the shutter was open: D0 + D1 t; what is left of the light of solid things and of the water's; cosine to the camera's axis
float soft(float t) { return length(vec2(spot(t), min(.25 * P.lens * abs(t * ahead - P.focus) / P.focus, .008 * P.w * pxAngle * t))); }      // blur by pixel and lens; half the radius of its disc
// The glow of the crests on the way from a to b. Pieces of equal weight: by height in the beam or, for flat rays, by what the water leaves of the light
vec3 glow(float a, float b) {
  float g = d.y / P.tall, y0 = o.y / P.tall; if (abs(g) < 1e-4) g = g < 0 ? -1e-4 : 1e-4; { float u = (-3.5 - y0) / g, v = (3.5 - y0) / g; a = max(a, min(u, v)); b = min(b, max(u, v)); } if (b - a < 1e-3) return vec3(0);
  const int N = 12; float A = tanh(y0 + g * a), B = tanh(y0 + g * b), E = 1 - exp(-P.dark * (b - a)), m = smoothstep(.2, 1.5, abs(g) * (b - a)), t0 = a, v0 = A; vec3 L = vec3(0); thin = P.body; wake = P.back; split = 0; hd = g;
  for (int i = 1; i <= N; i++) { float u = float(i) / N, t1 = i == N ? b : mix(a - log(1 - u * E) / P.dark, (atanh(mix(A, B, u)) - y0) / g, m), y1 = y0 + g * t1, v1 = tanh(y1), ds = t1 - t0, t = .5 * (t0 + t1); hy = y0 + g * t; hm = abs(g * ds) > .02 ? (v1 - v0) / (g * ds) : beam(hy);
    vec3 p = o + d * t; drift = D0.xz + D1.xz * t; vec3 l = light(p.xz, d.xz, ds, soft(t)) * (ds * exp(-P.dark * t) * foot(p.x)); if (early(p.xz)) l *= exp(-vec3(0, .9, 3.2) * (P.ember * abs(hy))); if (p.x < 0 && o.x > 0) l *= exp(.4 * p.x);
    if (P.wisp > 0) l *= max(1 + P.wisp * (fbm(p * vec3(1.7, 3, 1.7), 3) * 2.6 - 1.15) / (1 + 2 * ds * ds), .05);      // the water is still, and not quite clear: the light shows what hangs in it
    L += l; t0 = t1; v0 = v1; }
  return L * P.glow;
}
// and the bright line where the ray meets the plane
vec3 crest(float t) {
  vec3 p = o + d * t, D = D0 + D1 * t; drift = D.xz - d.xz * (D.y / d.y); float s = soft(t), l = s / -d.y; thin = P.thin; wake = 0; split = P.split; fuzz = .7 * l; return light(p.xz, d.xz, 2.47 * l, s) * (P.line * exp(-P.dark * t) * foot(p.x)); }      // the disc of the lens lies on the plane as an ellipse; box and bell together are as round as its profile

float hole(vec3 q, int k, out float edge) {               // distance to the rim of the nearest opening in a wall, < 0 inside it; edge: sideways from its middle
  float u = along(k, q.xz), s = k == 0 ? P.side.x : P.side.y, w = .5 * (k == 0 ? P.size.x : P.size.y), y = abs(q.y) - ((k == 0 ? P.size.z : P.size.w) - w); edge = k == 1 && abs(u) < .5 * s ? u : u - sign(u) * s; return y > 0 ? length(vec2(edge, y)) - w : abs(edge) - w; }
// Real stone, a scan: how bright it is at u of a wall (sideways, up) in light that grazes it on its way along l, on average 1. w: size of the scan, s: blur
float rock(vec2 u, vec2 l, float w, float s) { u = vec2(u.x, -u.y) / w; float lod = max(log2(5900 * s / w), 0); vec2 n = tex2l(P.relief, REPEAT, u, lod).xy * 2 - 1; return 3.8 * lum(tex2l(P.skin, REPEAT, u, lod).rgb) * max(1 - dot(n, l), 0); }
vec3 face(vec3 q, int k, float sd, float ed, bool lit, float s) {      // a wall, on the side the light comes from (lit) or in its lee. sd: distance from the nearest opening, ed: sideways from its middle
  vec2 p = q.xz + (k == 1 ? P.slab.xy : vec2(1, 0)) * (lit ? -.12 : .22), u = vec2(along(k, q.xz), q.y); thin = .3; wake = split = 0; float y = abs(q.y); vec3 l = light(p, vec2(0), 0, max(s, .16)) * (q.y < 0 ? k == 0 ? 0 : P.below * exp(q.y) : 1);
  if (k == 1) l *= 1 + .5 * smoothstep(.17, .15, sd) - .7 * exp(-sq((sd - .17) / .012));      // the windows have a frame
  return l * ((k == 0 ? smoothstep(P.size.z + 1.5, P.size.z - 1.5, y) : 1) * (lit ? P.wall * rock(u, vec2(0, 1), 6, s) : (P.lee + P.edge * exp(-max(sd, 0) / P.size.w)) * (k == 1 ? .42 : 1) * min(.15 + .2 * length(q - o), 1) * exp(-y * .3) * rock(u, vec2(sign(ed) * 1.6, .5), 6, s))); }      // in the lee darker right in front of the lens: no flash as one goes through
vec3 ridge(vec3 q, float s) {                             // the top of the low wall: a little light comes over both its edges
  float f = -past(1, q.xz); vec2 n = P.slab.xy, p = q.xz + n * f; thin = .3; wake = split = 0; return rock(vec2(along(1, q.xz), f), vec2(0, .8), 6, s) * (light(p + n * .2, vec2(0), 0, .16) * exp(-f * 6) + light(p - n * (P.thick + .2), vec2(0), 0, .16) * exp((f - P.thick) * 6)) * P.edge * .8; }
// The wall at the end. When the waves run too fast, what is left there of the light from three openings is still bands
vec3 screen(vec3 q, float s) {
  thin = 1.3; /* wide: crest by crest the wall would flicker ten times a second */ wake = split = 0; row = 3; vec3 l = P.white < 1 ? light(vec2(q.x - .12, q.z), vec2(0), 0, max(s, .1)) : vec3(0); row = 0; if (P.white > 0) l = mix(l, tex2l(P.bands, CLAMP, vec2(abs(q.z) / 20, .5), 0).rgb, P.white); float e = lum(l), y = abs(q.y);
  l = mix(l, vec3(e) * vec3(1.05, 1, .9), P.grey) * pow(clamp(e / .5, 1e-4, 4.), P.narrow);
  l *= P.wall; l /= 1 + .55 * lum(l); return l * (mix(rock(q.zy, vec2(0, q.y < 0 ? -1.6 : 1.6) * smoothstep(0., 1.5, y), 13, s), 1, P.stone) * exp(-1.4 * sq(y / P.high)) * smoothstep(P.size.z + 1.5, P.size.z - 1.5, y)); }
// Old coloured glass, blown, thick and uneven: what shines in it at q when a crest comes to its other side, what it lets through, and how it bends the ray
vec3 glass(vec3 q, out vec3 clear, out vec3 bend) {
  float u = along(1, q.xz), y = abs(q.y), e; int j = u < -.5 * P.side.y ? 0 : u > .5 * P.side.y ? 2 : 1; u -= float(j - 1) * P.side.y; vec3 a = vec3(u * 2.4 + .3 * sin(y * 3 + float(j)), y * 1.2, float(j) * 9 + 3); const float D = .05;
  float h = fbm(a, 2), hu = (fbm(a + vec3(D, 0, 0), 2) - h) / D, hy = (fbm(a + vec3(0, D, 0), 2) - h) / D, streak = fbm(vec3(u * 13 + 2 * h, y * 1.1, float(j) * 9), 3), rim = -hole(q, 1, e); clear = exp(-P.pane[j] * (.55 + .9 * h + .5 * (streak - .5)));
  bend = (vec3(-P.slab.y, 0, P.slab.x) * hu + vec3(0, hy, 0)) * .16; vec2 c = vec2(u * 9, y * 4.5), k = floor(c); vec3 b = hash3(ivec3(k, j)); c = (c - k - mix(vec2(.3), vec2(.7), b.xy)) * vec2(1, 1.6); float r = .06 + .16 * b.z * b.z, l0 = length(c), bubble = b.x + b.y > 1.15 ? exp(-sq((l0 - r) / .035)) * (.6 + c.y / r) : 0;
  float D0 = P.thick - P.deep + .05; wake = split = 0; P.t -= D0; P.g[0].phase -= P.g[0].k * D0; vec2 p = q.xz - P.slab.xy * D0; thin = .6; float l = lum(light(p, vec2(0), 0, .1)); thin = 4; float all = lum(light(p, vec2(0), 0, .1)); P.t += D0; P.g[0].phase += P.g[0].k * D0;      // the light in front of the wall, and the way from there: of the crest, and the mean
  // the cut edge of the glass mirrors the white light from behind, on the side that is turned to it, broken where the edge is chipped
  float bevel = exp(-sq((rim - .022) / .0045)) * smoothstep(.1, -.12, u - .5 * max(y - .95, 0)) * smoothstep(.38, .5, fbm(vec3(u * 4, y * 4, j), 2));
  float grain = .15 + 2.6 * streak * streak; vec3 body = clear / (lum(clear) + .3) * (P.shine * (l * ((1.1 * exp(-y * 2.8) + .1) * grain + .5 * bubble + .4 * exp(-rim / .025)) + all * .35 * grain));
  float hit = max(P.t - P.g[3 - j].start[j] - .7, 0); body += (clear / (lum(clear) + .3) + .5 * exp(-sq(y / .25))) * (3.5 * smoothstep(0., .06, hit) * exp(-9 * hit) * exp(-y * 1.8) * grain);      // the first crest strikes it: the whole pane rings, white where it was hit
  return (body + vec3(1, .86, .66) * ((.6 * l + 2 * all) * P.shine * bevel)) * (q.y < 0 ? P.below * exp(q.y) : 1); }
float rim(float sd, float s) { return smoothstep(2 * s, -2 * s, sd); }
// how soft the edge of a wall is for the light behind it: by pixel, lens and the wall's own way past the lens; x: an upright edge, y: a level one
vec2 edge(int k, float t) { vec3 D = D0 + D1 * t; D = .29 * clamp(D - d * (toward(k, D.xz) / toward(k, d.xz)), -1., 1.); float s = soft(t); return vec2(length(vec2(s, k == 1 ? dot(D.xz, vec2(-P.slab.y, P.slab.x)) : D.z)), length(vec2(s, D.y))); }
bool gone() { vec3 m = max(T, V); return max(m.r, max(m.g, m.b)) < .003; }
// Everything along the ray: L what solid things send, A what shines in the water, z: depth of the first solid thing
void see(out vec3 L, out vec3 A, out float z) {
  const float S = 90; float cut = 1, t0 = 0, plane = d.y < 0 ? -o.y / d.y : 1e9, zh = 1e4; T = V = vec3(1); L = A = vec3(0); bool done[3] = bool[3](false, false, false);
  #define WATER(t1) if (t1 > t0 && P.glow + P.line > 0) { A += V * glow(t0, t1); if (plane > t0 && plane <= t1) A += V * (cut * crest(plane)); t0 = t1; drift = vec2(0); fuzz = 0; }
  for (int i = 0; i < 3 && !gone(); i++) {
    int k = 3; float ta = S, tb = S, v = 0; for (int j = 0; j < 3; j++) { float w = toward(j, d.xz); if (abs(w) < 1e-5) w = 1e-5; float c = -past(j, o.xz), a = c / w, b = j == 2 ? 2 * S : (c - P.thick) / w; if (!done[j] && max(a, b) > t0 && min(a, b) < ta && (j < 2 || w > 0)) { k = j; ta = min(a, b); tb = max(a, b); v = w; } }      // the next wall
    if (k == 3) break; done[k] = true; bool over = k == 1 && o.y + d.y * max(ta, 0) > P.slab.w; vec3 q; float ed, sd;
    if (ta > 0) { WATER(ta) q = o + d * ta; float s = spot(ta); vec3 fog = T * exp(-P.dark * ta); if (k == 2) { L += fog * screen(q, s); zh = min(zh, ta); T = V = vec3(0); break; }
      sd = hole(q, k, ed); float top = k == 1 ? P.slab.w - q.y : 1e3, m = max(rim(sd, s), rim(top, s)); vec2 r = edge(k, ta); if (m < 1) L += fog * (1 - m) * face(q, k, sd, ed, v > 0, s); T *= m; float by = rim(sd, r.x), above = rim(top, r.y); V *= max(by, above); over = over || above > by; if (m < .5) zh = min(zh, ta); if (gone()) break; }
    if (over) { float tt = (P.slab.w - o.y) / d.y, top = d.y < 0 ? P.slab.w - o.y - d.y * tb : -1e3, s = spot(tb), m = rim(top, s); if (m < 1) { L += T * ((1 - m) * exp(-P.dark * tt)) * ridge(o + d * min(tt, tb), s); T *= m; if (m < .5) zh = min(zh, tt); } V *= rim(top, edge(k, tb).y); continue; }
    for (int h = 1 - k; h < 2; h++) {      // through an opening; in the second wall as far as the pane, and on from there
      bool pane = h == 0, lee = k == 1 && pane == (v < 0); float t1 = pane ? (-past(1, o.xz) - P.deep) / toward(1, d.xz) : tb; if (t1 < t0 || t1 > S) continue;
      q = o + d * t1; float s = spot(t1), w = .5 * (k == 0 ? P.size.x : P.size.y); sd = hole(q, k, ed); float m = rim(sd, s), tj = clamp(t1 - (abs(ed) - w) / max(abs(along(k, d.xz) - along(k, vec2(0))), 1e-5), max(ta, 0), t1); vec3 T0 = T;
      if (plane > t0 && plane <= tj) { float e; cut = smoothstep(0., -2.5 * soft(plane), hole(vec3(o.x + d.x * plane, 0, o.z + d.z * plane), k, e)); }      // a crest between the inner sides ends as softly as the lens draws it
      WATER(tj) cut = 1; t0 = t1;      // tj: where the ray meets an inner side
      if (m < 1) { vec2 n = k == 0 ? vec2(1, 0) : P.slab.xy, side = vec2(-n.y, n.x); vec3 r = o + d * tj; float back = past(k, r.xz); r.xz -= side * (sign(dot(d.xz, side)) * .03); thin = .3; wake = split = 0;      // the inner sides
        vec3 l = light(k == 0 ? vec2(min(r.x, -.01), r.z) : r.xz + n * ((lee ? .03 : -P.thick - .03) - back), vec2(0), 0, max(s, .05)); L += T0 * (1 - m) * exp(-P.dark * tj) * l * ((lee ? .7 : .5) * exp(-abs(r.y) * .25) * rock(vec2(back, r.y), vec2(1.5, .5), 6, 4 * s) * (r.y < 0 ? k == 0 ? 0 : P.below : 1)); if (m < .5) zh = min(zh, tj); }
      T *= m; V *= rim(sd, edge(k, t1).x); if (gone()) break;
      if (pane) { vec3 clear, bend; L += T * exp(-P.dark * t1) * glass(q, clear, bend); T *= clear; V *= clear; if (zh > t1) zh = t1; d = normalize(d + bend); o = q - d * t1; plane = d.y < 0 ? -o.y / d.y : 1e9; tb = (-past(1, o.xz) - (v < 0 ? P.thick : 0)) / toward(1, d.xz); } }
  }
  if (!gone()) WATER(S)
  z = zh * ahead;
}
