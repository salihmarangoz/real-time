// The water of the crown as a triangle mesh in a TLAS of its own, for everything that sends rays through it.
struct CV { vec3 p; uint n; };
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer CVBuf { CV v[]; };
struct CHit { float t; vec3 n, ng; bool enter; float curv; };          // n: smooth normal, ng: the triangle's; both towards the side the ray comes from; curv: how much the normal turns per metre
// Outside the square of half size box the water is the plane y = 0. False: the ray leaves for good.
bool crownHit(int tlas, CVBuf cv, IdxBuf ci, float box, vec3 o, vec3 d, float tmin, float tmax, out CHit h) {
  rayQueryEXT q; rayQueryInitializeEXT(q, AS[tlas], gl_RayFlagsOpaqueEXT, 255, o, tmin, d, tmax); rayQueryProceedEXT(q); h.t = tmax; h.curv = 0; bool ok = false;
  if (rayQueryGetIntersectionTypeEXT(q, true) != gl_RayQueryCommittedIntersectionNoneEXT) {
    ok = true; h.t = rayQueryGetIntersectionTEXT(q, true); uvec3 id = ci.t[rayQueryGetIntersectionPrimitiveIndexEXT(q, true)]; vec2 b = rayQueryGetIntersectionBarycentricsEXT(q, true); vec3 tv[3]; rayQueryGetIntersectionTriangleVertexPositionsEXT(q, true, tv);
    vec3 n0 = unpackN(cv.v[id.x].n), n1 = unpackN(cv.v[id.y].n), n2 = unpackN(cv.v[id.z].n); h.n = normalize(n0 * (1 - b.x - b.y) + n1 * b.x + n2 * b.y); h.curv = sqrt(max(max(dot(n1 - n0, n1 - n0) / dot(tv[1] - tv[0], tv[1] - tv[0]), dot(n2 - n0, n2 - n0) / dot(tv[2] - tv[0], tv[2] - tv[0])), dot(n2 - n1, n2 - n1) / dot(tv[2] - tv[1], tv[2] - tv[1]))); h.ng = normalize(cross(tv[1] - tv[0], tv[2] - tv[0])); if (dot(h.ng, h.n) < 0) h.ng = -h.ng; }
  if (abs(d.y) > 1e-7) { float tw = -o.y / d.y; if (tw > tmin && tw < h.t) { vec2 w = o.xz + d.xz * tw; if (max(abs(w.x), abs(w.y)) > box) { ok = true; h.t = tw; h.n = h.ng = vec3(0, 1, 0); h.curv = 0; } } }
  if (!ok) return false;
  h.enter = dot(d, h.ng) < 0; if (!h.enter) { h.n = -h.n; h.ng = -h.ng; }
  float c = dot(h.n, d); if (c > -.004) h.n = normalize(h.n - d * (c + .008)); return true;       // a smooth normal must not face away
}
// n at 589 nm is 1.333; wavelength l in nanometres
