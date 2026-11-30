# ALS: skaner skośny i nalot krzyżowy (projekt)

## Po co
Do modeli 3D z chmury ALS potrzebne są punkty na ścianach (elewacje, pnie), a skaner liniowy w nadir widzi prawie tylko dachy i teren. Dwie niezależne opcje, **obie domyślnie wyłączone**:
1. **Skaner skośny** – skaner pochylony w poprzek toru lotu o 15°, 25°, 35° albo 45°.
2. **Nalot krzyżowy** – po szeregach głównych drugi pełny komplet szeregów prostopadłych (te same odstępy i zakładka).

Razem: szeregi lecą na przemian tam i z powrotem (jak dziś), więc sąsiednie widzą ściany z przeciwnych stron; krzyż dokłada pozostałe dwie strony.

## Cele / nie-cele
- Cel: punkty na ścianach w LAS (kolory jak dotąd), poprawne planowanie, gęstość i czas lotu.
- Nie-cel: siatka (mesh/OBJ), dwa skanery naraz, skos wzdłuż toru, zmiana modelu szumów.
- Antycel: zmiana wyniku lotu, gdy obie opcje są wyłączone.

## Podejścia (rozważone)
1. **Skos w poprzek toru, jeden kąt – wybrane.** Najprostsze, z krzyżem daje cztery strony.
2. Skos wzdłuż toru – ściany tylko z dwóch stron przy jednym kierunku szeregów; odrzucone.
3. Dwa skanery (przód/tył) – podwaja impulsy i obciążenie klatki; odrzucone.

## Projekt
- `calc/Flight.hpp`: `FlightParams` + `obliqueDeg` (0 = wył.) i `crossFull` (bool). `PlanFlight`: przy skosie szerokość pasa `AGL·(tan(θ+fov/2) − tan(θ−fov/2))` i przesunięcie osi pasa o `AGL·tanθ` w poprzek toru; osie szeregów przesunięte tak, by pas pokrywał obszar (przy szeregach naprzemiennych przesunięcie zmienia stronę). Przy `crossFull` dodawane `build(az+90, 0, spacing)`; `crossStrips` (kalibracyjne) wtedy wyłączone, bo zbędne.
- `job/AerialJob.hpp`: nominalna rotacja skanera `boreNom_` zawiera skos (rzeczywista = nominalna × błąd montażu), więc `TrueRay`/`GeorefPoint` zostają bez zmian. Menu: pozycje „Skaner skosny” (cykl: wył., 15, 25, 35, 45) i „Nalot krzyzowy” (przełącznik), obie wywołują `Replan()`.
- Stan: `SaveState`/`LoadState` zapisują `oblique`, `crossFull`; brak klucza = wyłączone.
- Raport lotu i `PlanCsv`: wiersze o skosie i krzyżu.
- Testy: `tests/test_flight*.cpp` (szerokość i przesunięcie pasa, liczba szeregów z krzyżem, wyłączone = wynik jak dotąd), test lotu z fałszywym światem (punkty po stronie skosu; skos 0 = bez zmian).

## Zostawiam wykonawcy
- Czy `AlsAdjust` (`crossCount`, ocena boresightu) wymaga zmiany przy skosie i pełnym krzyżu; sprawdzić na teście.
- Szczegóły napisów menu i `Help.hpp` (ASCII).
- Przy skosie 45° zasięg `kMaxRangeM` i krawędź pasa: sprawdzić, czy promienie nie wychodzą poza zasięg.
