// Houses in their own measures. The asset's uv say which bay and floor of a wall a point belongs to, or how far along the eaves and up
// the slope of a roof it lies; the triangle's edges turn that into metres. Everything here is a formula with a filter as wide as the pixel:
// from near relief, frames and the room behind the glass, from afar the mean of the same, so nothing flickers.
struct Mat { vec3 alb, emit; float rough, f0, film; vec3 n, side; vec2 var; vec4 hor; float open; };      // film: share of it that shines; n: normal with the relief a pixel still sees; side: along the wall or the eaves; var: scatter of the slopes too fine for the pixel, along side and up; hor: how high (tangent) light must stand to reach the point from +side, -side, above, below; open: share of the sky it sees

float band(float x, float a, float b, float w) { return sat((min(b, x + .5 * w) - max(a, x - .5 * w)) / w); }      // share of a pixel w wide round x that lies between a and b
float every(float x, float p, float a, float b, float w) { return pulse(x / p, w / p, a / p, b / p); }              // the same for bands that come back every p metres
uint seedOf(uint a, uint b) { return pcg(a * 2654435761u ^ b); }
const mat3 ASKEW = mat3(.3363, .7651, -.5491, -.6119, .6225, .4928, .7189, .1702, .6740);
vec4 cloudy(vec3 q, float f, float w) { return tex3l(P.noise, REPEAT, ASKEW * q * f, log2(max(w * f * 128, 1.))); }      // noise with masses some 1 / f metres wide, seen by a pixel w wide; cut askew, so that no street or wall shows the pattern coming back
vec3 kelvin(float t) { return t < .5 ? mix(vec3(1, .56, .23), vec3(1, .79, .54), t * 2) : mix(vec3(1, .79, .54), vec3(.90, .96, 1), t * 2 - 1); }      // 2700 to 6500 K, as a camera set to 4000 K sees them

// What a ray finds in a room with its lamp on: p on the pane (x from its middle, y above the floor), d into it, metres; size: width, height, depth
vec3 room(vec3 p, vec3 d, vec3 size, uint s) {
  d = mix(d, vec3(1e-4), lessThan(abs(d), vec3(1e-4))); vec3 lo = vec3(-.5 * size.x, 0, 0), hi = vec3(.5 * size.x, size.y, size.z), t3 = (mix(lo, hi, greaterThan(d, vec3(0))) - p) / d; float t = min(min(t3.x, t3.y), t3.z), a = hash1(s + 1u), b = hash1(s + 2u), c = hash1(s + 3u);
  vec3 q = p + d * t, n = t == t3.z ? vec3(0, 0, -1) : t == t3.y ? vec3(0, -sign(d.y), 0) : vec3(-sign(d.x), 0, 0), lamp = vec3((a - .5) * size.x * .4, size.y - .5, size.z * (.35 + .25 * b)), l = lamp - q;
  vec3 paint = c < .5 ? mix(vec3(.72, .64, .50), vec3(.60, .60, .52), a) : c < .8 ? mix(vec3(.70, .50, .38), vec3(.52, .60, .62), b) : vec3(.62, .40, .30), alb = n.y > 0 ? vec3(.26, .16, .09) : n.y < 0 ? vec3(.80, .78, .74) : paint;
  if (n.z < 0) { if (abs(q.x - (b - .5) * size.x * .6) < .55 && q.y < 1.1 + .9 * c) alb = vec3(.16, .09, .05) * (.7 + .6 * a); else if (abs(q.x - (a - .5) * size.x * .5) < .35 && abs(q.y - 1.65) < .24) alb = vec3(.12, .13, .11); }      // a cupboard, a picture
  float r2 = dot(l, l); vec3 L = alb * (max(dot(n, l), 0.) / (r2 * sqrt(r2)) * 2.4 + .22); vec3 g = lamp - p; float u = dot(g, d) / dot(d, d); if (u > 0 && u < t) { g -= d * u; L += 5 * exp(-dot(g, g) / .02) + .5 * exp(-dot(g, g) / .3); } return L;
}

// A wall. blind: without windows; its uv are metres then
void wall(inout Mat m, Hit h, vec3 X, vec3 d, float fp, float on) {
  bool blind = h.type == T_WOOD; vec2 unit = vec2(length(h.T), length(h.B)), x = h.uv * unit, end = h.hi * unit; vec3 U = h.T / unit.x, V = h.B / unit.y; float ez = max(-dot(d, h.ng), .05); vec3 e = vec3(dot(d, U), dot(d, V), ez); vec2 fw = fp * sqrt(1 + e.xy * e.xy / (ez * ez));
  uint n = h.num * 7u; float r = hash1(n + 1u), r2 = hash1(n + 2u), r3 = hash1(n + 3u), r4 = hash1(n + 4u), r5 = hash1(n + 5u), z = r5 * 31; bool old = r5 < .4; m.side = U;
  // plaster of Istanbul: cream, ochre, pink, grey, some brick
  vec3 a = mix(vec3(.55, .48, .37), vec3(.47, .42, .37), r); if (r2 > .50) a = mix(vec3(.53, .39, .25), vec3(.50, .33, .26), r); if (r2 > .72) a = mix(vec3(.33, .33, .33), vec3(.55, .53, .50), r); if (r2 > .88) a = mix(vec3(.33, .15, .10), vec3(.27, .36, .35), r); a *= .62 + .45 * r3;
  vec4 big = cloudy(vec3(x, z), .045, fp), fine = cloudy(vec3(x, z + 9), .31, fp), run = tex3l(P.noise, REPEAT, vec3(x.x * .43, x.y * .022, z * .1), log2(max(fw.x * .43 * 128, 1.))); float wear = r4 * r4;
  a *= (.72 + .56 * big.x) * (.86 + .28 * fine.y) * (1 - (.25 + .35 * wear) * smoothstep(.46, .74, run.x)); a = mix(a, a * vec3(.62, .60, .55), smoothstep(1.6, -.2, x.y + 1.4 * (fine.x - .5)));      // stains that run down, damp at the foot
  float lost = smoothstep(.66 - .20 * wear, .70 - .20 * wear, big.y + .30 * (fine.x - .5)) * step(.62, wear);      // where the plaster fell, bricks: one house in five
  bool trim = x.y > 1000; if (trim) { lost = 0; a *= 1.05; } else if (blind && r3 > .55) lost = 1; if (lost > 0) { float row = x.y / .20, ro = floor(row); vec3 b = mix(vec3(.36, .17, .10), vec3(.28, .13, .085), hash1(uint(int(ro) * 71 + int(floor(x.x / .31 + .5 * mod(ro, 2.))) * 13 + 9000) + n)) * (.75 + .5 * fine.x); float joint = 1 - (1 - every(x.y, .20, 0., .022, fw.y)) * (1 - every(x.x + .155 * mod(ro, 2.), .31, 0., .018, fw.x)); b = mix(b, vec3(.30, .28, .25), joint); if (blind) b = mix(b, vec3(.30, .29, .28) * (.8 + .4 * fine.y), max(every(x.y, 3.05, 0., .28, fw.y), every(x.x + 2 * r, 4.2, 0., .32, fw.x))); a = mix(a, b, lost); }      // hollow bricks between a frame of concrete
  float glass = 0; vec4 hor = vec4(0); m.open = mix(.55, 1., smoothstep(0., 3., x.y));
  if (!blind && x.y > 0) {
    vec2 c = h.uv / vec2(2.5, 3), cell = vec2(2.5, 3) * unit, p = vec2((fract(c.x) - .5) * cell.x, fract(c.y) * cell.y); ivec2 k = ivec2(floor(c)); int floors = int(round(h.hi.y / 3)); uint s = seedOf(h.num, uint(k.x * 31 + k.y * 1057 + 5) ^ uint(int(round(h.ng.x * 7)) * 977 + 40000)); float h0 = hash1(s), h1 = hash1(s + 1u), h2 = hash1(s + 2u), h3 = hash1(s + 3u), h4 = hash1(s + 4u);
    float w = .5 * min(old ? 1.06 : mix(1.15, 1.9, r3), .74 * cell.x), y0 = old ? .78 : .92, y1 = min(y0 + (old ? 1.75 : 1.42), cell.y - .38), dep = old ? .22 : .14; bool shop = k.y == 0 && cell.y > 2.4 && r4 > .45; if (floors > 1 && k.y > 0 && !shop) { float q6 = hash1(n + 6u); if (q6 < .60 && cell.x > 1.9 && (q6 < .42 ? k.x % 3 == int(q6 * 24) % 3 : k.x == int(round(h.hi.x / 2.5)) / 2)) { y0 = .06; w = min(max(w, .62), .4 * cell.x); } }      // the door to a balcony, as in things.cpp
    if (shop) { w = .45 * cell.x; y0 = .22; y1 = cell.y - .72; dep = .30; }
    // bands between the floors, surrounds of old windows
    float bandAt = every(x.y, cell.y, 0., old ? .20 : .14, fw.y) * (old || r3 > .5 ? 1. : 0.), sur = old ? band(p.x, -w - .14, w + .14, fw.x) * band(p.y, y0 - .10, y1 + .22, fw.y) : band(p.x, -w - .08, w + .08, fw.x) * band(p.y, y0 - .08, y0, fw.y); a = mix(a, a * 1.25 + .03, max(bandAt, sur)); a *= 1 - .45 * band(p.y, cell.y - .16, cell.y, fw.y) * (old || r3 > .5 ? 1. : 0.);
    float cov = band(p.x, -w, w, fw.x) * band(p.y, y0, y1, fw.y);
    if (cov > 0) {
      vec2 q = p + e.xy * (dep / ez); float see = band(q.x, -w, w, fw.x) * band(q.y, y0, y1, fw.y), f = shop ? .05 : .06, frame = 1 - band(q.x, -w + f, w - f, fw.x) * band(q.y, y0 + f, y1 - f, fw.y);      // the pane lies back: what the jamb leaves of it, and its frame
      if (shop) frame = max(frame, every(q.x + w, w * 2 / max(floor(w), 1.), -.0, .05, fw.x)); else if (w > .72) frame = max(frame, band(abs(q.x), w * .333 - .5 * f, w * .333 + .5 * f, fw.x)); else frame = max(frame, band(abs(q.x), 0., .5 * f, fw.x)); if (old && !shop) frame = max(frame, band(q.y, mix(y0, y1, .68), mix(y0, y1, .68) + f, fw.y)); frame *= see; glass = cov * (see - frame);
      vec3 wood = r > .55 ? vec3(.62, .61, .58) : r > .3 ? vec3(.15, .085, .05) : vec3(.09, .13, .11); a = mix(a, mix(a * .55, mix(wood, vec3(.02), (see - frame) / max(see, 1e-3)), see), cov);
      hor = vec4(dep / max(w - q.x, .02), dep / max(w + q.x, .02), dep / max(y1 - q.y, .02), dep / max(q.y - y0, .02)) * min(glass * 1.4, 1.); m.n = normalize(h.ng + (U * (h3 - .5) + V * (h4 - .5)) * (.016 * glass));      // no two panes hang quite alike
      // curtains and blinds, lit or not
      float net = h1 < .30 ? 0. : h1 < .72 ? 1. : smoothstep(-.05, .05, abs(q.x) - w * (.35 + .5 * h2)), blind_ = !shop && h2 > .80 ? band(q.y, mix(y0, y1, h3 * .8), y1, fw.y) : 0., fold = .72 + .28 * sin(q.x * 34 + 5 * sin(q.x * 7 + h0 * 40)) * sat(1.3 - fw.x * 8); if (shop) net = 0; net = max(net, blind_);
      a = mix(a, vec3(.30, .28, .24) * fold, glass * net * .55); float far = smoothstep(.3, .8, max(fw.x / cell.x, fw.y / cell.y)), share = shop ? .55 : P.windows * (.35 + 1.3 * r4), lit = h0 < share ? 1. : h0 < share + .05 ? .14 : 0.;      // two of a hundred rooms or so have a small lamp only
      if (glass > 0 && on > 0) {
        vec3 col = kelvin(shop ? .35 + .6 * h2 : h2 > .92 ? 1.15 : h2 * h2 * .9), L = vec3(0); if (lit > 0 && far < 1) { float I = exp2(-3 * h3) * (shop ? 2.6 : 1.9) * lit; vec3 in_ = room(vec3(q.x + (h4 - .5) * .8, q.y, 0), e, vec3(max(cell.x, 2.6) + 1.2 * h1, cell.y - .22, shop ? 6. : 3.6 + 1.5 * h1), s); float veil = fold * mix(.35, .75, sat((q.y - y0) / (y1 - y0))); L = col * I * mix(in_, vec3(veil) * (blind_ > 0 ? vec3(.8, .55, .32) : vec3(1)), net * (blind_ > 0 ? 1. : .82)); }
        if (far > 0) { float l = clamp(log2(max(max(fw.x / cell.x, fw.y / cell.y), 1.)), 0., 6.); L = mix(L, vec3(1, .74, .47) * mips(k, h.num, l, P.windows * (.35 + 1.3 * r4), 5u) * .55, far); }
        m.emit += L * (glass * P.lights * on); }
    }
    m.open *= mix(1., .75, cov);
  }
  m.alb = a; m.rough = mix(.55, .09, glass); m.hor = hor; m.f0 = .04;
}

// A tiled roof: rows of clay tiles that run down the slope, laid in courses. x: along the eaves and up from them.
// The mean slope over a pixel is the difference of the heights at its edges, the mean square has a closed form too: what is left of it is roughness
void tiles(inout Mat m, Hit h, vec3 X, vec3 d, float fp) {
  vec2 unit = vec2(length(h.T), length(h.B)), x = h.uv * unit; vec3 U = h.T / unit.x, V = h.B / unit.y; float ez = max(-dot(d, h.ng), .05); vec2 e = vec2(dot(d, U), dot(d, V)), fw = 1.9 * fp * sqrt(1 + e * e / (ez * ez)); m.side = U;
  uint n = h.num * 7u; float r = hash1(n + 1u), r3 = hash1(n + 3u), r4 = hash1(n + 4u), r5 = hash1(n + 5u), z = r5 * 31; vec4 big = cloudy(vec3(x, z), .06, fp), fine = cloudy(vec3(x, z + 9), .35, fp), run = tex3l(P.noise, REPEAT, vec3(x.x * .30, x.y * .035, z * .1), log2(max(fw.x * .30 * 128, 1.)));
  bool turk = r4 > .5; vec2 pit = turk ? vec2(.21, .30) : vec2(.24, .34), i = floor(x / pit), f = x / pit - i; float amp = turk ? .036 : .014, lip = turk ? .024 : .016; ivec2 I = ivec2(i); float tone = hash1(uint(I.x * 7349 + I.y * 9151) ^ n * 40503u), seen = sat(1.6 - max(fw.x / pit.x, fw.y / pit.y));
  vec3 a = (r < .62 ? mix(vec3(.31, .115, .058), vec3(.22, .100, .062), r * 1.6) : mix(vec3(.30, .150, .075), vec3(.17, .105, .076), (r - .62) * 2.6)) * exp2(1.3 * r3 - .85); if (r5 > .8) a = mix(vec3(.13, .115, .10), vec3(.20, .17, .15), r); ivec2 pk = ivec2(floor(x / vec2(2.9, 2.0) + vec2(.5 * r, r3))); float fresh = step(hash1(uint(pk.x * 157 + pk.y * 331 + 70000) + n), .05); a = mix(a, vec3(.34, .15, .075), fresh * .8);
  a *= (.55 + .9 * big.x) * (1 + (tone - .5) * .75 * seen) * (.8 + .4 * fine.y); a = mix(a, vec3(.055, .060, .030), smoothstep(.56, .72, big.y + .22 * (fine.x - .5) + .10 * (1 - smoothstep(0., 2.5, x.y))) * (.35 + .5 * r)); a *= 1 - .4 * smoothstep(.5, .75, run.x);
  if (x.y < -500) { float s = (x.y + 1000) / .36, w = fw.y / .36, end_ = pulse(s, w, 0., .14); m.alb = mix(a * 1.1, vec3(.27, .24, .21), .30 * end_); m.n = normalize(h.n - V * .06); m.var = vec2(.05, .01); m.rough = .38; m.f0 = .03; m.film = .22 + .3 * r3; m.open = 1; return; }
  float K = PI / pit.x, u0 = x.x - .5 * fw.x, u1 = x.x + .5 * fw.x, su = amp * (abs(sin(K * u1)) - abs(sin(K * u0))) / fw.x, mu = sq(amp * K) * (.5 + (sin(2 * K * u1) - sin(2 * K * u0)) / (4 * K * fw.x));      // half round covers side by side
  float v0 = (x.y - .5 * fw.y) / pit.y, v1 = (x.y + .5 * fw.y) / pit.y, sv = lip * (fract(v0) - fract(v1)) / fw.y, step_ = every(x.y, pit.y, 0., lip * .7, fw.y), mv = sq(lip / pit.y) + 2. * step_;      // every course lies on the one below and ends in a step
  sv = clamp(sv, -1.2, 1.2); m.n = normalize(h.n - U * su - V * sv); m.var = vec2(max(mu - su * su, 0.), max(mv - sv * sv, 0.));
  float crest = amp * (1 - abs(sin(K * x.x))), near = sat(1.5 - fw.x / pit.x * 1.5), nearV = sat(1.5 - fw.y / pit.y * 1.5); m.hor = vec4(crest / (pit.x * (f.x < .5 ? .5 - f.x : 1.5 - f.x) + .01), crest / (pit.x * (f.x < .5 ? .5 + f.x : f.x - .5) + .01), 0, 0) * near + vec4(0, 0, lip / ((1 - f.y) * pit.y + .006), 0) * nearV;
  a *= mix(1., .45 + .55 * abs(sin(K * x.x)), near) * (1 - .55 * step_); m.open = .85;
  m.alb = a; m.rough = mix(.42, .30, smoothstep(.35, .65, big.z)) + .14 * (r4 - .5); m.f0 = .03; m.film = mix(.03, .18, r3 * r3) * mix(.75, 1.25, smoothstep(.35, .70, big.z)) * (1 - .6 * fresh) * mix(.25, 1., smoothstep(.08, .50, ez));      // seen flat along the roof the courses hide one another's wet faces: a plane that shines there reads as snow
}

// A flat roof: sheets of bitumen, screed or gravel, where the rain stands in puddles
void flat_(inout Mat m, Hit h, vec3 X, vec3 d, float fp) {
  uint n = h.num * 7u; float r = hash1(n + 1u), r2 = hash1(n + 2u), an = 3 * r, z = r2 * 31; vec2 q = mat2(cos(an), sin(an), -sin(an), cos(an)) * X.xz; float w = fp / max(-dot(d, h.ng), .08); vec4 big = cloudy(vec3(q, z), .07, w), fine = cloudy(vec3(q, z + 5), .5, w);
  vec3 a = r2 > .8 ? vec3(.27, .15, .11) : mix(vec3(.12), vec3(.33, .31, .29), r); a *= (.55 + .9 * big.x) * (.75 + .5 * fine.y); a *= 1 - .45 * every(q.x, 1.0, 0., .05, w) * step(r, .6); a = mix(a, a * .45 + .02, step(.86, hash1(uint(int(floor(q.x)) * 91 + int(floor(q.y / 3.1)) * 37 + 90000) + n)) * step(r, .6) * sat(1.5 - w));
  vec4 low = cloudy(vec3(q, z + 3), .022, w); float wet = smoothstep(.42, .74, low.x + .30 * (big.y - .5) + .12 * (r - .5)); m.alb = a * (1 - .4 * wet); m.rough = mix(.42, .16, wet); m.f0 = .025; m.film = mix(.12, .55, wet); m.n = normalize(h.n + vec3(fine.x - .5, 0, fine.y - .5) * (.10 * (1 - wet) * sat(1 - w))); }

// Walls of cut stone (uv in metres): courses of 42 cm, no two blocks alike or quite in line, open joints, weather
void ashlar(inout Mat m, Hit h, vec3 X, vec3 d, float fp) {
  vec2 unit = vec2(length(h.T), length(h.B)), x = h.uv; float ez = max(-dot(d, h.ng), .06); vec3 U = h.T / unit.x, V = h.B / unit.y; vec2 e = vec2(dot(d, U), dot(d, V)), fw = fp * sqrt(1 + e * e / (ez * ez)); float ro = floor(x.y / .42), len_ = .62 + .55 * hash1(uint(int(ro) + 5000) * 31u), bl = x.x / len_ + .37 * ro; uint s = uint(int(ro) * 811 + int(floor(bl)) * 57 + 100000) + h.num * 7u;
  vec4 big = cloudy(X, .05, fp), fine = cloudy(X, .55, fp), run = tex3l(P.noise, REPEAT, vec3(x.x * .35, x.y * .02, .3), log2(max(fw.x * .35 * 128, 1.))); float seen = sat(1.7 - max(fw.y / .42, fw.x / len_)), joint = max(every(x.y, .42, 0., .03, fw.y), pulse(bl, fw.x / len_, 0., .025 / len_)), t1 = hash1(s), t2 = hash1(s + 1u), t3 = hash1(s + 2u);
  m.alb = mix(vec3(.185, .163, .134), vec3(.157, .123, .094), t2 * seen + .5 * (1 - seen)) * (.55 + .8 * big.x) * (.8 + .4 * fine.y) * (1 + .7 * (t1 - .5) * seen) * (1 - .55 * joint) * (1 - .45 * smoothstep(.45, .72, run.x)); m.side = U;
  m.n = normalize(h.n + (U * (t2 - .5) + V * (t3 - .5)) * (.22 * seen)); m.var = vec2(.02 + .012 * (1 - seen)); m.rough = .42; m.film = .55 + .5 * fine.z; m.open = (1 - .4 * joint) * mix(.45, 1., smoothstep(0., 5., x.y)); }

// Lead sheets (uv in metres): standing seams every .62 m, laps every 2.6 m; each sheet has sagged a little and has its own grey. Small ones are the lids of the bazaar's lanterns
void lead(inout Mat m, Hit h, vec3 X, vec3 d, float fp) {
  vec2 x = h.uv; float w = fp / max(-dot(d, h.ng), .1), s = x.x / .62, i = floor(s), f = s - i, lap = x.y / 2.6 + .5 * mod(i, 2.), seam = pulse(s, w / .62, -.05, .05), seen = sat(1.5 - w / .62); bool lid = max(h.hi.x, h.hi.y) < 1.5; vec4 big = cloudy(X, .06, fp), fine = cloudy(X, .33, fp);
  uint id = lid ? seedOf(uint(int(X.x * .7) + 9000), uint(int(X.z * .7) + 9000) ^ h.num) : uint(int(i) * 91 + int(floor(lap)) * 17 + 50000) + h.num * 13u; float t1 = hash1(id), t2 = hash1(id + 1u), t3 = hash1(id + 2u); vec3 U = normalize(h.T), V = cross(h.n, U); float up_ = pulse(s, w / .62, .93, 1.), down = pulse(s, w / .62, 0., .07), tilt = up_ - down;      // the flanks of the seams: their mean over the pixel, what is left of them is scatter
  m.side = U; m.n = normalize(h.n + (lid ? (U * (t2 - .5) + V * (t3 - .5)) * .30 : U * tilt * .7 + (U * (t2 - .5) + V * (t3 - .5)) * (.035 * seen))); m.var = vec2(.012 + (lid ? 0. : .22 * max(up_ + down - tilt * tilt, 0.)), .012); m.alb = vec3(.118, .127, .142) * (.55 + .7 * big.y) * (.85 + .3 * fine.x) * mix(1., lid ? .65 + .7 * t1 : .86 + .28 * t1, lid ? 1. : seen) * (1 - .45 * pulse(lap, w / 2.6, 0., .02)) * (1 - .5 * seam); m.rough = mix(.25, .46, smoothstep(.3, .7, fine.z * .6 + big.x * .4)); m.f0 = .09; m.film = lid ? .1 + .5 * t1 * t1 : .35 + .5 * mix(.5, t1, seen); }

// What people put on their houses (src/city/things.cpp): 5 bits of the number are the paint, the rest is a seed
const uint THING = 1u << 27;
// A car in its own metres (see car() in things.cpp): panes between painted pillars, door gaps, arches, sills, lights, plates
void vehicle(inout vec3 a, inout Mat m, Hit h, vec3 d, float fp) {
  bool van = h.uv.y > 5, glass = h.type == T_GLASS; float ez = max(abs(dot(d, h.ng)), .12), H = van ? 1.95 : 1.46, y = h.uv.y - (van ? 10. : 0.), x = h.uv.x; vec2 w = fp * vec2(max(1., .8 / ez), max(1., abs(d.y) / ez)); vec3 black = vec3(.011); m.open = mix(.30, 1., smoothstep(.1, 1.1, y));
  if (abs(x) < 5) { float L = van ? 4.7 : 4.25, t = (y - .95) / (H - .98);
    if (glass) { float b0 = mix(-.47, van ? -.46 : -.40, t) * L, f0 = mix(van ? .31 : .235, van ? .16 : .05, t) * L, pane = band(y, van ? 1.06 : 1.00, H - .10, w.y) * band(x, van ? .22 * L - .75 : b0 + .20, f0 - .13, w.x) * (1 - band(x, -.16, -.06, w.x)); a = mix(a, black, pane); }
    else { float gap = max(max(band(x, .92, .94, w.x), band(x, -.12, -.10, w.x)), van ? 0. : band(x, -1.06, -1.04, w.x)) * band(y, .36, .95, w.y), arch = 0; for (float c = -.31; c < .4; c += .63) arch = max(arch, sat((.375 - length(vec2(x - c * L, y - .31))) / w.x + .5)); a = mix(a, black, max(max(gap, arch), .75 * band(y, 0., .40, w.y))); a *= 1 + .5 * band(y, .80, .82, w.y); m.film *= 1 - .9 * arch; }
  } else { bool back = x < 25; x -= back ? 20. : 30.; float s = abs(x);
    if (glass) a = mix(a, black, band(s, -1., .60, w.x) * band(y, 1.00, H - .09, w.y));
    else { a = mix(a, black, .75 * band(y, 0., .47, w.y)); a = mix(a, back ? vec3(.13, .006, .005) : vec3(.30, .31, .33), band(s, .48, .77, w.x) * band(y, back ? .62 : .58, back ? .84 : .73, w.y)); float plate = band(s, -1., .26, w.x) * band(y, .50, .61, w.y); a = mix(a, mix(vec3(.55), vec3(.05), max(every(x + 9, .072, 0., .042, w.x) * band(y, .525, .585, w.y) * band(x, -.20, .23, w.x), .8 * band(x, -.26, -.225, w.x))), plate); a = mix(a, black, back && y > .84 ? 0. : .6 * band(y, .87, .885, w.y)); }
  } }
void thing(inout Mat m, Hit h, vec3 d, float fp) {
  uint q = h.num & (THING - 1u), paint = q & 31u; float r = hash1((q >> 5) * 3u + 1u), r2 = hash1((q >> 5) * 3u + 2u); vec3 a = vec3(.015); m.rough = .45; m.f0 = .04; m.film = .8;
  switch (paint) {
    case 0u: a = mix(vec3(.30, .31, .32), vec3(.17, .12, .09), r * r * .8); m.rough = .34; m.f0 = .10; break;      // galvanized iron, some of it rusty
    case 1u: a = vec3(.50, .49, .45) * (.5 + .5 * r); m.rough = .30; break;
    case 2u: a = vec3(.035); m.rough = .30; break;
    case 3u: a = r < .3 ? vec3(.62, .62, .60) : r < .45 ? vec3(.42, .07, .06) : r < .6 ? vec3(.08, .13, .30) : r < .75 ? vec3(.45, .33, .12) : r < .88 ? vec3(.12, .26, .22) : vec3(.40, .22, .28); m.film = .3; break;      // washing
    case 4u: a = vec3(.33, .15, .08) * (.7 + .5 * r); break;
    case 5u: a = mix(vec3(.17, .10, .06), vec3(.36, .33, .29), step(.5, r)); break;
    case 6u: a = vec3(.035, .060, .020) * (.6 + r); m.film = .3; break;
    case 7u: a = vec3(.72, .72, .70); m.film = .3; break;      // a gull, its back, its beak
    case 8u: a = vec3(.33, .35, .38); m.film = .3; break;
    case 9u: a = vec3(.60, .36, .05); break;
    case 10u: a = vec3(.012, .016, .030); m.rough = .06; break;      // collectors
    case 11u: a = r < .45 ? vec3(.45, .45, .42) : r < .75 ? vec3(.05, .13, .30) : vec3(.05, .05, .055); m.rough = .28; break;
    case 12u: a = mix(vec3(.50, .45, .37), vec3(.45, .36, .28), r) * (.6 + .5 * r2); break;
    case 13u: a = r < .6 ? vec3(.05, .05, .055) : vec3(.40, .40, .38); m.rough = .35; break;
    case 14u: a = r < .30 ? vec3(.50, .50, .49) : r < .50 ? vec3(.02) : r < .70 ? vec3(.20, .21, .22) : r < .80 ? vec3(.28, .02, .02) : r < .90 ? vec3(.03, .06, .20) : vec3(.42, .30, .03); m.rough = .13; m.f0 = .05; m.film = 1; vehicle(a, m, h, d, fp); break;      // cars, every tenth a taxi
    case 16u: a = r < .35 ? vec3(.30, .03, .03) : r < .6 ? vec3(.04, .12, .07) : r < .8 ? vec3(.05, .08, .22) : vec3(.40, .33, .22); if (r2 > .5) a = mix(a, vec3(.55, .53, .48), every(h.uv.x, .5, 0., .25, max(fp, 1e-3))); m.film = .5; break; }      // awnings
  m.alb = a; }
