// Light made high up: airglow.
Params P;

// Ripples that the storm sends up through the airglow: rings around it, and long plain waves. w: how far a sample reaches along the layer (km)
float ripples(vec3 p, float w) {
  vec3 u = normalize(P.S); float r = length(p - u * dot(p, u)); vec3 e = normalize(cross(vec3(0, 0, 1), u)), n = cross(u, e); vec2 q = vec2(dot(p, e), dot(p, n)); float s = 0;
  float k = TAU / 38; s += .34 * exp(-.18 * sq(k * w)) * cos(k * r - 1.7 + 1.3 * sin(q.x * .013) + .8 * sin(q.y * .017)) * smoothstep(0., 60., r) / (1 + r / 420);
  k = TAU / 23; s += .16 * exp(-.18 * sq(k * w)) * cos(k * r + 2.1 * sin(q.x * .021 - q.y * .009)) * smoothstep(20., 90., r) / (1 + r / 260);
  for (int i = 0; i < 4; i++) { float a = .5 + .37 * i, l = 61. / (1 + .45 * i); vec2 d = vec2(cos(a), sin(a)); s += .13 * exp(-.18 * sq(TAU / l * w)) * cos(dot(q, d) * TAU / l + float(i * i) * 1.9 + 1.6 * sin(dot(q, d.yx) * .006 + i)); }
  vec4 z = tex3l(P.tNoise, REPEAT, vec3(q * .0011, .37), 0); return max(0., 1 + s * (.35 + 1.5 * z.x)) * (.62 + .76 * tex3l(P.tNoise, REPEAT, vec3(q * .00031, .11), 0).x);
}
// One glowing layer: altitude a, half width w. near: what lies before the ray's lowest point, far: behind it (that part shines through the air)
void layer(Ray r, float tmax, float a, float w, bool wavy, inout float near, inout float far) {
  float R = RE + a, r1 = sqrt(R * R - 2 * R * w), r2 = sqrt(R * R + 2 * R * w), s2 = halfChord(r, r2), s1 = halfChord(r, r1); if (s2 <= 0) return;
  for (int k = 0; k < 2; k++) {
    float a0 = max(k == 0 ? -s2 : s1, r.b), a1 = min(k == 0 ? -s1 : s2, r.b + tmax); if (a1 <= a0) continue; float c = .5 * (a0 + a1), e = .5 * (a1 - a0), sum = 0;
    for (int i = 0; i < 5; i++) { float s = c + e * GX[i], x = ((r.h - R) * (r.h + R) + s * s) / (2 * R * w); float v = sq(1 - x * x) * GW[i]; if (wavy) v *= ripples(r.o + r.d * (s - r.b), e * .45); sum += v; }
    if (k == 0) near += sum * e; else far += sum * e;
  }
}
void airglow(Ray r, float tmax, out vec3 near, out vec3 far) {
  const vec4 L[4] = vec4[4](vec4(96, 8, 1., 1), vec4(91.5, 7, .30, 1), vec4(86.5, 8, .55, 1), vec4(268, 88, .16, 0)); const vec3 C[4] = vec3[4](vec3(.36, 1., .28), vec3(1., .68, .12), vec3(1., .25, .14), vec3(1., .09, .07));
  near = far = vec3(0); if (P.airglow <= 0) return; for (int i = 0; i < 4; i++) { float n = 0, f = 0; layer(r, tmax, L[i].x, L[i].y, L[i].w > 0, n, f); float g = P.airglow * L[i].z / (L[i].y * 1.0667); near += C[i] * (n * g); far += C[i] * (f * g); }
}
