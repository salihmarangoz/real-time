#version 460
#include "scene.glsl"
layout(push_constant, scalar) uniform PC { ParamBuf b; PF data; int depth; float size; } pc;
layout(location = 0) in vec2 q; layout(location = 1) flat in vec3 col; layout(location = 0) out vec4 o;
void main() {
  Params P = pc.b.p; if (texelFetch(T2[pc.depth], ivec2(gl_FragCoord.xy), 0).r < 1e29) discard; o = vec4(col * exp(-.5 * dot(q, q)), 0);
}
