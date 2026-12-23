// A camera lens seen from the front: one of the four of TESS, as built (section drawing of the Lincoln Laboratory, measured;
// this table gives the published focal length of 146 mm). Every glass surface is a weak curved mirror behind the ones before it, so deep in the glass hang
// pictures of whatever is before the lens, one behind the other, each of another size and colour: the coating mirrors blue, the filter behind the second lens
// everything bluer than 600 nm, so what comes back from farther in is red. And through all the glass one sees what the lens has drawn on its detector; a lens
// sends that back to where it came from: what stands behind our back looks out at us, large.
// Radius (0: flat), place (metres into the lens), glass behind it, half its width
const int EYES = 16, FILTER = 3, STOP = 4, CHIP = 15;
const vec4 EYE[EYES] = vec4[EYES](vec4(.12050, 0, 1.8195, .0664), vec4(.21746, .01881, 1, .0633), vec4(.09587, .03961, 1.611, .0489), vec4(.57143, .05871, 1, .0442), vec4(0, .06127, 1, .0396), vec4(.45144, .06356, 1.742, .0453), vec4(.08536, .06840, 1, .0416), vec4(-.09548, .09063, 1.742, .0413),
  vec4(-.14051, .09576, 1, .0450), vec4(.11839, .09832, 1.611, .0541), vec4(-.28842, .12426, 1, .0541), vec4(.10220, .17100, 1.804, .0475), vec4(.19312, .18539, 1, .0436), vec4(-.07068, .20691, 1.603, .0433), vec4(0, .21147, 1, .0473), vec4(0, .21535, 1, .0350));
// how much wider than the pixel the cone is that leaves the lens again after a reflection at each of them, for an eye .8 m before the front
const float WIDEN[EYES] = float[EYES](14.3, 2.5, 9.2, 7.6, 1., 6.9, 7., 10., 6.1, 5.3, 7.5, 1.35, 2.6, 1.75, 1.25, 1.);
// No two coatings come out of the chamber alike, and the lens that films this one is focused on its rim: pictures deep in the glass are soft (radius of the blur, pixels)
const float COAT[EYES] = float[EYES](1., .30, .55, 1., 0., .10, .45, .05, .30, .12, .03, .70, .16, .05, .30, 1.), SOFT[EYES] = float[EYES](0., .6, 1.2, .8, 0., 2.5, 1.5, 3., 2.5, 3.5, 3., 1., 2.5, 3., 2., 0.);
vec3 coat(int i) { return i == STOP ? vec3(0) : i == FILTER ? vec3(.17, .50, .78) : i == CHIP ? vec3(.10, .13, .20) : vec3(.075, .045, .23) * COAT[i]; }
float glassBefore(int i) { return i == 0 ? 1. : EYE[i - 1].z; }
// on to surface i, z runs into the lens. False: past its rim; rim: how near one of them was (squared)
float rim;
bool go(inout vec3 o, vec3 d, int i, out vec3 n) {
  vec4 s = EYE[i]; vec3 a = o; if (s.x == 0) { o += d * ((s.y - o.z) / d.z); n = vec3(0, 0, -sign(d.z)); } else { vec3 c = o - vec3(0, 0, s.y + s.x); float b = dot(c, d), D = b * b - dot(c, c) + s.x * s.x; if (D < 0) return false; D = sqrt(D); o += d * ((d.z > 0) == (s.x > 0) ? -b - D : -b + D); n = (o - vec3(0, 0, s.y + s.x)) / s.x; if (dot(n, d) > 0) n = -n; }
  float q = dot(o.xy, o.xy) / (s.w * s.w); if (q < 1) { rim = max(rim, q); return true; } o = a; return false;
}
// from surface i back out to the front. False: caught by a rim
bool back(inout vec3 o, inout vec3 d, int i) { for (int j = i - 1; j >= 0; j--) { vec3 n; if (!go(o, d, j, n)) return false; d = refract(d, n, EYE[j].z / glassBefore(j)); if (dot(d, d) < .5) return false; } return true; }

struct Lens { vec3 X, Y, Z, at; };                      // the lens's own axes, Z into it, and the middle of its front face
vec3 strikeIn(vec3 r, float w) { return LIT * W.star * (1 - smoothstep(.6, 1.4, length(r - W.L) / max(W.glowR, 1.4 * w))); }
vec3 eye(vec3 o0, vec3 d0, Lens l, float sh) {          // the ray; sh: whether the stroke reaches the front
  mat3 B = mat3(l.X, l.Y, l.Z); vec3 o = (o0 - l.at) * B, d = d0 * B, T = vec3(1), sum = vec3(0), n;
  rim = 0; for (int i = 0; i < EYES; i++) {
    if (!go(o, d, i, n)) {                              // past the rim: the barrel, black rings and the red silicone that holds the glass
      Hit h; vec3 p = l.at + B * o, e = B * d; float a = 1e-5; for (int k = 0; k < 6; k++) { if (!trace(p, e, a, 1., h)) return sum; Mat m = W.mat.m[h.mat]; if (m.kind == GLASS) { a = h.t + 1e-5; continue; }
        return sum + T * T * m.color * (LIT * sh * .5 * (max(dot(h.n, W.L), 0.) + .06) + h.rest * W.restGain) / PI; } return sum; }
    vec3 R = coat(i); if (R.g > 0) {
      vec3 a = o, r = reflect(d, n); float w = WIDEN[i] * (W.px * UNIT) * (1 + 2 * SOFT[i]), in_ = rim; if (back(a, r, i)) { vec3 g = B * r, c = R * (1 + 5 * pow(1 - abs(dot(n, d)), 4.)), s = strikeIn(g, w) * sh; s += (i <= FILTER ? second(l.at + B * a - l.Z * 1e-4, g, w, false) : env(g, w) * smoothstep(.90, .94, -r.z)) * W.lamp * pow(WIDEN[i], .8); sum += T * T * c * s * (i < 3 ? 1. : smoothstep(1., .72, rim)); } rim = in_; }      // small pictures a little brighter than they'd be: their rings are thinner than a pixel; and fading toward the rims, where a real pupil is cut off bit by bit
    d = refract(d, n, glassBefore(i) / EYE[i].z); if (dot(d, d) < .5) return sum; T *= 1 - R;
  }
  return sum;
}
