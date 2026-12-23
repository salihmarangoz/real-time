// A sequence of triangle meshes in one file (.rts): opened as memory, frames decoded one by one.
//   "RTS1", u32 frameCount, frameCount entries of 60 bytes (Entry, packed), then the blobs; offsets count from the file's start.
//   vertices: 12 bytes {u16 x, y, z in the frame's bounds, u16 0, i16 octahedral normal x, y}, meshopt vertex codec
//   indices: u32 triples, counter-clockwise seen from the air, meshopt index codec
#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>
#include "os.h"
#include "../../third_party/meshoptimizer/meshoptimizer.h"

struct MeshSeq {
#pragma pack(push, 1)
  struct Entry { float time, lo[3], hi[3]; uint32_t vertices, triangles; uint64_t vertexAt; uint32_t vertexBytes; uint64_t indexAt; uint32_t indexBytes; };
#pragma pack(pop)
  struct Vertex { uint16_t x, y, z, pad; int16_t nx, ny; };         // as stored: can go to the GPU as it is
  static_assert(sizeof(Entry) == 60 && sizeof(Vertex) == 12);
  const uint8_t* data = nullptr; size_t size = 0; std::vector<Entry> frames;

  ~MeshSeq() { close(); }
  MeshSeq() = default; MeshSeq(const MeshSeq&) = delete; MeshSeq& operator=(const MeshSeq&) = delete;
  void close() { if (data) os::unmap(data, size); data = nullptr; size = 0; frames.clear(); }
  bool open(const char* path) {
    close(); data = os::map(path, size); if (!data) return false;
    uint32_t n = 0; if (size >= 8) memcpy(&n, data + 4, 4); if (!n || memcmp(data, "RTS1", 4) || 8 + n * sizeof(Entry) > size) { close(); return false; }
    frames.resize(n); memcpy(frames.data(), data + 8, n * sizeof(Entry));
    for (const Entry& e : frames) if (e.vertexAt + e.vertexBytes > size || e.indexAt + e.indexBytes > size) { close(); return false; }
    return true;
  }
  int count() const { return (int)frames.size(); }
  int at(double time) const {                                       // last frame that isn't later than time (seconds, physical)
    int a = 0, b = count(); while (b - a > 1) { const int m = (a + b) / 2; (frames[m].time <= time ? a : b) = m; } return a; }
  // raw data of frame i: v holds frames[i].vertices, idx 3 * frames[i].triangles. False if the file is damaged.
  bool decode(int i, Vertex* v, uint32_t* idx) const {
    const Entry& e = frames[i];
    return !meshopt_decodeVertexBuffer(v, e.vertices, sizeof(Vertex), data + e.vertexAt, e.vertexBytes) &&
           !meshopt_decodeIndexBuffer(idx, e.triangles * size_t(3), data + e.indexAt, e.indexBytes);
  }
  // the same as floats: metres and unit normals, 3 floats a vertex
  bool decode(int i, std::vector<float>& pos, std::vector<float>& nrm, std::vector<uint32_t>& idx) const {
    const Entry& e = frames[i]; std::vector<Vertex> v(e.vertices); idx.resize(e.triangles * size_t(3)); pos.resize(e.vertices * size_t(3)); nrm.resize(pos.size());
    if (!decode(i, v.data(), idx.data())) return false;
    for (size_t k = 0; k < v.size(); k++) { position(e, v[k], &pos[3 * k]); normal(v[k], &nrm[3 * k]); }
    return true;
  }
  static void position(const Entry& e, const Vertex& v, float* p) {
    const uint16_t q[3] = { v.x, v.y, v.z }; for (int a = 0; a < 3; a++) p[a] = float(e.lo[a] + (double(e.hi[a]) - e.lo[a]) * q[a] / 65535.); }
  static void normal(const Vertex& v, float* n) {
    float x = v.nx / 32767.f, y = v.ny / 32767.f; const float z = 1 - std::fabs(x) - std::fabs(y), t = z < 0 ? -z : 0; x += x < 0 ? t : -t; y += y < 0 ? t : -t;
    const float s = 1 / std::sqrt(x * x + y * y + z * z); n[0] = x * s; n[1] = y * s; n[2] = z * s; }
};
