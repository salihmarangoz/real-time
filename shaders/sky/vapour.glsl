// The storm cloud as what it is: vapour. It has no surface anywhere, only more or less of it, and light goes through all of it. Include
// after sky/bolt.glsl. The large shapes and the veils between them are baked for a box of the world (shape.comp), the small life at their
// edges is a tiling pattern (eddies.comp) that eats into them the deeper the thinner they are.
layout(buffer_reference, scalar, buffer_reference_align = 8) readonly buffer VapourBuf { int shape, wisps, kind, under; vec3 lo; float cell; ivec3 n; int bulk; };
VapourBuf VP;
const float THICK = .042;                                    // extinction per metre in the cores: there one sees 25 m, in the veils some hundred
// The cells of light before the camera (glow.comp): how deep their middles lie. 4 m to 5.5 km
const float GLOW_N = 128, GLOW_0 = 4, GLOW_K = .0573;
float glowDepth(float k) { return GLOW_0 * exp(k * GLOW_K); }
float glowCell(float t) { return log(max(t, GLOW_0) / GLOW_0) / GLOW_K; }
// Share of that density at p. w: the metres that the sample stands for; finer things are averaged, so nothing sparkles
float vapour(vec3 p, float w) {
  vec3 size = VP.cell * vec3(VP.n), u = (p - VP.lo) / size; float mip = log2(max(w / VP.cell, 1.)); vec2 s = tex3l(VP.shape, BORDER0, u, mip).xy; if (s.x + s.y < .003) return 0;
  vec4 n = tex3l(VP.wisps, REPEAT, p / 790., log2(max(w / 3.1, 1.))), m = tex3l(VP.wisps, REPEAT, p / 173. + .37, log2(max(w / .68, 1.))), slow = tex3l(VP.wisps, REPEAT, p / 3300. + .6, 0);
  s.x = tex3l(VP.shape, BORDER0, u + ((n.yzx - .45) * 90 + (m.xyz - .45) * 30) * mix(.2, 1.1, smoothstep(.35, .62, slow.y)) / size, mip).x;      // the pattern first bends the large shape, more on one flank than on the next, or its rim would be smooth like stone
  float torn = smoothstep(.35, .75, slow.x), eat = mix(.42 * n.x + .25 * n.y + .18 * m.x + .15 * m.y, .38 * n.z + .27 * n.w + .20 * m.z + .15 * m.w, smoothstep(.05, .55, s.x));      // then it eats into it: threads at the thin rim, billows further in; some flanks boil, others are torn by the wind and thin out
  float x = sat((s.x - .78 * eat) / (1 - .78 * eat)), r = smoothstep(0., mix(.42, 1.2, torn), x), v = s.y * sat(1.5 * n.x + .5 * m.x - .45) * .05 + .0015; return min(r, 1.) + v;
}
// The same from a volume with cells of 25 m and wider, for shadows
float bulk(vec3 p, float w) { return sq(tex3l(VP.bulk, BORDER0, (p - VP.lo) / (VP.cell * vec3(VP.n)), log2(max(w / 25, 1.))).x); }
