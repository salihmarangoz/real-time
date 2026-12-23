#include "sprites.h"
#include <functional>

// Seen in high-speed films (Cummer et al. 2006, Stenbaek-Nielsen and McHarg 2008): streamers start near 75 km, race down, split and
// thin out into beads of blue; a little later a brush of wide red ones shoots up from the same place and frays into a diffuse top.
std::vector<SpriteNode> makeSprite(SpriteKind kind, uint32_t seed, float size) {
  std::vector<SpriteNode> out; uint32_t line = 0, n = seed * 7919u; auto rnd = [&] { return hash1(n++); }; auto gauss = [&] { return (rnd() + rnd() + rnd() + rnd() - 2) * 1.0f; };
  struct Start { f3 p, d; float w, I, s, len, curl; bool up; int depth; float blue = 1; }; std::vector<Start> todo;
  auto run = [&](Start a) {                      // one streamer; its branches go on the list, so that a line's nodes stay together
    uint32_t id = line++; const bool up = a.up; f3 p = a.p, d = a.d; float s = a.s, step = up ? .6f : .40f; int N = std::max(4, int(a.len / step)); f3 drift(gauss() * .16f, gauss() * .16f, 0), kink; float bead = 1 + rnd() * 5, glow = 0; f3 home = d;
    for (int i = 0; i <= N; i++) {
      float u = float(i) / N, z = p.z, k = up ? std::pow(1 - u, 1.6f) * smooth(0, .12f, u + .02f) : std::pow(1 - u, .7f) * (a.depth ? smooth(-.02f, .03f, u) : smooth(0, .12f, u)) * (.72f + .28f * std::sin(s * 1.9f + a.curl * 900)), blue = up ? 0 : sat((62 - z) / 15) * a.blue, b = a.I * k * std::exp(glow); glow = glow * .86f + .42f * gauss();
      if (!up && z < 66) { bead -= step; if (bead < 0) { b = std::max(b * 3.f, .25f * a.I); bead = 1.5f + 9 * rnd() * rnd(); } }                    // beads stay bright where the streamers have thinned out
      out.push_back({p, a.w * (up ? 1 + 3.4f * u : 1 - .6f * u), b, s, blue, id});
      kink = kink * .8f + f3(gauss(), gauss(), gauss() * .3f) * a.curl; f3 aim = up ? norm(home + f3(home.x, home.y, 0) * (1.3f * u) + drift) : norm(home * (1 - .85f * u) + f3(drift.x, drift.y, -1) * (.35f + .9f * u)); d = norm(d * .80f + aim * .20f + kink);
      float left = a.len * (1 - u); if (a.depth < 3 && i > 2 && left > 2.5f && rnd() < (up ? .10f : .075f) * (a.depth ? .8f : 1)) { float an = rnd() * 2 * kPi, t = (up ? .30f : .22f) + .25f * rnd(); todo.push_back({p, norm(d + f3(std::cos(an), std::sin(an), 0) * t), a.w * (up ? .9f : .7f) * (up ? 1 + 2 * u : 1), b * (.35f + .5f * rnd()), s, left * (.4f + .55f * rnd()), a.curl * 1.1f, up, a.depth + 1, a.blue}); }
      p += d * step; s += step;
    }
  };
  // No two are alike: how many cores, how wide, how far its tendrils spread, how high it starts. A few long bright tendrils, many short faint ones
  float many = rnd(), open = .2f + .5f * rnd(), R = (kind == JELLY ? 9 + 5 * rnd() : kind == CARROT ? 1.4f + 2.6f * rnd() : .15f) * size; int cores = kind == JELLY ? 18 + int(16 * many) : kind == CARROT ? 4 + int(9 * many) : 1; float z0 = 75.5f + 2.2f * gauss();
  if (kind != COLUMN) { uint32_t id = line++; const float L = R + 12 * size; for (int i = 0; i <= 14; i++) { float u = i / 7.f - 1; out.push_back({f3(0, L * u, z0 + 4), 4.2f * size, .0016f * (1 - u * u) * (1 - u * u) * (1 - u * u), 6 * std::abs(u) - 2, 0, id}); } }      // the halo: a flat disc of red that is there first
  for (int k = 0; k < cores; k++) {
    float an = k * 2.399963f + rnd() * .9f, r = R * std::sqrt((k + .3f) / cores) * (.8f + .4f * rnd()), q = r / std::max(R, .1f); f3 c(r * std::cos(an), r * std::sin(an), z0 - (kind == JELLY ? 5.5f * q * q : 1.5f * q) + (kind == COLUMN ? 1.f : 2.4f) * gauss()), o(std::cos(an) * q, std::sin(an) * q, 0);
    float g = kind == COLUMN ? 1.f : std::exp(1.5f * gauss()) * (1.15f - .7f * q), lag = q * 5 + rnd() * 5; int down = kind == JELLY ? 2 + int(4 * rnd()) : kind == CARROT ? 3 + int(5 * rnd()) : 1, up = kind == COLUMN ? 1 : kind == JELLY ? 3 : 5;
    { uint32_t id = line++; float l = kind == COLUMN ? 1.f : .35f + .9f * rnd(); f3 p = c + f3(gauss() * .2f, gauss() * .2f, .6f + 2.6f * l); for (int i = 0; i < 9; i++) { float u = i / 8.f; out.push_back({p, .13f * (1 - .4f * u), 1.3f * g * std::sin(kPi * u), lag + 2 + 5.4f * l * u, .0f, id}); p += f3(gauss() * .07f, gauss() * .07f, -.68f) * l; } }                  // the bright core
    for (int j = 0; j < down; j++) { float t = kind == COLUMN ? .02f : .10f + .32f * rnd(), b = rnd() * 2 * kPi; todo.push_back({c, norm(f3(std::cos(b) * t, std::sin(b) * t, -1) + o * (kind == JELLY ? .20f : open)), .045f + .05f * rnd(), .85f * g * std::exp(1.5f * gauss()), lag, (kind == COLUMN ? 12 + 12 * rnd() : 8 + 30 * std::pow(rnd(), 1.5f)) * size, kind == COLUMN ? .010f : .018f + .026f * rnd(), false, 0, rnd() < .55f ? 1.f : .3f}); }
    for (int j = 0; j < up; j++) { float t = kind == COLUMN ? .03f : .30f + .75f * rnd(), b = rnd() * 2 * kPi; todo.push_back({c + f3(0, 0, 1.f), norm(f3(std::cos(b) * t, std::sin(b) * t, 1) + o * .6f), kind == COLUMN ? .12f : .26f, (kind == COLUMN ? .3f : .055f) * std::sqrt(g), lag + 5, (kind == COLUMN ? 6 : 7 + 9 * rnd()) * size, .04f, true, 0}); }
    for (size_t i = 0; i < todo.size(); i++) { Start a = todo[i]; run(a); } todo.clear(); }
  return out;
}
