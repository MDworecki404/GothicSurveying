// Szkice polowe w SVG (bez Gothic API): ciag niwelacyjny (schemat, bez skali) i ciag poligonowy (plan wg wspolrzednych).
// Znaki jak w szkicach geodezyjnych: trojkat = punkt nawiazania (reper/osnowa), kolko = punkt ciagu, strzalka = kierunek,
// luk ze strzalka = pomierzony kat poziomy (lewy). Teksty ASCII (zob. CLAUDE.md); plik otwiera sie w przegladarce.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include "FieldBook.hpp"
#include "PolygonReport.hpp"

namespace sketch {
inline std::string F(double v, int d) { char b[48]; std::snprintf(b, sizeof b, "%.*f", d, v); return b; }
inline std::string Sg(double v, int d) { char b[48]; std::snprintf(b, sizeof b, "%+.*f", d, v); return b; }
inline std::string Esc(const std::string& s) {
  std::string o; for (char c : s) { if (c == '&') o += "&amp;"; else if (c == '<') o += "&lt;"; else if (c == '>') o += "&gt;"; else o += c; }
  return o;
}

struct Svg {
  std::string o; double w, h;
  Svg(double w_, double h_) : w(w_), h(h_) {}
  void Line(double x1, double y1, double x2, double y2, const char* style = "stroke:#222;stroke-width:1.5") {
    o += "<line x1=\"" + F(x1, 1) + "\" y1=\"" + F(y1, 1) + "\" x2=\"" + F(x2, 1) + "\" y2=\"" + F(y2, 1) + "\" style=\"" + style + "\"/>\n";
  }
  void Text(double x, double y, const std::string& t, int size = 12, const char* anchor = "middle", bool bold = false) {
    o += "<text x=\"" + F(x, 1) + "\" y=\"" + F(y, 1) + "\" font-size=\"" + std::to_string(size) + "\" text-anchor=\"" + anchor + "\"" + (bold ? " font-weight=\"bold\"" : "") +
         " style=\"paint-order:stroke;stroke:#fff;stroke-width:3px\">" + Esc(t) + "</text>\n";
  }
  void Tri(double cx, double cy, double r) {   // trojkat wypelniony, wierzcholek do gory
    o += "<polygon points=\"" + F(cx, 1) + "," + F(cy - r, 1) + " " + F(cx - r * 0.87, 1) + "," + F(cy + r * 0.5, 1) + " " + F(cx + r * 0.87, 1) + "," + F(cy + r * 0.5, 1) +
         "\" style=\"fill:#222;stroke:#222\"/>\n";
  }
  void Circ(double cx, double cy, double r) {
    o += "<circle cx=\"" + F(cx, 1) + "\" cy=\"" + F(cy, 1) + "\" r=\"" + F(r, 1) + "\" style=\"fill:#fff;stroke:#222;stroke-width:1.5\"/>\n";
  }
  void Head(double x, double y, double dx, double dy, double len = 9) {   // grot o czubku w (x,y) skierowany wg jednostkowego (dx,dy)
    const double px = -dy, py = dx;
    o += "<polygon points=\"" + F(x, 1) + "," + F(y, 1) + " " + F(x - dx * len + px * len * 0.4, 1) + "," + F(y - dy * len + py * len * 0.4, 1) + " " +
         F(x - dx * len - px * len * 0.4, 1) + "," + F(y - dy * len - py * len * 0.4, 1) + "\" style=\"fill:#222\"/>\n";
  }
  std::string Finish(const std::string& title) const {
    return "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" + F(w, 0) + "\" height=\"" + F(h, 0) + "\" viewBox=\"0 0 " + F(w, 0) + " " + F(h, 0) +
           "\" font-family=\"Arial, Helvetica, sans-serif\">\n<title>" + Esc(title) + "</title>\n<rect width=\"100%\" height=\"100%\" fill=\"#fff\"/>\n" + o + "</svg>\n";
  }
};
}  // namespace sketch

// Szkic ciagu niwelacyjnego: schemat weza (6 punktow w wierszu), bez skali. Nad kazdym odcinkiem: (nr stanowiska) i przewyzszenie [m],
// pod nim suma dlugosci celowych [m]; przy punktach nazwa i wysokosc po wyrownaniu.
inline std::string LevelSketchSvg(const FieldBook& fb) {
  using namespace sketch;
  const int k = (int)fb.rows.size(), n = k + 1, P = 6;
  const double dx = 190, dy = 150, top = 90;
  const int rowsN = (n + P - 1) / P, cols = (std::min)(n, P);
  const double w = (std::max)(700.0, 260.0 + (cols - 1) * dx), h = top + (rowsN - 1) * dy + 170;   // z prawej zapas na podpisy przy punktach i pionowych odcinkach
  const double x0 = 70 + (w - 260.0 - (cols - 1) * dx) / 2;
  Svg s(w, h);
  auto px = [&](int i) { const int row = i / P, j = i % P; return x0 + (row % 2 == 0 ? j : P - 1 - j) * dx; };
  auto py = [&](int i) { return top + (i / P) * dy; };

  s.Text(w / 2, 28, "SZKIC POLOWY - niwelacja geometryczna (" + KindName(fb.kind) + ")", 16, "middle", true);
  std::string sub = std::to_string(k) + " stanowisk";
  if (fb.sum.hasClosure) sub += ",  fh = " + Sg(fb.sum.fhMm, 1) + " mm,  fh dop. = " + F(fb.sum.fhDopMm, 1) + " mm  (" + (fb.sum.withinTolerance ? "w granicach" : "PRZEKROCZONE") + ")";
  if (!fb.complete) sub += "  [robota przerwana]";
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
    if (known) s.Tri(px(i), py(i), 9); else s.Circ(px(i), py(i), 6);
    const std::string name = i == 0 ? fb.startName : fb.rows[i - 1].pointName;
    const double hM = i == 0 ? fb.startHeightM : fb.rows[i - 1].heightM;
    s.Text(px(i) + 11, py(i) + 24, name, 13, "start", true);
    s.Text(px(i) + 11, py(i) + 38, "H = " + F(hM, 3) + " m", 11, "start");
  }

  const double ly = h - 62;                                        // legenda
  s.Tri(60, ly, 7); s.Text(74, ly + 4, "reper / punkt nawiazania", 11, "start");
  s.Circ(250, ly, 5); s.Text(262, ly + 4, "punkt obrotowy (zabka)", 11, "start");
  s.Line(420, ly, 450, ly); s.Head(450, ly, 1, 0, 8); s.Text(460, ly + 4, "kierunek niwelacji", 11, "start");
  s.Text(60, ly + 26, "Nad strzalka: (nr stanowiska) i przewyzszenie Dh = wstecz - wprzod [m], pod nia: L = suma dlugosci celowych [m]. Schemat bez skali.", 11, "start");
  return s.Finish("Szkic polowy - niwelacja");
}

// Szkic ciagu poligonowego: plan wg wspolrzednych wyrownanych (N w gore), z nawiazaniami N1/N2 (linia przerywana), bokami (dlugosc [m])
// i lukami pomierzonych katow lewych (od kierunku wstecz zgodnie z ruchem wskazowek zegara do kierunku wprzod).
inline std::string PolygonSketchSvg(const PolygonReport& r) {
  using namespace sketch;
  if (!r.res.valid || r.res.x.size() < 2 || r.res.x.size() != r.res.y.size()) return "";
  struct Pt { double e, n; };
  const double kPi = 3.14159265358979;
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
  auto az = [](const Pt& a, const Pt& b) { double t = std::atan2(b.e - a.e, b.n - a.n); if (t < 0) t += 2 * 3.14159265358979; return t; };

  Svg s(W, H);
  s.Text(W / 2, 28, std::string("SZKIC POLOWY - ciag poligonowy (") + polyrep::PolyKindName(r.kind) + ")", 16, "middle", true);
  std::string sub = std::to_string((int)in.betaGon.size()) + " katow";
  if (r.res.hasAngleCheck) sub += ",  f_beta = " + Sg(r.res.fBetaGon, 4) + " g (dop. " + F(r.res.fBetaLimGon, 4) + " g)";
  if (r.res.hasLinearCheck) sub += ",  f_d = " + F(r.res.fd, 3) + " m (dop. " + F(r.res.fdLim, 3) + " m)";
  if (!r.complete) sub += "  [robota przerwana]";
  s.Text(W / 2, 48, sub, 12);

  double cE = 0, cN = 0; for (size_t i = 0; i < np; i++) { cE += p[i].e; cN += p[i].n; } cE /= np; cN /= np;
  const Pt cen{cE, cN};

  const char* dash = "stroke:#777;stroke-width:1.2;stroke-dasharray:5 4";   // nawiazania
  s.Line(X(n1), Y(n1), X(p[0]), Y(p[0]), dash);
  if (anch) s.Line(X(p[np - 1]), Y(p[np - 1]), X(n2), Y(n2), dash);
  for (size_t i = 0; i + 1 < p.size(); i++) {                      // boki
    s.Line(X(p[i]), Y(p[i]), X(p[i + 1]), Y(p[i + 1]));
    const double d = i < in.sideM.size() ? in.sideM[i] : std::hypot(p[i + 1].e - p[i].e, p[i + 1].n - p[i].n);
    const double mxs = (X(p[i]) + X(p[i + 1])) / 2, mys = (Y(p[i]) + Y(p[i + 1])) / 2;
    s.Text(mxs, mys - 5, F(d, 3) + " m", 11);
  }

  const size_t nb = in.betaGon.size();                             // luki katow lewych
  for (size_t i = 0; i < nb && i < np; i++) {
    const Pt* back = i > 0 ? &p[i - 1] : (closed ? &p[np - 1] : &n1);
    const Pt* fore = i + 1 < p.size() ? &p[i + 1] : (anch ? &n2 : nullptr);
    if (!fore) continue;
    const double ab = az(p[i], *back), af = az(p[i], *fore);
    double d = std::fmod(af - ab + 4 * kPi, 2 * kPi);
    const double R = 22, vx = X(p[i]), vy = Y(p[i]);
    auto at = [&](double a, double rad, double& qx, double& qy) { qx = vx + rad * std::sin(a); qy = vy - rad * std::cos(a); };
    double sx, sy, ex, ey; at(ab, R, sx, sy); at(ab + d, R, ex, ey);
    s.o += "<path d=\"M " + F(sx, 1) + " " + F(sy, 1) + " A " + F(R, 0) + " " + F(R, 0) + " 0 " + (d > kPi ? "1" : "0") + " 1 " + F(ex, 1) + " " + F(ey, 1) + "\" style=\"fill:none;stroke:#c0392b;stroke-width:1.5\"/>\n";
    s.Head(ex + std::cos(ab + d) * 3, ey + std::sin(ab + d) * 3, std::cos(ab + d), std::sin(ab + d), 8);   // styczna zgodnie z ruchem wskazowek
    double lx, ly; at(ab + d / 2, R + 24, lx, ly);
    s.Text(lx, ly + 4, F(in.betaGon[i], 4) + " g", 10);
  }
  for (size_t i = 0; i < np; i++) {                                // punkty i nazwy (nazwa po stronie przeciwnej niz luk kata)
    const bool known = i == 0 || (anch && i == np - 1);
    if (known) s.Tri(X(p[i]), Y(p[i]), 8); else s.Circ(X(p[i]), Y(p[i]), 5.5);
    double ox2 = X(p[i]) - X(cen), oy2 = Y(p[i]) - Y(cen), l = std::hypot(ox2, oy2); if (l < 1) { ox2 = 0; oy2 = -1; l = 1; }
    s.Text(X(p[i]) + ox2 / l * 20, Y(p[i]) + oy2 / l * 20 + 4, i < r.names.size() ? r.names[i] : "P" + std::to_string(i), 13, "middle", true);
  }
  s.Tri(X(n1), Y(n1), 8); s.Text(X(n1), Y(n1) - 14, closed ? "N1 (orientacja)" : "N1", 12, "middle", true);
  if (anch) { s.Tri(X(n2), Y(n2), 8); s.Text(X(n2), Y(n2) - 14, "N2", 12, "middle", true); }

  s.Line(W - 50, 100, W - 50, 62, "stroke:#222;stroke-width:1.5"); s.Head(W - 50, 62, 0, -1, 9); s.Text(W - 50, 118, "N", 12, "middle", true);   // polnoc

  const double ly = H - 90;                                        // legenda
  s.Tri(60, ly, 7); s.Text(74, ly + 4, "1 - punkt nawiazania (osnowa)", 11, "start");
  s.Circ(300, ly, 5); s.Text(312, ly + 4, "2 - punkt ciagu", 11, "start");
  s.o += "<path d=\"M 470 " + F(ly + 6, 0) + " A 12 12 0 0 1 494 " + F(ly + 6, 0) + "\" style=\"fill:none;stroke:#c0392b;stroke-width:1.5\"/>\n"; s.Head(494, ly + 6, 0, 1, 7);
  s.Text(506, ly + 4, "3 - kat lewy (wartosc w gradach)", 11, "start");
  s.Line(720, ly, 760, ly); s.Text(770, ly + 4, "4 - bok [m]", 11, "start");
  s.Text(60, ly + 26, "Plan wg wspolrzednych wyrownanych, polnoc u gory. Linia przerywana - nawiazanie do punktu osnowy.", 11, "start");
  return s.Finish("Szkic polowy - ciag poligonowy");
}
