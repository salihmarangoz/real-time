// The light of one flash on its way from Istanbul to the Moon, at true scale and true speed, as a cut through its half sphere (the ground swallows the other half) in the plane of Earth and Moon that
// faces us: so its front stands exactly where the number of kilometres says. A flash is eight strokes, a 32nd apart: eight fronts, 16 000 km apart. Not true: nothing out there could scatter enough of it to be seen.
const float STROKES[8] = float[8](1., .20, .26, .16, .22, .13, .18, .10);      // the first is the one to follow
vec3 crossing(vec3 d) {
  vec3 s = P.S - P.pos, m = normalize(P.moon - s), n = -s - m * dot(-s, m); n = normalize(n); float dn = dot(d, n), t = dot(s, n) / min(dn, -1e-4); if (dn > -1e-3) return vec3(0);
  vec3 q = d * t - s; float r = length(q), up = smoothstep(-.12, .4, dot(q, normalize(P.S)) / max(r, 1.)), soft = max(t * P.px * .8 / sqrt(-dn), P.shellMove * .5); vec3 L = vec3(0);
  for (int j = 0; j < 8; j++) { float R = P.shell - j * 16018., x = R - r; if (R <= 0) break; if (x < -soft) continue;
    float a = STROKES[j] * pow(4e4 / (R + 4e4), .6) * smoothstep(-soft, soft, x); x = max(x, 0.); L += a * (vec3(.36, .52, 1.) * .22 * exp(-x / (3500 + .03 * R)) + vec3(.90, .95, 1.) * 2.2 * exp(-x / (300 + soft * .3))); }
  return L * up;
}
