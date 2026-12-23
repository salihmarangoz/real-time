// Small vector maths, layout-compatible with GLSL scalar layout.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <initializer_list>

struct f2 { float x = 0, y = 0; };
struct f3 { float x = 0, y = 0, z = 0; f3() {} f3(float a) : x(a), y(a), z(a) {} f3(float a, float b, float c) : x(a), y(b), z(c) {} };
struct f4 { float x = 0, y = 0, z = 0, w = 0; f4() {} f4(float a, float b, float c, float d) : x(a), y(b), z(c), w(d) {} f4(f3 v, float d) : x(v.x), y(v.y), z(v.z), w(d) {} };
inline f3 operator+(f3 a, f3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline f3 operator-(f3 a, f3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline f3 operator*(f3 a, f3 b) { return {a.x * b.x, a.y * b.y, a.z * b.z}; }
inline f3 operator*(f3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline f3 operator*(float s, f3 a) { return a * s; }
inline f3 operator/(f3 a, float s) { return a * (1 / s); }
inline f3 operator-(f3 a) { return {-a.x, -a.y, -a.z}; }
inline f3& operator+=(f3& a, f3 b) { return a = a + b; }
inline float dot(f3 a, f3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline f3 cross(f3 a, f3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float len(f3 a) { return std::sqrt(dot(a, a)); }
inline f3 norm(f3 a) { float l = len(a); return l > 0 ? a / l : a; }
inline float mix(float a, float b, float t) { return a + (b - a) * t; }
inline double mix(double a, double b, double t) { return a + (b - a) * t; }
inline f3 mix(f3 a, f3 b, float t) { return a + (b - a) * t; }
inline float sat(float x) { return std::min(1.f, std::max(0.f, x)); }
inline float smooth(float a, float b, float x) { x = sat((x - a) / (b - a)); return x * x * (3 - 2 * x); }
inline float smoother(float a, float b, float x) { x = sat((x - a) / (b - a)); return x * x * x * (x * (x * 6 - 15) + 10); }
const float kPi = 3.14159265359f;

// a number in [0, 1) out of a number
inline float hash1(uint32_t n) { n = n * 747796405u + 2891336453u; n = ((n >> ((n >> 28u) + 4u)) ^ n) * 277803737u; return float(((n >> 22u) ^ n) >> 8) / 16777216.f; }

// Cubic through points (x, value) with uneven spacing: never overshoots, level at both ends
inline float track(double x, std::initializer_list<f2> l) {
  const f2* k = l.begin(); int n = int(l.size()), i = 0; if (x <= k[0].x) return k[0].y; if (x >= k[n - 1].x) return k[n - 1].y; while (x > k[i + 1].x) i++;
  auto rise = [&](int j) { return (k[j + 1].y - k[j].y) / (k[j + 1].x - k[j].x); }; auto slope = [&](int j) { if (j == 0 || j == n - 1) return 0.f; float a = rise(j - 1), b = rise(j), h = k[j].x - k[j - 1].x, g = k[j + 1].x - k[j].x; return a * b <= 0 ? 0.f : 3 * (h + g) / ((2 * g + h) / a + (g + 2 * h) / b); };
  float h = k[i + 1].x - k[i].x, t = float(x - k[i].x) / h, u = 1 - t; return k[i].y * u * u * (1 + 2 * t) + k[i + 1].y * t * t * (1 + 2 * u) + h * t * u * (slope(i) * u - slope(i + 1) * t);
}

struct Cam {
  f3 pos{0, 2, 10}, at{0, 2, 0}, up{0, 1, 0};
  float fov = 50;              // vertical, degrees
  float focus = 0;             // metres to the focal plane; 0: distance to at
  float lens = 0;              // aperture diameter in metres; 0: everything sharp
  bool mirror = false;         // left for right: where a scene has to go on in the direction of the next one
  // rays: dir = normalize(fwd + right * nx * tx + upv * ny * ty), nx, ny in [-1, 1], ny up
  f3 fwd() const { return norm(at - pos); }
  f3 right() const { return norm(cross(fwd(), up)) * (mirror ? -1.f : 1.f); }
  f3 upv() const { return cross(norm(cross(fwd(), up)), fwd()); }
  void roll(float deg) { f3 f = fwd(), r = right(), u = upv(); float a = deg * kPi / 180; up = u * std::cos(a) + r * std::sin(a); (void)f; }
};
