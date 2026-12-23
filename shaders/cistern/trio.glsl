// Three lasers in one drop of water (src/cistern/trio.*). Millimetres; the drop is a ball round the origin; the three stars share the x axis.
// Nothing is marched but the white ball: a pulse on a straight piece of its way is a Gaussian across times what the laser emitted along it, and what a camera ray
// collects of it has a closed form. The camera ray itself goes into the water and through its inner reflections, so every pulse has its mirror images in the wall.
#define NO_MAIN
#define aaSetup dropSetup                                // the names that aa.glsl calls are ours
#define sampleAt dropSample
#include "drop_in.glsl"
#undef aaSetup
#undef sampleAt
#include "gobo.glsl"
#include "lamps.glsl"
struct Beam { vec3 p; float s; vec3 d; float len; vec3 e; float n; vec3 t; int hue; vec3 wt, ws; };        // as in trio.h
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer Beams { Beam v[]; };
struct Thread { vec3 p; float s; vec3 d; float w; }; const int TH = 24;
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer Threads { Thread v[]; };
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer List { int v[]; };
struct TrioP {
  vec3 pos, fwd, right, up; float tx, ty; int w, h, frame; float R, n; Beams beams; Threads threads; List list; int nIn, nOut, nHit; Wave pulse; float s0; float core, fine, halo, haloR, ball, wall, spot; vec3 cold, front; float front1, step1, shell, glint, born; vec3 squash; float flat_;
  int field, dye; float x0, r1, texel, white; vec3 grown; float meet; vec4 bead[8]; float lit[8]; float focus, lens, water, mist, exposure, roll, veil, wisp, dust, twist, inner, outer;
  vec3 ax[3]; int env; float hall, blur; vec3 mouth; vec4 lamp[3]; float lampSize; int under; float over, underGain, spray; vec4 hue;          // the splash's hall behind the drop: this scene's axes in it, its map (crown_env.comp), brightness, blur of the lens, light of the well's mouth; the lamps; the picture that this one takes the place of
};
layout(buffer_reference, scalar, buffer_reference_align = 8) readonly buffer TrioBuf { TrioP t; };
TrioP Q;
vec3 toBall(vec3 v) { return v + Q.squash * (Q.flat_ * dot(Q.squash, v)); }          // the drop is a little flat along one axis; everything is worked out in a space where it is a ball
vec3 toWorld(vec3 v) { return v - Q.squash * (Q.flat_ / (1 + Q.flat_) * dot(Q.squash, v)); }
void aaSetup() {
  Q = TrioBuf(uint64_t(pc.b)).t; P.pos = toBall(Q.pos); P.fwd = Q.fwd; P.right = Q.right; P.up = Q.up; P.tx = Q.tx; P.ty = Q.ty; P.w = Q.w; P.h = Q.h; P.frame = Q.frame; P.sh = Shape(Q.R, 0, 0, 0); SH = P.sh; P.n = Q.n; P.field = Q.field; P.x0 = Q.x0; P.r1 = Q.r1; P.texel = Q.texel;
  P.focus = Q.focus; P.lens = Q.lens; P.water = Q.water; P.mist = Q.mist; P.exposure = Q.exposure; P.roll = Q.roll; P.veil = Q.veil; P.wisp = Q.wisp; P.dust = Q.dust; P.twist = Q.twist; P.inner = Q.inner; P.outer = Q.outer; P.dye = Q.dye; P.bmax = 1e9; pxAngle = 2 * P.ty / P.h;
}
float erf1(float x) { float a = abs(x), t = 1 / (1 + .47047 * a), y = 1 - t * (.3480242 + t * (-.0958798 + t * .7478556)) * exp(-a * a); return x < 0 ? -y : y; }
float shone(int hue, float f0, float f1) { float m = .5 * (f0 + f1), w = max(f1 - f0, .012); return waveMean(Q.pulse, m - .5 * w + Q.s0, m + .5 * w + Q.s0)[hue & 3]; }          // what laser 'hue' emitted, between two optical lengths
vec3 hot(vec3 e, float s) { return e * s + max(e.r, max(e.g, e.b)) * .16 * s * s; }          // where it is strongest, at the tip, a pulse is nearly white
float mist1 = 1.6, soft = .02; float near1(Beam b, float l) { return exp(-sq((length(b.p + b.d * l) - Q.R) / mist1)) * ((b.hue & 8) != 0 ? smoothstep(0., .35, l) : 1.); }          // the mist is only around the drop; seen through the drop it is thinner still, or a pulse that is yet to come would be a smudge there
// What the pulses in the water or in the air send along the ray from o to o + d S. far, k: as in march(). The list holds the pieces that shine at this moment: first those in the water, then those in the air, then the walls hit lately
vec3 beams(vec3 o, vec3 d, float S, float far, float k, bool air) {
  vec3 L = vec3(0); const float H = sq(Q.haloR); const int i0 = air ? Q.nIn : 0, i1 = air ? Q.nIn + Q.nOut : Q.nIn;
  for (int i = i0; i < i1; i++) {
    int id = Q.list.v[i]; Beam b = Q.beams.v[id]; vec3 w = o - b.p; float c = dot(d, b.d), wl = dot(w, b.d), t = clamp((c * wl - dot(w, d)) / max(1 - c * c, 1e-6), 0., S), l = clamp(wl + c * t, 0., b.len); vec3 g = w + d * t - b.d * l; float blur2 = sq(foot(t, far, k)) * .07;
    float vt = b.wt.x + l * (b.wt.y + l * b.wt.z) + blur2, vs = b.ws.x + l * (b.ws.y + l * b.ws.z) + blur2; if (dot(g, g) > 12 * (max(vt, vs) + H)) continue;
    vec3 s = cross(b.d, b.t); bool near = false; float p0 = dot(w, b.t), p1 = dot(d, b.t), r0 = dot(w, s), r1 = dot(d, s);
    for (int h = 0; h < 2; h++) {                        // the beam itself, and the light the water has scattered once more around it
      float A = 1 / (vt + h * H), B = 1 / (vs + h * H), al = max(p1 * p1 * A + r1 * r1 * B, 1e-6), be = p0 * p1 * A + r0 * r1 * B, x = p0 * p0 * A + r0 * r0 * B - be * be / al; if (x > 24) continue; float ts = -be / al, sg = 1 / sqrt(al);
      float I = exp(-.5 * x) * sqrt(A * B) * sg * .19947 * (erf1((S - ts) / (1.41421 * sg)) - erf1(-ts / (1.41421 * sg))), la = wl + c * clamp(ts - 1.25 * sg, 0., S), lb = wl + c * clamp(ts + 1.25 * sg, 0., S); if (I <= 0) continue;
      float lo = min(la, lb), hi = max(la, lb); if (air || b.hue > 3) { float full = max(hi - lo, .01); lo = max(lo, 0.); hi = min(hi, b.len); if (hi <= lo) continue; I *= min((hi - lo) / full, 1.) * (air ? near1(b, lo) : 1.); }          // outside, and where the three meet, a piece ends in the open
      float lag = h == 0 ? 0. : x * H * 1.6 + .02;          // scattered light comes later the farther out it is, so the pulse has the shape of a bullet
      L += b.e * (I * (h == 0 ? Q.core : Q.halo) * shone(b.hue, b.s + b.n * lo + lag, b.s + b.n * hi + lag)); if (h == 0) near = true; }
    if (near) for (int j = id * TH; j < id * TH + TH; j++) {      // its fine rays, each a thread of light with a front of its own
      Thread f = Q.threads.v[j]; vec3 u = o - f.p; float a = dot(d, f.d), q = max(1 - a * a, 1e-4), uf = dot(u, f.d), ts = (a * uf - dot(u, d)) / q; if (ts < 0 || ts > S) continue; float m = uf + a * ts; if (m < 0 && air || m > b.len + .02) continue; float fade = air ? near1(b, m) : 1.;
      vec3 r = u + d * ts - f.d * m; float v = sq(.0012 + .0016 * fract(f.w * 7.7)) + soft * min(vt, vs) + blur2; float x = dot(r, r) / v; if (x > 20) continue; L += hot(b.e, shone(b.hue, f.s + b.n * m, f.s + b.n * m)) * (fade * f.w * Q.fine * exp(-.5 * x) / (sqrt(TAU * v * q) * TH)); }
  }
  return L;
}
// Every hit sends a ball of its colour through the water: light that the wall scatters. It has the signature of all light here: a sharp front, nearly white, and a coloured envelope that falls off behind
// it. Where two balls grow through each other their colours add up. The brightness inside is exp((rho - r) / l), a shell; along a ray that is Dawson's integral, also when the ray ends in the middle of
// it, and the mean over the shutter is a difference of two such integrals: nothing is stepped
float dawson2(float u) { return 2 * sqrt(u) * (1 + u * (.142241 + u * (.030063 + u * .015636))) / (1 + u * (.800310 + u * (.335260 + u * (.041985 + u * .031271)))); }          // 2 D(sqrt u), Filobello-Nino and others 2019
float shell1(float c, float b, float r, float l) { float q = sqrt(b * b + c * c), m = min(q, r), e = r > b ? exp((m - r) / l) * m * sqrt(l / (m + b)) * dawson2(max(m - b, 0.) / l) : 0.; return c < 0 ? -e : e; }          // from the ray's nearest point to c
float solid1(float c0, float c1, float b, float r) { float h = sqrt(max(r * r - b * b, 0.)); return clamp(c1, -h, h) - clamp(c0, -h, h); }
float shellMean(float c0, float c1, float b, float r0, float r1, float l) { return l / (r1 - r0) * max(solid1(c0, c1, b, r1) - solid1(c0, c1, b, r0) - shell1(c1, b, r1, l) + shell1(c0, b, r1, l) + shell1(c1, b, r0, l) - shell1(c0, b, r0, l), 0.); }
vec3 balls(vec3 o, vec3 d, float S, float far, float k) {
  vec3 L = vec3(0), A = L; float white = 0; for (int i = Q.nIn + Q.nOut; i < Q.nIn + Q.nOut + Q.nHit; i++) { Beam b = Q.beams.v[Q.list.v[i]]; float r = (Q.front[b.hue & 3] - b.s) / b.n; if (b.hue > 3 || r <= 0 || r > 2.4 * Q.R) continue; vec3 w = o - b.p; float m = -dot(w, d), b2 = dot(w, w) - m * m, r1 = r + .5 * Q.step1, r0 = max(r - .5 * Q.step1, 0.), h = sqrt(max(b2, 1e-6)); if (h > r1) continue;
    float x = min(h / r, 1.), line = Q.front1 * pow(x, 10.) * shellMean(-m, S - m, h, r0, r1, .006), body = .75 * shellMean(-m, S - m, h, r0, r1, .2), e = max(b.e.r, max(b.e.g, b.e.b)), g = exp(-sq(r / 2.)) * mix(.05, 1., x * x * x * x);          // laser light is polarised: most of it is scattered to the sides, so one sees the outline of the ball
    L += b.e * ((line + body) * g); A[b.hue & 3] += (line + body) * g * e; white += .18 * line * g * e; }
  return Q.ball * (L + white + (4.8 * A.r * A.g / (A.r + A.g + 1e-6) * vec3(1, .92, 0) + 3.5 * A.g * A.b / (A.g + A.b + 1e-6) * vec3(0, .9, 1) + 3.5 * A.b * A.r / (A.b + A.r + 1e-6) * vec3(1, 0, .85))); }          // two colours together shine a little more than their sum, or yellow would look brown on black
vec3 wall(vec3 p, float size) {                          // where a pulse meets the wall, the wall lights up
  vec3 L = vec3(0); float v = sq(Q.spot) + sq(size) * .07; for (int i = Q.nIn + Q.nOut; i < Q.nIn + Q.nOut + Q.nHit; i++) { Beam b = Q.beams.v[Q.list.v[i]]; vec3 g = p - b.p; float x = dot(g, g) / v; if (x < 40) L += b.e * ((exp(-.5 * x) + .06 * exp(-.08 * x)) * shone(b.hue, b.s - .02, b.s + .02)); } return L * Q.wall / (TAU * v); }
// The room round the drop is black but for three cold lights: two strips behind it, left and right, which only graze its edge, and a large soft window over the lens's shoulder, which shows how it is curved
// Behind them the hall in which the splash stands, as the splash's own pictures show it (envAt() in crown_field.glsl), and the three lamps. wide: the ray's own spread; the pool is a mirror
vec3 hallAt(vec3 d, float ang) { float lod = log2(ang / sqrt(hemiO(d)) * float(textureSize(T2[Q.env], 0).x)), h = 1 - d.y, w = max(ang, .006); vec3 e = tex2l(Q.env, CLAMP, hemiE(d), lod).rgb; return mix(vec3(lum(e)), e, Q.hue.w) * Q.hue.rgb * Q.hall + Q.mouth * exp(-pow(2 * h / (sq(.041) + w * w), 2.)) * sq(.041) / (sq(.041) + w * w); }
vec3 behind(vec3 o, vec3 d, float wide, bool first) {   // first: seen past the drop, so through the lens far out of focus
  vec3 L = vec3(0); for (int i = 0; i < 3; i++) L += lampDisc(i, toBall(Q.lamp[i].xyz) - o, d, Q.lamp[i].w, Q.lampSize, wide, P.right, P.up); if (Q.env < 0) return L;
  vec3 w = normalize(toWorld(d)); w = Q.ax[0] * w.x + Q.ax[1] * w.y + Q.ax[2] * w.z; float k = 1; if (w.y < 0) { k = fresnel(-w.y, P.n); w.y = -w.y; } if (!first) return L + hallAt(normalize(vec3(w.x, max(w.y, 1e-3), w.z)), max(Q.blur * .25, wide)) * k; float s = max(Q.blur, wide); vec3 a = normalize(cross(w, vec3(.31, .17, .93))), b = cross(w, a), H = vec3(0);
  for (int i = 0; i < 7; i++) { float r = sqrt((float(i) + .5) / 7) * s * 1.2, t = float(i) * 2.39996; vec3 q = w + (a * cos(t) + b * sin(t)) * r; H += hallAt(normalize(vec3(q.x, max(q.y, 1e-3), q.z)), s * .9); } return L + H * (k / 7); }
vec3 sky(vec3 o, vec3 d, bool mirror) {
  float a = dot(d, P.fwd), x = dot(d, P.right), y = dot(d, P.up), L = 0;
  if (mirror && a > 0) { float az = abs(x) / a; L = smoothstep(.02, .12, az) * smoothstep(.42, .14, az) * smoothstep(.95, .1, abs(y - (x < 0 ? .25 : -.2)) / .9) * (x < 0 ? 1. : .4); }
  if (a < -.05) { vec2 u = vec2(x, y) / -a - vec2(-1.1, .95); L += 1.1 * smoothstep(1., .5, abs(u.x) / .62) * smoothstep(1., .5, abs(u.y) / .72) * (.8 + .5 * u.y); } return Q.cold * L + behind(o, d, footA, false); }
vec3 outline(vec3 o, vec3 d, float S) {                 // the white ball on its first way through the water has the closed form of the coloured ones; red runs ahead, blue comes last
  vec3 L = vec3(0), w = o - vec3(Q.meet, 0, 0); float m = -dot(w, d), h = sqrt(max(dot(w, w) - m * m, 1e-6)); if (Q.grown.x <= 0 || Q.grown.z - .5 > Q.R * 1.8 || h > Q.grown.x + .5 * Q.step1) return L;
  for (int i = 0; i < 3; i++) { float r = Q.grown[i], r1 = max(r + .5 * Q.step1, .002), r0 = max(r - .5 * Q.step1, 0.), x = min(h / max(r, .01), 1.); L[i] = (Q.front1 * pow(x, 10.) * shellMean(-m, S - m, h, r0, r1, .006) + .25 * shellMean(-m, S - m, h, r0, r1, .07)) * mix(.05, 1., x * x * x * x) / (r * r + .12); } return L * Q.shell; }
vec3 white(vec3 o, vec3 d, float S, float far, float k, bool wet, bool deep) {
  if (Q.white <= 0) return vec3(0); float reach = Q.grown.x * (wet ? 1. : 1.38) + .12; vec3 w = o - vec3(Q.meet, 0, 0); float m = -dot(w, d), h = reach * reach - dot(w, w) + m * m; if (h <= 0) return vec3(0); float t0 = max(m - sqrt(h), 0.), t1 = min(m + sqrt(h), S); if (t1 <= t0) return vec3(0);          // no light is farther from the point yet
  vec3 W = veil(o, d, S, far, k, wet) * Q.born, p; float t; if (veilAt(o, d, S, t, p) > 0) W *= .35 + 1.3 * sq(.5 + .5 * sin(p.x * 2.3 + 1.4 * sin(p.y * 1.9 + .7)) * cos(p.y * 1.6 - 1.1 * sin(p.x * 1.5 + 2.)));          // the sediment lies unevenly
  if (wet) return deep ? W + P.water * march(o + d * t0, d, t1 - t0, far + t0 * k, k) + outline(o, d, S) : W;
  float A = dot(d.yz, d.yz), B = dot(o.yz, d.yz), C = dot(o.yz, o.yz) - sq(P.r1), D = B * B - A * C; if (D <= 0) return W; float x0 = (P.x0 - o.x) / d.x, x1 = (P.x0 + 2 * P.r1 - o.x) / d.x; t0 = max(max(t0, (-B - sqrt(D)) / A), min(x0, x1)); t1 = min(min(t1, (-B + sqrt(D)) / A), max(x0, x1));
  return t1 > t0 ? W + P.mist * march(o + d * t0, d, t1 - t0, far + t0, 1) : W; }
vec3 air(vec3 o, vec3 d, float S, float far) { return beams(o, d, S, far, 1, true) + white(o, d, S, far, 1, false, true); }
#ifndef TRIO_DUST
vec3 drop(vec3 o, vec3 d, float far, int bounces, inout uint id) {          // what comes along a ray that starts in the air: the pulses there, the big drop, everything in it
  float T = 1, R = Q.R, b = dot(o, d), D = b * b - dot(o, o) + R * R, a = -b - sqrt(max(D, 0.)); if (D <= 0 || a < 0) return air(o, d, 60, far) + behind(o, d, footA, far == 0);
  vec3 L = air(o, d, a, far), n = normalize(o + d * a); o = n * R; far += a; float ci = max(-dot(n, d), 1e-3), ct = sqrt(1 - (1 - ci * ci) / sq(P.n)), F = fresnel(ci, P.n); id = aaId(1u, n);
  { vec3 r = reflect(d, n); widen(a, ci, 1, 2); soft = 1; L += F * (sky(o, r, true) + air(o, r, 60, far)); footW = 0; footA = pxAngle; } widen(a, ci, ci / (P.n * ct), abs(1 - ci / (P.n * ct))); T = 1 - F; float all = T; L += T * wall(o, foot(0, far, 1)); d = refract(d, n, 1 / P.n);
  for (int k = 0; k < bounces; k++) {                    // in a ball every inner reflection has the same angle; those too weak to matter fade before they are left out. Every point is put back on the ball and every direction to length 1: without that the errors grow sixfold with each turn, and rays near the edge end as black dots
    float S = -2 * dot(o, d); soft = .02 + .05 * float(k); L += T * (beams(o, d, S, far, 1 / P.n, false) + balls(o, d, S, far, 1 / P.n) + (k > 0 ? .3 : 1.) * white(o, d, S, far, 1 / P.n, true, k < 2)); n = normalize(o + d * S); o = n * R; far += S / P.n; L += T * wall(o, foot(0, far, 1)); vec3 e = refract(d, -n, P.n); float w0 = footW, a0 = footA;
    if (T * (1 - F) > .01) { widen(S, ct, P.n * ct / ci, abs(P.n * ct / ci - 1)); mist1 = .9; soft = .3; L += T * (1 - F) * (sky(o, e, false) + (k < 2 ? air(o, e, 60, far) : vec3(0))); mist1 = 1.6; footW = w0; footA = a0; }
    widen(S, ct, 1, 2); all *= F; T = all * smoothstep(.002, .01, all); if (T <= 0) break; d = normalize(reflect(d, -n)); }
  soft = .02; return L;
}
// The big drop as the lens sees it. Where its edge runs through a pixel, what lies a pixel inside the edge and what lies behind the drop are mixed by the share each has of the pixel: right at the edge the water
// changes so fast that single rays would draw a dotted line
vec3 seen(vec3 o, vec3 d, inout uint id) {
  float l = length(o), b = -dot(o, d), px = pxAngle * b, x = (Q.R - sqrt(max(l * l - b * b, 0.))) / px; if (b < 0 || abs(x) >= 1) return drop(o, d, 0, 6, id);
  vec3 past = air(o, d, 60, 0) + behind(o, d, footA, true), u = o / -l; float s = (Q.R - px) / l; return mix(past, drop(o, u * sqrt(1 - s * s) + normalize(d - u * dot(d, u)) * s, 0, 6, id), smoothstep(-1., 1., x)); }
int beadAt(vec3 o, vec3 d, float t1, out float t) {      // the nearest of the small drops on the way
  int hit = -1; t = t1; for (int i = 0; i < 8; i++) { vec3 w = o - Q.bead[i].xyz; float b = dot(w, d), D = b * b - dot(w, w) + sq(Q.bead[i].w); if (D <= 0) continue; float x = -b - sqrt(D); if (x > 0 && x < t) { t = x; hit = i; } } return hit; }
vec3 bead(int i, vec3 o, vec3 d, float t, out vec3 n) {  // a small drop shows the whole scene, upside down; when the white light passes it, it gathers it to a spark
  vec3 C = Q.bead[i].xyz; float r = Q.bead[i].w; vec3 p = o + d * t; n = (p - C) / r; float ci = max(-dot(n, d), 1e-3), F = fresnel(ci, P.n); vec3 e = refract(d, n, 1 / P.n), q = p - e * (2 * r * dot(n, e)), m = (q - C) / r, x = refract(e, -m, P.n), u = normalize(C - vec3(Q.meet, 0, 0)), L = F * sky(p, reflect(d, n), true); uint id;
  widen(t, ci, 1, 2 * Q.R / r * .5); L += sq(1 - F) * drop(q, x, t, 2, id);
  if (Q.lit[i] > 1e-4) { vec3 f = C + u * r * .92, h = normalize(-u - d); vec3 g = cross(f - p, e); float spark = exp(-dot(g, g) / sq(.10 * r)), mirror = exp(-(1 - dot(n, h)) / .0012); L += Q.glint * Q.lit[i] * vec3(.92, .97, 1.) * (sq(1 - F) * (160 * spark + .7 * pow(.5 + .5 * dot(m, u), 3.)) + 60 * mirror); }
  return L; }
vec3 sampleAt(vec2 px, float rnd, out float z, out uint id) {
  footW = 0; footA = pxAngle; dither = rnd; vec2 q = px / vec2(P.w, P.h) * 2 - 1; vec3 o = P.pos, d = normalize(toBall(P.fwd + P.right * q.x * P.tx - P.up * q.y * P.ty)), n; z = length(o); id = 0u; float b = dot(o, d), D = b * b - dot(o, o) + sq(Q.R), t; int i = beadAt(o, d, D > 0 ? -b - sqrt(D) : 60, t);
  vec3 L = vec3(0); if (i < 0 || Q.spray < 1) L = seen(o, d, id); if (i >= 0 && Q.spray > 0) { footW = 0; footA = pxAngle; L = mix(L, air(o, d, t, 0) + bead(i, o, d, t, n), Q.spray); id = aaId(uint(2 + i), n); } L = shoulder(L);          // the small drops come out of the dark once the big one has our eye
  return Q.under < 0 ? L : mix(tex2l(Q.under, CLAMP, px / vec2(textureSize(T2[Q.under], 0)), 0).rgb * Q.underGain, L, Q.over); }
#define AA_FRAME P.frame
#define AA_W P.w
#define AA_H P.h
#define AA_HDR pc.hdr
#define AA_DEPTH pc.depth
#define AA_ID pc.id
#define AA_LIST pc.list
#define AA_EXPOSURE P.exposure
#define AA_MORE (Q.under >= 0 || Q.spray < 1 ? 5 : 2)          // the drop's edge before the bright hall
#include "aa.glsl"
#endif
