// Capillary waves on the water of the splash (bars 32-40). The simulated water is ten times too thick to carry them, and without them it is a poor lens: they are what gathers its light into a net of lines, as the
// waves of a pool do under the sun. They stand in space, so the two sides of a sheet get different ones and it is thick here and thin there. RIP: slope, shortest and longest wave (metres), share of the rings around the axis
vec4 RIP = vec4(.14, .0032, .0085, .45);
vec3 ripple(vec3 p) {                                  // gradient of their height
  vec3 g = vec3(0); float r = length(p.xz) + 1e-6; vec3 out_ = vec3(p.x, 0, p.z) / r; const int N = 20, M = 4;
  for (int i = 0; i < N; i++) { float u = (float(i) + .5) / float(N), z = 1 - 2 * u, s = sqrt(1 - z * z), a = float(i) * 2.39996; vec3 d = vec3(s * cos(a), z, s * sin(a)); g += d * cos(dot(p, d) * TAU / mix(RIP.y, RIP.z, fract(float(i) * .618034)) + float(i * i) * 1.7); }
  g *= sqrt(2. / float(N)) * (1 - RIP.w); for (int i = 0; i < M; i++) g += (out_ * RIP.w * .8) * cos((r + p.y) * TAU / mix(RIP.y * 1.4, RIP.z, float(i) / float(M - 1)) + float(i) * 2.1);
  return g * RIP.x * smoothstep(.045, .030, r);
}
// The normal with them; out in the drops, which are round, there are none
void rippled(inout CHit h, vec3 p, vec3 d) {
  vec3 g = ripple(p) * smoothstep(900., 250., h.curv); g -= h.n * dot(g, h.n); h.n = normalize(h.enter ? h.n - g : h.n + g); float c = dot(h.n, d); if (c > -.02) h.n = normalize(h.n - d * (c + .03));
}
