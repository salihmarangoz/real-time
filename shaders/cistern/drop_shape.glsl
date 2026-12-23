// The drop: a body of revolution about x, r(theta) = R (1 + a2 P2 + a3 P3 + a4 P4) with Legendre polynomials of cos(theta),
// the shapes in which a free drop swings. Origin in its middle.
struct Shape { float R, a2, a3, a4; };
Shape SH;
float shapeR(float c) { float q = c * c; return SH.R * (1 + SH.a2 * (1.5 * q - .5) + SH.a3 * (2.5 * q - 1.5) * c + SH.a4 * ((35 * q - 30) * q + 3) * .125); }
float shapeD(float c) { float q = c * c; return SH.R * (SH.a2 * 3 * c + SH.a3 * (7.5 * q - 1.5) + SH.a4 * (17.5 * q - 7.5) * c); }     // dr/dc
float shapeF(vec3 p) { float l = length(p); return l - shapeR(p.x / max(l, 1e-6)); }                                                 // < 0 inside
vec3 shapeG(vec3 p) { float l = max(length(p), 1e-6); vec3 u = p / l; float c = u.x; return u - shapeD(c) / l * (vec3(1, 0, 0) - c * u); }
// where a line enters (a) and leaves (b); false: it passes by. The body is convex, so Newton from outside can't miss.
bool crossDrop(vec3 o, vec3 d, out float a, out float b) {
  float t = -dot(o, d); a = b = 0; for (int i = 0; i < 2; i++) { const float h = .02; float f0 = shapeF(o + d * (t - h)), f1 = shapeF(o + d * t), f2 = shapeF(o + d * (t + h)), k = f0 - 2 * f1 + f2; if (k > 1e-9) t += clamp(.5 * h * (f0 - f2) / k, -.3, .3); }
  vec3 m = o + d * t; float f = shapeF(m); if (f >= 0) return false; float r = shapeR(m.x / max(length(m), 1e-6)), w = sqrt(max(r * r - dot(m, m), 0.)) * 1.03 + .002; a = t - w; b = t + w;
  for (int i = 0; i < 4; i++) { vec3 p = o + d * a, q = o + d * b; a -= shapeF(p) / min(dot(shapeG(p), d), -1e-3); b -= shapeF(q) / max(dot(shapeG(q), d), 1e-3); }
  return true;
}
