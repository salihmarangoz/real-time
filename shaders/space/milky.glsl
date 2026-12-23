// The Milky Way in the direction d (catalogue axes). Long lenses magnify the map: there a cubic filter hides its texels, which the eye finds in a black sky
vec3 milkyWay(int t, vec3 d, float px) {
  vec2 uv = vec2(.5 - atan(d.y, d.x) / TAU, acos(clamp(d.z, -1., 1.)) / PI), s = vec2(textureSize(T2[t], 0)); float w = px * s.x / TAU; if (w > .7) return tex2l(t, EQUIRECT, uv, max(0., log2(w))).rgb;
  vec2 p = uv * s - .5, f = fract(p), e = 1 - f; p -= f; vec2 w0 = e * e * e / 6, w3 = f * f * f / 6, w1 = 2. / 3 - .5 * f * f * (2 - f), g = w0 + w1, a = (p - .5 + w1 / g) / s, b = (p + 1.5 + w3 / (1 - g)) / s;
  return mix(mix(tex2l(t, EQUIRECT, b, 0).rgb, tex2l(t, EQUIRECT, vec2(a.x, b.y), 0).rgb, g.x), mix(tex2l(t, EQUIRECT, vec2(b.x, a.y), 0).rgb, tex2l(t, EQUIRECT, a, 0).rgb, g.x), g.y);
}
