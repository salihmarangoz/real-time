// Many lamps at once, one in every bay, that go on one after another: as fast as light, and all their light makes one wall; faster, and it
// falls behind as a wake (a V of light). Every shell is exact and closed-form, nothing is marched.
// Included by shade.glsl when DRIPS is defined. u: metres behind the front.
float dripE(float u, float w) {                          // the pulse: hard front, short tail, long faint tail
  return u <= -w ? 0. : smoothstep(-w, w, u) * (exp(-max(u, 0.) / P.dripTail) + P.dripLong * exp(-max(u, 0.) / P.dripLast));
}
vec3 dripCol(float u) { return mix(P.dripA, P.dripB, smoothstep(0., P.dripTail * 3.5, u)); }
float dripOpen(vec3 w) {                                 // free distance from a drip in direction w: every bay is alike, so one shadow cube serves them all
  return texcl(P.shadow, NEAREST, w, 0).r;
}
vec3 dripShade(Mat m, Hit h, vec3 p, vec3 v, float delay, float fp) {
  const int K = 5; float be[K]; int bi[K]; for (int k = 0; k < K; k++) { be[k] = 0; bi[k] = -1; } float w = .02 + fp + .5 * P.motion;
  for (int i = 0; i < P.nDrips; i++) { vec4 q = P.drips.v[i]; vec3 l = q.xyz - p; float r = length(l), u = q.w - delay - r; if (u < -w || u > 3 * P.dripLast) continue; float c = dot(m.n, l); if (c <= 0 || dot(h.nb, l) <= 0) continue;
    float e = dripE(u, w) * c / r * fall(r); if (e < .002 || e <= be[K - 1]) continue; int k = K - 1; for (; k > 0 && e > be[k - 1]; k--) { be[k] = be[k - 1]; bi[k] = bi[k - 1]; } be[k] = e; bi[k] = i; }
  vec3 s = vec3(0);
  for (int k = 0; k < K && bi[k] >= 0; k++) { if (be[k] < be[0] * .04) break; vec4 q = P.drips.v[bi[k]]; vec3 l = q.xyz - p; float r = length(l); l /= r; float w = k < 2 ? reaches(h, p, l, r, fp) : dripOpen(-l) < r - .12 ? 0. : 1.; if (w <= 0) continue; s += brdf(m, v, l) * w * be[k] * dripCol(q.w - delay - r); if (k == 0) sunlit = !h.carved; }
  return s;
}
// light scattered from the drips' shells along a segment. On a mirrored segment the light seen at s is s metres older: then a
// shell of path length A is met where r + s = A, once. The mist is sampled once per ray, the shadow once per crossing of a shell
vec3 dripFog(vec3 o, vec3 d, float S, float delay, bool late) {
  const int J = 5; const float SHELL[J + 1] = float[6](0., .22, .60, 1.3, 2.8, 7.); vec3 sum = vec3(0); float nz[8], sk = min(S, 60.) / 7.;
  if (!late) for (int k = 0; k < 8; k++) { vec3 x = o + d * sk * float(k); nz[k] = .35 + 1.1 * tex3l(P.noise, REPEAT, x * vec3(.045, .07, .045), 0).x + .8 * exp(-max(x.y, 0.) * .9); }
  vec3 col[J]; float em[J]; for (int j = 0; j < J; j++) { float um = .5 * (SHELL[j] + SHELL[j + 1]) * P.dripTail; em[j] = dripE(um, .001); col[j] = dripCol(um); }
  for (int i = 0; i < P.nDrips; i++) {
    vec4 q = P.drips.v[i]; float A = q.w - delay; if (A <= 0) continue; vec3 lo = q.xyz - o; float b = dot(lo, d), h2 = max(dot(lo, lo) - b * b, 1e-6), r0 = length(lo);
    if (!late) {
      if (b < -A || b - A > S || h2 > A * A) continue; float s1 = sqrt(A * A - h2); vec3 c[2] = vec3[2](vec3(0), vec3(0)); vec2 w = vec2(0), m = vec2(0);
      for (int j = 0; j < J; j++) {                      // nested shells of the tail, near and far side
        float ra = A - SHELL[j + 1] * P.dripTail, rb = A - SHELL[j] * P.dripTail; if (rb <= .03 || rb * rb <= h2) break; float s0 = ra > 0 && ra * ra > h2 ? sqrt(ra * ra - h2) : 0., g = em[j] * fall(max(.5 * (max(ra, 0.) + rb), .15));
        for (int k = 0; k < 2; k++) { float a0 = max(k == 0 ? b - s1 : b + s0, 0.), a1 = min(k == 0 ? b - s0 : b + s1, S), l = (a1 - a0) * g; if (l <= 0) continue; c[k] += col[j] * l; w[k] += l; m[k] += l * .5 * (a0 + a1); }
        s1 = s0; if (s0 <= 0) break; }
      for (int k = 0; k < 2; k++) { if (w[k] < 1e-5) continue; float s = m[k] / w[k]; vec3 v = o + d * s - q.xyz; float r = length(v); if (dripOpen(v / r) < r - .06) continue; float cs = -dot(v, d) / r, f = min(s / sk, 6.999); int n = int(f); sum += c[k] * mix(1., .6975 / pow(1.3025 - 1.1 * cs, 1.5), .6) * mix(nz[n], nz[n + 1], f - float(n)); }
    } else {
      if (r0 > A) continue; float prev = min((A * A - r0 * r0) / (2 * (A - b)), S), w = 0, m = 0; vec3 c = vec3(0);
      for (int j = 0; j < 3 && prev > 0; j++) { float a = A - SHELL[j + 1] * P.dripTail, s = a > r0 ? min((a * a - r0 * r0) / (2 * (a - b)), S) : 0., l = (prev - s) * em[j]; if (l > 0) { c += col[j] * l; w += l; m += l * .5 * (s + prev); } prev = s; }
      if (w > 1e-5) { vec3 v = o + d * (m / w) - q.xyz; float r = length(v); if (dripOpen(v / r) > r - .06) sum += c * fall(max(r, .15)); }
    }
  }
  return sum * P.fog / (4 * PI);
}
// the lamps themselves: each a star that flares when it goes on and stays, a little smaller with the distance than a lens would show it. dripStar.z: its width in 720ths of the picture's height, so that a larger picture is not a darker one
vec3 dripPoints(vec3 o, vec3 d, float S, float delay, bool late) {
  vec3 sum = vec3(0); float before = length(o - P.pos); for (int i = 0; i < P.nDrips; i++) { vec4 q = P.drips.v[i]; vec3 lo = q.xyz - o; float s = dot(lo, d); if (s < .05 || s > S) continue; float way = before + s, b2 = max(dot(lo, lo) - s * s, 0.), w = max(.02, way * P.ty / 360 * P.dripStar.z); if (b2 > sq(4 * w)) continue; float u = q.w - delay - (late ? s : 0.); if (u > -.1) sum += dripCol(0.) / 30 * smoothstep(-.1, .1, u) * (P.dripStar.x * exp(-max(u, 0.) / 4.5) + P.dripStar.y * exp(-max(u, 0.) / 60)) * pow(10 / max(way, 1.), .5) * exp(-b2 / (w * w)); }
  return sum;
}
