// Shared by acoustics.cpp (ray tracing) and wave.cpp (low frequencies): constants, who listens, what sounds, the hall on the GPU.
#pragma once
#include "cistern/geometry.h"
#include <cstdio>
#include <cstdlib>
using cis::PITCH;

// ---- the air and the stones
const float C = 341.f;                                        // speed of sound at 15 degrees C, 90 % humidity
const int SR = 48000, BANDS = 9;
const float FREQ[BANDS] = {63, 125, 250, 500, 1000, 2000, 4000, 8000, 16000};
const float T60[BANDS] = {11.5f, 11, 10, 8, 6.5f, 4.5f, 2.5f, 1.2f, .45f};                                                  // what the music asks for; 63 Hz carried on, 16 kHz only a first guess: there the air decides
const float MARBLE[BANDS] = {.01f, .01f, .01f, .01f, .015f, .02f, .025f, .03f, .04f}, WATER[BANDS] = {.008f, .008f, .008f, .010f, .013f, .015f, .02f, .025f, .03f};   // absorption, textbook values; the brick's is found by calibration
const float RELIEF[3] = {.030f * .1645f, .026f * .1562f, .006f * .1545f};                                                  // rms in metres: DEPTH in geometry.cpp times the standard deviation of the height maps
const float SCATTER[3] = {.12f, .12f, .05f};                  // what bulges, broken edges and joints scatter at every frequency

// ---- who listens, what sounds
struct Listener { const char* name; f3 c, look, axis[2], off[2]; };      // centre, view; where the two microphones look and sit
struct Src { f3 p; float near; f3 n; u32 group; };            // near > 0: sits in a surface with normal n
const f3 DROP(0, .03f, 0);
inline std::vector<Listener> listeners() {
  f3 far(-17.5f, .55f, 1.1f), h = norm(f3(far.x, 0, far.z));  // the camera of part 1 and the way to it from the drop
  std::vector<Listener> v = {{"far", far, -h}, {"close", h * std::sqrt(2.5f * 2.5f - .52f * .52f) + f3(0, .55f, 0), -h}};
  for (auto& l : v) { f3 r = cross(l.look, f3(0, 1, 0)); float a = 55 * kPi / 180; for (int i = 0; i < 2; i++) { float s = i ? 1 : -1; l.axis[i] = l.look * std::cos(a) + r * (s * std::sin(a)); l.off[i] = r * (s * .085f); } } return v; }        // ORTF: 17 cm, 110 degrees
inline std::vector<Src> rows() {                              // group n - 1: the two columns at x = +(n - .5) bays beside the nave, group 13 + n: at -x. At their feet, 1 cm in front of the shaft on the nave's side
  std::vector<Src> v; for (int side = 1; side >= -1; side -= 2) for (int n = 1; n <= cis::NX / 2; n++) for (int z = -1; z <= 1; z += 2) v.push_back({{side * (n - .5f) * PITCH, .1f, z * (PITCH / 2 - .475f)}, .5f, {0, 0, float(-z)}, u32(v.size() / 2)}); return v; }

struct Hall { gpu::Tlas tl; gpu::Buf mods; std::vector<gpu::Buf> keep; std::vector<gpu::Accel> bl; };
struct Setup {                                                // as in hall.glsl
  u64 mods, src; f3 c, axis[2], off[2]; int tlas; u32 nSrc; float k, air, perM, maxLen, disc, alpha[4], sigma[4], s0[4], specLen, detMax; u32 specN, samples, bins; float binPerM; };
void save(const std::string& name, const void* d, size_t n);  // into the output folder
double seconds();                                             // since the start
std::string wave(const Hall&, float brickGuess, int rate, float length);      // wave.cpp; returns its part of meta.json
