// Constrained Delaunay triangulation (CGAL): cdt IN OUT
// IN:  u32 nv, f64 xy[2 nv], u32 ne, u32 edge[2 ne]      OUT: u32 nv, f64 xy[2 nv], u32 nt, u32 tri[3 nt]
#include <CGAL/Exact_predicates_inexact_constructions_kernel.h>
#include <CGAL/Constrained_Delaunay_triangulation_2.h>
#include <CGAL/Triangulation_vertex_base_with_info_2.h>
#include <CGAL/spatial_sort.h>
#include <cstdio>
#include <vector>
typedef CGAL::Exact_predicates_inexact_constructions_kernel K;
typedef CGAL::Triangulation_vertex_base_with_info_2<unsigned, K> Vb;
typedef CGAL::Triangulation_data_structure_2<Vb, CGAL::Constrained_triangulation_face_base_2<K>> Tds;
typedef CGAL::Constrained_Delaunay_triangulation_2<K, Tds, CGAL::Exact_predicates_tag> CDT;
template <class T> std::vector<T> rd(FILE* f, size_t n) { std::vector<T> v(n); if (fread(v.data(), sizeof(T), n, f) != n) exit(2); return v; }
int main(int c, char** a) {
  FILE* f = fopen(a[1], "rb"); unsigned nv = rd<unsigned>(f, 1)[0]; auto p = rd<double>(f, 2 * (size_t)nv);
  unsigned ne = rd<unsigned>(f, 1)[0]; auto e = rd<unsigned>(f, 2 * (size_t)ne); fclose(f);
  CDT t; std::vector<CDT::Vertex_handle> h(nv); CDT::Face_handle hint;
  std::vector<unsigned> ord(nv); for (unsigned i = 0; i < nv; i++) ord[i] = i;
  std::vector<std::pair<K::Point_2, unsigned>> pts(nv); for (unsigned i = 0; i < nv; i++) pts[i] = {K::Point_2(p[2 * i], p[2 * i + 1]), i};
  typedef CGAL::First_of_pair_property_map<std::pair<K::Point_2, unsigned>> PM;
  CGAL::spatial_sort(pts.begin(), pts.end(), CGAL::Spatial_sort_traits_adapter_2<K, PM>());
  for (auto& q : pts) { auto v = t.insert(q.first, hint); hint = v->face(); h[q.second] = v; }
  for (unsigned i = 0; i < ne; i++) if (h[e[2 * i]] != h[e[2 * i + 1]]) t.insert_constraint(h[e[2 * i]], h[e[2 * i + 1]]);
  unsigned n = 0; std::vector<double> o; for (auto v : t.finite_vertex_handles()) { v->info() = n++; o.push_back(v->point().x()); o.push_back(v->point().y()); }
  std::vector<unsigned> tr; for (auto g : t.finite_face_handles()) for (int k = 0; k < 3; k++) tr.push_back(g->vertex(k)->info());
  f = fopen(a[2], "wb"); unsigned nt = tr.size() / 3; fwrite(&n, 4, 1, f); fwrite(o.data(), 8, o.size(), f); fwrite(&nt, 4, 1, f); fwrite(tr.data(), 4, tr.size(), f); fclose(f);
  printf("cdt: %u points, %u edges -> %u vertices, %u triangles\n", nv, ne, n, nt);
}
