// Coarsens a fine, even triangle mesh to a wanted edge length that varies over the surface: neighbours that are too close are
// merged (one of the two is kept where it is, so every vertex stays exactly on the surface with its exact normal), then edges are
// flipped towards even angles. Better triangles for reflections than a quadric simplifier gives. Where the wanted length is below the mesh's
// own (tiny drops, threads), edges are first split, the new vertices on the curve that the two ends' normals describe.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <vector>

struct Coarsen {
  typedef uint32_t u32; struct P3 { float x, y, z; };
  std::vector<P3> pos, nrm; std::vector<float> size; std::vector<u32> tri;   // size: wanted edge length at each vertex
  std::vector<int> O, VC; std::vector<char> dead, lock; std::vector<u32> seen; u32 stamp = 0; size_t alive = 0;

  static P3 sub(P3 a, P3 b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
  static P3 cross(P3 a, P3 b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
  static float dot(P3 a, P3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
  static int next(int c) { return c % 3 == 2 ? c - 2 : c + 1; }
  static int prev(int c) { return c % 3 == 0 ? c + 2 : c - 1; }
  static float quality(P3 a, P3 b, P3 c) {                          // 1 for an even triangle, 0 for a line
    const P3 u = sub(b, a), v = sub(c, a), w = sub(c, b), n = cross(u, v); return 3.4641016f * std::sqrt(dot(n, n)) / (dot(u, u) + dot(v, v) + dot(w, w) + 1e-30f); }

  // corner table: O[c] is the corner across the edge opposite to corner c (-1 at a border). Vertices on odd edges are locked.
  void build() {
    const size_t nc = tri.size(), nv = pos.size(); O.assign(nc, -1); VC.assign(nv, -1); lock.assign(nv, 0); dead.assign(nc / 3, 0); seen.assign(nv, 0); alive = nc / 3;
    std::vector<u32> at(nv + 1, 0), list(nc); for (size_t c = 0; c < nc; c++) at[tri[next(c)] + 1]++; for (size_t v = 0; v < nv; v++) at[v + 1] += at[v];
    { std::vector<u32> k(at.begin(), at.end() - 1); for (size_t c = 0; c < nc; c++) list[k[tri[next(c)]]++] = c; }   // corners by the start of their opposite edge
    for (size_t c = 0; c < nc; c++) { const u32 a = tri[next(c)], b = tri[prev(c)]; int hit = -1, n = 0, same = 0; VC[tri[c]] = c;
      for (u32 k = at[b]; k < at[b + 1]; k++) if (tri[prev(list[k])] == a) { hit = list[k]; n++; }
      for (u32 k = at[a]; k < at[a + 1]; k++) same += tri[prev(list[k])] == b;
      if (n == 1 && same == 1) O[c] = hit; else lock[a] = lock[b] = 1; }
    std::vector<u32> deg(nv, 0); for (u32 v : tri) deg[v]++;        // a vertex where two sheets touch has more corners than one turn around it finds
    for (size_t v = 0; v < nv; v++) if (VC[v] >= 0 && !lock[v]) { u32 n = 0; int c = VC[v]; do { n++; const int o = O[next(c)]; if (o < 0) { n = 0; break; } c = next(o); } while (c != VC[v] && n <= deg[v]); if (n != deg[v]) lock[v] = 1; }
  }
  // Collapse v into its neighbour across corner c (tri[c] == v, w == the corner's prev vertex). Returns the worst new triangle's quality, or -1 if
  // it can't be done. A new triangle may be worse than `limit` only if the worst one around v already was.
  float tryCollapse(int c0, float limit) const {
    const u32 v = tri[c0], w = tri[prev(c0)]; const P3 pw = pos[w]; const int second = next(O[next(c0)]);   // triangles c0 and second hold the edge v-w
    const u32 s = const_cast<Coarsen*>(this)->mark(w); int common = 0; float worst = 1, was = 1; int c = c0;
    do { const u32 a = tri[next(c)], b = tri[prev(c)]; if (seen[a] == s && a != w) common++;
      const P3 A = pos[a], B = pos[b]; const float q0 = quality(pos[v], A, B); was = std::min(was, q0);
      if (c != c0 && c != second) { const P3 n = cross(sub(A, pw), sub(B, pw)); const float l = std::sqrt(dot(n, n)), q = quality(pw, A, B); worst = std::min(worst, q);
        if (!(dot(n, nrm[a]) > .25f * l && dot(n, nrm[b]) > .25f * l && dot(n, nrm[w]) > .25f * l) && !(q < .02f && q0 < .02f)) return -1; }
      c = next(O[next(c)]); } while (c != c0);
    return common == 2 && worst >= std::min(limit, was) && apart(c0, second) && apart(second, c0) ? std::max(worst, 1e-6f) : -1;
  }
  // The triangle of corner c goes and its two outer neighbours are glued together: they have to be two, and neither of them the triangle that goes with it.
  // Where sheets touch they may not be; mark() sees only one of the sheets there.
  bool apart(int c, int mate) const { int t[3], n = 0; for (int k = c - c % 3, e = k + 3; k < e; k++) if (O[k] < 0) t[n++] = -1 - k; else if (O[k] / 3 != mate / 3) t[n++] = O[k] / 3; return n == 2 && t[0] != t[1]; }
  u32 mark(u32 w) { stamp++; int c = VC[w]; const int c0 = c; do { seen[tri[next(c)]] = stamp; seen[tri[prev(c)]] = stamp; const int o = O[next(c)]; if (o < 0) { c = c0; do { seen[tri[next(c)]] = stamp; seen[tri[prev(c)]] = stamp; const int q = O[prev(c)]; if (q < 0) break; c = prev(q); } while (c != c0); break; } c = next(o); } while (c != c0); return stamp; }
  void collapse(int c0) {
    const u32 v = tri[c0], w = tri[prev(c0)]; const int second = next(O[next(c0)]); int c = c0; std::vector<int>& ring = tmp; ring.clear(); do { ring.push_back(c); c = next(O[next(c)]); } while (c != c0);
    for (int k : ring) tri[k] = w;
    auto drop = [&](int cv) { const int t = cv / 3; int side[2], n = 0; for (int k = 3 * t; k < 3 * t + 3; k++) { if (O[k] >= 0 && O[k] / 3 == other) continue; side[n < 2 ? n++ : 1] = O[k]; }   // glue the two outer neighbours together
      if (side[0] >= 0) O[side[0]] = side[1]; if (side[1] >= 0) O[side[1]] = side[0]; dead[t] = 1; alive--;
      for (int k = 0; k < 2; k++) if (side[k] >= 0) { VC[tri[next(side[k])]] = next(side[k]); VC[tri[prev(side[k])]] = prev(side[k]); } };
    other = second / 3; const int first = c0 / 3; drop(c0); other = first; drop(second); VC[v] = -1;
  }
  std::vector<int> tmp; int other = -1;

  std::vector<char> kept;
  void merge(float s, float limit) {                                // a vertex with a neighbour closer than s times the wanted length goes, unless something was merged into it in this pass
    kept.assign(pos.size(), 0);
    for (u32 v = 0; v < pos.size(); v++) { if (VC[v] < 0 || lock[v] || kept[v]) continue; float best = -1; int at = -1; const int c0 = VC[v]; int c = c0;
      do { const u32 w = tri[prev(c)]; const P3 d = sub(pos[w], pos[v]); const float L = s * std::min(size[v], size[w]); if (dot(d, d) < L * L && O[next(c)] >= 0) { const float q = tryCollapse(c, std::max(limit, best)); if (q > best) { best = q; at = c; } } c = next(O[next(c)]); } while (c != c0);
      if (at >= 0) { kept[tri[prev(at)]] = 1; collapse(at); } }
  }
  bool joined(u32 a, u32 b) { const u32 s = mark(a); return seen[b] == s; }
  int flips() {                                                     // Delaunay flips on the surface
    int n = 0; for (int c = 0; c < (int)tri.size(); c++) { if (dead[c / 3]) continue; const int o = O[c]; if (o < c) continue; const u32 p = tri[c], a = tri[next(c)], b = tri[prev(c)], q = tri[o]; if (p == q) continue;
      const P3 P = pos[p], A = pos[a], B = pos[b], Q = pos[q], u = sub(A, P), v = sub(B, P), x = sub(A, Q), y = sub(B, Q);
      const float cp = dot(u, v) / std::sqrt(dot(u, u) * dot(v, v) + 1e-30f), cq = dot(x, y) / std::sqrt(dot(x, x) * dot(y, y) + 1e-30f); if (cp + cq > -1e-3f) continue;   // angles add up to less than 180 degrees
      const P3 n1 = cross(sub(A, P), sub(Q, P)), n2 = cross(sub(Q, P), sub(B, P)); const float l1 = std::sqrt(dot(n1, n1)), l2 = std::sqrt(dot(n2, n2));
      if (!(dot(n1, nrm[p]) > .5f * l1 && dot(n1, nrm[a]) > .5f * l1 && dot(n1, nrm[q]) > .5f * l1 && dot(n2, nrm[p]) > .5f * l2 && dot(n2, nrm[b]) > .5f * l2 && dot(n2, nrm[q]) > .5f * l2)) continue;
      if (joined(p, q)) continue;
      // (p a b)(q b a) -> (p a q)(q b p)
      const int cn = next(c), cb = prev(c), on = next(o), oa = prev(o), Ob = O[cn], Oq = O[on]; (void)cb; (void)oa;   // Ob: across b-p; Oq: across a-q
      tri[cb] = q; tri[oa] = p; O[c] = Oq; if (Oq >= 0) O[Oq] = c; O[o] = Ob; if (Ob >= 0) O[Ob] = o; O[cn] = on; O[on] = cn;
      VC[p] = c; VC[a] = cn; VC[q] = o; VC[b] = on; n++; }
    return n;
  }
  void refine() {
    std::unordered_map<uint64_t, u32> mid; std::vector<char> near(pos.size(), 0); auto key = [](u32 a, u32 b) { return a < b ? uint64_t(a) << 32 | b : uint64_t(b) << 32 | a; };
    for (size_t i = 0; i < tri.size(); i += 3) for (int k = 0; k < 3; k++) { const u32 a = tri[i + k], b = tri[i + (k + 1) % 3]; const float s = std::min(size[a], size[b]); if (s > 1.2f) continue; const P3 d = sub(pos[b], pos[a]); const float l2 = dot(d, d); if (l2 < 1.7f * s * s) continue;
      auto [it, fresh] = mid.try_emplace(key(a, b), (u32)pos.size()); if (!fresh) continue; const P3 A = pos[a], B = pos[b], na = nrm[a], nb = nrm[b]; P3 n = { na.x + nb.x, na.y + nb.y, na.z + nb.z }; const float l = std::sqrt(dot(n, n)); if (!(l > .3f)) n = na; else n = { n.x / l, n.y / l, n.z / l };
      const float l1 = std::sqrt(l2), h = std::min(std::max((dot(d, nb) - dot(d, na)) / 8, -.12f * l1), .12f * l1); pos.push_back({ (A.x + B.x) / 2 + h * n.x, (A.y + B.y) / 2 + h * n.y, (A.z + B.z) / 2 + h * n.z }); nrm.push_back(n); size.push_back(s); near.push_back(1); near[a] = near[b] = 1; }   // only the part the two ends agree on: the bulge
    if (mid.empty()) return; const size_t nt = tri.size();
    for (size_t i = 0; i < nt; i += 3) { const u32 v[3] = { tri[i], tri[i + 1], tri[i + 2] }; if (near[v[0]] + near[v[1]] + near[v[2]] < 2) continue; u32 m[3]; int n = 0; for (int k = 0; k < 3; k++) { auto it = mid.find(key(v[k], v[(k + 1) % 3])); m[k] = it == mid.end() ? ~0u : it->second; n += m[k] != ~0u; }
      auto put = [&](size_t at, u32 a, u32 b, u32 c) { if (at < nt) { tri[at] = a; tri[at + 1] = b; tri[at + 2] = c; } else { tri.push_back(a); tri.push_back(b); tri.push_back(c); } };
      if (n == 3) { put(i, m[0], m[1], m[2]); put(nt, v[0], m[0], m[2]); put(nt, v[1], m[1], m[0]); put(nt, v[2], m[2], m[1]); }
      else if (n) { int k = 0; if (n == 1) { while (m[k] == ~0u) k++; put(i, v[k], m[k], v[(k + 2) % 3]); put(nt, m[k], v[(k + 1) % 3], v[(k + 2) % 3]); }
        else { while (m[k] != ~0u) k++; const u32 a = v[k], b = v[(k + 1) % 3], c = v[(k + 2) % 3], p = m[(k + 1) % 3], q = m[(k + 2) % 3]; put(i, c, q, p); put(nt, a, b, p); put(nt, a, p, q); } } }
  }
  void run() {
    refine(); refine(); build(); for (float s : { .16f, .28f, .4f, .5f, .58f, .58f }) { merge(s, .35f); flips(); } merge(.58f, .2f);   // ends with mean edges of about the wanted length
    for (int k = 0; k < 4 && flips(); k++) {}
    compact();
  }
  void compact() { size_t n = 0; for (size_t t = 0; t < dead.size(); t++) if (!dead[t]) { for (int k = 0; k < 3; k++) tri[n * 3 + k] = tri[t * 3 + k]; n++; } tri.resize(n * 3);
    std::vector<u32> map(pos.size(), ~0u); u32 m = 0; for (u32& v : tri) { if (map[v] == ~0u) map[v] = m++; } std::vector<P3> p(m), q(m); std::vector<float> s(m); for (size_t v = 0; v < pos.size(); v++) if (map[v] != ~0u) { p[map[v]] = pos[v]; q[map[v]] = nrm[v]; s[map[v]] = size[v]; } for (u32& v : tri) v = map[v]; pos.swap(p); nrm.swap(q); size.swap(s); }

  // Wanted lengths: triangles may stand off the surface by about `e` (edge^2 * curvature / 8 = e), between lo and hi, changing by at most `grade` per length. e is chosen for `target` triangles.
  // Round things keep at least 2 pi / turn edges around them, however small they are.
  float plan(const std::vector<float>& curvature, float lo, float hi, float grade, float turn, size_t target) {
    const size_t nv = pos.size(); std::vector<float> area(nv, 0); for (size_t i = 0; i < tri.size(); i += 3) { const P3 n = cross(sub(pos[tri[i + 1]], pos[tri[i]]), sub(pos[tri[i + 2]], pos[tri[i]])); const float a = std::sqrt(dot(n, n)) / 6; for (int k = 0; k < 3; k++) area[tri[i + k]] += a; }
    std::vector<u32> e; e.reserve(tri.size()); for (size_t i = 0; i < tri.size(); i += 3) for (int k = 0; k < 3; k++) { const u32 a = tri[i + k], b = tri[i + (k + 1) % 3]; if (a < b) { e.push_back(a); e.push_back(b); } }
    std::vector<float> len(e.size() / 2); for (size_t i = 0; i < len.size(); i++) { const P3 d = sub(pos[e[2 * i]], pos[e[2 * i + 1]]); len[i] = grade * std::sqrt(dot(d, d)); }
    float a = 1e-4f, b = 2; size.resize(nv);
    for (int it = 0; it < 9; it++) { const float m = std::sqrt(a * b); for (size_t v = 0; v < nv; v++) { const float k = std::max(curvature[v], 1e-6f); size[v] = std::min(std::max(std::min(std::sqrt(8 * m / k), turn / k), lo), hi); }
      for (int sweep = 0; sweep < 6; sweep++) { auto relax = [&](size_t i) { float &p = size[e[2 * i]], &q = size[e[2 * i + 1]]; const float l = len[i]; if (p > q + l) p = q + l; else if (q > p + l) q = p + l; }; if (sweep & 1) for (size_t i = len.size(); i-- > 0;) relax(i); else for (size_t i = 0; i < len.size(); i++) relax(i); }
      double n = 0; for (size_t v = 0; v < nv; v++) n += area[v] / (double(size[v]) * size[v]); n *= 2.31; if (n > target) a = m; else b = m; }
    return b;
  }
};
