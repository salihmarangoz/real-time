// The three laser lamps of the hall, red, green and blue, far out of focus: behind the splash (crown.glsl) and behind the drop that hangs over it (trio.glsl). A lamp is a soft disc in the shape
// of the lens's nine blades, a little brighter at its edge, with a faint glow around it.
// v: from the ray's start to the lamp; on: 1 is a lamp that waits, one that fires is far brighter and white in its middle; size: the disc's radius, wide: spread of the ray, both in radians. Radiance on a picture of exposure 1
vec3 lampDisc(int i, vec3 v, vec3 d, float on, float size, float wide, vec3 right, vec3 up) {
  float l = length(v), c = dot(v, d) / l; if (on <= 0 || c < .85) return vec3(0); vec3 g = d / c - v / l; float r = length(g), a = atan(dot(g, up), dot(g, right)) + .21 + TAU, k = cos(PI / 9) / cos(mod(a, TAU / 9) - PI / 9);
  float s = sqrt(sq(size) + sq(wide)), x = r / (s * mix(1., k, .7)), soft = .20 + .8 * wide / s, disc = (1 - smoothstep(1 - soft, 1 + soft, x)) * (.80 + .35 * x * x * x), halo = .055 / (1 + sq(r / (1.6 * s))) * smoothstep(9., 2., r / s);
  vec3 e = i == 0 ? vec3(1, .035, .012) : i == 1 ? vec3(.05, .86, .10) : vec3(.07, .20, 1.25); float b = on * (disc + halo) * sq(size / s); return e * .45 * b + .012 * b * b; }
