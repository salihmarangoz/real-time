// Materials of the spacecraft as they look a metre before the lens. Include after witness.glsl.
// Light: the stroke, a point far away, with one hard shadow; what the craft throws on itself (baked per vertex, `bounce`); what the sky sends (`rest`);
// and mirrors, which are traced once and see the lit craft or the real sky.

// ---- crinkled foil. Slopes from a tile, laid on from the three sides of the craft's box; returns the turned normal, s2: what the pixel can't resolve
vec4 foilTile(vec2 q, float fp, float size) { return tex2l(W.foil, REPEAT, q / size, max(0., log2(fp * 2048 / size))); }
vec3 crinkle(vec3 p, vec3 n, float amount, float seed, float fp, out float s2) {
  vec3 k = pow(abs(n), vec3(6)); k /= k.x + k.y + k.z; vec3 g = vec3(0); s2 = 0; p += seed * .37;
  for (int a = 0; a < 3; a++) { if (k[a] < .04) continue; vec2 q = a == 0 ? p.yz : a == 1 ? p.zx : p.xy; vec4 A = foilTile(q, fp, .42), B = foilTile(mat2(.8, -.6, .6, .8) * q + .31, fp, .173); vec2 s = A.xy * .8 + B.xy * .5; s2 += k[a] * (.64 * max(A.z - dot(A.xy, A.xy), 0.) + .25 * max(B.z - dot(B.xy, B.xy), 0.)); g += k[a] * (a == 0 ? vec3(0, s) : a == 1 ? vec3(s.y, 0, s.x) : vec3(s, 0)); }
  s2 *= .5 * amount * amount; return normalize(n - amount * (g - n * dot(n, g)));
}
// Light that comes from everywhere doesn't make creased foil evenly bright: every crease mirrors another part of what is around. A factor of mean 1: bright here, dark there; s2: what
// the pixel can't resolve is averaged
float creased(vec3 q, vec3 n, float amount, float s2) { if (amount < 1e-3) return 1; const float K = 3.2, ALL = .10; return exp(K * dot(q - n, normalize(cross(n, vec3(.31, .82, .48)))) / amount + .5 * K * K * (min(s2 / (amount * amount), ALL) - ALL)); }
// ---- fine scratches: a groove shines where the half vector stands across it, so of all the scratches in all directions one sees rings around every highlight
float scratches(vec3 p, vec3 n, vec3 h, float fp, float density) {
  vec3 k = abs(n); mat3 B = basis(n); vec3 hn = h - n * dot(h, n); float s = 0, tilt = length(hn); int ax = k.x > k.y && k.x > k.z ? 0 : k.y > k.z ? 1 : 2; vec2 q = ax == 0 ? p.yz : ax == 1 ? p.zx : p.xy;
  for (int i = 0; i < 22; i++) {
    float a = (float(i) + .37 * sin(float(i) * 7.)) * PI / 22; vec2 e = vec2(cos(a), sin(a)); vec3 t = ax == 0 ? vec3(0, e) : ax == 1 ? vec3(e.y, 0, e.x) : vec3(e, 0); t = normalize(t - n * dot(n, t)); float x = dot(h, t), w = .016 + 3. * fp; if (abs(x) > 3 * w + .09 * tilt) continue;
    vec2 u = mat2(e.x, -e.y, e.y, e.x) * q / .047 + vec2(i) * vec2(.371, .713); vec2 l = tex2l(W.scratch, REPEAT, u, max(0., log2(fp * 1024 / .047))).rg; if (l.x < .02) continue; float own = (l.y / l.x - .5) * .18, across = dot(h, cross(n, t)); s += l.x * l.x * exp(-sq((x + own * across) / w)) / (1 + sq(tilt / .22)); }
  return s * density;
}

// ---- light that comes back from another part of the craft, or from the sky. Perfect mirrors pass it on; star: whether the stroke itself is looked for at the end
vec3 second(vec3 o, vec3 d, float w, bool star) {
  vec3 T = vec3(1); Hit h;
  for (int i = 0; i < 6; i++) {
    if (!trace(o, d, 0, 1e4, h)) return T * (env(d, w) + (star || i > 0 ? LIT * W.star * (1 - smoothstep(.6, 1.4, length(d - W.L) / max(W.glowR, w))) : vec3(0)));
    Mat m = W.mat.m[h.mat]; m.color = colorAt(m, h.uv); if (m.kind == MIRROR && m.gap <= 0 && m.rough < .03) { T *= fresnel(m.color, dot(h.n, -d)); o = lift(h); d = reflect(d, h.n); if (W.lamp <= 0) w += h.curv * h.t * w * 2; continue; }
    vec3 E = strokeAt(h.p); if (m.kind == MESH) return T * mix(env(d, w), m.color * (E * .25 + h.rest) / PI, .15); vec3 c = m.kind == CELLS ? m.color + .02 : m.kind == RETRO ? vec3(.1) : m.color; float nl = dot(h.n, W.L), even = 1; if (m.kind == FOIL) { float s2; vec3 q = crinkle(h.p, h.n, .20 * m.crinkle, m.seed, max(h.t * w, 5e-4), s2); even = creased(q, h.n, .20 * m.crinkle, s2); }
    float lit = nl > 0 && dot(h.ng, W.L) > 0 && E.b > 1e-6 && !blocked(lift(h), W.L) ? 1 : 0;
    vec3 L = c * (E * (max(nl, 0.) * lit * (m.kind == FOIL ? .06 : mix(1., .35, m.metal)) + h.bounce * even) + h.rest * W.restGain) / PI; if (lit > 0 && (m.metal > 0 || m.kind == CELLS)) L += E * (m.metal > 0 ? c : vec3(.05)) * gloss(h.n, -d, W.L, max(sq(m.rough), .10), 0) * .6; return T * L; }
  return vec3(0);
}
vec3 mirrored(Hit h, vec3 n, vec3 d, float a, float w) { vec3 r = reflect(d, n); if (dot(r, h.ng) <= 0) r = normalize(r - h.ng * (dot(r, h.ng) * 1.02 - .01)); return second(lift(h), r, 1.8 * a + w, false); }

// ---- a corner cube of LAGEOS: a round face, three mirrors at right angles behind it. Whatever comes in goes back to where it came from, if it finds the way
// out through the face, and if it meets all three facets flat enough to be reflected completely. So in every cube one sees what lies behind one's own back; and
// where a facet lets go, the metal of the well behind it, lit by what the light's own way through the cube has lost there.
struct Cube { vec3 c, a, e; float R; bool black; };    // middle of its face, axis, direction of a back edge, radius; black: one of germanium
Cube cubeOf(int k) { PF q = W.extra; int i = k * 12; return Cube(vec3(q.v[i], q.v[i + 1], q.v[i + 2]), vec3(q.v[i + 4], q.v[i + 5], q.v[i + 6]), vec3(q.v[i + 8], q.v[i + 9], q.v[i + 10]), q.v[i + 7], q.v[i + 3] > .5); }
float glassOut(float c) { const float n = 1.457; float s2 = n * n * (1 - c * c); if (s2 >= 1) return 1; float t = sqrt(1 - s2), a = (n * c - t) / (n * c + t), b = (c - n * t) / (c + n * t); return .5 * (a * a + b * b); }
vec3 corner(Hit h, vec3 d, float w, float fp, float sh, vec3 soft) {
  const float N = 1.457; Cube q = cubeOf(int(h.more >> 3)); float R = q.R, DEEP = 1.4613 * R; bool black = q.black; vec3 k = cross(q.a, q.e), g = refract(d, q.a, 1 / N); const float u = sqrt(2 / 3.), v = sqrt(1 / 3.); mat3 B = mat3(q.e * u + q.a * v, (q.e * -.5 + k * .8660254) * u + q.a * v, (q.e * -.5 - k * .8660254) * u + q.a * v);
  vec3 I = (h.p - q.c + q.a * DEEP) * B, D = g * B, X = -I - D * (2 * DEEP / abs(dot(g, q.a))); float r = length(X - dot(X, vec3(1)) / 3), in_ = clamp((R - r) / fp + .5, 0., 1.) * step(max(D.x, max(D.y, D.z)), -1e-4);
  vec3 A = max(-D, vec3(1e-4)), t = I / A; float e = min(abs(t.x - t.y) * min(A.x, A.y), min(abs(t.y - t.z) * min(A.y, A.z), abs(t.x - t.z) * min(A.x, A.z))), line = clamp((.00022 - e) / fp + .5, 0., 1.) * min(1., .00044 / fp), T = black ? 0. : glassOut(A.x) * glassOut(A.y) * glassOut(A.z) * in_ * (1 - line);
  vec3 F = fresnel(vec3(black ? .36 : .035), dot(-d, q.a)), back = env(-d, w) + LIT * sh * W.star * exp(-sq(length(d + W.L) / .085)); vec3 dim = (vec3(.0016, .0018, .0021) + .02 * line) * (LIT * sh * .7 + soft) * (black ? .1 : 1.);
  if (!black) {
    vec3 G = max(-(refract(-W.L, q.a, 1 / N) * B), vec3(1e-4)); float left = 1, well = 0; ivec3 o = t.x < t.y ? t.y < t.z ? ivec3(0, 1, 2) : t.x < t.z ? ivec3(0, 2, 1) : ivec3(2, 0, 1) : t.x < t.z ? ivec3(1, 0, 2) : t.y < t.z ? ivec3(1, 2, 0) : ivec3(2, 1, 0);
    vec3 H = normalize(A + G);
    for (int i = 0; i < 3; i++) { int j = o[i]; float a = glassOut(A[j]); vec3 P = abs(I + D * t[j]) / R; float edge = min(P[(j + 1) % 3], P[(j + 2) % 3]); well += left * (1 - a) * (1 - glassOut(G[j])) * G[j] * smoothstep(0., .7, edge) * (.10 + 1.6 * pow(H[j], 40.)); left *= a; } dim += vec3(.10) * LIT * sh * well; }
  return (1 - F) * (1 - F) * (T * back) + (1 - T) * dim + F * mirrored(h, q.a, d, .001, w) + F * LIT * sh * gloss(q.a, -d, W.L, .004, 0);
}

#include "witness_eye.glsl"

// ---- the outline in the dark: two weak lights behind the craft. Where a surface turns away from us even dull paint mirrors, so they draw its edges
vec3 rims(Hit h, vec3 n, vec3 v, vec3 o, vec3 f0, vec3 body, float a, float s2) {
  vec3 c = vec3(0); [[dont_unroll]] for (int i = 0; i < 2; i++) { vec3 l = WB.w.rimAt[i], e = WB.w.rimLit[i] * W.rim; float nl = dot(n, l); if (nl <= 0 || dot(h.ng, l) <= 0) continue; e *= body * nl / PI + fresnel(f0, dot(normalize(l + v), v)) * gloss(n, v, l, max(a, .06), s2); if (max(e.r, e.b) > 2e-4 && !blocked(o, l)) c += e; }
  return c;
}

float holes(Mat m, vec2 uv, float fp) { if (m.weave <= 0) return 0.; vec2 q = (fract(uv * vec2(m.stretch, m.ior) / m.wire) - .5) * m.wire; return clamp((.5 * (m.weave + fp) - length(q)) / fp, 0., 1.) * min(1., sq(m.weave / fp)); }      // foil is pierced in rows, so that the air could get out

float net(vec3 n, vec3 t, vec3 q) { vec3 p = q - n * dot(q, n); float l = length(p), k = l > 1e-6 ? sq(dot(p, t) / l) : .5; return .045 * (.75 + .9 * pow(k, 8.) + .9 * pow(1 - k, 8.)) / (pow(max(l, .03), 1.8) * (1 + 1.5 * l * l)); }      // q: light and eye, added: see MESH
vec3 shade(Hit h, vec3 d, float wide) {               // wide: angle that a pixel covers here
  Mat m = W.mat.m[h.mat]; m.color = colorAt(m, h.uv); vec3 v = -d, n = h.n, L = W.L, E = strokeAt(h.p), rn = h.n, rf = vec3(.04), rb = vec3(0); LIT = E; float ra_ = .01, nv = max(dot(n, v), .03), fp = h.t * wide / sqrt(nv), s2 = .10 * sq(min(h.curv * fp, 1.)), a = max(sq(m.rough), .0009), w = wide + h.curv * fp * 2; vec3 o = lift(h); bool on = max(E.r, E.b) > 1e-6;
  float sh = on && dot(h.ng, L) > 0 && !blocked(o, L) ? 1 : 0; vec3 soft = E * h.bounce + h.rest * W.restGain, c = vec3(0);
  if (m.kind == MESH) {
    // a knitted net of thin wires, too fine to be seen one by one: a wire shines where it stands across the half vector, and there's a wire for every direction,
    // a few more along and across the knitting. So the net glows on its far side too, most around the place where the light itself stands behind it. Before that
    // it is hardly there: the weak lights that draw all outlines leave it out, and the night side of the Earth hangs in a web of ribs and cords
    vec3 t = normalize(h.du - n * dot(n, h.du) + 1e-9); sh = on && !blocked(h.p + n * (dot(n, L) > 0 ? 1e-3 : -1e-3), L) ? 1 : 0;
    return m.color * mix(vec3(1), m.color, .8) * (E * sh * net(n, t, L + v) + (h.rest * W.restGain + E * h.bounce) * .35);
  }
  if (m.kind == RETRO && (h.more & 7u) == 0u) c = corner(h, d, w, fp, sh, soft);
  else if (m.kind == FOIL) {
    float r2; vec3 q = crinkle(h.p, n, .20 * m.crinkle, m.seed, fp, r2); if (dot(q, v) < .02) q = normalize(q + v * (.03 - dot(q, v))); s2 += r2; float y = tex3l(W.noise, REPEAT, h.p * 1.9 + m.seed, 0).x; a *= .45 + 2.2 * y * y; vec3 F = fresnel(mix(m.color, vec3(1), .08 * sat(1 - m.color.b / m.color.r)), dot(q, v)); float hz = m.haze;      // handled here more, there less; the clear film over the metal mirrors white
    c = F * E * sh * ((1 - hz) * gloss(q, v, L, a, s2) + hz * (.75 * gloss(q, v, L, m.hazeA, s2) + .25 * gloss(n, v, L, .5, 0))) + m.color * soft / PI * .25 * creased(q, n, .20 * m.crinkle, r2) + F * (1 - hz * .5) * mirrored(h, q, d, a, w + sqrt(r2) * 2); c *= 1 - .92 * holes(m, h.uv, fp); rn = q; rf = m.color; ra_ = a;
  } else if (m.kind == MIRROR && m.gap <= 0 && m.rough < .03) {
    vec3 F = fresnel(m.color, nv); c = F * second(o, reflect(d, n), W.lamp > 0 ? wide : w, true) + F * E * sh * .004; rf = m.color;      // the mirrors of a telescope don't spread the light, seen from their focus
  } else if (m.kind == METAL || m.kind == MIRROR && m.metal > .5 && m.gap <= 0) {
    vec3 t = vec3(0); float ra = a; if (m.grain == 1) t = cross(m.axis, n); if (dot(t, t) < 1e-3 && m.grain == 1) t = cross(m.axis, normalize(h.p)); if (m.grain == 2) t = normalize(h.dv) * h.uv.x - normalize(h.du) * h.uv.y; else if (m.grain == 3) t = h.du; t -= n * dot(n, t); float tl = length(t), pat = tex3l(W.noise, REPEAT, h.p * 6.1 + m.seed, 0).x; ra *= .8 + .4 * pat; if (m.tints > 0) { float k = floor(h.uv.x), x = hash1(int(k)), y = tex3l(W.noise, REPEAT, vec3(k * .37, h.uv.y * .8, m.seed), 0).x; m.color *= (.62 + .6 * x) * (.7 + .6 * y); ra *= .75 + .6 * hash1(int(k) + 999); }      // tubes of a cooled bell: each has its own history
    float g; if (tl > 1e-6) { t /= tl; float k = sqrt(1 - .9 * m.stretch); g = glossAlong(n, t, v, L, ra * k, ra / k, s2); } else g = gloss(n, v, L, ra, s2);
    vec3 F = fresnel(m.color, nv); if (m.scratches > 0 && sh > 0) g += scratches(h.p, n, normalize(v + L), fp, m.scratches) * .55 * max(dot(n, L), 0.) ; float k = smoothstep(.02, .16, a); g = mix(g, gloss(n, v, L, .42, 0), mix(.018, .07, k)); c = F * E * sh * g + m.color * soft / PI * mix(.10, .55, k) + F * mix(1., .55, k) * mirrored(h, n, d, ra * .9, w); rf = m.color; rb = m.color * .15; ra_ = ra;
  } else if (m.kind == CELLS || m.kind == MIRROR) {
    // a grid of tiles: cells under clear glass, or silvered glass
    vec2 u = h.uv, id = floor(u), f = abs(fract(u) - .5), g = vec2(m.gap, m.gap * m.aspect), pw = fp / max(vec2(length(h.du), length(h.dv)), 1e-6); vec3 rn = hash3(ivec3(id, h.mat)) - .5; vec3 tilt = normalize(h.du + 1e-9) * rn.x + normalize(h.dv + 1e-9) * rn.y; vec3 q = normalize(n + tilt * m.tilt * 2);
    vec2 e = clamp((f - .5 + g) / pw + .5, 0., 1.); float gap = max(e.x, e.y), ex = f.x + f.y - (1 - m.corner); gap = max(gap, clamp(ex / (pw.x + pw.y) + .5, 0., 1.)); vec3 F = fresnel(vec3(m.kind == CELLS ? .045 : 0), nv);
    if (m.kind == CELLS) {
      float bus = m.bus > 0 ? clamp((m.busw * .5 - abs(fract(fract(u.x) * m.bus) - .5)) * 1. / (pw.x * m.bus) + .5, 0., 1.) : 0, fine = .06; vec3 under = mix(m.color * (1 + .5 * rn.z), vec3(.50, .51, .53), max(bus, fine)); under = mix(under, m.gapColor, gap); float metal = max(bus, fine) * (1 - gap);
      vec3 body = under * (E * sh * max(dot(n, L), 0.) + soft) / PI + E * sh * (vec3(.030, .050, .16) * (1 - gap) * gloss(q, v, L, .16, s2) + vec3(.5) * metal * gloss(q, v, L, .22, s2) + .02 * gap * gloss(n, v, L, .4, s2)); vec3 mir = mirrored(h, q, d, .002, w); body += mir * vec3(.05, .07, .16) * (1 - gap) * (1 - nv * .5);
      c = (1 - F) * body + (1 - gap) * (F * mir + F * E * sh * gloss(q, v, L, .012, s2)); rn = q; rb = under; ra_ = .02;
    } else { F = fresnel(m.color, nv); c = (1 - .9 * holes(m, h.uv, fp)) * mix(F * (mirrored(h, q, d, a, w) + E * sh * W.gleam * gloss(q, v, L, max(a, .004), s2)), .04 * (E * sh * max(dot(n, L), 0.) + soft) / PI, gap); rn = q; rf = m.color; ra_ = max(a, .004); }
  } else if (m.kind == GLASS) {                       // only what it mirrors, see look() for what one sees through it
    if (W.eye) {
      // front lens of a camera: its own faces throw little back, see eye(). A few grains of dust and a breath of haze lie on it
      int k_ = 0; for (int i = 1; i < 4; i++) if (length(h.p - WB.w.eyeAt[i]) < length(h.p - WB.w.eyeAt[k_])) k_ = i; vec3 z = -WB.w.eyeAxis[k_], x = normalize(cross(vec3(0, 0, 1), z)); c = eye(W.pos, d, Lens(x, cross(z, x), z, WB.w.eyeAt[k_]), sh); vec2 q = vec2(dot(h.p, x), dot(h.p, cross(z, x))) / .0061, id = floor(q); vec3 k = hash3(ivec3(id, 7)); float r = length((fract(q) - .1 - .8 * k.xy) * .0061), g = k.z < .7 ? 0. : .00002 + .00015 * pow((k.z - .7) / .3, 9.);
      return c + (E * sh + h.rest) * (.4 * smoothstep(g + fp, g, r) * sq(min(1., g / fp)) + .0008 + .0012 * tex3l(W.noise, REPEAT, h.p * 21., 0).x); }
    vec3 F = fresnel(vec3(.04), nv); c = F * (mirrored(h, n, d, .002, w) + E * sh * gloss(n, v, L, .01, s2));
  } else if (m.kind == ABLATIVE) {
    // cloth of carbon: threads run around and along, each a bundle of fibres that shines across its own direction; unresolved, both at once. Streaks from the flame along it
    vec3 t = normalize(h.du - n * dot(n, h.du) + 1e-9), b = normalize(h.dv - n * dot(n, h.dv) + 1e-9); vec2 q = h.uv / max(m.weave, 1e-3) * 2; float over = mix(.5, mod(floor(q.x) + floor(q.y), 4.) < 2. ? 1. : 0., clamp(1.4 - fp * 3 / m.weave, 0., 1.)), y = tex3l(W.noise, REPEAT, vec3(h.uv.x * 2.1, h.uv.y * .16, m.seed), 0).x, z = tex3l(W.noise, REPEAT, h.p * 1.7 + m.seed, 0).y, x = tex3l(W.noise, REPEAT, vec3(h.uv.x * 9.7, h.uv.y * .5, m.seed + .5), 0).x;
    float dirt = (.45 + 1.1 * z) * (.6 + .8 * y) * (.75 + .5 * x); vec3 F = fresnel(vec3(.05), nv); float g = mix(glossAlong(n, b, v, L, .16, .55, s2), glossAlong(n, t, v, L, .16, .55, s2), over); c = m.color * dirt * (E * sh * max(dot(n, L), 0.) + soft) / PI + F * E * sh * g * (.15 + .8 * x * y * 2) + F * .5 * soft / PI; rb = m.color * dirt; ra_ = .3;
  } else {                                            // paint; black paint is a forest of fibres and soot, which even at flat angles is no mirror
    float nl = max(dot(n, L), 0.); vec3 F = fresnel(vec3(.04), nv); float al = max(a, .03); if (m.kind == BLACK) F *= .6 * sat(nv * 6); float g = tex3l(W.noise, REPEAT, h.p * 9.3 + m.seed, 0).y; vec3 alb = m.color * (.9 + .2 * g);
    if (m.kind == PAINT && m.corner > 0) { float pw = fp / max(length(h.du), 1e-6), k = mix(clamp((m.corner - length(fract(h.uv) - .5)) / pw + .5, 0., 1.), PI * m.corner * m.corner, smoothstep(.5, 1.2, pw)); alb = mix(alb, m.gapColor, k); al = mix(al, sq(m.busw), k); F = mix(F, max(F, m.gapColor), k); }
    c = alb * (E * sh * nl + soft) / PI + E * sh * F.g * (m.kind == BLACK ? sq(sat(nl * 6)) : 1.) * gloss(n, v, L, al, s2);
    F *= mix(1., .3, smoothstep(.1, .4, al)) * (m.kind == BLACK ? .5 : .8); if (al > .12) c += F * soft / PI; else if (F.g > .004) c += F * mirrored(h, n, d, al, w);      // dull paint mirrors so wide a cone that all light around does as well
    rb = alb; ra_ = max(al, .1);
    if (m.through > 0 && on && dot(h.ng, L) < 0 && !blocked(h.p - h.ng * 2e-4, L)) c += alb * sqrt(alb) * m.through * E * -dot(n, L) * 2.5 / PI;      // a thin sheet with the light behind it glows
  }
  if (W.rim > 0) c += rims(h, rn, v, o, rf, rb, ra_, s2);
  if (W.lamp > 0 && !W.eye && on) c += E * W.lamp * (m.color * nv * (1 - .7 * m.metal) / PI + mix(vec3(.04), m.color, m.metal) * gloss(n, v, v, max(a, .05), s2 + .002));
  return c;
}
