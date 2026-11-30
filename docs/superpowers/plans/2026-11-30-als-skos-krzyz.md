# ALS: skaner skosny i nalot krzyzowy - plan implementacji

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Dwie opcje ALS, domyslnie wylaczone: skaner skosny (15/25/35/45 st. w poprzek toru) i pelny nalot krzyzowy (drugi komplet szeregow prostopadlych).

**Architecture:** Skos to stala dodana do kata zwierciadla `theta` (wiazka `(sin t, 0, -cos t)` obraca sie o skos wokol osi wzdluz toru), wiec `TrueRay`/`GeorefPoint`/`AlsAdjust` (czyta `p.theta`) i boresight zostaja bez zmian. `PlanFlight` liczy asymetryczny pas i przesuwa osie lotu tak, by pasy naziemne tworzyly rowna siatke. Krzyz = drugie `build(az+90)` z tym samym odstepem.

**Tech Stack:** C++20 (naglowki), testy `g++` bez frameworka (`tests/test_*.cpp`, `assert`).

**Spec:** `docs/superpowers/specs/2026-11-30-als-skos-krzyz-design.md`

## Global Constraints

- `calc/` i `job/` bez Gothic API; teksty w grze (menu, Help, raport) ASCII bez polskich znakow, komentarze po polsku.
- Obie opcje domyslnie wylaczone; przy wylaczonych wynik planu i lotu identyczny jak dotad (istniejace testy bez zmian).
- Stare zapisy (`stan_slot`) bez nowych kluczy wczytuja sie jako wylaczone.
- Katy skosu: 0 (wyl.), 15, 25, 35, 45 st.
- Commity: `wersja X.Y.Z: ...` po polsku, ASCII, bez `Co-Authored-By`. Wersja: patrz `scripts/package.py` (`VERSION` 0.14.2) - nie zmieniac bez prosby; commit z opisem bez numeru, jesli wlasciciel nie poda.

## Review Focus

- Skos 45 st. + AGL 150 m: promien krawedzi ma ok. 580 m, a `kMaxRangeM` = 250 ucina punkty - test, ze przy skosie punkty z krawedzi pasa sa zapisane.
- Skos ujemny/zly kat w stanie (`oblique` spoza listy) - wczytanie nie moze zepsuc lotu: sprowadzic do 0.
- Pas niepokrywajacy obszaru przy skosie z naprzemiennymi kierunkami - test rownomiernych srodkow pasow naziemnych.
- Krzyz razem z `calib` - krzyz wylacza szeregi kalibracyjne (nie sumuja sie).
- `PhotoJob` dziedziczy `AerialJob` i menu - skos ma byc w nim niedostepny z powodem, krzyz dziala.

---

### Task 1: Planowanie - skos i pelny krzyz (`calc/Flight.hpp`)

**Files:**
- Modify: `src/calc/Flight.hpp` (`FlightParams`, `FlightPlan`, `PlanFlight`)
- Test: `tests/test_flight.cpp`

**Interfaces:**
- Produces: `FlightParams::obliqueDeg` (double, 0 = wyl.), `FlightParams::crossFull` (bool), `FlightPlan::offsetM` (double: przesuniecie srodka pasa naziemnego od osi lotu, `AGL*tan(skos)`). Konwencja: przy skosie > 0 skaner patrzy na **prawo od kierunku lotu**; os lotu szeregu leci `s*offsetM` na lewo od srodka pasa naziemnego, gdzie `s = +1` dla szeregow parzystych w `build` (kierunek +u) i `-1` dla nieparzystych.
- Produces: `pl.swathM = AGL * (tan(skos + fov/2) - tan(skos - fov/2))`; plan odrzucony (`ok=false`, `msg`), gdy `skos + fov/2 >= 85`.

- [ ] **Step 1: Napisz testy** w `tests/test_flight.cpp` (nowe funkcje, dopisz do `main`):
  - `oblique_off_is_identity`: `Square()` z `obliqueDeg=0, crossFull=false` daje te same `strips` (a, b, lengthM) co plan sprzed zmiany - porownaj z `PlanFlight(Square())` liczonym dwa razy z jawnie ustawionymi polami (`assert(near(...))`) oraz `pl.offsetM == 0`.
  - `oblique_swath_and_offset`: `obliqueDeg = 25`, AGL 50, fov 60: `near(pl.swathM, 50*(tan(55deg)-tan(-5deg)), 1e-6)`, `near(pl.offsetM, 50*tan(25deg), 1e-6)`.
  - `oblique_ground_centers_even`: dla `obliqueDeg = 45`, `stripAzDeg = 0`: dla kazdego szeregu `k` srodek naziemny `E = a.e + s_k*offsetM` (s_k = +1 gdy `b.n > a.n`, czyli lot na polnoc i skos na prawo = wschod; -1 przy locie na poludnie) - roznice kolejnych srodkow rowne `pl.spacingM` (tol. 1e-6) i srodki pokrywaja `[E0, E0+100]` (pierwszy srodek >= E0 - spacing, ostatni <= E0+100+spacing).
  - `oblique_too_steep_refused`: `obliqueDeg = 60` => `!ok`, `msg` niepusty.
  - `cross_full_doubles_strips`: `crossFull = true` na `Square()`: `strips.size() == 2 * base.strips.size()` (kwadrat), druga polowa prostopadla (`|a.n-b.n| < 1e-6` dla pierwszej polowy, `|a.e-b.e| < 1e-6` dla drugiej), `pl.crossCount == base.strips.size()`, id kolejne 0..n-1.
  - `cross_full_overrides_calib`: `crossFull = true, crossStrips = 3` daje tyle samo szeregow co `crossFull = true, crossStrips = 0`.

- [ ] **Step 2: Uruchom** `g++ -std=c++20 -Wall -static -I src tests/test_flight.cpp -o $env:TEMP\t.exe; & $env:TEMP\t.exe` - oczekiwane: blad kompilacji (brak pol).

- [ ] **Step 3: Zaimplementuj** w `src/calc/Flight.hpp`: dodaj pola `double obliqueDeg = 0; bool crossFull = false;` do `FlightParams` i `double offsetM = 0;` do `FlightPlan`. W `PlanFlight`: policz `off = aglM*tan(skos)` i `swathM` wg wzoru; odrzuc skos z `skos + fov/2 >= 85`. W lambdzie `build` dodaj parametr `off`: przeciecia z wielokatem licz jak dotad na linii `c` (srodek naziemny), ale punkty `a`, `b` emituj na `v = c - s*off` (s wg parzystosci `li`, liczona **przed** odwroceniem kolejnosci/zamiana a<->b). Przy `off == 0` wynik musi byc bit-w-bit jak dotad. Ostatni krok: `if (p.crossFull)` dolacz `build(p.stripAzDeg + 90.0, 0, pl.spacingM, off)` zamiast `crossStrips`; w przeciwnym razie istniejacy blok `crossStrips` (z `off`). `pl.crossCount = cross.size()` w obu przypadkach.

- [ ] **Step 4: Uruchom test** jak w kroku 2 oraz `powershell -File tests/run.ps1` - oczekiwane: `ALL OK`.

- [ ] **Step 5: Commit** `git add src/calc/Flight.hpp tests/test_flight.cpp; git commit -m "ALS: plan nalotu ze skosem skanera i pelnym nalotem krzyzowym"`

### Task 2: Lot, menu, stan, pomoc (`job/AerialJob.hpp`)

**Files:**
- Modify: `src/job/AerialJob.hpp` (Menu, OnMenu, Replan, EmitPulse, SaveState/LoadState, raport lotu ~linia 362, `kMaxRangeM`), `src/job/PhotoJob.hpp` (wylaczenie skosu), `src/engine/Help.hpp` (opis opcji), `README.md` (krotka wzmianka w sekcji ALS)
- Test: `tests/test_aerial_job.cpp`

**Interfaces:**
- Consumes: Task 1 (`FlightParams::obliqueDeg`, `crossFull`, `FlightPlan::offsetM`).
- Produces: menu `{"oblique", ...}` (cykl 0/15/25/35/45) i `{"cross_full", ...}` (przelacznik); klucze stanu `oblique` (Int), `crossFull` (Bool); `virtual bool SupportsOblique() const { return true; }` w `AerialJob` (`false` w `PhotoJob`).

- [ ] **Step 1: Napisz testy** w `tests/test_aerial_job.cpp` wg wzoru istniejacych testow lotu ze sztucznym swiatem (`TestHooks`, bez szumu odleglosci, profil zerowy):
  - `oblique_default_off_menu`: `Menu()` zawiera `oblique` i `cross_full`; etykiety mowia "wylaczony"/"wylaczony"; `OnMenu("oblique")` x5 wraca do 0; kolejne wartosci 15, 25, 35, 45.
  - `oblique_flight_points_on_scanned_side`: lot ze skosem 25 nad plaskim terenem sztucznego swiata; sredni `theta` punktow ~ 25 (tol. 3), a punkty leza srednio po tej stronie osi lotu, na ktora wskazuje `plan.offsetM` (wyznacz znak empirycznie wg konwencji `RotFromRpy`: jesli prawa strona to przeciwny znak niz w planie, popraw znak w `Flight.hpp` Task 1 i jego test, nie w tescie lotu).
  - `oblique_edge_beams_kept`: AGL 150 + skos 45: liczba punktow z `theta > 70` jest > 0 (`MaxRange()` > 580).
  - `oblique_state_roundtrip`: `SaveState` -> `LoadState` zachowuje skos i krzyz; `StateKV` bez kluczy => skos 0, krzyz false; `oblique=33` w stanie => 0.
  - `oblique_adjust_keeps_bore`: lot ze skosem 25 przy zerowym profilu bledow, potem `adjust` wg istniejacego testu wyrownania - wynik boresight ~ 0 (tak jak bez skosu, ta sama tolerancja).
  - `cross_full_disables_calib`: po wlaczeniu `cross_full` pozycja `calib` ma `enabled == false`.
  - Test `PhotoJob` (jesli istnieje plik testu): pozycja `oblique` niedostepna.

- [ ] **Step 2: Uruchom** `g++ -std=c++20 -Wall -static -I src tests/test_aerial_job.cpp -o $env:TEMP\t.exe; & $env:TEMP\t.exe` - oczekiwane: FAIL/blad kompilacji.

- [ ] **Step 3: Zaimplementuj** w `AerialJob`:
  - w `EmitPulse`: `theta = MirrorThetaDeg(...) + params_.obliqueDeg` (przed `TrueRay`; to samo `theta` idzie do `GeorefPoint` i `AlsPoint`);
  - `double MaxRange() const { return params_.obliqueDeg > 0 ? 700.0 : kMaxRangeM; }` i uzyj go w miejsce `kMaxRangeM` w `EmitPulse` i raporcie lotu;
  - `Menu()`: wiersze `oblique` ("Skaner skosny: wylaczony / 25 st. na prawo od kierunku lotu (zmien)", powod niedostepnosci: "tylko w skanowaniu laserowym" gdy `!SupportsOblique()`) i `cross_full` ("Nalot krzyzowy: wylaczony / wlaczony (zmien)"); `calib` dostaje `enabled = !flying_ && !params_.crossFull`;
  - `OnMenu`: `oblique` -> nastepna wartosc z `{0,15,25,35,45}` + `Replan()` (tylko gdy `SupportsOblique()`), `cross_full` -> negacja + `Replan()`;
  - `Replan()` bez zmian poza tym, ze parametry sa juz w `params_`;
  - `SaveState`: `s.Int("oblique", (int)params_.obliqueDeg); s.Bool("crossFull", params_.crossFull)`; `LoadState`: odczyt, `oblique` spoza `{0,15,25,35,45}` => 0;
  - raport lotu (ok. linii 362): dopisz wiersze "Skos skanera: X st." i "Nalot krzyzowy: tak/nie";
  - `PhotoJob`: `bool SupportsOblique() const override { return false; }`.
  - `Help.hpp`: dwa krotkie akapity (ASCII) o skosie i nalocie krzyzowym, w sekcji ALS; `README.md`: 2-3 zdania w sekcji skanowania z drona.

- [ ] **Step 4: Uruchom** test z kroku 2, potem `powershell -File tests/run.ps1` - oczekiwane: `ALL OK`. Zmiany w `engine/` brak, wiec `powershell -File scripts/build.ps1` tylko dla pewnosci kompilacji (`BUILD OK`).

- [ ] **Step 5: Commit** `git add src tests README.md; git commit -m "ALS: skaner skosny (15/25/35/45 st.) i nalot krzyzowy w menu lotu"`

---

**Nie sprawdzone bez gry:** wyglad lotu i widok wiazki w grze (`engine/`) - po zmianie trzeba polecec recznie z opcja skosu i krzyzem na obszarze z budynkami.
