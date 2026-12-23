// The Column of Tears by its formula, the same one that shapes the mesh (tears() in geometry.cpp). The mesh, in cells of 6 mm, only carries the outline: here
// every pixel gets the true slope of the carving, and the shadow that the carving throws on itself is looked up in the formula too. So no triangle shows.
const float CARVE_TOP = .021;                            // metres: nothing of the relief stands out farther
float shaft(float y) { float u = clamp((y - .03) / 6.39, 0., 1.); return .465 - .055 * u * u - .01 * exp(-u * 30.); }
// a: angle, y: height, fp: what a pixel covers; finer than that nothing stays, or it would crawl from far
float tears(float a, float y, float fp) {
  const float N = 10., PY = .34, W = TAU * .455 / N, R = .062, TIP = .165, R2 = .003, B = (R - R2) / TIP, C = sqrt(1 - B * B); float h = 0, near = 1, wr = sq(.010) + sq(fp), ws = sq(.008) + sq(fp), ridge = .013 * .010 / sqrt(wr), stem = .009 * .008 / sqrt(ws); int j0 = int(floor(y / PY));
  for (int j = j0 - 2; j <= j0 + 1; j++) {
    float f = a / TAU * N + ((j & 1) != 0 ? .5 : 0.); f -= floor(f + .5); float x = abs(f * W), v = y - float(j) * PY, k = -B * x + C * v, d = k < 0 ? length(vec2(x, v)) - R : k > C * TIP ? length(vec2(x, v - TIP)) - R2 : C * x + B * v - R; near = min(near, d);
    float e = d > .03 ? 0. : ridge * exp(-d * d / wr) + .015 * smoothstep(.018, .042, -d) - .012 * (1 - smoothstep(.007, .017, length(vec2(x, v)))), st = v > TIP && v < 2 * PY - R ? stem * exp(-x * x / ws) * smoothstep(0., .03, v - TIP + .02) : 0.; h = max(h, max(e, st)); if (d < -.018) h = e; }
  float g = a / TAU * 2 * N; g -= floor(g + .5); float x = abs(g) * W * .5;
  return (h + .0042 * exp(-sq(133. * fp)) * cos(TAU * (y - x * 1.15) / .036) * smoothstep(.012, .026, near) * smoothstep(.008, .018, x)) * smoothstep(.14, .30, y) * (1 - smoothstep(6.2, 6.38, y));
}
// q: a place near the column, in its own space. Out: the place on the carving, its normal, and how deep it lies, 0 in a groove, 1 on a ridge
vec3 carve(inout vec3 q, float fp, out float high) {
  float a = atan(q.z, q.x), r = shaft(q.y), e = max(.0007, fp * .6), h = tears(a, q.y, fp); float ga = (tears(a + e / r, q.y, fp) - tears(a - e / r, q.y, fp)) / (2 * e), gy = (tears(a, q.y + e, fp) - tears(a, q.y - e, fp) + shaft(q.y + e) - shaft(q.y - e)) / (2 * e);
  vec3 er = vec3(q.x, 0, q.z) / length(q.xz), ea = vec3(-er.z, 0, er.x); q.xz = er.xz * (r + h); high = smoothstep(-.005, .012, h); return normalize(er - ea * ga - vec3(0, gy, 0));
}
// How much of a light in direction l gets past the carving to q, 0..1, and how far out the way is free. The edge of the shadow gets softer with the distance to what throws it, never harder than a pixel
float carveLit(vec3 q, vec3 l, float fp, out float free) {
  float s = .0022, open = 1; for (int i = 0; i < 18; i++) { vec3 x = q + l * s; float up = length(x.xz) - shaft(x.y); if (up > CARVE_TOP + .004) break; open = min(open, (up - tears(atan(x.z, x.x), x.y, fp)) / (s * .035 + fp * .6)); if (open < -1) break; s *= 1.31; }
  free = s; return smoothstep(-1., 1., open);
}
