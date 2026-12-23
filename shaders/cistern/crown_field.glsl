// What all shaders of the crown's macro picture share: parameters, light field, mist. The light in the water and in the mist
// comes from the light field baked for the frozen state (crown_light.comp): where there is light, and how long its
// way there was. What the source emitted that long ago is looked up exactly, so fronts are sharp at any magnification.
#include "scene.glsl"
#include "gobo.glsl"
#include "crown_mesh.glsl"
struct Macro {
  vec3 pos, fwd, right, up; float tx, ty; vec3 L; float box; Wave wave, bowWave; CVBuf cv; IdxBuf ci; vec3 lo; float cell; ivec3 dim; int tlas;
  int light, path, light2, path2, air, env, noise, w, h, frame, show; float mist, milk, bite, echo, srcR, srcGain, exposure, envGain, envBlur, phase, falloff, near, far, lit;          // lit: how far the first light has come
  vec4 ball; int bow; float bowMilk, bowMist, bowBite, bowNear, bowFar; vec3 sky; vec4 glint; float silk; vec2 lens; vec4 hue; vec2 skin; float pure, body, gloss; vec4 strip, lamp[3]; float lampSize; vec4 falls; float halo;          // falls: a second round drop, centre and radius (0: none); halo: 1: the mist that a lamp in moving water lights up is a ball round it, so that the hall behind it stays cold; 0: it lies over the pool alone. The drop that makes the rainbow: centre, radius (0: none), its table (src/cistern/crown_bow.h), and how much water and air scatter there; sky: light of the well's mouth, straight above; glint: the call, one point; silk: how streaky the water is; lens: aperture (metres) and 1 / distance of focus; hue: tint and saturation of the hall; skin: brightness and thickness (metres) of the front's own edge in the mist; in the water it is weak, because the wall stands around the lamp like a sphere and would light up all at once; pure: chroma of the rainbow; body: chroma of the light that hangs in the water, which has no colour of its own; gloss: brightness of the hall in mirrors; strip: a narrow cold light that only outer reflections show: direction (x, z), sine of its half width, brightness
};
layout(buffer_reference, scalar, buffer_reference_align = 8) readonly buffer MacroBuf { Macro m; };
Macro M; float pxA;

vec3 envAt(vec3 d, float ang) { d.y = max(d.y, 0.); float lod = log2(max(ang, 1e-6) / sqrt(hemiO(d)) * float(textureSize(T2[M.env], 0).x)); float h = 1 - d.y, w = max(ang, .006); vec3 e = tex2l(M.env, CLAMP, hemiE(d), lod).rgb; return mix(vec3(lum(e)), e, M.hue.w) * M.hue.rgb * M.envGain + M.sky * exp(-pow(2 * h / (sq(.041) + w * w), 2.)) * sq(.041) / (sq(.041) + w * w); }      // the well's mouth is 2.4 degrees in radius
// How much of the light at distance r from the source reaches the eye: phase function and a fall-off that is slower than the real one, so that near and far fit on film
vec3 paler(vec3 e, float k) { return mix(lum(e) * vec3(1, max(1 + .5 * (.62 - e.g / max(e.r, 1e-9)), .98), .85), e, k); }          // towards champagne, not towards grey: on film a pale orange turns pink, so the redder the light, the greener the pale end
float edge(vec3 p) { return smoothstep(.0505, .030, length(p.xz)); }                  // the light field ends in a circle, not in the corners of its box
float reach(vec3 v, float r, vec3 d, bool water) { float g = water ? .35 : M.phase, x = 1 + g * g + 2 * g * dot(v, d) / r; return (1 - g * g) / (x * sqrt(x)) / (4 * PI) * pow(max(r, 1e-3) / .025, -M.falloff) * 1600; }
float haze(vec3 p) { return (.55 + .9 * tex3l(M.noise, REPEAT, p * 21., 0).x) * smoothstep(.050, .034, max(length(p.xz), p.y + .006)) * M.mist; }
// The water isn't mixed evenly: threads that run up the sheet and out along the rim, clouds in the pool below
float silk(vec3 p) { float r = length(p.xz), k = smoothstep(-.001, .004, p.y); vec3 q = mix(p * 38., vec3(p.x / max(r, .004) * 1.1, p.y * 9. + r * 14., p.z / max(r, .004) * 1.1), k); vec4 n = tex3l(M.noise, REPEAT, q, 0); return mix(.55, mix(1., .30 + 1.9 * smoothstep(.30, .72, n.x * .75 + n.y * .25), M.silk), k); }
// The light field at p, times what the source emitted when that light left. r0, r1: distance to the source at both ends of the step whose middle is p; late: by how much older than now the field is seen
vec3 field(int light, int path, vec3 q, float lod, float f0, float f1, float bite, float skin, float body) {
  float a = min(f0, f1), b = max(f0, f1); if (a > M.lit) return vec3(0); vec2 h = tex3l(path, CLAMP, q, max(lod - 1, 0.)).rg * 1e-3; float lo = a + h.x - h.y, up = b + h.x + h.y; vec3 l = tex3l(light, CLAMP, q, lod).rgb, e = lo > M.lit ? vec3(0) : waveAt(M.wave, .5 * (lo + up), up - lo);
  if (bite > 0) l *= pow(min((l.r + l.g + l.b) * (1. / 3), 30.), bite);
  if (skin * M.skin.x > 0) { b = max(b, a + 1e-6); e += vec3(1, .85, .62) * (skin * M.skin.x * M.skin.y * (exp((min(b, M.lit) - M.lit) / M.skin.y) - exp((a - M.lit) / M.skin.y)) / (b - a)); }          // the edge of the front came straight from the lamp
  if (body < 1) e = paler(e, mix(body, 1., smoothstep(1.5, 5., lum(l))));          // pale where it only hangs, the lamp's own colour in the caustic lines
  return l * e;
}
bool span(vec3 o, vec3 d, float S, out float t0, out float t1) {                 // part of a ray inside the light field and inside the sphere that light has reached
  vec3 a = (M.lo - o) / d, b = (M.lo + vec3(M.dim) * M.cell - o) / d, m0 = min(a, b), m1 = max(a, b); t0 = max(max(m0.x, max(m0.y, m0.z)), 0.); t1 = min(min(m1.x, min(m1.y, m1.z)), S);
  vec3 v = o - M.L; float h = dot(v, d), D = h * h - dot(v, v) + M.lit * M.lit; if (D <= 0) return false; D = sqrt(D); t0 = max(t0, -h - D); t1 = min(t1, -h + D); return t1 > t0; }
// Light scattered towards the eye between o and o + d * S; late: how old the light field is at o, in metres of light, slope: by how much it gets older per metre; most: steps
vec3 glow(vec3 o, vec3 d, float S, float late, float slope, bool water, float jit, int most) {
  if (M.light < 0) {                                   // moving water has no baked field: light that spreads as if there were no surfaces, in closed form
    vec3 v = o - M.L; float h = dot(v, d), b = sqrt(max(dot(v, v) - h * h, sq(M.srcR))), k = water ? M.milk * (asinh((h + S) / b) - asinh(h / b)) / .010 : M.mist * (atan((h + S) / b) - atan(h / b)) / b; if (water) { vec3 p = o + d * clamp(-h, 0, S); k *= mix(1., silk(p), smoothstep(.008, .016, length(p.xz))); } vec3 e = waveAt(M.wave, length(v + d * .5 * S), .001) * k;
    if (!water && M.halo > 0) { const float R = .055; float w = sqrt(max(R * R - b * b, 0.)); e = mix(e, waveAt(M.wave, length(v + d * clamp(-h, 0., S)), .001) * M.mist * (atan((h + clamp(w - h, 0., S)) / b) - atan((h + clamp(-w - h, 0., S)) / b)) / b * smoothstep(R, .3 * R, b), M.halo); }
    return (water ? paler(e, M.body) : e) * .02;      // in water it falls with 1 / r instead of 1 / r^2 (equal at 10 mm), so that the drop around the lamp and the jet below it fit on film; threads in the walls of crown and cavity, none in the jet
  }
  float t0, t1; if (!span(o, d, S, t0, t1)) return vec3(0); float len = t1 - t0; int N = clamp(int(ceil(len / (water ? .0006 : .006))), 1, most); float ds = len / N, lod = max(log2(ds / M.cell) - (water ? .8 : 1.2), 0.), s0 = t0, r0 = length(o + d * t0 - M.L), g0 = reach(o + d * t0 - M.L, r0, d, water); vec3 sum = vec3(0), inv = 1 / (vec3(M.dim) * M.cell);
  for (int i = 0; i < N; i++) { float s1 = t0 + ds * (i + 1); vec3 p = o + d * mix(s0, s1, jit), v = o + d * .5 * (s0 + s1) - M.L, v1 = o + d * s1 - M.L; float r1 = length(v1), g1 = reach(v1, r1, d, water), g = (g0 + 4 * reach(v, length(v), d, water) + g1) / 6;          // the steep fall-off is integrated, only the light field is sampled at random places
    vec3 e = field(M.light, M.path, (p - M.lo) * inv, lod, r0 + late + s0 * slope, r1 + late + s1 * slope, M.bite, water ? .12 : 1., water ? M.body : 1.); if (e.r > 0) sum += e * g * (water ? edge(p) * silk(p) : haze(p)); r0 = r1; s0 = s1; g0 = g1; }
  if (water) { int E = min(N, 4); float de = len / E; for (int i = 0; i < E; i++) { float s1 = t0 + de * i; vec3 p = o + d * (s1 + de * jit), v = p - M.L; float r = length(v);          // the echo is smoother
    sum += field(M.light2, M.path2, (p - M.lo) * inv, max(log2(de / M.cell) - 1, 0.), r + late + s1 * slope, r + late + (s1 + de) * slope, 0, 0, M.body) * reach(v, r, d, true) * edge(p) * M.echo * N / E; } }
  return sum * ds * (water ? M.milk : 1.);
}
float airS(float k) { return mix(M.near, M.far, k * k * (.4 * k + .6)); }          // distance of a slice of the camera's grid of mist, k in 0..1; and back
float airK(float t) { float y = sat((t - M.near) / (M.far - M.near)), k = sqrt(y); for (int i = 0; i < 3; i++) k -= (k * k * (.4 * k + .6) - y) / max(1.2 * k * k + 1.2 * k, 1e-3); return k; }
// Light in and around the round drop, summed along a ray. inside: the ray runs in the drop; N: steps; fine: how long they are near the drop, in radii
vec3 bowGlow(vec3 o, vec3 d, float S, float late, float slope, bool inside, int N, float fine, float jit) {
  if (M.ball.w <= 0 || M.bowMilk + M.bowMist <= 0) return vec3(0); float R = (inside ? 1. : M.bowFar) * M.ball.w, hole = max(M.bowNear, 2.2); vec3 v = o - M.ball.xyz, ax = normalize(M.ball.xyz - M.L), sum = vec3(0); float h = dot(v, d), D = h * h - dot(v, v) + R * R; if (D <= 0) return sum; D = sqrt(D); float t0 = max(-h - D, 0.), t1 = min(-h + D, S); if (t1 <= t0) return sum;
  float along = dot(d, ax), a0 = t0, a1 = t0, near = sq(hole * M.ball.w) - dot(v, v) + h * h; if (!inside && near > 0) { near = sqrt(near); a0 = clamp(-h - near, t0, t1); a1 = clamp(-h + near, t0, t1); }
  float len[3] = {a0 - t0, a1 - a0, t1 - a1}, from[3] = {t0, a0, a1}; if (a1 <= a0) { len[0] = t1 - t0; len[1] = len[2] = 0; }          // before the drop, around it, behind it: around it the light is finer than elsewhere, and so are the steps; later there is none
  if (hole > 2.2) { len[1] = 0; if (len[0] + len[2] <= 0) return sum; }
  for (int part = 0; part < 3; part++) { int n = int(ceil(part == 1 ? len[1] / (fine * M.ball.w) : N * len[part] / (hole > 2.2 ? len[0] + len[2] : t1 - t0))); float ds = len[part] / max(n, 1), k = ds / M.ball.w; for (int i = 0; i < n; i++) {
    float t = from[part] + ds * (i + jit); vec3 q = (v + d * t) / M.ball.w; float r = length(q), z = dot(q, ax), out_ = max(max(r / 15, z / 8.8), 1.), fade = 1; if (!inside) { if (r < 1) continue; fade = smoothstep(M.bowFar, M.bowFar - 3.1, r) / sq(out_); }
    q /= out_; z /= out_; float rho = length(q - ax * z), f = length(M.ball.xyz + q * M.ball.w - M.L) + (r - r / out_) * M.ball.w + late + slope * t;          // out_: past the table's end light runs straight on away from the drop, and thins out
    vec2 uv = vec2((z + 17) / 26, rho / 13), e = k / out_ * vec2(along / 26, (dot(q, d) - z * along) / max(rho, k * .5) / 13), f1 = vec2(-e.y, e.x) / max(length(e), 1e-9) * 7e-4; int l0 = inside ? 0 : z > 0 ? 3 : 4, l1 = inside ? 2 : z > .5 ? 3 : z > 0 ? 4 : 5;       // what passes goes on, what is reflected goes back
    for (int l = l0; l <= l1; l++) { if (f > M.lit || lum(tex2al(M.bow, CLAMP, vec3(uv, l), 4).rgb) == 0) continue; vec4 b = textureGrad(sampler2DArray(T2A[nonuniformEXT(M.bow)], SMP[ANISO_CLAMP]), vec3(uv, l), e, f1);          // averaged along the step only: edges stay sharp
      float g = f + b.a / max(b.r + b.g + b.b, 1e-9) * M.ball.w; if (g < M.lit) sum += b.rgb * paler(waveAt(M.bowWave, g, ds), inside ? M.body : 1.) * fade * ds; } } }
  return sum * (inside ? M.bowMilk : M.bowMist) * 100.;
}
