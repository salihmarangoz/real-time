#version 460
#include "bindless.glsl"
struct Glyph { vec4 rect, uv; vec4 color; };                 // rect in pixels
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer Glyphs { Glyph g[]; };
layout(push_constant, scalar) uniform PC { Glyphs g; vec2 res; int atlas; float edge; int shade; } pc;
layout(location = 0) out vec2 uv; layout(location = 1) flat out vec4 color;
void main() { Glyph g = pc.g.g[gl_InstanceIndex]; vec2 c = vec2(gl_VertexIndex & 1, gl_VertexIndex >> 1); vec2 p = mix(g.rect.xy, g.rect.zw, c); uv = mix(g.uv.xy, g.uv.zw, c); color = g.color; gl_Position = vec4(p / pc.res * 2 - 1, 0, 1); }
