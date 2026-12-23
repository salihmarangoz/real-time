#version 460
// Dust that hangs still in the water, above and below the plane the light flies in. A grain shines as a crest passes it and is dark again before the next one comes. Each belongs to a cell of a grid that is fixed in space, so the
// camera can fly on for ever. Drawn after the picture has been blurred: a grain brings its own disc, if the lens doesn't see it sharp, and its own streak along the camera's way.
#include "waves.glsl"
layout(location = 0) out vec2 at; layout(location = 1) flat out vec3 col; layout(location = 2) flat out vec2 spotWay;      // where in the disc, in pixels, x along the streak; radius, length of the streak
const int N = 110; const float CELL[3] = float[3](.05, .16, .5);      // three grids, each N x N around what the lens is focused on: fine near by, coarse far away
bool hidden(vec3 a, vec3 b) {      // does a wall stand between the two?
  vec3 v = b - a; for (int k = 0; k < 2; k++) for (int i = 0; i < 2; i++) { float t = -(past(k, a.xz) + P.thick * i) / toward(k, v.xz), e; vec3 q = a + v * t; if (t > 0 && t < 1 && (k == 1 ? q.y < P.slab.w : hole(q, k, e) > 0)) return true; } return false; }
void main() {
  P = pc.b.p; pxAngle = 2 * P.ty / P.h; gl_Position = vec4(2, 2, 2, 1); at = spotWay = vec2(0); col = vec3(0);
  int i = gl_InstanceIndex, g = i / (N * N); i %= N * N; float size = CELL[g]; vec3 mid = P.pos + P.fwd * min(P.focus, P.pos.y / max(-P.fwd.y, .1)); ivec2 c = ivec2(floor(mid.xz / size)) + ivec2(i % N, i / N) - N / 2;
  vec3 h = hash3(ivec3(c, g)), k = hash3(ivec3(c, g + 7)); vec3 p; p.xz = (vec2(c) + h.xy) * size; vec2 rim = abs(p.xz - mid.xz) / (size * N * .5); float in_ = smoothstep(1., .8, max(rim.x, rim.y)); if (in_ <= 0) return;
  p.y = (k.x < .5 ? -1 : 1) * (k.y * k.y * (g == 0 ? .5 : 1.3)); float s = h.z * h.z * h.z, wide = mix(.0010, .0075, s * s) * (g == 0 ? .5 : g == 1 ? 1. : 1.6);
  vec3 v = p - P.pos, v0 = p - P.pos0; float z = dot(v, P.fwd), z0 = dot(v0, P.fwd0); if (min(z, z0) < .05) return;
  thin = .12; wake = 1.1; split = 0; hy = hd = 0; hm = 1; vec3 L = light(p.xz, vec2(1, 0), 0, 0); L *= P.dust * in_ * beam(p.y / P.tall * .45) * smoothstep(.05, .25, z) * exp(-P.dark * z); if (max(L.r, max(L.g, L.b)) * P.exposure < 1e-4 || hidden(P.pos, p)) return;
  vec2 S = vec2(P.w, P.h), a = (vec2(dot(v, P.right) / P.tx, -dot(v, P.up) / P.ty) / z * .5 + .5) * S, b = (vec2(dot(v0, P.right0) / P.tx, -dot(v0, P.up0) / P.ty) / z0 * .5 + .5) * S, way = a - b; float l = min(length(way), 90 * UNIT); way = l < .3 ? vec2(1, 0) : normalize(way);
  float r = wide / (z * pxAngle), R = min(length(vec2(max(r, UNIT), .5 * P.lens * abs(z - P.focus) / (z * P.focus) * P.h * .5 / P.ty)), P.w * .016); col = L * sq(r / R); if (max(col.r, max(col.g, col.b)) * P.exposure < 4e-4) return;
  vec2 q = vec2(gl_VertexIndex & 1, gl_VertexIndex >> 1) * 2 - 1; at = q * (R * 1.75 + 1 + vec2(.5 * l, 0)); spotWay = vec2(R, l); gl_Position = vec4((a - way * .5 * l + way * at.x + vec2(-way.y, way.x) * at.y) / S * 2 - 1, 0, 1);
}
