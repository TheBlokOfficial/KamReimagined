# Teren, siatka świata i skala mapy

> **Status: zastąpiony przez [ADR-0004](../decisions/0004-terrain.md) (Accepted, 2026-10-18).** Obowiązują ADR-0004 i [przegląd](../archive/reviews/terrain.md). Ten dokument zostaje jako zapis obserwacji i historii szkicu. Fragmenty sprzeczne z ADR-0004 są poniżej poprawione lub oznaczone.

## Obserwacje z oryginału (screeny edytora i debugu KaM Remake r16397)
- **Etykieta na środku kafla:** `ID-rotacja-[C]-8`, np. `37-0-C-8`.
  - `C` pojawia się na części kafli; to prawdopodobnie kafel **postawiony ręcznie** (edytor ma opcję „Zastąp płytki dodane ręcznie”).
  - Ostatnia liczba (8) jest nieznana, może to poziom blendowania.
- **Terrain Kinds:** każdy kafel pokazuje **własne** 4 rodzaje terenu w swoich rogach (np. 0, 34, 35, 215).
  To prawdopodobnie ID kafla reprezentującego dany rodzaj.
  Wspólny wierzchołek sąsiednich kafli dostaje więc 4 osobne wpisy, które mogą się nie zgadzać. Stąd niejednoznaczność.
- **Wysokość:** osobny tryb debugu pokazuje wartość w wierzchołkach.
- **Obiekty** (drzewa, rośliny, kamienie, gałęzie) i **zwierzęta** (wilki itp.) stoją i poruszają się **na wierzchołkach** siatki, nie na środkach kafli. To obserwacja wizualna. Logika obiektów i jednostek jest na kaflach (ADR-0004 pkt 1). Pivot renderu sprite'ów to pytanie Q4 w przeglądzie.
- **Pędzel terenu w edytorze:**
  - ~30 rodzajów w 6 grupach: trawy, piach/mieszane, bagno/woda, śnieg/lód, kamień/góry, złoża/lawa;
  - 6 rodzajów masek przejść: brak, Soft1–3, Straight, Gradient;
  - rozmiar pędzla, kształt (koło/kwadrat);
  - opcje: „Losowe elementy”, „Zastąp płytki dodane ręcznie”, „Obiekty na teren”, „Napraw pędzle”.
- **Paleta płytek:**
  - wszystkie kafle oryginału (z dziurami), w tym ręczne przejścia: brzegi wody, wodospady, krawędzie gór, złoża, drogi;
  - pod spodem duży blok przejść **dodanych przez Remake** (trawa/piach/śnieg/ziemia);
  - opcje: rotacja i „Losowy kierunek”.
- **Paleta obiektów:** numerowane obiekty, pędzel z gęstością, wiek drzew, „Zastąp obiekty”.
- **Kolory graczy:** 27 slotów w edytorze.
- **Panel debug** (warto mieć podobny):
  - nakładki: ID terenu, rodzaje, nakładki, wysokość, jam meter, ID obiektów, wiek drzew i pól, tile lock, właściciel, jednostka na kaflu i wierzchołku;
  - render: animacje, oświetlenie, cienie, warstwy 1–3, siatka;
  - gra: prędkość ×300, pauza i savepoint przed tickiem N, własny seed.

## Kluczowy wniosek: logika na kaflach, rodzaj i wysokość na wierzchołkach (ADR-0004)
Korekta względem pierwotnego szkicu. Komórka logiczna to **kafel**, nie wierzchołek. Przeniesienie o pół kafla zmieniłoby współrzędne misji i pozycje obiektów (przegląd §0 pkt 1).

- **Komórka logiczna = kafel** (jednostki, domy, obiekty, drogi, pola, właściciel, mgła).
- **Wierzchołek** = rodzaj terenu (`kind: u8`), wysokość (`height: u8`), zajętość przekątnej. Każdy wierzchołek ma **jeden** rodzaj, więc niezgodność rogów sąsiednich kafli jest niemożliwa.
- **Kafel graficzny** = kwadrat między 4 wierzchołkami. Wygląd wynika z oryginalnego kafla (override, `Combo`, maski), a flagi z 4 rogów, trzymane w cache.
- Przechodniość, budowa i zasoby: flagi kafla z reguły rogów Remake'a (`computeTileFlags`). Złoża i pola to stan per kafel (`deposit`, `fieldStage`), nie rodzaj terenu.

## Zasady renderowania terenu
1. **Oryginalna grafika ma pierwszeństwo.** Z `tiles.json` budujemy tabelę: rodzaje w 4 rogach (z rotacjami) → lista oryginalnych kafli.
   - Mapy oryginału zachowują zapisany wariant i rotację kafla.
   - Nowe i zmienione kafle dostają wariant z hasha `(x, y, mapSeed)`, stałego i przypiętego testem (ADR-0004 pkt 8).
   - Kafel przejściowy używa oryginalnego kafla przejścia, jeśli taki istnieje.
2. **Maski jako fallback** tam, gdzie oryginał nie ma kafla dla pary rodzajów. Używa masek Soft1–3/Straight/Gradient, kompozycja w shaderze, bez szumu (szum to odstępstwo D-4).
3. **Graf przejść:** pierwotnie planowana blokada (3+ rodzajów eliminowane u źródła) jest **odrzucona** w przeglądzie (§1 pkt 2.5). Zamiast tego miękka preferencja generatora (P8), a edytor dopuszcza wszystko z fallbackiem masek. Poza ADR-0004, TODO: osobna decyzja.
4. **Nadpisanie kafla `TileOverride`** (ID kafla + rotacja) dla kafli specjalnych, np. wodospady, mosty, `tkCustom`. Zmiana rodzaju wierzchołka czyści override 4 sąsiednich kafli (ADR-0004 pkt 8).
5. **Wysokość i światło:** przesunięcie Y o `H/33.333` kafla i światło wg formuły Remake'a w jednym przebiegu, w przestrzeni gamma (ADR-0004 pkt 10).
6. **Konwersja oryginalnych map:** `ADDN/TILE`, jeśli plik go ma. Inaczej algorytm dokładności (1..5 wg `CornersTerKinds`) z deterministycznym tie-breakiem, a nie głosowanie. Round-trip wyglądu i flag; różnice zapisujemy jako override (ADR-0004 pkt 11).

## Skala mapy: do 1024×1024
Remake ma limit 256×256 i według dyskusji na jego GitHubie większe mapy miały problemy z wydajnością. Cel: **do 1024×1024** (to 16× więcej komórek niż 256²), bez stałych `MAX_MAP_SIZE` (ADR-0004 pkt 12).

| System | Wymaganie |
|---|---|
| Pamięć | 1024² ≈ 1 mln kafli i wierzchołków. Teren ok. 22 MB w `sim`, SoA row-major (ADR-0004 pkt 12). Mgła wojny ~1 MB na gracza. |
| Pathfinding | Kierunek do rozstrzygnięcia w osobnym ADR (poza ADR-0004, pkt 15; pytanie Q5). Kandydat: **hierarchiczny** (chunki, HPA*, A* lokalnie), spójność obszarów (flood fill) jako test osiągalności, inkrementalna aktualizacja zmienionych chunków, deterministyczne remisy. |
| Grupy wojsk | Rozważyć flow fields dla wielu jednostek z tym samym celem. |
| Logistyka | Koszt trasy tragarzy z grafu hierarchicznego (drogi), bez pełnego A* dla każdej oferty. |
| Render | Tekstury danych + vertex pulling; `glTexSubImage2D` tylko dla brudnych prostokątów (`TerrainDirty`). Chunkowanie po stronie renderu (przegląd §1 pkt 4.2, P5). |
| Symulacja | Wzrost: skan co 200. kafla (`TERRAIN_PACE=200`), faza `index mod 200`. Tempo niezależne od rozmiaru mapy (ADR-0004 pkt 14). |
| Współrzędne | `u16` na oś; fixed-point pozycji z zapasem na 1024. |

## Research: stan (po ADR-0004)
- Komórka logiczna i przechodniość: **zamknięte.** Logika na kaflach N×N, przechodniość z 4 rogów (ADR-0004 pkt 1, 3; research §1).
- Znaczenie `C` i ostatniej liczby w etykiecie, rodzaje jako liczby (0/34/35/215): **zamknięte** (research §2).
- Pokrycie tabeli przejść: częściowo. Ok. 60 z 406 par ma kafle, liczba przybliżona (research §3). Pełne pokrycie: TODO.
- Formuła oświetlenia i cieni wzgórz: **zamknięte** (ADR-0004 pkt 10).
- Woda, lawa i animacje przy przejściach: **zamknięte** (research §5; ADR-0004 pkt 9).
- Wąskie gardło dużych map: **zamknięte** w przeglądzie §0 pkt 4 (mgła, flood fill, płaski A*). Mgła i pathfinding mają osobne ADR-y.
