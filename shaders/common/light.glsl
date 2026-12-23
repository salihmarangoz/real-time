// Light with a finite speed. The C++ side fills one row of texels per source and frame (struct Wave in sync.h):
// F(f) = integral over 0..f of the emission visible at optical distance f from the source, already averaged over the
// shutter. The mean emission between two distances is a difference of F: exact however thin the fronts are.
struct Wave { int tex; float inv; };
const float WAVE_N = 16384.;
vec3 waveF(Wave w, float f) { return tex2l(w.tex, CLAMP, vec2((f * w.inv + .5) / WAVE_N, .5), 0).rgb; }
vec3 waveMean(Wave w, float f0, float f1) { return (waveF(w, f1) - waveF(w, f0)) / (f1 - f0); }
vec3 waveAt(Wave w, float f, float width) { width = max(width, 1.5 / w.inv); return waveMean(w, f - .5 * width, f + .5 * width); }
// Light between f0 and f1 with the optical distance at which its middle lies: for weights that change along the way.
vec4 waveMid(Wave w, float f0, float f1) { vec4 a = tex2l(w.tex, CLAMP, vec2((f0 * w.inv + .5) / WAVE_N, .5), 0), b = tex2l(w.tex, CLAMP, vec2((f1 * w.inv + .5) / WAVE_N, .5), 0), d = b - a; float l = lum(d.rgb); return vec4(d.rgb, abs(l) > 1e-9 ? clamp(d.a / l, min(f0, f1), max(f0, f1)) : .5 * (f0 + f1)); }
