// The test stage: sea with rough reflections, a black skyline of boxes along the shore. See src/sky/test.cpp.
#include "bindless.glsl"
#include "light.glsl"
bool blockedByBoxes(vec3 o, vec3 d, float t);
#define SKY_BLOCKED(o, d, t) blockedByBoxes(o, d, t)
#include "sky/sky.glsl"
layout(push_constant, scalar) uniform PC { SkyBuf b; int hdr, depth, id; PU list; vec3 pos, fwd, right, up; float tx, ty; int w, h, frame; float exposure; } pc;
const int BOXES = 26;
void box(int i, out vec3 c, out vec3 h) {                    // blocks, two minarets and a big lump where Hagia Sophia would stand
  float u = float(i); if (i == 0) { c = vec3(-20, 22, 60); h = vec3(38, 32, 38); return; } if (i == 1) { c = vec3(-75, 30, 20); h = vec3(2.5, 45, 2.5); return; } if (i == 2) { c = vec3(40, 30, 110); h = vec3(2.5, 45, 2.5); return; }
  float a = -900. + u * 75.; h = vec3(18 + 22 * hash1(uint(i) * 7u), 8 + 24 * hash1(uint(i) * 13u), 18 + 20 * hash1(uint(i) * 5u)); c = vec3(a, h.y, -260 + 420 * hash1(uint(i) * 3u) + a * .25);
}
float hitBox(vec3 o, vec3 inv, vec3 c, vec3 h) { vec3 a = (c - h - o) * inv, b = (c + h - o) * inv, mn = min(a, b), mx = max(a, b); float t0 = max(mn.x, max(mn.y, mn.z)), t1 = min(mx.x, min(mx.y, mx.z)); return t1 < max(t0, 0.) ? 1e30 : t0 > 0 ? t0 : 1e30; }
float boxes(vec3 o, vec3 d, out int k) { float t = 1e30; k = -1; vec3 inv = 1 / d, c, h; for (int i = 0; i < BOXES; i++) { box(i, c, h); float u = hitBox(o, inv, c, h); if (u < t) { t = u; k = i; } } return t; }
bool blockedByBoxes(vec3 o, vec3 d, float t) { int k; return boxes(o, d, k) < t; }
float pxAngle;
void aaSetup() { skySetup(pc.b); pxAngle = 2 * pc.ty / pc.h; }
vec3 seaN(vec2 p, float fp, out float a2) {                  // long waves as normals, what is smaller than the footprint as roughness
  vec2 s = vec2(0); a2 = 6e-4; for (int i = 0; i < 14; i++) { float an = float(i) * 2.4 + .7 * sin(float(i)), len = 34. * pow(.72, float(i)), k = TAU / len, amp = .030; vec2 d = vec2(cos(an), sin(an)); float vis = exp(-sq(fp * k * .6)); s += d * amp * vis * cos(dot(p, d) * k + float(i * i)); a2 += .5 * amp * amp * (1 - vis * vis) * 2; } return normalize(vec3(-s.x, 1, -s.y)); }
vec3 sampleAt(vec2 px, float rnd, out float z, out uint id) {
  vec2 uv = px / vec2(pc.w, pc.h), q = uv * 2 - 1; vec3 d = pc.fwd + pc.right * q.x * pc.tx - pc.up * q.y * pc.ty; float l = length(d); d /= l; vec3 o = pc.pos; z = 1e30; id = 0u;
  int k; float t = boxes(o, d, k), ts = d.y < 0 ? -o.y / d.y : 1e30; vec3 c; if (min(t, ts) > 6e4) { c = skyMiss(o, d, uv, pxAngle, rnd); z = skyDist / l; return c; }
  if (t < ts) { vec3 q, h, p = o + d * t; box(k, q, h); vec3 e = (p - q) / h, n = step(vec3(.9999), abs(e)) * sign(e); n = normalize(n); z = t / l; id = aaId(uint(k) + 2u, n); vec3 E = boltLight(p, n, n, 0) + skyLight(p, n, 0); c = skyOver(E * .16 / PI, o, d, t, uv, pxAngle, rnd); z = skyDist / l; return c; }
  vec3 p = o + d * ts; float a2, fp = ts * pxAngle / max(-d.y, .02); vec3 n = seaN(p.xz, fp, a2); if (dot(n, d) > -.02) n = normalize(n - d * (dot(n, d) + .03)); vec3 r = reflect(d, n); r.y = abs(r.y); float F = .02 + .98 * pow(1 - max(-dot(n, d), 0.), 5.), al = sqrt(a2);
  z = ts / l; id = aaId(1u, vec3(0, 1, 0)); int kb; float tb = boxes(p + vec3(0, .1, 0), r, kb); c = tb < 1e29 ? vec3(0) : F * (skyMirror(p, r, al, 0) + boltShine(p, n, -d, max(al, .01), 0)); c += boltLight(p, vec3(0, 1, 0), vec3(0, 1, 0), 0) * (.015 / PI); c = skyOver(c, o, d, ts, uv, pxAngle, rnd); z = skyDist / l; return c;
}
#define AA_FRAME pc.frame
#define AA_W pc.w
#define AA_H pc.h
#define AA_HDR pc.hdr
#define AA_DEPTH pc.depth
#define AA_ID pc.id
#define AA_LIST pc.list
#define AA_EXPOSURE pc.exposure
#include "aa.glsl"
