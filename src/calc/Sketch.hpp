// Szkice polowe (bez Gothic API): ciag niwelacyjny (schemat bez skali), ciag poligonowy i plan pikiet (tachimetria, GNSS) wg wspolrzednych.
// Kazdy szkic to Scene (lista prymitywow) - ta sama scena daje plik SVG (do przegladarki) i rysunek w grze (engine/MapView.hpp: MapOpenSketch).
// Znaki jak w szkicach geodezyjnych: trojkat = punkt nawiazania (reper/osnowa/stanowisko), kolko = punkt, strzalka = kierunek,
// luk ze strzalka = pomierzony kat poziomy (lewy). Teksty ASCII (zob. CLAUDE.md).
#pragma once
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <map>
#include <string>
#include <vector>
#include "FieldBook.hpp"
#include "GnssReport.hpp"
#include "PolygonReport.hpp"
#include "TachyReport.hpp"

namespace sketch {
inline const double kPi = 3.14159265358979;
inline std::string F(double v, int d) { char b[48]; std::snprintf(b, sizeof b, "%.*f", d, v); return b; }
inline std::string Sg(double v, int d) { char b[48]; std::snprintf(b, sizeof b, "%+.*f", d, v); return b; }
inline std::string Esc(const std::string& s) {
  std::string o; for (char c : s) { if (c == '&') o += "&amp;"; else if (c == '<') o += "&lt;"; else if (c == '>') o += "&gt;"; else o += c; }
  return o;
}

// Prymityw sceny. t: 'L' linia, 'T' tekst, 'M' znacznik (shape: t trojkat, c kolko), 'H' grot, 'A' luk (od azymutu a0 o a1 zgodnie z ruchem wskazowek).
// role: 0 zasadnicza, 1 pomocnicza (nawiazania), 2 akcent (katy, punkty nawiazania).
struct Prim {
  char t = 0, shape = 0; double x1 = 0, y1 = 0, x2 = 0, y2 = 0, r = 0, a0 = 0, a1 = 0; int role = 0, size = 12, anchor = 0; bool bold = false, dashed = false;
  std::string text;
};

inline const char* RoleColor(int role) { return role == 2 ? "#c0392b" : role == 1 ? "#777" : "#222"; }

struct Svg {
  std::string o, title; double w, h; std::vector<Prim> prims;
  Svg(double w_, double h_, const std::string& t = "") : title(t), w(w_), h(h_) {}
  bool Empty() const { return w <= 0 || prims.empty(); }

  void Line(double x1, double y1, double x2, double y2, int role = 0, bool dashed = false) {
    Prim p; p.t = 'L'; p.x1 = x1; p.y1 = y1; p.x2 = x2; p.y2 = y2; p.role = role; p.dashed = dashed; prims.push_back(p);
    o += "<line x1=\"" + F(x1, 1) + "\" y1=\"" + F(y1, 1) + "\" x2=\"" + F(x2, 1) + "\" y2=\"" + F(y2, 1) + "\" style=\"stroke:" + RoleColor(role) + ";stroke-width:" + (role == 1 ? "1.2" : "1.5") +
         (dashed ? ";stroke-dasharray:5 4" : "") + "\"/>\n";
  }
  void Text(double x, double y, const std::string& t, int size = 12, const char* anchor = "middle", bool bold = false) {
    Prim p; p.t = 'T'; p.x1 = x; p.y1 = y; p.text = t; p.size = size; p.anchor = anchor[0] == 's' ? 0 : anchor[0] == 'm' ? 1 : 2; p.bold = bold; prims.push_back(p);
    o += "<text x=\"" + F(x, 1) + "\" y=\"" + F(y, 1) + "\" font-size=\"" + std::to_string(size) + "\" text-anchor=\"" + anchor + "\"" + (bold ? " font-weight=\"bold\"" : "") +
         " style=\"paint-order:stroke;stroke:#fff;stroke-width:3px\">" + Esc(t) + "</text>\n";
  }
  void Tri(double cx, double cy, double r, int role = 0) {   // trojkat wypelniony, wierzcholek do gory
    Prim p; p.t = 'M'; p.shape = 't'; p.x1 = cx; p.y1 = cy; p.r = r; p.role = role; prims.push_back(p);
    o += "<polygon points=\"" + F(cx, 1) + "," + F(cy - r, 1) + " " + F(cx - r * 0.87, 1) + "," + F(cy + r * 0.5, 1) + " " + F(cx + r * 0.87, 1) + "," + F(cy + r * 0.5, 1) +
         "\" style=\"fill:" + RoleColor(role) + ";stroke:" + RoleColor(role) + "\"/>\n";
  }
  void Circ(double cx, double cy, double r, const char* fill = "#fff") {   // kolko; fill != biale = wypelnione kolorem (pikiety wg prefiksu)
    Prim p; p.t = 'M'; p.shape = 'c'; p.x1 = cx; p.y1 = cy; p.r = r; p.role = std::string(fill) == "#fff" ? 0 : 1; prims.push_back(p);
    o += "<circle cx=\"" + F(cx, 1) + "\" cy=\"" + F(cy, 1) + "\" r=\"" + F(r, 1) + "\" style=\"fill:" + fill + ";stroke:#222;stroke-width:1.5\"/>\n";
  }
  void Head(double x, double y, double dx, double dy, double len = 9, int role = 0) {   // grot o czubku w (x,y) skierowany wg jednostkowego (dx,dy)
    Prim p; p.t = 'H'; p.x1 = x; p.y1 = y; p.x2 = dx; p.y2 = dy; p.r = len; p.role = role; prims.push_back(p);
    const double px = -dy, py = dx;
    o += "<polygon points=\"" + F(x, 1) + "," + F(y, 1) + " " + F(x - dx * len + px * len * 0.4, 1) + "," + F(y - dy * len + py * len * 0.4, 1) + " " +
         F(x - dx * len - px * len * 0.4, 1) + "," + F(y - dy * len - py * len * 0.4, 1) + "\" style=\"fill:" + RoleColor(role) + "\"/>\n";
  }
  // Luk kata: srodek (cx,cy), promien R, od azymutu a0 (0 = w gore, rosnie zgodnie z ruchem wskazowek) o d radianow, ze strzalka na koncu.
  void Arc(double cx, double cy, double R, double a0, double d) {
    Prim p; p.t = 'A'; p.x1 = cx; p.y1 = cy; p.r = R; p.a0 = a0; p.a1 = d; p.role = 2; prims.push_back(p);
    const double sx = cx + R * std::sin(a0), sy = cy - R * std::cos(a0), ex = cx + R * std::sin(a0 + d), ey = cy - R * std::cos(a0 + d);
    o += "<path d=\"M " + F(sx, 1) + " " + F(sy, 1) + " A " + F(R, 1) + " " + F(R, 1) + " 0 " + (d > kPi ? "1" : "0") + " 1 " + F(ex, 1) + " " + F(ey, 1) + "\" style=\"fill:none;stroke:#c0392b;stroke-width:1.5\"/>\n";
    const double tx = std::cos(a0 + d), ty = std::sin(a0 + d);        // styczna zgodnie z ruchem wskazowek
    Head(ex + tx * 3, ey + ty * 3, tx, ty, 8, 2);
  }
  std::string Xml() const {
    return "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" + F(w, 0) + "\" height=\"" + F(h, 0) + "\" viewBox=\"0 0 " + F(w, 0) + " " + F(h, 0) +
           "\" font-family=\"Arial, Helvetica, sans-serif\">\n<title>" + Esc(title) + "</title>\n<rect width=\"100%\" height=\"100%\" fill=\"#fff\"/>\n" + o + "</svg>\n";
  }
};

// Skala graficzna (okragla dlugosc ~100 px) w lewym dolnym rogu planu.
inline void ScaleBar(Svg& s, double pxPerM, double x, double y) {
  const double m = 100.0 / pxPerM, p10 = std::pow(10.0, std::floor(std::log10(m)));
  const double len = m >= 5 * p10 ? 5 * p10 : m >= 2 * p10 ? 2 * p10 : p10;
  s.Line(x, y, x + len * pxPerM, y); s.Line(x, y - 4, x, y + 4); s.Line(x + len * pxPerM, y - 4, x + len * pxPerM, y + 4);
  s.Text(x + len * pxPerM / 2, y - 7, F(len, len < 1 ? 1 : 0) + " m", 11);
}
}  // namespace sketch

// ---- Niwelacja: schemat weza (6 punktow w wierszu), bez skali. Nad kazdym odcinkiem: (nr stanowiska) i przewyzszenie [m],
// pod nim suma dlugosci celowych [m]; przy punktach nazwa i wysokosc po wyrownaniu.
inline sketch::Svg LevelScene(const FieldBook& fb, bool wip = false) {   // wip: robota w toku (bez kontroli fh, "[w toku]")
  using namespace sketch;
  const int k = (int)fb.rows.size(), n = k + 1, P = 6;
  if (k == 0) return Svg(0, 0);
  const double dx = 190, dy = 150, top = 90;
  const int rowsN = (n + P - 1) / P, cols = (std::min)(n, P);
  const double w = (std::max)(700.0, 260.0 + (cols - 1) * dx), h = top + (rowsN - 1) * dy + 170;   // z prawej zapas na podpisy przy punktach i pionowych odcinkach
  const double x0 = 70 + (w - 260.0 - (cols - 1) * dx) / 2;
  Svg s(w, h, "Szkic polowy - niwelacja");
  auto px = [&](int i) { const int row = i / P, j = i % P; return x0 + (row % 2 == 0 ? j : P - 1 - j) * dx; };
  auto py = [&](int i) { return top + (i / P) * dy; };

  s.Text(w / 2, 28, "SZKIC POLOWY - niwelacja geometryczna (" + KindName(fb.kind) + ")", 16, "middle", true);
  std::string sub = std::to_string(k) + " stanowisk";
  if (fb.sum.hasClosure && !wip) sub += ",  fh = " + Sg(fb.sum.fhMm, 1) + " mm,  fh dop. = " + F(fb.sum.fhDopMm, 1) + " mm  (" + (fb.sum.withinTolerance ? "w granicach" : "PRZEKROCZONE") + ")";
  if (wip) sub += "  [w toku]"; else if (!fb.complete) sub += "  [robota przerwana]";
  s.Text(w / 2, 48, sub, 12);

  for (int i = 0; i < k; i++) {                                    // odcinek i -> i+1
    const double ax = px(i), ay = py(i), bx = px(i + 1), by = py(i + 1);
    s.Line(ax, ay, bx, by);
    const double mx = (ax + bx) / 2, my = (ay + by) / 2, len = std::hypot(bx - ax, by - ay), ux = (bx - ax) / len, uy = (by - ay) / len;
    s.Head(mx + ux * 6, my + uy * 6, ux, uy);
    const FbRow& r = fb.rows[i];
    const std::string t1 = "(" + std::to_string(r.standNo) + ") " + Sg(r.dhMm / 1000.0, 3) + " m", t2 = "L = " + F((r.sightBackCm + r.sightForeCm) / 100.0, 1) + " m";
    if (std::fabs(by - ay) < 1) { s.Text(mx, my - 28, t1, 12, "middle", true); s.Text(mx, my - 13, t2, 11); }
    else { s.Text(mx + 12, my - 2, t1, 12, "start", true); s.Text(mx + 12, my + 13, t2, 11, "start"); }
  }
  for (int i = 0; i < n; i++) {                                    // punkty: pierwszy i (poza otwartym) ostatni = trojkat
    const bool known = i == 0 || (i == k && fb.kind != TraverseKind::Open);
    if (known) s.Tri(px(i), py(i), 9, 2); else s.Circ(px(i), py(i), 6);
    const std::string name = i == 0 ? fb.startName : fb.rows[i - 1].pointName;
    const double hM = i == 0 ? fb.startHeightM : fb.rows[i - 1].heightM;
    s.Text(px(i) + 11, py(i) + 24, name, 13, "start", true);
    s.Text(px(i) + 11, py(i) + 38, "H = " + F(hM, 3) + " m", 11, "start");
  }

  const double ly = h - 62;                                        // legenda
  s.Tri(60, ly, 7, 2); s.Text(74, ly + 4, "reper / punkt nawiazania", 11, "start");
  s.Circ(250, ly, 5); s.Text(262, ly + 4, "punkt obrotowy (zabka)", 11, "start");
  s.Line(420, ly, 450, ly); s.Head(450, ly, 1, 0, 8); s.Text(460, ly + 4, "kierunek niwelacji", 11, "start");
  s.Text(60, ly + 26, "Nad strzalka: (nr stanowiska) i przewyzszenie Dh = wstecz - wprzod [m], pod nia: L = suma dlugosci celowych [m]. Schemat bez skali.", 11, "start");
  return s;
}
inline std::string LevelSketchSvg(const FieldBook& fb) { const sketch::Svg s = LevelScene(fb); return s.Empty() ? "" : s.Xml(); }

// ---- Poligon: plan wg wspolrzednych wyrownanych (N w gore), z nawiazaniami N1/N2 (linia przerywana), bokami (dlugosc [m])
// i lukami pomierzonych katow lewych (od kierunku wstecz zgodnie z ruchem wskazowek zegara do kierunku wprzod).
inline sketch::Svg PolygonScene(const PolygonReport& r, bool wip = false) {
  using namespace sketch;
  if (!r.res.valid || r.res.x.size() < 2 || r.res.x.size() != r.res.y.size()) return Svg(0, 0);
  struct Pt { double e, n; };
  const PolyInput& in = r.in;
  std::vector<Pt> p;                                               // P0..: x = N, y = E
  for (size_t i = 0; i < r.res.x.size(); i++) p.push_back({r.res.y[i], r.res.x[i]});
  const bool closed = r.kind == TraverseKind::Closed, anch = r.kind == TraverseKind::Anchored;
  const size_t np = closed ? p.size() - 1 : p.size();              // zamkniety: ostatni = A
  const Pt n1{in.eN1, in.nN1}, n2{in.eN2, in.nN2};

  double emin = 1e300, emax = -1e300, nmin = 1e300, nmax = -1e300;
  auto ext = [&](const Pt& q) { emin = (std::min)(emin, q.e); emax = (std::max)(emax, q.e); nmin = (std::min)(nmin, q.n); nmax = (std::max)(nmax, q.n); };
  for (size_t i = 0; i < np; i++) ext(p[i]);
  ext(n1); if (anch) ext(n2);
  const double W = 900, H = 760, mx = 90, myTop = 80, myBot = 130;
  const double rw = (std::max)(1.0, emax - emin), rh = (std::max)(1.0, nmax - nmin);
  const double kScale = (std::min)((W - 2 * mx) / rw, (H - myTop - myBot) / rh);
  const double ox = (W - rw * kScale) / 2, oy = myTop + ((H - myTop - myBot) - rh * kScale) / 2;
  auto X = [&](const Pt& q) { return ox + (q.e - emin) * kScale; };
  auto Y = [&](const Pt& q) { return oy + (nmax - q.n) * kScale; };
  auto az = [&](const Pt& a, const Pt& b) { double t = std::atan2(b.e - a.e, b.n - a.n); if (t < 0) t += 2 * kPi; return t; };

  Svg s(W, H, "Szkic polowy - ciag poligonowy");
  s.Text(W / 2, 28, std::string("SZKIC POLOWY - ciag poligonowy (") + polyrep::PolyKindName(r.kind) + ")", 16, "middle", true);
  std::string sub = std::to_string((int)in.betaGon.size()) + " katow";
  if (r.res.hasAngleCheck) sub += ",  f_beta = " + Sg(r.res.fBetaGon, 4) + " g (dop. " + F(r.res.fBetaLimGon, 4) + " g)";
  if (r.res.hasLinearCheck) sub += ",  f_d = " + F(r.res.fd, 3) + " m (dop. " + F(r.res.fdLim, 3) + " m)";
  if (wip) sub += "  [w toku]"; else if (!r.complete) sub += "  [robota przerwana]";
  s.Text(W / 2, 48, sub, 12);

  double cE = 0, cN = 0; for (size_t i = 0; i < np; i++) { cE += p[i].e; cN += p[i].n; } cE /= np; cN /= np;
  const Pt cen{cE, cN};

  s.Line(X(n1), Y(n1), X(p[0]), Y(p[0]), 1, true);                 // nawiazania
  if (anch) s.Line(X(p[np - 1]), Y(p[np - 1]), X(n2), Y(n2), 1, true);
  for (size_t i = 0; i + 1 < p.size(); i++) {                      // boki
    s.Line(X(p[i]), Y(p[i]), X(p[i + 1]), Y(p[i + 1]));
    const double d = i < in.sideM.size() ? in.sideM[i] : std::hypot(p[i + 1].e - p[i].e, p[i + 1].n - p[i].n);
    s.Text((X(p[i]) + X(p[i + 1])) / 2, (Y(p[i]) + Y(p[i + 1])) / 2 - 5, F(d, 3) + " m", 11);
  }

  const size_t nb = in.betaGon.size();                             // luki katow lewych
  for (size_t i = 0; i < nb && i < np; i++) {
    const Pt* back = i > 0 ? &p[i - 1] : (closed ? &p[np - 1] : &n1);
    const Pt* fore = i + 1 < p.size() ? &p[i + 1] : (anch ? &n2 : nullptr);
    if (!fore) continue;
    const double ab = az(p[i], *back), af = az(p[i], *fore);
    const double d = std::fmod(af - ab + 4 * kPi, 2 * kPi), R = 22, vx = X(p[i]), vy = Y(p[i]);
    s.Arc(vx, vy, R, ab, d);
    s.Text(vx + (R + 24) * std::sin(ab + d / 2), vy - (R + 24) * std::cos(ab + d / 2) + 4, F(in.betaGon[i], 4) + " g", 10);
  }
  for (size_t i = 0; i < np; i++) {                                // punkty i nazwy (nazwa po stronie przeciwnej niz luk kata)
    const bool known = i == 0 || (anch && i == np - 1);
    if (known) s.Tri(X(p[i]), Y(p[i]), 8, 2); else s.Circ(X(p[i]), Y(p[i]), 5.5);
    double ox2 = X(p[i]) - X(cen), oy2 = Y(p[i]) - Y(cen), l = std::hypot(ox2, oy2); if (l < 1) { ox2 = 0; oy2 = -1; l = 1; }
    s.Text(X(p[i]) + ox2 / l * 20, Y(p[i]) + oy2 / l * 20 + 4, i < r.names.size() ? r.names[i] : "P" + std::to_string(i), 13, "middle", true);
  }
  s.Tri(X(n1), Y(n1), 8, 2); s.Text(X(n1), Y(n1) - 14, closed ? "N1 (orientacja)" : "N1", 12, "middle", true);
  if (anch) { s.Tri(X(n2), Y(n2), 8, 2); s.Text(X(n2), Y(n2) - 14, "N2", 12, "middle", true); }

  s.Line(W - 50, 100, W - 50, 62); s.Head(W - 50, 62, 0, -1, 9); s.Text(W - 50, 118, "N", 12, "middle", true);   // polnoc
  ScaleBar(s, kScale, 60, H - 125);

  const double ly = H - 90;                                        // legenda
  s.Tri(60, ly, 7, 2); s.Text(74, ly + 4, "1 - punkt nawiazania (osnowa)", 11, "start");
  s.Circ(300, ly, 5); s.Text(312, ly + 4, "2 - punkt ciagu", 11, "start");
  s.Arc(482, ly + 6, 12, -kPi / 2, kPi); s.Text(506, ly + 4, "3 - kat lewy (wartosc w gradach)", 11, "start");
  s.Line(720, ly, 760, ly); s.Text(770, ly + 4, "4 - bok [m]", 11, "start");
  s.Text(60, ly + 26, "Plan wg wspolrzednych wyrownanych, polnoc u gory. Linia przerywana - nawiazanie do punktu osnowy.", 11, "start");
  return s;
}
inline std::string PolygonSketchSvg(const PolygonReport& r) { const sketch::Svg s = PolygonScene(r); return s.Empty() ? "" : s.Xml(); }

// ---- Plan pikiet (tachimetria, GNSS): stanowiska (trojkaty) z nawiazaniami (przerywane), pikiety jako kolka w kolorze prefiksu
// (T teren, B budynek, D droga, P plot, S slup, Z zielen, K krawedz); kolejno zmierzone pikiety B/D/P/K tego samego prefiksu laczy linia.
struct SkPt { std::string name; double n = 0, e = 0, h = 0; bool hasH = false; };
struct SkStation { std::string name; double n = 0, e = 0; std::vector<SkPt> backs; };
struct PointSketch { std::string title, subtitle; std::vector<SkStation> stations; std::vector<SkPt> pts; };

inline PointSketch TachySketchInput(const TachyReport& r, bool wip = false) {
  PointSketch ps; ps.title = "SZKIC POLOWY - tachimetria (pikiety)";
  auto st = [&](const std::string& name, double n, double e, const std::vector<TachyBacksight>& bs) {
    SkStation s; s.name = name.empty() ? "S" : name; s.n = n; s.e = e;
    for (const TachyBacksight& b : bs) {                                // nawiazanie: ze stanowiska azymutem i odlegloscia wg wspolrzednych
      SkPt q; q.name = b.name; q.n = n + b.distCoordM * std::cos(b.azGon * sketch::kPi / 200.0); q.e = e + b.distCoordM * std::sin(b.azGon * sketch::kPi / 200.0); s.backs.push_back(q);
    }
    return s;
  };
  if (r.stations.empty()) ps.stations.push_back(st(r.stationName, r.stationN, r.stationE, r.backsights));
  else for (const TachyStationRec& s : r.stations) ps.stations.push_back(st(s.stationName.empty() ? s.label : s.stationName, s.n, s.e, s.backsights));
  for (const TachyPoint& p : r.points) { SkPt q; q.name = p.name; q.n = p.n; q.e = p.e; q.h = p.h; q.hasH = true; ps.pts.push_back(q); }
  ps.subtitle = std::to_string(r.points.size()) + " pikiet, " + std::to_string(ps.stations.size()) + " stanowisk" + (wip ? "  [w toku]" : r.complete ? "" : "  [robota przerwana]");
  return ps;
}
inline PointSketch GnssSketchInput(const GnssReport& r, bool wip = false) {
  PointSketch ps; ps.title = "SZKIC POLOWY - pomiar GNSS (punkty)";
  for (const GnssPoint& p : r.points) { SkPt q; q.name = p.name; q.n = p.n; q.e = p.e; q.h = p.h; q.hasH = true; ps.pts.push_back(q); }
  ps.subtitle = std::to_string(r.points.size()) + " punktow" + (wip ? "  [w toku]" : r.complete ? "" : "  [robota przerwana]");
  return ps;
}

inline sketch::Svg PointsScene(const PointSketch& ps) {
  using namespace sketch;
  if (ps.pts.empty()) return Svg(0, 0);                            // sama pozycja stanowiska nie jest jeszcze szkicem
  double emin = 1e300, emax = -1e300, nmin = 1e300, nmax = -1e300;
  auto ext = [&](double e, double n) { emin = (std::min)(emin, e); emax = (std::max)(emax, e); nmin = (std::min)(nmin, n); nmax = (std::max)(nmax, n); };
  for (const SkPt& q : ps.pts) ext(q.e, q.n);
  for (const SkStation& s : ps.stations) { ext(s.e, s.n); for (const SkPt& b : s.backs) ext(b.e, b.n); }
  const double W = 900, H = 760, mx = 90, myTop = 80, myBot = 130;
  const double rw = (std::max)(5.0, emax - emin), rh = (std::max)(5.0, nmax - nmin);
  const double kScale = (std::min)((W - 2 * mx) / rw, (H - myTop - myBot) / rh);
  const double ce = (emin + emax) / 2, cn = (nmin + nmax) / 2, cy = myTop + (H - myTop - myBot) / 2;   // srodek zakresu -> srodek obszaru planu
  auto X = [&](double e) { return W / 2 + (e - ce) * kScale; };
  auto Y = [&](double n) { return cy + (cn - n) * kScale; };
  Svg s(W, H, "Szkic polowy - pikiety");
  s.Text(W / 2, 28, ps.title, 16, "middle", true);
  s.Text(W / 2, 48, ps.subtitle, 12);

  static const std::map<char, std::pair<const char*, const char*>> kPref = {   // prefiks -> kolor, opis
    {'T', {"#2e7d32", "teren"}}, {'B', {"#8d4b1f", "budynek"}}, {'D', {"#555555", "droga"}}, {'P', {"#7b1fa2", "plot"}},
    {'S', {"#c62828", "slup"}}, {'Z', {"#66bb6a", "zielen"}}, {'K', {"#1565c0", "krawedz"}}};
  auto pref = [](const std::string& nm) { return nm.empty() || !std::isalpha((unsigned char)nm[0]) ? '?' : (char)std::toupper((unsigned char)nm[0]); };
  auto color = [&](char c) { auto it = kPref.find(c); return it == kPref.end() ? "#999999" : it->second.first; };

  for (const SkStation& st : ps.stations) for (const SkPt& b : st.backs) {   // nawiazania: przerywana linia stanowisko -> punkt
    s.Line(X(st.e), Y(st.n), X(b.e), Y(b.n), 1, true);
    s.Tri(X(b.e), Y(b.n), 7, 2); s.Text(X(b.e) + 9, Y(b.n) - 8, b.name, 12, "start", true);
  }
  for (size_t i = 1; i < ps.pts.size(); i++) {                     // linie B/D/P/K: tylko bezposrednio po sobie zmierzone pikiety tego samego prefiksu
    const char a = pref(ps.pts[i - 1].name), b = pref(ps.pts[i].name);
    if (a == b && (a == 'B' || a == 'D' || a == 'P' || a == 'K')) s.Line(X(ps.pts[i - 1].e), Y(ps.pts[i - 1].n), X(ps.pts[i].e), Y(ps.pts[i].n), 1);
  }
  std::map<char, bool> used;
  for (const SkPt& q : ps.pts) {
    const char c = pref(q.name); used[c] = true;
    s.Circ(X(q.e), Y(q.n), 4.5, color(c));
    s.Text(X(q.e) + 7, Y(q.n) - 5, q.name, 11, "start", true);
    if (q.hasH) s.Text(X(q.e) + 7, Y(q.n) + 8, F(q.h, 2), 9, "start");
  }
  for (const SkStation& st : ps.stations) { s.Tri(X(st.e), Y(st.n), 9, 2); s.Text(X(st.e) + 11, Y(st.n) + 18, st.name, 13, "start", true); }

  s.Line(W - 50, 100, W - 50, 62); s.Head(W - 50, 62, 0, -1, 9); s.Text(W - 50, 118, "N", 12, "middle", true);
  ScaleBar(s, kScale, 60, H - 125);
  const double ly = H - 90; double lx = 60;                         // legenda
  if (!ps.stations.empty()) { s.Tri(lx, ly, 7, 2); s.Text(lx + 14, ly + 4, "stanowisko", 11, "start"); lx += 110; }
  for (const auto& u : used) { auto it = kPref.find(u.first); s.Circ(lx, ly, 4.5, color(u.first)); s.Text(lx + 10, ly + 4, std::string(1, u.first) + " " + (it == kPref.end() ? "inne" : it->second.second), 11, "start"); lx += 100; }
  s.Text(60, ly + 26, "Plan wg wspolrzednych, polnoc u gory; przy pikiecie nazwa i wysokosc [m]. Linia - kolejne pikiety B/D/P/K; przerywana - nawiazanie.", 11, "start");
  return s;
}
inline std::string TachySketchSvg(const TachyReport& r) { const sketch::Svg s = PointsScene(TachySketchInput(r)); return s.Empty() ? "" : s.Xml(); }
inline std::string GnssSketchSvg(const GnssReport& r) { const sketch::Svg s = PointsScene(GnssSketchInput(r)); return s.Empty() ? "" : s.Xml(); }
