// Bars 16-18. A Gorgon's head stands upside down in the water as the foot of a column. Light needs two beats to cross her; when
// the stone is going dark, the water answers with an upright face, because its light has the longer way.
#define MEDUSA
#include "scene.glsl"
#include "shade.glsl"
layout(push_constant, scalar) uniform PC { ParamBuf b; int hdr, depth, id; PU list; HeadBuf m; } pc;

// ---- the water: it breathes, and it climbs a little where it touches the stone
float shore(vec2 p) { vec2 q = (headOf(vec3(p.x, 0, p.y)).xz - HD.shoreO) * HD.shoreS; return any(lessThan(q, vec2(0))) || any(greaterThan(q, vec2(1))) ? .1 : tex2l(HD.shore, CLAMP, q, 0).r; }
// foot: a pixel on the water, long along the view, narrow across it: a wave counts as much as is left of it after averaging over that. fine: ripples of
// centimetres. They throw the caustics; seen this flat they would only cut the mirror image into steps, so there one sees almost nothing but the slow swell
vec2 poolSlope(vec2 p, mat2 foot, float fine) {
  vec2 s = vec2(0); float t = P.matter;
  for (int i = 0; i < 6; i++) { float a = float(i) * 2.4 + .7, k = TAU / (1.9 * pow(.72, float(i))); vec2 d = vec2(cos(a), sin(a)); s += d * .0027 * exp(-.5 * sq(length(d * foot) * k * .5)) * sin(dot(p, d) * k + float(i * i) * 1.9 + t * sqrt(9.8 * k)); }
  for (int i = 0; i < 6; i++) { float a = float(i) * 1.9 + .2, l = .085 * pow(.80, float(i)), k = TAU / l; vec2 d = vec2(cos(a), sin(a)); float w = .5 + .5 * sin(dot(p, d.yx) * 3.1 + float(i) + t * .4); s += d * .0017 * fine * w * exp(-.5 * sq(length(d * foot) * k * .5)) * sin(dot(p, d) * k + float(i) * 2.2 + t * sqrt(9.8 * k + 7.3e-5 * k * k * k)); }
  return s * HD.ripple;
}
vec3 poolN(vec2 p, mat2 foot) {
  vec2 s = poolSlope(p, foot, .15); float e = shore(p);
  if (e < .03) { const float h = 1.5e-3; vec2 g = vec2(shore(p + vec2(h, 0)) - shore(p - vec2(h, 0)), shore(p + vec2(0, h)) - shore(p - vec2(0, h))) / (2 * h); float b = .85 * exp(-max(e, 0.) / .0030); s += -g * b; }          // the meniscus, 2.5 mm high
  return normalize(vec3(-s.x, 1, -s.y));
}

// ---- the marble
struct Marble { vec3 alb, n; float rough, wet; };
vec3 slopeOf(vec3 s, float f, float e) { const vec2 k = vec2(1, -1); vec3 g = vec3(0); vec3 o[4] = vec3[4](k.xyy, k.yyx, k.yxy, k.xxx); for (int i = 0; i < 4; i++) g += o[i] * tex3l(P.noise, REPEAT, s * f + o[i] * e, 0).x; return g / (4 * e); }
Marble marble(vec3 s, vec3 n, vec4 att, float open, float y, float fp) {
  Marble m; float skin = att.x, wound = att.y, flow = att.z, cav = att.w; vec4 n1 = tex3l(P.noise, REPEAT, s * 1.1 + .13, 0), n2 = tex3l(P.noise, REPEAT, s * 5.7 + .37, 0), n3 = tex3l(P.noise, REPEAT, s * vec3(3.1, .7, 3.1) + .71, 0);
  m.alb = mix(vec3(.62, .575, .505), vec3(.50, .435, .35), smoothstep(.36, .66, n1.x + .3 * (n2.x - .5))); m.alb *= mix(vec3(1), vec3(.70, .71, .74), smoothstep(.72, .92, n1.w) * .8); m.alb *= .86 + .28 * n2.y;
  m.alb = mix(m.alb, vec3(.70, .655, .58), smoothstep(.40, .16, cav) * .55);                                  // worn ridges
  float dirt = smoothstep(.52, .86, cav + (n2.x - .5) * .5) * (1 - .4 * skin) + .35 * smoothstep(.75, .3, open); m.alb *= mix(vec3(1), vec3(.34, .27, .19), sat(dirt) * .8);
  float lime = smoothstep(.25, .8, flow + (n2.y - .5) * .35); m.alb = mix(m.alb, vec3(.68, .64, .565), lime * .5); m.alb *= mix(vec3(1), vec3(.58, .50, .38), smoothstep(.10, .3, flow) * (1 - lime) * .6);
  m.alb = mix(m.alb, vec3(.70, .67, .61), smoothstep(.25, .5, wound) * smoothstep(1., .55, wound) * .5); m.alb *= 1 - .75 * smoothstep(.6, 1., wound);
  float h = y - .05 - .10 * (n1.y - .5) - .05 * (n2.x - .5), alga = smoothstep(.055, -.02, h); m.alb = mix(m.alb, vec3(.105, .115, .055) * (.6 + .8 * n2.y), alga * .82); m.alb = mix(m.alb, vec3(.60, .575, .51), exp(-sq((y - .010 - .010 * (n3.y - .5)) / .0055)) * smoothstep(.35, .6, n2.y) * .8);
  m.wet = sat(smoothstep(.17, .02, y - .16 * (n1.z - .5)) + smoothstep(.12, .42, flow + .25 * (n3.x - .5)) + .30 * smoothstep(.45, .7, n1.y)) * HD.wet;
  m.alb = mix(m.alb, pow(m.alb, vec3(1.32)) * .92, m.wet);                                                    // wet stone is darker and richer
  float amp = mix(.085, .016, m.wet) * mix(1., .55, skin); vec3 g = slopeOf(s, 9.5, .006) * amp * exp(-fp * 90.) + slopeOf(s + 3.7, 2.3, .010) * amp * .35; g = turn(g); m.n = normalize(n - (g - n * dot(g, n)));
  m.rough = mix(mix(.66, .52, skin), .19, m.wet) + .10 * (n2.x - .5); return m;
}
float ggx(vec3 n, vec3 v, vec3 l, float a, float f0) { vec3 h = normalize(v + l); float a2 = a * a, nh = sat(dot(n, h)), nv = max(dot(n, v), .04), nl = max(dot(n, l), 1e-3); return a2 / (PI * sq(nh * nh * (a2 - 1) + 1)) * .5 / (nl * sqrt(a2 + (1 - a2) * nv * nv) + nv * sqrt(a2 + (1 - a2) * nl * nl)) * (f0 + (1 - f0) * pow(1 - sat(dot(v, h)), 5.)); }
// Marmara marble is coarse: here and there the face of a crystal, 2 to 3 mm wide, throws the light straight at the eye
float crystals(vec3 s, vec3 n, vec3 h, float fp) {
  vec3 q = s * 420.; ivec3 c = ivec3(floor(q)); vec3 r = hash3(c), f = fract(q) - .5 - .3 * (hash3(c + 91) - .5); vec3 m = normalize(n + (r - .5) * 1.1);
  return smoothstep(.985, .999, dot(m, h)) * exp(-dot(f, f) * 9.) * exp(-sq(fp / .0035)) * pow(r.x, 7.);          // a few bright ones, many faint
}
vec3 still(float f) { float l = smoothstep(0., .008, f - HD.end); return l * mix(vec3(1, .55, .26), vec3(1), l); }          // what is left of the light f metres from the lamp: it ends as an ember does
#define NIGHT (vec3(.0145, .025, .044) * HD.night)       // a little sky from the well, that has always been there: what the lamp leaves dark is blue, not nothing
// light leaving her towards -d, as it was 'delay' metres ago
vec3 stone(vec3 p, vec3 n, vec3 ng, vec3 d, float delay, float fp, float jit) {
  HeadV A = HD.v.v[headI.x], B = HD.v.v[headI.y], C = HD.v.v[headI.z]; vec3 w = headW, v = -d; float bend = headBend; vec4 att = unpackUnorm4x8(A.att) * w.x + unpackUnorm4x8(B.att) * w.y + unpackUnorm4x8(C.att) * w.z, vis = unpackUnorm4x8(A.vis) * w.x + unpackUnorm4x8(B.vis) * w.y + unpackUnorm4x8(C.vis) * w.z;
  vec3 l = P.L - p; float r = length(l); l /= r; float f = r + delay; bool below = p.y < 0; vec3 c = vec3(0);
  vec3 last = waveF(P.wave, f + 2.6) - waveF(P.wave, f - .02); if (max(last.r, last.g) <= 0) last = waveF(HD.glow, f) - waveF(HD.glow, f - .02);
  Marble m = marble(headOf(p), n, att, vis.z, p.y, fp); if (!below) c = m.alb * NIGHT * vis.z * sq(.5 + .5 * dot(m.n, normalize(HD.R[0] + vec3(0, .7, 0)))); const vec3 dark = c; if (last.r < 1e-7) return c;            // no light in reach
  float a = sqrt(sq(sq(m.rough)) + min(.5 * sq(bend * fp), .10)), F0 = mix(.045, .03, m.wet), fr = fall(r); vec3 kd = m.alb * .96 / PI;
  vec3 dim = below ? .6 * (1 - fresnel(max(l.y, .02), IOR)) * exp(p.y / max(l.y * .75 + .25, .05) * vec3(9., 6.5, 7.5)) : vec3(1);
  vec3 e = waveAt(P.wave, f, .006 + fp * 1.2) * fr * dim; float nl = dot(m.n, l);
  if (nl > 0 && max(e.r, e.b) > 1e-6) {
    float V = vis.x; if (V > .004 && V < .996) { const int K = 5; mat3 S = basis(l); V = 0; for (int i = 0; i < K; i++) { float an = (float(i) + jit) * 2.39996, q = sqrt((float(i) + fract(jit * 7.13)) / float(K)) * P.srcRadius; vec3 t = P.L + S[0] * cos(an) * q + S[1] * sin(an) * q - p; float rt = length(t); if (!blocked(p + ng * 1.1e-3, t / rt, rt - .03)) V++; } V /= float(K); }
    if (V > 0) { V *= smoothstep(0., .06, dot(n, l)); c += e * V * nl * (kd * (1 - HD.gain) + ggx(m.n, v, l, a, F0) + vec3(1, .97, .92) * .9 * crystals(headOf(p), n, normalize(v + l), fp) * (1 - .7 * att.x)); } }
  c += kd * vec3(1.06, 1., .93) * HD.gain * unpack3(A.spread) * w.x * waveAt(HD.glow, f, .01) * fr * dim + kd * vec3(1.06, 1., .93) * HD.gain * (unpack3(B.spread) * w.y + unpack3(C.spread) * w.z) * waveAt(HD.glow, f, .01) * fr * dim;
  if (!below && vis.y > .01) {                          // by way of the water: from below, a little later, drawn into bright lines by the ripples
    vec3 I = vec3(P.L.x, -P.L.y, P.L.z), k = I - p; float r2 = length(k); k /= r2; float n2 = dot(m.n, k), F = fresnel(max(-k.y, 0.), IOR);
    if (n2 > 0) { vec3 e2 = waveAt(P.wave, r2 + delay, .02) * fall(r2); if (max(e2.r, e2.b) > 1e-6) { float t = p.y / -k.y; vec2 q = p.xz + k.xz * t; const float h = .004; mat2 w = mat2(h + 2 * t * P.srcRadius / r2); vec2 s0 = poolSlope(q, w, 1.), sx = poolSlope(q + vec2(h, 0), w, 1.), sz = poolSlope(q + vec2(0, h), w, 1.); float D = 2 * t; vec2 u = (sx - s0) / h * D, z = (sz - s0) / h * D; float J = abs((1 - u.x) * (1 - z.y) - u.y * z.x);
      c += e2 * vis.y * F * n2 * min(1 / max(J, .10), 5.) * (kd + ggx(m.n, v, k, a, F0)); } } }
  { vec3 s = vec3(0), F0_ = waveF(P.wave, f); float x0 = 0; for (int i = 0; i < HBINS; i++) { float x1 = hEdge(float(i) + .5); vec3 F1 = waveF(P.wave, f + x1); int j = i >> 1, b = i & 1; float g = unpackHalf2x16(A.ir[j])[b] * w.x + unpackHalf2x16(B.ir[j])[b] * w.y + unpackHalf2x16(C.ir[j])[b] * w.z; s += g * (F1 - F0_) / (x1 - x0); F0_ = F1; x0 = x1; }
    c += kd * s * fr * vec3(1.10, .97, .80) * HD.bounce * mix(.55, 1., vis.z) * (below ? dim : vec3(1)); }
  return dark + (c - dark) * still(f);
}

// ---- the mist: a front of light walks through it, the head's shadow behind it
bool lit(vec3 p, float r) { vec3 q = p - P.L; float z = dot(q, HD.mF); vec2 u = vec2(dot(q, HD.mR), dot(q, HD.mU)) / (z * HD.mTan) * .5 + .5; if (z > 0 && all(greaterThan(u, vec2(0))) && all(lessThan(u, vec2(1))) && tex2l(HD.mask, NEAREST, u, 0).r < r - .012) return false; return texcl(P.shadow, NEAREST, q / r, 0).r > r - .06; }
vec3 haze(vec3 o, vec3 d, float S, float delay, bool late, int N, float jit) {
  S = min(S, 7.); float ds = S / float(N); vec3 sum = vec3(0), FA = waveF(P.wave, length(P.L - o) + delay); float fA = length(P.L - o) + delay;
  for (int i = 0; i < N; i++) { vec3 b = o + d * ds * float(i + 1); float rb = length(P.L - b), fB = rb + delay + (late ? ds * float(i + 1) : 0.); vec3 FB = waveF(P.wave, fB), e = abs(fB - fA) > .004 ? (FB - FA) / (fB - fA) : waveAt(P.wave, .5 * (fA + fB), .006); FA = FB; fA = fB; if (max(e.r, e.b) < 1e-6) continue;
    vec3 p = o + d * ds * (float(i) + jit); float r = length(p - P.L); if (!lit(p, r)) continue; float c = dot(d, (P.L - p) / r), ph = mix(1., .75 / pow(1.25 - c, 1.5), .5); float dens = .30 + 1.5 * exp(-max(p.y, 0.) / .16) + 1.1 * (tex3l(P.noise, REPEAT, p * vec3(.33, .6, .33) + vec3(P.matter * .01, 0, 0), 0).x - .35) + .5 * (tex3l(P.noise, REPEAT, p * 1.4, 0).y - .5); if (!late) dens *= smoothstep(.2, 2.2, ds * (float(i) + jit)); sum += e * fall(r) * ph * max(dens, .02); }
  return sum * ds * P.fog / (4 * PI);
}
vec3 glint(vec3 o, vec3 d, float t, float before) { vec3 k = P.glint.xyz - o; float s = dot(k, d); if (P.glint.w <= 0 || s < 0 || s > t + .02) return vec3(0); return vec3(.88, .95, 1) * P.glint.w * exp(-sq(length(k - d * s) / ((before + s) * pxAngle * (.8 * UNIT)))); }

#include "tear.glsl"

const vec3 SHAFT = vec3(.12, .10, .08);               // the hall's column on top of her keeps in the dark: her face has the frame for itself
vec3 sight(vec3 o, vec3 d, float jit, out float z, out uint id) {
  Hit h = trace(o, d, .002, 60., 1u); float tw = d.y < -1e-6 ? -o.y / d.y : 1e9; bool pool = tw < h.t; float t = pool ? tw : h.t; vec3 L = haze(o, d, t, 0, false, 24, jit), p = o + d * t; float fp = t * pxAngle; z = h.kind == NONE && !pool ? 30. : t; id = 0u;
  { vec3 q, n; float s; bool lime; if (tearHit(o, d, t, fp, q, s, lime)) { fp = s * pxAngle; L = haze(o, d, s, 0, false, 24, jit) + tear(d, q, lime, fp, jit, n) + glint(o, d, s + .01, 0); z = lime ? s : dot(HD.tear - o, d); id = aaId(lime ? 72u : 100u + seen % 100u, tearTo(n)); return L; } }          // the whole drop is sharp
  if (!pool) { L += glint(o, d, t, 0); if (h.kind == HEAD) { id = aaId(70u, h.n); L += stone(p, h.n, h.ng, d, 0, fp, jit); } else if (h.kind == HALL) { id = aaId(1u + h.mat, h.n); L += SHAFT * shade(h, p, d, 0, fp); } return L; }
  vec2 v = normalize(d.xz); vec3 n = poolN(p.xz, mat2(v * fp / max(-d.y, .02), vec2(-v.y, v.x) * fp)); if (dot(n, d) > -.004) n = normalize(n - d * (dot(n, d) + .01)); float F = fresnel(-dot(n, d), IOR); vec3 r = reflect(d, n); r.y = max(r.y, .002); r = normalize(r); id = aaId(90u, n);
  vec3 a = p + vec3(0, 4e-4, 0); Hit g = trace(a, r, 0, 60., 1u); vec3 q = a + r * g.t; float fq = (t + g.t) * pxAngle; L += F * exp(-t * .13) * haze(a, r, g.t, 0, true, 14, jit); if (g.kind != NONE) { z = t + g.t; id = aaId(g.kind == HEAD ? 91u : 92u, g.n); }
  if (g.kind == HEAD) L += F * stone(q, g.n, g.ng, r, g.t, fq, jit); else if (g.kind == HALL) L += F * SHAFT * shade(g, q, r, g.t, fq); 
  // under the surface: a hand's breadth of dark stone, and murky water with the light in it
  vec3 u = refract(d, n, 1 / IOR); Hit b = trace(p - vec3(0, 4e-4, 0), u, 0, .6, 1u); const vec3 X = vec3(9., 6.5, 7.5); if (b.kind == HEAD) L += (1 - F) * exp(-b.t * X) * stone(p + u * b.t, b.n, b.ng, u, b.t * IOR, fp, jit);
  { vec3 l = P.L - p; float rl = length(l); l /= rl; vec3 e = waveAt(P.wave, rl + .02, .03) * fall(rl); if (max(e.r, e.b) > 1e-6 && lit(p + vec3(0, .004, 0), rl)) L += (1 - F) * e * (1 - fresnel(l.y, IOR)) * vec3(.0016, .0018, .0010) * (1 - exp(-min(b.t, .6) * X)); }
  return L;
}
void aaSetup() { P = pc.b.p; HD = pc.m.h; pxAngle = 2 * P.ty / P.h; SH = Shape(2.4625, -.050, .022, .010); tearK = tearOf(normalize(HD.tear - P.L)); }
vec3 sampleAt(vec2 px, float rnd, out float z, out uint id) { vec2 q = px / vec2(P.w, P.h) * 2 - 1; vec3 dir = P.fwd + P.right * q.x * P.tx - P.up * q.y * P.ty; float l = length(dir); vec3 c = sight(P.pos, dir / l, rnd, z, id); z = min(z, 3.2) / l; return c; }          // behind her there is only mist: for the lens it is as far as the stone
#define AA_FRAME P.frame
#define AA_SHOW (P.spare != 0)
#define AA_W P.w
#define AA_H P.h
#define AA_HDR pc.hdr
#define AA_DEPTH pc.depth
#define AA_ID pc.id
#define AA_LIST pc.list
#define AA_EXPOSURE P.exposure
#include "aa.glsl"
