#version 460
#include "bindless.glsl"
// How long the disc lay over this pixel: its chord moves past while the shutter opens and closes softly, so a streak fades towards both ends.
// A larger disc is brighter in its middle: with an even one the dust would look like confetti
layout(location = 0) in vec2 at; layout(location = 1) in flat vec3 col; layout(location = 2) in flat vec2 shape; layout(location = 0) out vec4 o;
float opened(float u) { u = clamp(u, -1., 1.); return .5 * (u + sin(3.14159265 * u) / 3.14159265); }      // part of the shutter's time gone by, from -.5 to .5
void main() { float r = shape.y + .35 * UNIT, w = sqrt(max(r * r - at.y * at.y, 0.)), x = max(abs(at.x) - shape.x, 0.), f = 1 - min((x * x + at.y * at.y) / (r * r), 1.); o = vec4(col * mix(1., 2 * f, smoothstep(1.2 * UNIT, 4. * UNIT, shape.y)) * smoothstep(r + .35 * UNIT, r - 1.05 * UNIT, abs(at.y)) * (opened((at.x + w) / shape.x) - opened((at.x - w) / shape.x)), 0); }
