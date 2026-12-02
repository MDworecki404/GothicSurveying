#include <cassert>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include "job/Jobs.hpp"

static bool has(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

struct FakeGnss : IWorld {
  bool ground = true; SkyMask mask; double now = 0; std::vector<std::string> said;
  bool PlaceMarker(int, MarkerKind) override { return true; }
  bool FeetWithinCm(int, double) const override { return true; }
  void PlaceRod(RodRole, int) override {}
  void RemoveRod(RodRole) override {}
  bool PlaceInstrument() override { return true; }
  void RemoveInstrument() override {}
  double PointHeightM(int) const override { return 0; }
  double SightDistCm(int) const override { return 0; }
  double Random01() override { return 0.5; }
  void ShiftInstrumentMm(double) override {}
  void Say(const std::string& t) override { said.push_back(t); }
  int poles = 0, tripods = 0;
  bool PlacePole() override { poles++; return ground; }
  bool PlaceGnssTripod() override { tripods++; return ground; }
  GridPos baseAt{5500100.0, 6500150.0, 12.0}; bool controlNear = false;
  bool PlaceBase(GridPos& g) override { g = baseAt; return ground; }
  ControlPoint ctl;                                                              // znak osnowy pod tyczka (znane wspolrzedne)
  std::vector<ControlPoint> ControlNearHero(double) const override { return controlNear ? std::vector<ControlPoint>{ctl} : std::vector<ControlPoint>{}; }
  SkyMask SkyHorizon() const override { return mask; }
  GridPos pole{5500100.0, 6500200.0, 12.5};
  GridPos PoleGroundGrid() const override { return pole; }
  bool HeroGround(GridPos& g) const override { g = pole; return true; }
  double NowSec() const override { return now; }
  std::string TimeText() const override { return "09:15:03"; }
  std::vector<ControlPoint> stored; std::string nextId = "O1";                 // osnowa: zapisane punkty i id nadawane przez swiat
  std::string StoreControlPoint(const ControlPoint& cp) override { if (nextId.empty()) return ""; stored.push_back(cp); return nextId; }
};

struct Fx {
  FakeGnss w; std::unique_ptr<Job> job;
  explicit Fx(bool trueErr = false, bool isStatic = false) { job = (isStatic ? CreateGnssStatic : CreateGnssRover)(w, JobOptions{TraverseKind::Open, CalcMode::Auto, trueErr}); }
  bool enabled(const std::string& id) const { for (auto& m : job->Menu()) if (m.id == id) return m.enabled; return false; }
  std::string label(const std::string& id) const { for (auto& m : job->Menu()) if (m.id == id) return m.label; return ""; }
  void menu(const std::string& id) { job->OnMenu(id); }
  void advance(int sec) { for (int i = 0; i < sec; i++) { w.now += 1; job->Tick(); } }
  std::string status() const { std::string s; for (auto& l : job->StatusLines()) s += l + "\n"; return s; }
  void measure(int sec) { menu("pole"); menu("start"); advance(sec); }
};

static void stakeout_guides_confirms_and_advances() {
  Fx f(true);
  assert(!f.enabled("stake") && !f.enabled("confirm"));
  f.menu("pole"); assert(f.enabled("design") && !f.enabled("stake"));          // najpierw punkty projektowe
  f.menu("design"); assert(f.enabled("stake") && f.job->NeedsChoice("stake") && f.job->TachyChoices("stake").size() == 4);
  f.menu("stake:W1"); assert(f.enabled("unstake") && f.enabled("fine") && f.enabled("pole") && !f.enabled("start") && !f.enabled("finish"));
  f.advance(30);
  const std::string g = f.job->FineGuide(f.w.pole);
  assert(has(g, "W1") && has(g, "m na NE") && !f.enabled("confirm"));            // tyczka 7 m od punktu
  f.w.pole = GridPos{5500105.0, 6500205.0, 12.5}; f.advance(3);                    // przestawiona na punkt projektowy
  assert(f.enabled("confirm") && has(f.status(), "Punkt wytyczony"));
  f.menu("confirm");
  assert(has(f.label("stake"), "W2") && f.enabled("unstake"));                     // kolejny cel, sesja trwa
  f.advance(30); f.w.pole = GridPos{5500115.0, 6500205.0, 12.5}; f.advance(3); f.menu("confirm");
  f.menu("unstake");
  const GnssReport r = f.job->FinishGnss(true);
  assert(r.points.size() == 2 && r.points[0].name == "W1" && r.points[1].name == "W2" && has(r.points[0].note, "wytyczenie W1") && has(r.points[0].note, "prawdziwa odchylka"));
  assert(r.points[0].hasTrue && std::fabs(r.points[0].dNmm) < 60.0 && std::fabs(r.points[0].dEmm) < 60.0);
  StateKV st; f.job->SaveState(st); Fx h(true); h.job->LoadState(st);            // lista punktow i wykonanie przezywaja zapis
  assert(h.job->TachyChoices("stake").size() == 2);
}

static void rtk_receiver_runs_while_pole_stands_and_keeps_fix() {
  Fx f; f.menu("pole");
  assert(!has(f.status(), "fix RTK")); f.advance(30);
  assert(has(f.status(), "fix RTK") && has(f.status(), "Rozpocznij pomiar"));      // fix jest, zanim zaczniemy pomiar
  f.menu("start"); f.advance(10); assert(f.enabled("store")); f.menu("store");
  f.w.pole = GridPos{5500140.0, 6500260.0, 12.0}; f.menu("pole"); f.advance(1);     // tyczka przeniesiona na nowy punkt
  assert(has(f.status(), "fix RTK"));                                              // fix zostaje po przeniesieniu
  f.menu("start"); assert(has(f.status(), "Epoki: 0") && has(f.status(), "fix RTK"));   // nowy punkt: uśrednianie od zera
  f.advance(10); assert(f.enabled("store"));
  for (double& h : f.w.mask.horizonDeg) h = 85.0;                                   // zasłonięte niebo: utrata fixu
  f.advance(3); assert(!has(f.status(), "fix RTK"));
  for (double& h : f.w.mask.horizonDeg) h = 0.0;                                    // niebo wolne: fix wraca po krótkiej inicjalizacji
  f.advance(20); assert(has(f.status(), "fix RTK"));
  f.menu("discard"); assert(f.enabled("start") && has(f.status(), "fix RTK"));      // odrzucenie punktu nie wyłącza odbiornika
  const SkyView sv = f.job->SkyPlot();                                              // wykres nieba: satelity z flagą użycia i profil horyzontu
  int used = 0; for (const SkySat& s : sv.sats) if (s.used) used++;
  assert(sv.sats.size() >= 12 && used >= 12 && sv.horizonDeg[0] == 0.0);
  for (double& h : f.w.mask.horizonDeg) h = 85.0; f.advance(1);
  const SkyView sb = f.job->SkyPlot(); used = 0; for (const SkySat& s : sb.sats) if (s.used) used++;
  assert(sb.sats.size() >= 12 && used == 0 && sb.horizonDeg[5] == 85.0);          // maska zasłania wszystko, satelity nadal widać na wykresie (na czerwono)
  Fx g; assert(g.job->SkyPlot().sats.empty());                                      // bez tyczki brak wykresu
}

static void typed_prefix_names_points_and_numbers_each_prefix() {
  Fx f; f.menu("pole"); f.advance(30);
  assert(has(f.label("prefix"), "Prefiks punktow: P") && f.job->TextPrompt("prefix") != "" && f.job->TextValue("prefix") == "P" && f.job->TextPrompt("pole").empty());
  f.menu("prefix:DROGA"); assert(f.job->TextValue("prefix") == "DROGA");
  f.menu("prefix:A1"); f.menu("prefix:"); f.menu("prefix:1x");                        // zle prefiksy (cyfra na koncu, pusty, zaczyna sie od cyfry) nie zmieniaja nic
  assert(f.job->TextValue("prefix") == "DROGA");
  f.menu("start"); f.advance(10); f.menu("store");
  f.menu("prefix:B"); f.menu("start"); f.advance(10); f.menu("store");
  f.menu("prefix:DROGA"); f.menu("start"); f.advance(10); f.menu("store");            // DROGA2, nie pomylone z B1
  const GnssReport r = f.job->FinishGnss(true);
  assert(r.points.size() == 3 && r.points[0].name == "DROGA1" && r.points[1].name == "B1" && r.points[2].name == "DROGA2");
  StateKV st; f.job->SaveState(st); Fx h; h.job->LoadState(st); assert(h.job->TextValue("prefix") == "DROGA");
  StateKV old; old.Int("prefixIdx", 1); Fx o; o.job->LoadState(old); assert(o.job->TextValue("prefix") == "B");   // stary zapis: indeks predefiniowanego prefiksu
}

static void registry_lists_gnss() {
  bool found = false;
  for (const JobType& t : JobTypes()) if (t.id == "gnss") { found = t.gnss && t.name == "Pomiar GNSS (RTK)"; }
  assert(found);
  FakeGnss w; auto j = CreateGnssRover(w, JobOptions{TraverseKind::Open, CalcMode::Auto});
  assert(j->Kind() == JobKind::Gnss && j->ActiveRodPoints().empty() && j->RodPointFor(RodRole::Back) < 0 && !j->OnReading(1, 1000));
}

static void menu_enablement_follows_state() {
  Fx f;
  assert(f.enabled("pole") && f.enabled("antenna"));
  for (const char* id : {"start", "store", "control", "discard", "finish", "fine"}) assert(!f.enabled(id));
  f.menu("pole"); assert(f.enabled("start") && f.enabled("fine"));      // precyzyjne ustawienie tyczki: gdy stoi i nie trwa pomiar
  f.menu("start");
  assert(!f.enabled("pole") && !f.enabled("antenna") && !f.enabled("start") && !f.enabled("fine") && f.enabled("discard") && !f.enabled("store"));
}

static void pole_blocked_without_ground() {
  Fx f; f.w.ground = false; f.menu("pole");
  assert(!f.enabled("start") && !f.w.said.empty() && has(f.w.said.back(), "gruntu"));
}

static void open_sky_fix_then_store() {
  Fx f; f.measure(60);
  assert(has(f.status(), "fix RTK") && has(f.status(), "Niebo zasloniete: 0%") && f.enabled("store"));
  f.menu("store");
  GnssReport r = f.job->FinishGnss(true);
  assert(r.points.size() == 1 && r.points[0].name == "P1" && r.points[0].solution == "fix RTK" && r.points[0].note == "bez pomiaru kontrolnego");
  assert(r.points[0].timeText == "09:15:03" && r.complete && !r.points[0].hasTrue);
  assert(f.enabled("finish") && f.job->CanFinish());
}

static void store_without_fix_is_flagged() {
  Fx f; f.w.mask.nearestObstacleM = 2.5; f.measure(20);                 // wielodrogowosc 0,5: float, nigdy fix
  assert(has(f.status(), "przeszkoda blisko"));                          // powod braku fixu widoczny w panelu
  assert(f.enabled("store")); f.menu("store");
  GnssReport r = f.job->FinishGnss(true);
  assert(r.points.size() == 1 && has(r.points[0].note, "zapis bez fixu") && r.points[0].solution == "float RTK");
}

static void blocked_sky_never_enables_store() {
  Fx f; for (double& h : f.w.mask.horizonDeg) h = 90; f.measure(120);
  assert(has(f.status(), "Niebo zasloniete: 100%"));
  assert(!f.enabled("store") && has(f.status(), "brak rozwiazania") && !has(f.status(), "nan") && !has(f.status(), "inf"));
}

static int epochsOf(const std::string& status) { size_t i = status.find("Epoki: "), k = 7; if (i == std::string::npos) { i = status.find("Sesja: "); } return i == std::string::npos ? -1 : std::atoi(status.c_str() + i + k); }

static void clock_frozen_means_no_epochs() {
  Fx f; f.menu("pole"); f.menu("start");
  for (int i = 0; i < 10; i++) f.job->Tick();
  assert(epochsOf(f.status()) == 0);
  f.w.now += 1000; f.job->Tick();                                        // duzy skok: najwyzej 5 epok na Tick
  assert(epochsOf(f.status()) <= 5);
  for (int i = 0; i < 250; i++) f.job->Tick();                           // dogonienie zegara (po 5 epok na Tick)
  const int before = epochsOf(f.status());
  f.w.now = 10; f.job->Tick();                                           // skok wstecz nie psuje stanu
  assert(epochsOf(f.status()) == before);
  f.advance(3); assert(epochsOf(f.status()) >= 1);
}

static void antenna_presets_cycle_and_bias_height() {
  Fx f; const char* expect[] = {"2.100", "2.500", "1.500", "1.800", "2.000"};
  assert(has(f.label("antenna"), "2.000"));
  for (int i = 0; i < 4; i++) { f.menu("antenna"); assert(has(f.label("antenna"), expect[i])); }   // zostajemy na 1.800
  f.measure(60); f.menu("store");
  GnssReport r = f.job->FinishGnss(true);
  assert(r.points.size() == 1 && r.points[0].antennaM == 1.8 && std::fabs(r.points[0].h - 12.5 - 0.2) < 0.05);
  f.menu("antenna"); assert(has(f.label("antenna"), "2.000"));
}

static void true_error_columns_when_enabled() {
  Fx f(true); f.measure(60); f.menu("store");
  GnssPoint p = f.job->FinishGnss(true).points[0];
  assert(f.job->FinishGnss(true).showTrueError && p.hasTrue);
  assert(std::fabs(p.d2Dmm - std::sqrt(p.dNmm * p.dNmm + p.dEmm * p.dEmm)) < 1e-9 && p.d2Dmm < 50.0);
  Fx g; g.measure(60); g.menu("store"); assert(!g.job->FinishGnss(true).points[0].hasTrue);
}

static void abort_returns_partial_report() {
  Fx f; assert(f.job->FinishGnss(false).points.empty());
  f.measure(60); f.menu("store"); f.menu("start"); f.advance(5);
  GnssReport r = f.job->FinishGnss(false);
  assert(!r.complete && r.points.size() == 1);
  assert(!f.job->CanFinish());                                           // trwa pomiar
}

static void discard_clears_measurement() {
  Fx f; f.measure(30); f.menu("discard");
  assert(f.enabled("start") && f.job->FinishGnss(true).points.empty() && !f.enabled("discard") && !f.job->CanFinish());
}

static void control_requires_fix_and_30_minutes() {
  Fx f(false, true); f.menu("pole"); f.menu("base"); f.menu("start"); bool sawEnabled = false, sawFixBelow30 = false;
  for (int t = 1; t <= 60; t++) {
    f.advance(1);
    const bool fix = has(f.status(), "fix RTK"); const int ep = epochsOf(f.status());
    assert(f.enabled("control") == (fix && ep >= 30));
    if (f.enabled("control")) sawEnabled = true;
    if (fix && ep < 30) sawFixBelow30 = true;
  }
  assert(sawEnabled && sawFixBelow30);
  Fx g(false, true); g.w.mask.nearestObstacleM = 2.5; g.menu("pole"); g.menu("base"); g.menu("start");   // wielodrogowosc: nigdy fix
  for (int t = 1; t <= 60; t++) { g.advance(1); assert(!g.enabled("control")); }
  Fx r; assert(!r.enabled("control")); r.measure(60); assert(!r.enabled("control"));                    // RTK nie zaklada osnowy
}

static void staticMeasure(Fx& f, int min) { f.menu("pole"); f.menu("base"); f.menu("start"); f.advance(min); }

static void control_stores_point_and_report() {
  Fx f(false, true); staticMeasure(f, 60); assert(f.enabled("control"));
  f.menu("control");
  assert(f.w.stored.size() == 1);
  GnssReport r = f.job->FinishGnss(true);
  assert(r.points.size() == 1 && has(r.points[0].note, "osnowa O1"));
  const ControlPoint& cp = f.w.stored[0];
  assert(cp.n == r.points[0].n && cp.e == r.points[0].e && cp.h == r.points[0].h && cp.solution == "fix RTK" && cp.epochs >= 30 && cp.timeText == "09:15:03");
  double x, y, z; GnssFromGrid(f.w.PoleGroundGrid(), x, y, z);
  assert(std::fabs(cp.x - x) < 1e-6 && std::fabs(cp.y - y) < 1e-6 && std::fabs(cp.z - z) < 1e-6);
  assert(f.enabled("start") && !f.enabled("control"));                          // pomiar zakonczony, mozna mierzyc nastepny
}

static void control_failure_does_not_store() {
  Fx f(false, true); f.w.nextId = ""; staticMeasure(f, 60);
  f.menu("control");
  assert(f.w.stored.empty() && f.job->FinishGnss(true).points.empty());
  assert(!f.w.said.empty() && has(f.w.said.back(), "osnowy") && f.enabled("control"));   // nadal mierzymy, mozna ponowic
}

static void own_base_needed_for_corrections() {
  Fx f; f.menu("corr"); assert(has(f.label("corr"), "wlasna") && f.enabled("base"));
  f.measure(60);
  assert(has(f.status(), "brak bazy") && !has(f.status(), "fix RTK"));            // bez bazy tylko rozwiazanie autonomiczne
  f.menu("discard"); f.menu("base"); f.menu("start"); f.advance(60);
  assert(has(f.status(), "fix RTK") && has(f.status(), "wlasna baza"));
  f.menu("store");
  const GnssPoint p = f.job->FinishGnss(true).points[0];
  assert(has(p.note, "baza na dowolnym punkcie") && has(p.note, "linia bazowa 50 m"));
}

static void base_on_control_point_is_accurate_arbitrary_base_shifts_all() {
  auto err = [](bool control) {
    Fx f(true); f.w.controlNear = control; f.menu("corr"); f.menu("pole"); f.menu("base"); f.menu("start"); f.advance(60); f.menu("store");
    return f.job->FinishGnss(true).points[0].d2Dmm;
  };
  assert(err(true) < 100.0 && err(false) > 300.0);                                // baza na znaku osnowy: cm; baza na dowolnym punkcie: przesuniecie rzedu metra
}

static void static_is_separate_job_needing_30_minutes() {
  bool found = false;
  for (const JobType& t : JobTypes()) if (t.id == "gnss_static") found = t.gnss && t.name == "Statyka GNSS (osnowa)";
  assert(found);
  Fx f(false, true);
  assert(f.enabled("corr") && has(f.label("corr"), "siec") && f.job->Name() == "Statyka GNSS (osnowa)");   // domyslnie poprawki z sieci, bez bazy
  f.menu("pole"); f.menu("start"); f.advance(10);                                   // 1 s gry = 1 min obserwacji, bez bazy
  assert(has(f.status(), "min") && !f.enabled("store") && !f.enabled("control"));
  Fx g(false, true); assert(!g.enabled("base")); g.menu("corr"); assert(has(g.label("corr"), "wlasna baza") && g.enabled("base"));   // wlasna baza opcjonalna
  f.advance(25); assert(f.enabled("store") && f.enabled("control"));
  f.menu("store");
  assert(has(f.job->FinishGnss(true).points[0].note, "statyka"));
}

static void static_uses_tripod_rtk_uses_pole() {
  Fx s(false, true); s.menu("pole"); assert(s.w.tripods == 1 && s.w.poles == 0 && has(s.label("pole"), "statywie"));
  Fx r; r.menu("pole"); assert(r.w.poles == 1 && r.w.tripods == 0);
}

static void rtk_has_no_static_switch() { Fx f; assert(f.enabled("corr") && f.label("mode").empty()); }

static void state_roundtrip_gnss() {
  Fx f; f.menu("corr"); f.menu("base"); f.menu("antenna");
  f.measure(160); f.menu("store");                                                  // jeden punkt zapisany (wlasna baza)
  f.menu("start"); f.advance(5);                                                    // drugi pomiar w trakcie: sesja nie jest zapisywana
  StateKV st; assert(f.job->CanSaveState()); f.job->SaveState(st);
  Fx g; assert(g.job->LoadState(StateKV::FromText(st.ToText())));
  const GnssReport a = f.job->FinishGnss(true), b = g.job->FinishGnss(true);
  assert(a.points.size() == 1 && b.points.size() == 1 && GnssToCsv(a) == GnssToCsv(b));
  assert(g.label("corr") == f.label("corr") && g.label("antenna") == f.label("antenna") && g.enabled("start") && !g.enabled("discard"));   // sesja zerwana, tyczka stoi
}

static void control_check_before_rtk_and_repeat_measurement() {
  Fx f; f.menu("pole"); f.advance(1);
  assert(!f.enabled("chk") && !f.enabled("chkend") && has(f.status(), "Brak pomiaru kontrolnego"));   // bez znaku osnowy nie ma kontroli
  f.w.controlNear = true; f.w.ctl.id = "G01"; f.w.ctl.n = f.w.pole.n; f.w.ctl.e = f.w.pole.e; f.w.ctl.h = f.w.pole.h;
  assert(f.enabled("chk"));
  f.menu("chk"); assert(!f.enabled("chk") && !f.enabled("store") && !f.enabled("chkend") && has(f.status(), "Pomiar kontrolny na G01"));
  f.advance(40); assert(f.enabled("chkend") && !f.enabled("store") && f.job->NextStep() == "chkend");
  f.menu("chkend");
  GnssReport r = f.job->FinishGnss(false);
  assert(r.rtk && r.checks.size() == 1 && r.checks[0].ok && r.checks[0].pointId == "G01" && std::fabs(r.checks[0].dNmm) < 120.0 && std::fabs(r.checks[0].dHmm) < 90.0);
  assert(has(f.status(), "Kontrola G01") && has(f.w.said.back(), "w limicie"));
  f.menu("start"); f.advance(20); f.menu("store");                                  // punkt po zaliczonej kontroli: bez ostrzezenia
  f.menu("start"); f.advance(20); f.menu("store");                                  // ten sam punkt drugi raz: powtorzenie z roznica
  r = f.job->FinishGnss(true);
  assert(r.points.size() == 2 && r.points[0].note.empty() && has(r.points[1].note, "powtorzenie P1") && has(r.points[1].note, "limit 50 mm"));
  assert(has(GnssToCsv(r), "# Pomiar kontrolny na G01") && !has(GnssToCsv(r), "BRAK pomiaru"));
  StateKV st; f.job->SaveState(st); Fx h; h.job->LoadState(st); assert(h.job->FinishGnss(true).checks.size() == 1);   // kontrola przezywa zapis
  Fx g; g.w.controlNear = true; g.w.ctl.n = g.w.pole.n + 0.2; g.w.ctl.e = g.w.pole.e; g.w.ctl.h = g.w.pole.h;       // znak 20 cm obok: kontrola przekroczona
  g.menu("pole"); g.menu("chk"); g.advance(40); g.menu("chkend");
  r = g.job->FinishGnss(true); assert(r.checks.size() == 1 && !r.checks[0].ok && has(g.w.said.back(), "PRZEKROCZONA"));
  g.menu("start"); g.advance(20); g.menu("store"); assert(has(g.job->FinishGnss(true).points[0].note, "ostatnia kontrola przekroczona"));
  Fx s(false, true); s.menu("pole"); assert(!s.enabled("chk") && !s.job->FinishGnss(true).rtk);           // statyka nie ma kontroli RTK
}

int main() {
  stakeout_guides_confirms_and_advances(); rtk_receiver_runs_while_pole_stands_and_keeps_fix(); typed_prefix_names_points_and_numbers_each_prefix();
  registry_lists_gnss(); menu_enablement_follows_state(); pole_blocked_without_ground(); open_sky_fix_then_store();
  store_without_fix_is_flagged(); blocked_sky_never_enables_store(); clock_frozen_means_no_epochs();
  antenna_presets_cycle_and_bias_height(); true_error_columns_when_enabled(); abort_returns_partial_report(); discard_clears_measurement();
  control_requires_fix_and_30_minutes(); control_stores_point_and_report(); control_failure_does_not_store();
  own_base_needed_for_corrections(); base_on_control_point_is_accurate_arbitrary_base_shifts_all(); static_is_separate_job_needing_30_minutes(); rtk_has_no_static_switch(); static_uses_tripod_rtk_uses_pole();
  state_roundtrip_gnss();
  control_check_before_rtk_and_repeat_measurement();
  std::puts("test_gnss_job OK");
  return 0;
}
