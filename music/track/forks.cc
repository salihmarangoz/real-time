// When does the tip of a stroke pass its forks? The picture's own channel (src/sky/bolt.cpp), with the ground height the city finds under it.
// Printed once, by hand, from the project folder:   g++ -std=c++20 -O2 -w -x c++ -o build/track/forks music/track/forks.cc && build/track/forks
#include "../../src/sky/bolt.cpp"
#include <cstdio>
#include <dirent.h>
void Groove::bad(double) {}
static float ground(float x, float z) {                               // the highest surface over (x, z): the first thing a ray from 2000 m above hits
  float best = 0; DIR* d = opendir("assets/city"); while (dirent* e = readdir(d)) { std::string n = e->d_name; if (n.size() < 5 || n.substr(n.size() - 4) != ".rtm" || !n.compare(0, 4, "tree")) continue;
    FILE* f = fopen(("assets/city/" + n).c_str(), "rb"); char t[4]; uint32_t h[3]; fread(t, 1, 4, f); fread(h, 4, 3, f); std::vector<f3> p(h[0]); fread(p.data(), 12, h[0], f); if (h[2] & 1) fseek(f, 12l * h[0], SEEK_CUR); if (h[2] & 2) fseek(f, 8l * h[0], SEEK_CUR); std::vector<uint32_t> i(3ul * h[1]); fread(i.data(), 4, i.size(), f); fclose(f);
    for (size_t k = 0; k < i.size(); k += 3) { f3 a = p[i[k]], b = p[i[k + 1]], c = p[i[k + 2]]; double D = (b.x - a.x) * (c.z - a.z) - (c.x - a.x) * (b.z - a.z); if (std::abs(D) < 1e-9) continue; double u = ((x - a.x) * (c.z - a.z) - (c.x - a.x) * (z - a.z)) / D, v = ((b.x - a.x) * (z - a.z) - (x - a.x) * (b.z - a.z)) / D; if (u >= 0 && v >= 0 && u + v <= 1) best = std::max(best, float(a.y + u * (b.y - a.y) + v * (c.y - a.y))); } }
  closedir(d); return best; }
int main() {
  const double beat = 1281.4;                                         // metres of light per beat; the tip climbs a third of it
  struct Q { const char* name; sky::Stroke s; f3 cam, at; }; for (Q q : {Q{"64.0", {.x = 0, .z = 0, .seed = 14, .leanX = 60, .leanZ = 90}, {2150, 90, -3187}, {2150 - .559f * 1000, 195, -3187 + .829f * 1000}}, {"80.0", {.x = 60, .z = -30, .seed = 5, .leanX = 60, .leanZ = 90}, {0, 0, 0}, {0, 0, 1}}}) {
    q.s.ground = ground(q.s.x, q.s.z); sky::Channel c = sky::makeChannel(q.s); printf("%s: ground %.2f m, enters the cloud after %.3f beats, %zu branches\n", q.name, q.s.ground, 3 * c.line[0][c.airNodes - 1].s / beat, c.line.size() - 1);
    f3 fw = norm(q.at - q.cam), r = norm(cross(fw, {0, 1, 0})); struct F { double t, len, w, x; }; std::vector<F> v;
    for (size_t i = 1; i < c.line.size(); i++) { auto& l = c.line[i]; double L = 0, W = 0; for (size_t k = 1; k < l.size(); k++) { double e = len(l[k].p - l[k - 1].p); L += e; W += e * l[k].w; } f3 d = l[0].p - q.cam; v.push_back({3 * l[0].s / beat * 4, L, W, dot(d, r) / dot(d, fw)}); }
    std::sort(v.begin(), v.end(), [](const F& a, const F& b) { return a.t < b.t; }); for (auto& f : v) if (f.t < 12.6) printf("  {%.3f, %.0f, %.1f, %+.4f}\n", f.t, f.len, f.w, f.x);      // sixteenths after the stroke began, metres, metres times brightness, place on the screen
    printf("tip:"); for (double t = 0; t <= 12; t += 1) { f3 d = c.at(float(t / 4 * beat / 3), 6) - q.cam; printf(" %+.4f", dot(d, r) / dot(d, fw)); } printf("\n"); }
}
