// The red ring that is called ELVES. A stroke's radio pulse is a sphere that grows with the speed of light; where it cuts the sheet of thin gas 90 km up
// stands a line that is almost white, behind it a red wake that dies within some km. Brighter here, dimmer there, as the gas up there is.
// near: what lies before the ray's lowest point, else what lies behind it
vec3 ringOf(Stroke S, Ray r, float tmax, bool before) {
  if (P.elves <= 0 || S.amp <= 0 || S.R < 60) return vec3(0); const float R = RE + 90, w = 2.2; float s1 = halfChord(r, sqrt(R * R - 2 * R * w)), s2 = halfChord(r, sqrt(R * R + 2 * R * w));
  vec3 u = normalize(S.p), m = r.o - S.p; float mb = dot(m, r.d), q = S.R * S.R - dot(m, m) + mb * mb; if (s2 <= 0 || q <= 0) return vec3(0); q = sqrt(q);      // the front cuts the ray at the roots of a quadratic: its edge is exact
  float a0 = max(max(before ? -s2 : s1, r.b), r.b - mb - q), a1 = min(min(before ? -s1 : s2, r.b + tmax), r.b - mb + q); if (a1 <= a0) return vec3(0); vec3 p0 = r.o + r.d * (a0 - r.b), p1 = r.o + r.d * (a1 - r.b), pm = .5 * (p0 + p1);
  float b0 = S.R - length(p0 - S.p), b1 = S.R - length(p1 - S.p); if (min(b0, b1) > 60) return vec3(0); bool near = min(b0, b1) < 9;
  vec3 dir = normalize(pm); float gas = mix(.25, 1.25, ripples(pm, (a1 - a0) * .2)) * (.35 + 1.5 * smoothstep(.30, .72, tex3l(P.tNoise, REPEAT, dir * 11., 0).y)) * exp2(1.6 * (tex3l(P.tNoise, REPEAT, dir * 43., 0).z - .5)), wake = 1 + .9 * (tex3l(P.tNoise, REPEAT, dir * 29. + .3, 0).y - .5), L = near ? .5 * (a1 - a0) : a1 - a0; vec3 sum = vec3(0);
  // near the front the light changes within metres of it: both halves of the way are sampled ever closer towards their ends (s = L t^2)
  for (int j = 0; j < (near ? 4 : 1); j++) for (int g = 0; g < 5; g++) {
    float t = near ? .25 + .25 * GX[g] + .5 * (j & 1) : .5 + .5 * GX[g], s = near ? j < 2 ? a0 + L * t * t : a1 - L * t * t : a0 + L * t, k = GW[g] * L * (near ? .5 * t : .5), x = ((r.h - R) * (r.h + R) + s * s) / (2 * R * w); vec3 v = r.o + r.d * (s - r.b) - S.p; float D = length(v), c = dot(v, u) / D, back = S.R - D, field = sqrt(max(0., 1 - c * c)) * 178 / D;      // a dipole: nothing straight up
    sum += (sq(1 - x * x) * k * field * field * field * smoothstep(.10, .42, field) * smoothstep(0., .5, back)) * (vec3(1., .80, .74) * 95 * exp(-back / .3 - 20 * x * x) + vec3(1., .40, .33) * 16 * exp(-back / (.9 * wake) - 9 * x * x) + vec3(1., .10, .06) * 4.2 * exp(-back / (3.6 * wake)) + vec3(1., .075, .055) * .55 * exp(-back / 14)); }
  sum *= gas / (w * 1.0667) * S.amp * P.elves; return sum / (1 + .12 * sum.g);      // where one looks along the edge it would burn out
}
vec3 ringLine(Ray r, float tmax, bool before) { vec3 L = vec3(0); for (int i = 0; i < 3; i++) L += ringOf(P.el[i], r, tmax, before); return L; }
