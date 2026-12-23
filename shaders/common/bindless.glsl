// Included first by every shader. Matches src/core/gpu.cpp.
#extension GL_EXT_ray_query : require
#extension GL_EXT_ray_tracing_position_fetch : require
#extension GL_EXT_buffer_reference : require
#extension GL_EXT_buffer_reference2 : require
#extension GL_EXT_scalar_block_layout : require
#extension GL_EXT_shader_explicit_arithmetic_types : require
#extension GL_EXT_nonuniform_qualifier : require
#extension GL_EXT_samplerless_texture_functions : require
#extension GL_EXT_shader_image_load_formatted : require
#extension GL_EXT_shader_atomic_float : require
#extension GL_EXT_control_flow_attributes : require

layout(set = 0, binding = 0) uniform texture2D T2[];          // index: Img.s
layout(set = 0, binding = 0) uniform utexture2D T2U[];
layout(set = 0, binding = 0) uniform texture2DArray T2A[];
layout(set = 0, binding = 0) uniform texture3D T3[];
layout(set = 0, binding = 0) uniform textureCube TC[];
layout(set = 0, binding = 0) uniform textureCubeArray TCA[];
layout(set = 0, binding = 1) uniform sampler SMP[9];
layout(set = 0, binding = 1) uniform samplerShadow SMPS[9];
layout(set = 0, binding = 2) uniform image2D I2[];            // index: Img.u[mip]
layout(set = 0, binding = 2) uniform image2DArray I2A[];
layout(set = 0, binding = 2) uniform image3D I3[];
layout(set = 0, binding = 2, r32f) uniform image2D I2R[];     // for atomics
layout(set = 0, binding = 2, r32f) uniform image2DArray I2AR[];
layout(set = 0, binding = 3) uniform accelerationStructureEXT AS[];

// How many pixels as wide as one at 1080 lines is; gpu.cpp puts it in when it makes a pipeline. Points, threads and grain, as fine as a pixel or counted in pixels, keep their size by it: a larger picture is sharper, but it is the same picture
layout(constant_id = 0) const float UNIT = 1;

const int REPEAT = 0, CLAMP = 1, NEAREST = 2, ANISO = 3, SHADOW = 4, EQUIRECT = 5, ANISO_CLAMP = 6, NEAREST_REPEAT = 7, BORDER0 = 8;

#define tex2l(i, s, uv, l) textureLod(sampler2D(T2[nonuniformEXT(i)], SMP[s]), uv, l)
#define tex2g(i, s, uv, dx, dy) textureGrad(sampler2D(T2[nonuniformEXT(i)], SMP[s]), uv, dx, dy)
#define tex2al(i, s, uvl, l) textureLod(sampler2DArray(T2A[nonuniformEXT(i)], SMP[s]), uvl, l)
#define tex3l(i, s, p, l) textureLod(sampler3D(T3[nonuniformEXT(i)], SMP[s]), p, l)
#define texcl(i, s, d, l) textureLod(samplerCube(TC[nonuniformEXT(i)], SMP[s]), d, l)

layout(buffer_reference, scalar, buffer_reference_align = 4) buffer PF { float v[]; };
layout(buffer_reference, scalar, buffer_reference_align = 4) buffer PV2 { vec2 v[]; };
layout(buffer_reference, scalar, buffer_reference_align = 4) buffer PV3 { vec3 v[]; };
layout(buffer_reference, scalar, buffer_reference_align = 4) buffer PV4 { vec4 v[]; };
layout(buffer_reference, scalar, buffer_reference_align = 4) buffer PU { uint v[]; };
layout(buffer_reference, scalar, buffer_reference_align = 4) buffer PU3 { uvec3 v[]; };

const float PI = 3.14159265359, TAU = 6.28318530718;
float sq(float x) { return x * x; }
float sat(float x) { return clamp(x, 0., 1.); }
vec3 sat(vec3 x) { return clamp(x, vec3(0), vec3(1)); }
float lum(vec3 c) { return dot(c, vec3(.2126, .7152, .0722)); }

// octahedral normal in 32 bits
vec2 octE(vec3 n) { n /= abs(n.x) + abs(n.y) + abs(n.z); vec2 p = n.xy; if (n.z < 0) p = (1 - abs(p.yx)) * mix(vec2(-1), vec2(1), greaterThanEqual(p, vec2(0))); return p; }
vec3 octD(vec2 p) { vec3 n = vec3(p, 1 - abs(p.x) - abs(p.y)); float t = max(-n.z, 0.); n.xy += mix(vec2(t), vec2(-t), greaterThanEqual(n.xy, vec2(0))); return normalize(n); }
vec3 unpackN(uint u) { return octD(unpackSnorm2x16(u)); }

uint aaId(uint object, vec3 n) { uvec2 q = uvec2(clamp(octE(n) * .5 + .5, 0., 1.) * 4095. + .5); return object << 24 | q.y << 12 | q.x; }     // for aa.glsl
#define AA_BLURRED 0xffffffffu           // instead of an id: so far out of focus that the lens averages the noise away; only next to something bright does it get more rays

// hashes and noise
uint pcg(uint v) { uint s = v * 747796405u + 2891336453u, w = ((s >> ((s >> 28u) + 4u)) ^ s) * 277803737u; return (w >> 22u) ^ w; }
uvec3 pcg3(uvec3 v) { v = v * 1664525u + 1013904223u; v.x += v.y * v.z; v.y += v.z * v.x; v.z += v.x * v.y; v ^= v >> 16u; v.x += v.y * v.z; v.y += v.z * v.x; v.z += v.x * v.y; return v; }
uint rngState;
void seed(uvec3 v) { rngState = pcg3(v).x; }
float rnd() { rngState = pcg(rngState); return float(rngState >> 8) * (1. / 16777216.); }
vec2 rnd2() { return vec2(rnd(), rnd()); }
float hash1(uint n) { return float(pcg(n) >> 8) * (1. / 16777216.); }
vec3 hash3(ivec3 p) { return vec3(pcg3(uvec3(p)) >> 8u) * (1. / 16777216.); }
float vnoise(vec3 p) {
  ivec3 i = ivec3(floor(p)); vec3 f = p - vec3(i); f = f * f * f * (f * (f * 6 - 15) + 10); float r = 0;
  for (int k = 0; k < 8; k++) { ivec3 o = ivec3(k & 1, k >> 1 & 1, k >> 2); vec3 w = mix(1 - f, f, vec3(o)); r += w.x * w.y * w.z * hash3(i + o).x; } return r;
}
float fbm(vec3 p, int oct) { float a = .5, r = 0; for (int i = 0; i < oct; i++) { r += a * vnoise(p); p = p * 2.03 + 17.1; a *= .5; } return r; }

mat3 basis(vec3 n) { float s = n.z >= 0 ? 1. : -1., a = -1 / (s + n.z), b = n.x * n.y * a; return mat3(vec3(1 + s * n.x * n.x * a, s * b, -s * n.x), vec3(b, s + n.y * n.y * a, -n.y), n); }
vec3 cosDir(vec3 n, vec2 u) { float r = sqrt(u.x), p = TAU * u.y; return normalize(basis(n) * vec3(r * cos(p), r * sin(p), sqrt(max(0., 1 - u.x)))); }
