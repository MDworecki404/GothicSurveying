#include <cassert>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include "calc/Sketch.hpp"

static bool has(const std::string& s, const char* t) { return s.find(t) != std::string::npos; }
static void save(const char* name, const std::string& svg) {
  std::filesystem::create_directories("tests/out");
  std::ofstream(std::string("tests/out/") + name) << svg;                // do ogladania w przegladarce
}

static void level_sketch_anchored_and_long() {
  std::vector<Stand> s = { {1500, 1200, 3000, 3000}, {1400, 1650, 3000, 3000}, {1300, 1100, 3000, 3000} };
  std::vector<std::string> names = {"1", "2", "B"};
  FieldBook fb = BuildFieldBook(TraverseKind::Anchored, CalcMode::Auto, s, names, 100.0, 100.7, true);
  const std::string svg = LevelSketchSvg(fb);
  assert(has(svg, "<svg") && has(svg, "</svg>") && has(svg, "(1) +0.300 m") && has(svg, "(2) -0.250 m") && has(svg, "(3) +0.200 m"));
  assert(has(svg, "L = 60.0 m") && has(svg, "H = 100.000 m") && has(svg, "fh = ") && has(svg, ">B<"));
  save("szkic_niwelacja.svg", svg);
  std::vector<Stand> many; std::vector<std::string> nm;                  // 9 stanowisk: zawija sie na drugi wiersz (waz)
  for (int i = 0; i < 9; i++) { many.push_back({1500, 1400, 2000, 2000}); nm.push_back(std::to_string(i + 1)); }
  FieldBook lg = BuildFieldBook(TraverseKind::Open, CalcMode::Auto, many, nm, 50.0, 50.0, false);
  const std::string sv2 = LevelSketchSvg(lg);
  assert(has(sv2, "(9) +0.100 m") && has(sv2, "przerwana") && !has(sv2, "fh = "));
  save("szkic_niwelacja_dluga.svg", sv2);
}

static void polygon_sketch_anchored_and_closed() {
  PolygonReport r; r.kind = TraverseKind::Anchored; r.names = {"A", "1", "2", "B"};
  r.in.kind = r.kind; r.in.nN1 = 1000; r.in.eN1 = 1000; r.in.nA = 1100; r.in.eA = 1200; r.in.nB = 1460; r.in.eB = 1560; r.in.nN2 = 1600; r.in.eN2 = 1640;
  r.in.betaGon = {184.8109, 203.7398, 172.4127, 201.6052}; r.in.sideM = {170.306, 199.991, 147.662};
  r.res = PolygonCompute(r.in); assert(r.res.valid);
  const std::string svg = PolygonSketchSvg(r);
  assert(has(svg, "184.8109 g") && has(svg, "170.306 m") && has(svg, ">N2<") && has(svg, "<path") && has(svg, "f_beta"));
  save("szkic_poligon.svg", svg);

  PolygonReport c; c.kind = TraverseKind::Closed; c.names = {"A", "1", "2", "3", "A"};
  c.in.kind = c.kind; c.in.nA = 1000; c.in.eA = 1000; c.in.sideM = {100, 100, 100, 100};
  c.in.nN1 = 900; c.in.eN1 = 1000; c.in.orientBetaGon = 300; c.in.betaGon = {100, 100, 100, 100};
  c.res = PolygonCompute(c.in); assert(c.res.valid);
  const std::string sc = PolygonSketchSvg(c);
  assert(has(sc, "N1 (orientacja)") && !has(sc, ">N2<") && has(sc, "100.0000 g"));
  save("szkic_poligon_zamkniety.svg", sc);

  PolygonReport bad; assert(PolygonSketchSvg(bad).empty());              // brak wyniku: nie ma czego rysowac
}

static void points_sketch_tachy_and_gnss() {
  TachyReport t; t.stationName = "S1"; t.stationN = 1000; t.stationE = 2000;
  TachyBacksight b; b.name = "G1"; b.azGon = 300; b.distCoordM = 40; t.backsights.push_back(b);   // 300g = zachod od stanowiska
  const char* nm[] = {"T1", "B1", "B2", "B3", "T2", "D1"}; const double pn[] = {1010, 1020, 1020, 1030, 1005, 990}, pe[] = {2010, 2015, 2025, 2025, 1995, 2030};
  for (int i = 0; i < 6; i++) { TachyPoint p; p.name = nm[i]; p.n = pn[i]; p.e = pe[i]; p.h = 100 + i; t.points.push_back(p); }
  const sketch::Svg sc = PointsScene(TachySketchInput(t));
  assert(!sc.Empty() && sc.w == 900);
  int dashed = 0; for (const sketch::Prim& p : sc.prims) if (p.t == 'L' && p.dashed) dashed++;
  assert(dashed == 1);                                                   // nawiazanie S1 -> G1
  const std::string svg = TachySketchSvg(t);
  assert(has(svg, ">B1<") && has(svg, ">S1<") && has(svg, ">G1<") && !has(svg, "budynek") && !has(svg, "teren") && has(svg, "6 pikiet"));   // bez legendy prefiksow
  assert(!has(svg, "stanowisko"));                                       // ani legendy symboli
  save("szkic_tachimetria.svg", svg);
  t.points.clear(); assert(TachySketchSvg(t).empty());                   // bez pikiet nie ma co rysowac

  GnssReport g; for (int i = 0; i < 3; i++) { GnssPoint p; p.name = "T" + std::to_string(i + 1); p.n = 5500000 + 10.0 * i; p.e = 6500000 + 7.0 * i; p.h = 150; g.points.push_back(p); }
  const std::string sg = GnssSketchSvg(g); assert(has(sg, "GNSS") && has(sg, ">T3<") && !has(sg, "stanowisko"));
  save("szkic_gnss.svg", sg);
}

int main() { level_sketch_anchored_and_long(); polygon_sketch_anchored_and_closed(); points_sketch_tachy_and_gnss(); std::printf("test_sketch OK\n"); return 0; }
