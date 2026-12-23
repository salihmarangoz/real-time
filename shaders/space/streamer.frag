#version 460
#include "streamer.glsl"
layout(location = 0) in vec4 q; layout(location = 1) in vec2 a; layout(location = 2) flat in float zz; layout(location = 0) out vec4 o;
void main() {
  Params P = pc.b.p; if (texelFetch(T2[pc.depth], ivec2(gl_FragCoord.xy), 0).r < zz) discard;
  float wide = smoothstep(.12, .3, a.y), head = smoothstep(-.25 - 2.5 * wide, .25 + 2.5 * wide, q.y) * exp(-max(q.y, 0.) / mix(.45, 1.3, wide)) * (1 - .93 * wide), stay = smoothstep(-.2 - 2.5 * wide, .6 + 4 * wide, q.y) * mix(.16 + .84 * smoothstep(1., 13., q.y), 1., wide) * exp(-pc.age / 1.5); vec3 red = mix(vec3(1., .08, .055), vec3(1., .085, .17), smoothstep(78., 66., a.x)), c = mix(red, vec3(.42, .25, .84), q.w);
  float thin = 1 - wide; vec3 core = mix(vec3(1., .34, .38), vec3(.60, .52, 1.), q.w); o = vec4((mix(c, mix(c, vec3(1), .22), thin * exp(-pc.age / .35)) * stay * mix(.78, 1.7, thin) * (1 + q.w) + core * head * mix(3., 7., thin)) * (q.z * (exp(-q.x * q.x) + .11 * thin * smoothstep(.3, 3., q.y) * exp(-q.x * q.x / 12)) * pc.gain), 0);      // a white-hot point falls, behind it a fine thread that is dark at first and glows up; a dim red haze around them that comes up behind the front, or it would end like a cut pipe
}
