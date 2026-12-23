// What a ray meets: tiles of the city, the sea, the cloud ceiling; and their materials.
const int NONE = 0, CITY = 1, SEA = 2;
struct Hit { float t; int kind; vec3 n, ng; vec2 uv; uint type, num; vec3 T, B; vec2 hi; };      // T, B: metres per unit of uv; hi: the triangle's greatest uv, for a wall its length and height
Hit trace(vec3 o, vec3 d, float tmin, float tmax) {
  Hit h; h.t = tmax; h.kind = NONE; h.n = h.ng = vec3(0, 1, 0); h.type = h.num = 0u; h.uv = h.hi = vec2(0); h.T = vec3(1, 0, 0); h.B = vec3(0, 1, 0); rayQueryEXT q; rayQueryInitializeEXT(q, AS[P.tlas], gl_RayFlagsOpaqueEXT, 3, o, tmin, d, tmax); rayQueryProceedEXT(q);
  if (rayQueryGetIntersectionTypeEXT(q, true) != gl_RayQueryCommittedIntersectionNoneEXT) {
    h.t = rayQueryGetIntersectionTEXT(q, true); h.kind = CITY; Tile T = P.tiles.t[rayQueryGetIntersectionInstanceCustomIndexEXT(q, true)]; uint k = rayQueryGetIntersectionPrimitiveIndexEXT(q, true); uvec3 i = T.idx.v[k]; vec2 b = rayQueryGetIntersectionBarycentricsEXT(q, true); vec3 w = vec3(1 - b.x - b.y, b), v[3]; rayQueryGetIntersectionTriangleVertexPositionsEXT(q, true, v); mat4x3 M = rayQueryGetIntersectionObjectToWorldEXT(q, true); for (int j = 0; j < 3; j++) v[j] = M * vec4(v[j], 0);
    h.ng = normalize(cross(v[1] - v[0], v[2] - v[0])); if (dot(h.ng, d) > 0) h.ng = -h.ng; h.n = normalize(M * vec4(unpackN(T.nrm.v[i.x]) * w.x + unpackN(T.nrm.v[i.y]) * w.y + unpackN(T.nrm.v[i.z]) * w.z, 0)); if (dot(h.n, h.ng) < 0) h.n = -h.n; vec2 a0 = T.uv.v[i.x], a1 = T.uv.v[i.y], a2 = T.uv.v[i.z]; h.uv = a0 * w.x + a1 * w.y + a2 * w.z; h.hi = max(max(a0, a1), a2);
    { vec3 p = v[1] - v[0], r = v[2] - v[0]; vec2 s = a1 - a0, t = a2 - a0; float D = s.x * t.y - t.x * s.y; if (abs(D) > 1e-8) { h.T = (p * t.y - r * s.y) / D; h.B = (r * s.x - p * t.x) / D; } else { h.T = normalize(p); h.B = cross(h.ng, h.T); } } uint id = T.id.v[k]; h.type = id & 15u; h.num = id >> 4;
  }
  if (d.y < -1e-6) { float t = -o.y / d.y; if (t > tmin && t < h.t) { h.t = t; h.kind = SEA; h.n = h.ng = vec3(0, 1, 0); } }
  return h;
}
float pulse(float x, float w, float a, float b) { x -= .5 * w; vec2 q = vec2(x, x + w), i = floor(q), f = clamp(q - i, a, b) - a; return ((i.y - i.x) * (b - a) + f.y - f.x) / w; }      // share of x .. x + w in which fract is between a and b
float mips(ivec2 c, uint n, float l, float p, uint salt) {     // random windows, averaged over blocks of 2^l x 2^l: lit share around p
  int i = int(l); float r = 0; for (int k = 0; k < 2; k++) { ivec2 q = c >> (i + k); float h = hash1(uint(q.x * 7349 + q.y * 9151) ^ n * 2654435761u ^ salt + uint(i + k) * 77u); r += (k == 0 ? 1 - fract(l) : fract(l)) * (i + k == 0 ? step(h, p) : clamp(p + (h - .5) * 1.7 * sqrt(p * (1 - p)) / exp2(float(i + k)), 0., 1.)); } return r;
}
// what shows through the windows of a wall; glass: its share of the pixel. uv: 2.5 a bay, 3 a floor. fw: size of the pixel in uv
vec3 windows(uint num, vec2 uv, vec2 fw, out float glass) {
  float r3 = hash1(num * 7u + 3u), r4 = hash1(num * 7u + 4u), ww = .22 + .12 * r3; vec2 c = uv / vec2(2.5, 3), w = max(fw / vec2(2.5, 3), vec2(1e-3)); bool shop = c.y < 1 && r4 > .45; if (shop) ww = .44; if (uv.y < 0) { glass = 0; return vec3(0); }
  glass = pulse(c.x, w.x, .5 - ww, .5 + ww) * pulse(c.y, w.y, shop ? .06 : .26, .81); ivec2 k = ivec2(floor(c)); float l = clamp(log2(max(max(w.x, w.y), 1.)), 0., 6.), on = mips(k, num, l, shop ? .5 : P.windows * (.4 + 1.2 * r4), 5u), b = hash1(uint(k.x * 31 + k.y * 57) + num * 11u), v = hash1(uint(k.x * 131 + k.y * 71) + num * 5u);
  vec3 col = l > 1 ? vec3(1, .72, .44) : b > .86 ? vec3(.72, .86, 1.) : mix(vec3(1, .60, .28), vec3(1, .82, .58), b); float curtain = l > 1 ? .67 : .35 + .65 * hash1(uint(floor(uv.x * 1.7) * 3. + 900.) + num * 13u + uint(k.y) * 7u); return col * (glass * on * curtain * mix(.4 + 1.1 * v, .95, sat(l)) * (shop ? 2.2 : 1.));
}

#include "house.glsl"
#include "street.glsl"
const uint SHIP = 1048647u; const vec3 PAINT[11] = vec3[11](vec3(.72, .72, .70), vec3(.30, .06, .05), vec3(.30, .25, .20), vec3(.75, .52, .08), vec3(.24, .05, .04), vec3(.06, .13, .10), vec3(.66, .65, .60), vec3(.30, .28, .25), vec3(.45, .30, .08), vec3(.05, .07, .11), vec3(.17, .05, .04));      // the ships' numbers and paint: assets/city/numbers.json
bool lampsOff = false;                                          // for mirrors too rough to find a lamp or a window by chance: lamps.comp draws those
Mat material(Hit h, vec3 X, vec3 d, float fp, float late) {
  Mat m; m.emit = vec3(0); m.rough = .6; m.f0 = .04; uint t = h.type; float r = hash1(h.num * 7u + 1u), r2 = hash1(h.num * 7u + 2u), r3 = hash1(h.num * 7u + 3u), on = grid(X, late); vec3 n = tex3l(P.noise, REPEAT, X * .013, 0).xyz, a = vec3(.18, .17, .15) * (.7 + .6 * n.x), lamp = streets(X + h.ng * 3., log2(max(fp / 4., 1.))) * on; float fall_ = t <= T_CLUTTER ? .12 : t == T_STONE ? .2 * exp(-max(h.uv.y, 0.) / 5.) : 0.;      // share of it that a surface gets: what stands high stays dark, a silhouette
  m.n = h.n; m.side = h.T; m.var = vec2(0); m.hor = vec4(0); m.open = m.film = 1;
  if (h.num >= THING) { thing(m, h, d, fp); a = m.alb; fall_ = .10; }
  else if (t == T_WALL || t == T_WOOD) { wall(m, h, X, d, fp, on); a = m.alb; fall_ = .55 * exp(-max(h.uv.y, 0.) / 9.); }
  else if (t == T_TILE) { tiles(m, h, X, d, fp); a = m.alb; } else if (t == T_FLAT) { flat_(m, h, X, d, fp); a = m.alb; }
  else if (t == T_CLUTTER) a = vec3(.33) * (.4 + r); else if (t == T_STONE) { ashlar(m, h, X, d, fp); a = m.alb; if (h.num >= 1048576u) m.emit = a * vec3(1, .62, .30) * (P.lights * on * .80 * exp(-max(h.uv.y, 0.) / 16.)); }      // floodlights at the foot of the monuments
  else if (t == T_LEAD) { lead(m, h, X, d, fp); a = m.alb; } else if (t == T_METAL && h.num - SHIP < 11u) { float run = tex3l(P.noise, REPEAT, vec3(X.x * .11, X.y * .012, X.z * .11), 0).x; a = mix(PAINT[h.num - SHIP], vec3(.12, .055, .03), .75 * smoothstep(.50, .72, run)) * (.7 + .5 * n.y); m.rough = .45; }      // rust has run down them
  else if (t == T_METAL) { a = vec3(.36, .37, .39); m.rough = .3; m.f0 = .2; }
  else if (t == T_GOLD) { a = vec3(.7, .5, .2); m.rough = .25; m.f0 = .5; } else if (t == T_GLASS) { float g; a = vec3(.02); m.rough = .08; if (h.num >= 900000u && h.num < 1048576u) { m.film = .5; m.emit = mix(vec3(1, .50, .17), vec3(1, .70, .38), r * r) * ((r2 < .45 ? .30 + .8 * r3 * r3 : .02) * P.lights * on); } else m.emit = windows(h.num, h.uv, vec2(fp * 2), g) * P.lights * on * .6; }      // lanterns on the lanes of the covered bazaar: some are lit from inside
  else if (t == T_ASPHALT) { asphalt(m, h, X, d, fp); a = m.alb; fall_ = 1; } else if (t == T_PAVING) { paving(m, h, X, d, fp); a = m.alb; fall_ = 1; } else if (t == T_GREEN) { grass(m, h, X, d, fp); a = m.alb; fall_ = .8; } else if (t == T_FOLIAGE) { crown(m, h, X, d, fp); a = m.alb; fall_ = .4; } else if (t == T_POND) { a = vec3(.01); m.rough = .06; } else { earth(m, h, X, d, fp); a = m.alb; fall_ = .9; }
  if (t != T_LEAD && t != T_GLASS && t != T_GOLD && t != T_METAL) a *= .6;        // everything porous is soaked
  m.alb = a; m.emit += a * (lamp * fall_ + vec3(1, .66, .40) * (.02 * P.lights * on * m.open)); if (lampsOff) m.emit = vec3(0); return m;      // the second: what the wet air over the city throws back
}
