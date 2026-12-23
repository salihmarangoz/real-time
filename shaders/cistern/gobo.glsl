// The crown's projection: what the frozen water does to the source's light, as maps over the upper hemisphere (one array layer
// per state of the crown). The hemisphere is an octahedron's upper half turned by 45 degrees, so that it fills the square.
vec2 hemiE(vec3 d) { vec2 p = d.xz / (abs(d.x) + abs(d.y) + abs(d.z)); return vec2(p.x + p.y, p.x - p.y) * .5 + .5; }
vec3 hemiD(vec2 uv) { vec2 q = uv * 2 - 1, p = vec2(q.x + q.y, q.x - q.y) * .5; return normalize(vec3(p.x, 1 - abs(p.x) - abs(p.y), p.y)); }
float hemiO(vec3 d) { float s = abs(d.x) + abs(d.y) + abs(d.z); return 2 * s * s * s; }     // solid angle per unit of uv area
