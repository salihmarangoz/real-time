// Pack .rtm frames into one .rts (layout: src/core/meshseq.h), or check a .rts against the .rtm files it came from.
//   pack OUT.rts LIST      LIST: lines "seconds path.rtm"
//   pack -check FILE.rts LIST
//   pack -get FILE.rts FRAME OUT.rtm     one frame as a mesh file
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include "../../src/core/meshseq.h"

struct Rtm { std::vector<float> pos, nrm; std::vector<uint32_t> idx; };
static Rtm read(const std::string& path) {
  FILE* f = fopen(path.c_str(), "rb"); uint32_t h[4]; if (!f || fread(h, 4, 4, f) != 4 || memcmp(h, "RTM1", 4) || h[3] != 1) { fprintf(stderr, "bad mesh %s\n", path.c_str()); exit(1); }
  Rtm m; m.pos.resize(h[1] * 3ul); m.nrm.resize(h[1] * 3ul); m.idx.resize(h[2] * 3ul);
  if (fread(m.pos.data(), 12, h[1], f) != h[1] || fread(m.nrm.data(), 12, h[1], f) != h[1] || fread(m.idx.data(), 12, h[2], f) != h[2]) { fprintf(stderr, "short mesh %s\n", path.c_str()); exit(1); }
  fclose(f); return m;
}
static int16_t snorm(float v) { return (int16_t)std::lround(std::clamp(v, -1.f, 1.f) * 32767); }

int main(int argc, char** argv) {
  if (argc == 5 && !strcmp(argv[1], "-get")) {
    MeshSeq s; const int i = atoi(argv[3]); std::vector<float> pos, nrm; std::vector<uint32_t> idx; if (!s.open(argv[2]) || i < 0 || i >= s.count() || !s.decode(i, pos, nrm, idx)) { fprintf(stderr, "no frame %d in %s\n", i, argv[2]); return 1; }
    FILE* f = fopen(argv[4], "wb"); if (!f) { perror(argv[4]); return 1; } const uint32_t h[3] = { (uint32_t)(pos.size() / 3), (uint32_t)(idx.size() / 3), 1 }; fwrite("RTM1", 1, 4, f); fwrite(h, 4, 3, f); fwrite(pos.data(), 4, pos.size(), f); fwrite(nrm.data(), 4, nrm.size(), f); fwrite(idx.data(), 4, idx.size(), f); return fclose(f) != 0;
  }
  const bool check = argc > 1 && !strcmp(argv[1], "-check"); if (argc != 3 + check) { fprintf(stderr, "pack [-check] FILE.rts LIST\n"); return 1; }
  const char* file = argv[1 + check]; std::ifstream list(argv[2 + check]); std::vector<std::pair<double, std::string>> in; double t; std::string p; while (list >> t >> p) in.push_back({ t, p });
  if (!check) {
    std::vector<MeshSeq::Entry> table; FILE* f = fopen(file, "wb"); if (!f) { perror(file); return 1; } uint64_t at = 8 + in.size() * sizeof(MeshSeq::Entry); fseek(f, at, SEEK_SET);
    meshopt_encodeVertexVersion(1); meshopt_encodeIndexVersion(1); size_t tris = 0, most = 0;
    for (auto& [time, path] : in) {
      Rtm m = read(path); MeshSeq::Entry e{}; e.time = (float)time; e.vertices = m.pos.size() / 3; e.triangles = m.idx.size() / 3; tris += e.triangles; most = std::max<size_t>(most, e.triangles);
      for (int a = 0; a < 3; a++) { e.lo[a] = 1e9; e.hi[a] = -1e9; for (size_t i = a; i < m.pos.size(); i += 3) { e.lo[a] = std::min(e.lo[a], m.pos[i]); e.hi[a] = std::max(e.hi[a], m.pos[i]); } }
      // the rest level y = 0 must be one of the 65536 steps, so that the flat edge is exactly flat
      { const double s = (double(e.hi[1]) - e.lo[1]) / 65533, k = std::ceil(-e.lo[1] / s); e.lo[1] = float(-k * s); e.hi[1] = float((65535 - k) * s); }
      std::vector<MeshSeq::Vertex> v(e.vertices);
      for (size_t i = 0; i < v.size(); i++) { uint16_t q[3]; for (int a = 0; a < 3; a++) q[a] = (uint16_t)std::clamp(std::lround((double(m.pos[3 * i + a]) - e.lo[a]) / (double(e.hi[a]) - e.lo[a]) * 65535), 0l, 65535l);
        float x = m.nrm[3 * i], y = m.nrm[3 * i + 1]; const float z = m.nrm[3 * i + 2], s = 1 / (std::fabs(x) + std::fabs(y) + std::fabs(z)); x *= s; y *= s; if (z < 0) { const float a = (1 - std::fabs(y)) * (x < 0 ? -1 : 1), b = (1 - std::fabs(x)) * (y < 0 ? -1 : 1); x = a; y = b; }
        v[i] = { q[0], q[1], q[2], 0, snorm(x), snorm(y) }; }
      std::vector<unsigned char> a(meshopt_encodeVertexBufferBound(v.size(), 12)), b(meshopt_encodeIndexBufferBound(m.idx.size(), v.size()));
      a.resize(meshopt_encodeVertexBufferLevel(a.data(), a.size(), v.data(), v.size(), 12, 3)); b.resize(meshopt_encodeIndexBuffer(b.data(), b.size(), m.idx.data(), m.idx.size()));
      e.vertexAt = at; e.vertexBytes = a.size(); at += a.size(); e.indexAt = at; e.indexBytes = b.size(); at += b.size(); fwrite(a.data(), 1, a.size(), f); fwrite(b.data(), 1, b.size(), f); table.push_back(e);
    }
    const uint32_t n = table.size(); fseek(f, 0, SEEK_SET); fwrite("RTS1", 1, 4, f); fwrite(&n, 4, 1, f); fwrite(table.data(), sizeof(MeshSeq::Entry), n, f); if (fclose(f)) { perror(file); return 1; }
    printf("%s: %u frames, %.1f MB, triangles: mean %zu, most %zu\n", file, n, at / 1e6, tris / std::max<size_t>(n, 1), most); return 0;
  }
  MeshSeq s; if (!s.open(file)) { fprintf(stderr, "can't open %s\n", file); return 1; } if (s.count() != (int)in.size()) { fprintf(stderr, "%d frames, %zu expected\n", s.count(), in.size()); return 1; }
  double worstP = 0, worstN = 0, ms = 0, msMost = 0; int wrong = 0;
  for (int i = 0; i < s.count(); i++) {
    const Rtm m = read(in[i].second); const auto& e = s.frames[i]; std::vector<float> pos, nrm; std::vector<uint32_t> idx; std::vector<MeshSeq::Vertex> raw(e.vertices); std::vector<uint32_t> rawIdx(e.triangles * 3ul);
    const auto t0 = std::chrono::steady_clock::now(); bool ok = s.decode(i, raw.data(), rawIdx.data()); const double d = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(); ms += d; msMost = std::max(msMost, d);
    ok = ok && s.decode(i, pos, nrm, idx) && pos.size() == m.pos.size() && idx.size() == m.idx.size() && std::fabs(e.time - in[i].first) < 1e-6; double step = 0; for (int a = 0; a < 3; a++) step = std::max(step, (double(e.hi[a]) - e.lo[a]) / 65535);
    for (size_t k = 0; ok && k < pos.size(); k++) { const double q = std::fabs(pos[k] - m.pos[k]); worstP = std::max(worstP, q); if (q > .51 * step + 1e-8) ok = false; if (k % 3 == 1 && m.pos[k] == 0 && std::fabs(pos[k]) > 1e-9) ok = false; }
    for (size_t k = 0; ok && k < nrm.size(); k += 3) { const double x = nrm[k] - m.nrm[k], y = nrm[k + 1] - m.nrm[k + 1], z = nrm[k + 2] - m.nrm[k + 2], a = std::sqrt(x * x + y * y + z * z) * 57.29578; worstN = std::max(worstN, a); if (a > .02) ok = false; }
    for (size_t k = 0; ok && k < idx.size(); k += 3) { const uint32_t *a = &idx[k], *b = &m.idx[k]; const int r = a[0] == b[0] ? 0 : a[0] == b[1] ? 1 : 2; ok = a[0] == b[r] && a[1] == b[(r + 1) % 3] && a[2] == b[(r + 2) % 3]; }   // the codec may rotate a triangle
    if (!ok) { wrong++; printf("frame %d differs from %s\n", i, in[i].second.c_str()); }
  }
  printf("%s: %d frames checked, %d wrong; worst position error %.2f micrometres, normal %.4f degrees; decoding %.2f ms a frame, at most %.2f\n", file, s.count(), wrong, worstP * 1e6, worstN, ms / s.count(), msMost); return wrong != 0;
}
