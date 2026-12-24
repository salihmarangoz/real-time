// Every sound of the kit alone, for the ear and for the spectrogram:   music/track/lab.sh [what]   -> out/track/sounds/*.wav
#include "kit.h"
static const std::string OUT = "out/track/sounds/"; static std::string what;
static void out(const std::string& n, std::function<St()> make) { if (what != "all" && n.find(what) == std::string::npos) return; St x = make(), y(x.n() + 4800); add(y, x, 2400); save(OUT + n + ".wav", norm(y, .9)); }
static St line(const std::string& l, int len16, std::function<double(double)> note = nullptr) { St o(len16 * S16); if (!note) note = [](double s) { return hz(motif(32, s)); }; for (auto& y : lyrics(l, note)) add(o, growl(y, uint64_t(y.s) + 7), std::lround(y.s * S16)); return o; }

int main(int argc, char** argv) {
  what = argc > 1 ? argv[1] : "all"; const double S = double(S16) / SR; auto Gb = [](double s) { return hz(s < 11 ? "Gb2" : "F2"); };
  out("growl_bar", [&] { return line("0+4gaO9| 6+3gaO8 9+2duo5! 11+2gaO8 13+3duo6\\", 16); });
  out("growl_vowels", [&] { return line("0+4guo9 4+4goO9 8+4gOa9 12+4gaA9 16+4geI9", 20, [](double) { return hz("F2"); }); });
  out("growl_marks", [&] { return line("0+3gaO9/ 4+3gaO9\\ 8+3gaO9^ 12+3guA9< 16+3guA9> 20+3gaO9| 24+3gaO9! 28+3gaO9*", 32, [](double) { return hz("F2"); }); });
  out("words_xy", [&] { return line("0+5=REAL9 12+4=TIME9", 20, Gb); }); out("words_close", [&] { return line("0+4=REAL9 4+5=TIME9", 12, [](double s) { return hz(s < 4 ? "Bb2" : "Gb2"); }); });
  out("melt_time", [&] { Syl y; y.word = "TIME"; y.f = hz("Gb2"); y.len = 12; y.drops = melt(y.f, 1.6, 4, {5, 7, 9, 11}); St o(12 * S16); add(o, growl(y, 5), 0); return o; });
  out("melt_wind", [&] { Syl y; y.word = "TIME"; y.f = hz("Gb2"); y.len = 12; y.drops = melt(y.f, 1.6, 4, {5, 6, 7}, 8, 12); St o(12 * S16); add(o, growl(y, 5), 0); return o; });
  out("melt_growl", [&] { Syl y; y.f = hz("Gb2"); y.len = 12; y.p = .2; y.drops = melt(y.f, 1.6, 4, {5, 7, 9, 11}); St o(12 * S16); add(o, growl(y, 5), 0); return o; });
  out("voice", [&] { return voice({{0, 1.2, hz("F2"), .8}, {1.2, .7, hz("C3"), 1}, {1.9, .8, hz("Db3"), 1}, {2.7, 1.2, hz("A2"), .9}}, 4.6, 3); });
  out("choir", [&] { return choir({{0, 5, "F3", 1, 'a', 'a'}, {6, 2.5, "C4", .9, 'O', 'O'}, {9, 3.5, "Db4", 1, 'a', 'a'}, {13, 2.5, "A3", .85, 'O', 'O'}, {16, 3.5, "Bb3", .9, 'O', 'a'}, {20, 9, "Gb3", 1, 'a', 'a'}}, 32 * S, 14, 3); });
  out("choir_words", [&] { return choir({{0, 5, "Gb3", 1, 'R', 'R'}, {12, 5, "F3", 1, 'T', 'T'}}, 18 * S, 12, 3); }); out("choir_words_close", [&] { return choir({{0, 4, "Gb3", 1, 'R', 'R'}, {4, 5, "F3", 1, 'T', 'T'}}, 10 * S, 12, 3); });
  out("breath_in", [&] { return breath(1.6, true, 3); }); out("breath_out", [&] { return breath(3, false, 3); });
  out("boom", [&] { return boom(3.5, 1); }); out("boom_steel", [&] { return boom(3.5, 1, .8); }); out("knock", [&] { return St(knock(1, 3)); });
  out("snare", [&] { return St(snare(1, 3)); }); out("hat", [&] { return hat(.03, 1, 3); }); out("hat_open", [&] { return hat(.1, 1, 3); }); out("splash", [&] { return splash(1, 3); }); out("ghost", [&] { return ghost(1, 3); });
  out("grit", [&] { return grit(.5, .11, 3); }); out("rain", [&] { return rain(2, 3); }); out("drops", [&] { return drops(1.5, 3000, .5, 9, 2.5, .35, 3); }); out("plink", [&] { return plink(); });
  out("slab", [&] { return strike(slab(), .3, 3, .8); }); out("gate", [&] { return strike(gate(), 2.5, 3, .6); }); out("semantron", [&] { return semantron({hz("F3"), hz("C4")}, 1.2, 1, 3); }); out("stab", [&] { return stab({hz("F3"), hz("C4"), hz("F4")}, 200, 3); }); out("iron", [&] { return iron({hz("F3"), hz("C4"), hz("F4")}, 1, 1, 3); });
  for (const char* r : {"snare", "growl", "plink"}) {                 // the rooms, each with three sounds
    auto src = [=] { return r[0] == 's' ? St(snare(1, 3)) : r[0] == 'p' ? plink() : line("0+3gaO9|", 3); }; auto in = [=](const St& ir, double sec) { St x = src(), o(int(sec * SR)); add(o, x, 0, .5); St w = norm(wet(x, ir, 200, o.n())); add(o, w, 0, .5); fadeEnd(o, 50); return o; }; const std::string n = r;
    for (char k : {'c', 'p', 'k', 'h'}) out("room_" + std::string(1, k) + "_" + n, [=] { return in(walls(k, 87.35, 3), 1); });
    out("room_hall_" + n, [=] { return in(hall(), 6); }); out("room_cistern_" + n, [=] { return in(cistern(6, .6, 3), 6); });
    out("room_water_" + n, [=] { St x = src(); x.l.resize(SR); x.r.resize(SR); return underwater(x); }); out("room_open_" + n, [=] { St x = src(); x.l.resize(2 * SR); x.r.resize(2 * SR); return openAir(x); }); out("room_space_" + n, [=] { St x = src(); x.l.resize(8 * SR); x.r.resize(8 * SR); return deepSpace(x); });
    out("room_shrinks_" + n, [=] { St x = src(); x.l.resize(3 * SR); x.r.resize(3 * SR); return room(x, [](double t) { return std::pow(.05, clamp(t / 2, 0, 1)); }, 6, [](double) { return 6000.; }, 3); }); }
}
