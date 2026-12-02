// Raport pomiaru GNSS: model punktów, CSV, DOCX, linie podsumowania (bez Gothic API).
#pragma once
#include <cmath>
#include <string>
#include <vector>
#include "Docx.hpp"
#include "FieldBook.hpp"
#include "Gnss.hpp"

struct GnssPoint {
  std::string name, timeText;
  double n = 0, e = 0, h = 0;
  std::string solution;                            // GnssSolName(...)
  int used = 0; double pdop = 0, hRmsMm = 0, vRmsMm = 0; int epochs = 0; double antennaM = 2.0;
  std::string note;
  bool hasTrue = false; double dNmm = 0, dEmm = 0, dHmm = 0, d2Dmm = 0;   // błąd względem prawdziwego punktu w grze
};

// Pomiar kontrolny przed pomiarem RTK na punkcie o znanych współrzędnych (rozporządzenie z 2020: § 9 ust. 3-5: dx, dy <= 0,12 m, dh <= 0,09 m).
inline constexpr double kGnssCheckPlanMm = 120.0, kGnssCheckHMm = 90.0;
// Powtórny, niezależny pomiar punktu (osnowa pomiarowa z RTK: § 12 ust. 1 pkt 2 i § 14 ust. 3: różnice współrzędnych <= 0,05 m).
inline constexpr double kGnssRepeatMm = 50.0;
inline bool GnssCheckOk(double dNmm, double dEmm, double dHmm) {
  return std::fabs(dNmm) <= kGnssCheckPlanMm && std::fabs(dEmm) <= kGnssCheckPlanMm && std::fabs(dHmm) <= kGnssCheckHMm;
}
struct GnssCheck {
  std::string pointId, timeText;                   // punkt osnowy, na którym zrobiono kontrolę
  double dNmm = 0, dEmm = 0, dHmm = 0;             // pomiar minus znane współrzędne [mm]
  bool ok = true;
};

struct GnssReport {
  bool complete = true, showTrueError = false;
  bool rtk = false;                                // robota RTK (kontrola wymagana); statyka jej nie ma
  std::string dateText;
  std::vector<GnssPoint> points;
  std::vector<GnssCheck> checks;
};

namespace gnssdetail {
inline std::vector<std::string> Cells(const GnssPoint& p, int nr, bool withTrue) {
  using fbdetail::Num;
  std::vector<std::string> c = {std::to_string(nr), p.name, p.timeText, Num(p.n, 3), Num(p.e, 3), Num(p.h, 3), p.solution, std::to_string(p.used),
                                Num(p.pdop, 1), Num(p.hRmsMm / 1000.0, 3), Num(p.vRmsMm / 1000.0, 3), std::to_string(p.epochs), Num(p.antennaM, 3), p.note};
  if (withTrue) {
    if (p.hasTrue) for (double v : {p.dNmm, p.dEmm, p.dHmm, p.d2Dmm}) c.push_back(Num(v / 1000.0, 3));   // pomiar GNSS w metrach
    else for (int i = 0; i < 4; i++) c.push_back("");
  }
  return c;
}
}  // namespace gnssdetail

// Nagłówek i wiersz CSV (bez końca linii); używane też do logu punktów na bieżąco.
inline std::string GnssCsvHeader(bool showTrueError) {
  std::string o = "nr;punkt;czas;N_m;E_m;H_m;rozwiazanie;satelity;PDOP;RMS_H_m;RMS_V_m;epoki;antena_m;uwagi";
  if (showTrueError) o += ";blad_N_m;blad_E_m;blad_H_m;blad_2D_m";
  return o;
}
inline std::string GnssCsvRow(const GnssPoint& p, int nr, bool showTrueError) {
  std::vector<std::string> c = gnssdetail::Cells(p, nr, showTrueError);
  c[13] = fbdetail::Csv(c[13]);                    // uwagi mogą zawierać ; i "
  std::string o;
  for (size_t i = 0; i < c.size(); i++) { if (i) o += ";"; o += c[i]; }
  return o;
}

// Linie opisujące pomiary kontrolne (dla CSV z "# ", dla DOCX jako akapity); dla RTK bez kontroli ostrzeżenie.
inline std::vector<std::string> GnssCheckLines(const GnssReport& r) {
  using fbdetail::Num;
  std::vector<std::string> out;
  if (!r.rtk) return out;
  for (const GnssCheck& c : r.checks)
    out.push_back("Pomiar kontrolny na " + c.pointId + " (" + c.timeText + "): dN " + Num(c.dNmm, 0) + " mm, dE " + Num(c.dEmm, 0) + " mm, dH " + Num(c.dHmm, 0) + " mm - " +
                  (c.ok ? "zgodny z wymogiem (dN, dE <= 120 mm, dH <= 90 mm)" : "PRZEKROCZONY (dN, dE <= 120 mm, dH <= 90 mm)"));
  if (r.checks.empty()) out.push_back("BRAK pomiaru kontrolnego przed pomiarem RTK (rozporzadzenie z 2020: co najmniej raz dziennie, punkt o znanych wspolrzednych)");
  return out;
}

inline std::string GnssToCsv(const GnssReport& r) {
  std::string o;
  if (!r.complete) o += "# UWAGA: pomiar niekompletny (robota przerwana)\n";
  for (const std::string& l : GnssCheckLines(r)) o += "# " + l + "\n";
  o += GnssCsvHeader(r.showTrueError) + "\n";
  int nr = 0;
  for (const GnssPoint& p : r.points) o += GnssCsvRow(p, ++nr, r.showTrueError) + "\n";
  return o;
}

inline std::vector<std::string> GnssSummaryLines(const GnssReport& r) {
  using fbdetail::Num;
  std::vector<std::string> out;
  int fix = 0; double sumPdop = 0;
  for (const GnssPoint& p : r.points) { if (p.solution == GnssSolName(SolType::Fix)) fix++; sumPdop += p.pdop; }
  const double avg = r.points.empty() ? 0.0 : sumPdop / (double)r.points.size();
  out.push_back("Punkty: " + std::to_string(r.points.size()) + ", w fixie: " + std::to_string(fix) + ", sredni PDOP: " + Num(avg, 1));
  if (r.rtk) {
    int bad = 0; for (const GnssCheck& c : r.checks) if (!c.ok) bad++;
    out.push_back(r.checks.empty() ? "Brak pomiaru kontrolnego (wymagany przed RTK)" : "Pomiar kontrolny: " + std::to_string(r.checks.size()) + (bad ? ", w tym przekroczony: " + std::to_string(bad) : ", w limicie"));
  }
  if (r.points.empty()) return out;
  const GnssPoint* worst = &r.points[0];
  for (const GnssPoint& p : r.points)
    if (r.showTrueError ? p.d2Dmm > worst->d2Dmm : p.pdop > worst->pdop) worst = &p;
  out.push_back(r.showTrueError ? "Najgorszy punkt: " + worst->name + " (" + Num(worst->d2Dmm / 1000.0, 3) + " m)"
                                : "Najgorszy punkt: " + worst->name + " (PDOP " + Num(worst->pdop, 1) + ")");
  return out;
}

inline std::string GnssBuildDocx(const GnssReport& r) {
  using namespace docxdetail;
  std::string body = Para("Pomiar GNSS (RTK)", true, 36, true);
  body += Para("data: " + r.dateText + (r.complete ? "" : " (pomiar niekompletny - robota przerwana)"));
  std::vector<std::string> head = {"Nr", "Punkt", "Czas", "N [m]", "E [m]", "H [m]", "Rozwiązanie", "Satelity", "PDOP", "RMS H [m]", "RMS V [m]",
                                   "Epoki", "Antena [m]", "Uwagi"};
  if (r.showTrueError) for (const char* h : {"Błąd N [m]", "Błąd E [m]", "Błąd H [m]", "Błąd 2D [m]"}) head.push_back(h);
  std::string tbl = "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/><w:tblBorders>";
  for (const char* b : {"top", "left", "bottom", "right", "insideH", "insideV"})
    tbl += std::string("<w:") + b + " w:val=\"single\" w:sz=\"4\" w:space=\"0\" w:color=\"000000\"/>";
  tbl += "</w:tblBorders></w:tblPr><w:tblGrid>";
  const int width = 14000 / (int)head.size();      // użyteczna szerokość A4 poziomej to ok. 14500 dxa
  for (size_t i = 0; i < head.size(); i++) tbl += "<w:gridCol w:w=\"" + std::to_string(width) + "\"/>";
  tbl += "</w:tblGrid>" + Row(head, true, width);
  int nr = 0;
  for (const GnssPoint& p : r.points) tbl += Row(gnssdetail::Cells(p, ++nr, r.showTrueError), false, width);
  body += tbl + "</w:tbl>";
  for (const std::string& l : GnssSummaryLines(r)) body += Para(l, true);
  for (const std::string& l : GnssCheckLines(r)) body += Para(l);
  return WrapDocx(body);
}
