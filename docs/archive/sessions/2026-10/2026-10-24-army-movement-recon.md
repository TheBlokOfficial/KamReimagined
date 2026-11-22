# 2026-10-24: sesja 30, zwiad ruchu wojska

## Zakres

- W zakresie: opis obecnej logiki ruchu grup (marsz, obrót, zmiana pozycji z obrotem, omijanie przeszkód i gór)
  w naszym `sim` na tle Remake'a; bezgłowy poligon scenariuszy na buildzie Linux w chmurze; macierz wariantów
  (liczebność, szerokość szyku, kąt obrotu, dystans, teren); eksperymenty z wariantami lepszego ruchu.
- Poza zakresem: zmiany w `src/` i `tests/`, wycinki implementacji, ADR-y.

## Zrobione

- Opis logiki ruchu grup i słabe punkty S1–S14:
  [movement-recon/reports/logic.md](../../recon/movement-recon/reports/logic.md).
- Poligon (1187 scenariuszy, deterministyczny) i wyniki bazowe:
  [proving-ground.md](../../recon/movement-recon/reports/proving-ground.md), źródło w
  [movement-recon/harness/](../design/movement-recon/harness/).
- Eksperymenty: strategie rozkazów i parametry, przydział slotów (P1–P3), pchanie i korekty (W1–W4), rozłam przy górze
  i „za dowódcą” (F0–F6), kolejność wymarszu przy obrocie (R0–R4). Zestawienie wyników i kandydatów:
  [movement-recon/README.md](../../recon/movement-recon/README.md); łaty w
  [movement-recon/patches/](../../recon/movement-recon/patches/).
- Propozycja odstępstwa #25 (tryb ruchu alternatywnego) w [deviations.md](../../../design/deviations.md).

## Decyzje

- deviation: build na Linuksie zamiast check z kontraktu (Windows/MinGW) — sesja w chmurze; zależności przez git
  (`FETCHCONTENT_SOURCE_DIR_YYJSON/STB`, archiwa GitHuba blokuje proxy), GLFW bez backendów X11/Wayland,
  `KR_WARNINGS_AS_ERRORS=OFF` lokalnie; testy `[group]` przechodzą.
- Poligon i eksperymenty w scratchpadzie i odłączonych worktree, bez commitu kodu — eksperyment wewnętrzny; na koniec
  raporty, łaty i źródło poligonu zapisane w `docs/archive/recon/movement-recon/`, bo kontener jest ulotny.
- Commit na gałąź sesji `claude/cool-newton-gs4i9a`, nie na `main` (kontrakt: raport prosto na `main`) — środowisko
  chmury pozwala pushować tylko na gałąź sesji; scalenie z `main` po stronie użytkownika.
- Ocena wariantów po `formedTick` (wszyscy na slotach z właściwym kierunkiem) i warunku dowódcy; warianty łamiące
  warunek odrzucone.

## Decyzje użytkownika

- Dowódca oddziału się nie zmienia: ta sama jednostka fizycznie dochodzi na swój slot na nowym froncie.
- Przyciski obrotu kręcą szykiem wokół stojącego dowódcy i tak zostaje; obrót „dowódca do ostatniego szeregu” to
  ręczny manewr gracza, nie zmiana przycisku.
- Wszystkie jednostki poza konnicą mają tę samą prędkość; drzewa i kamienie nie są przeszkodami.
- Lepszy ruch wchodzi jako tryb alternatywny (przełącznik `standard` / `alternatywny`), na start argument uruchomienia,
  później opcja hosta lub świata; wejdzie, jeśli w grze wygląda naturalnie i daje same korzyści. Użytkownik chce go
  przetestować w grze w następnej sesji.
- Lockstep zostaje (pytanie ogólne, bez zmiany planu).
- Tryb alternatywny obejmuje wszystkich kandydatów, także R4 (wymarsz szeregami co 4 ticki, jedyne sztuczne
  czekanie): zostaje do oceny w grze.
- Implementacja w chmurze (sim i testy na Linuksie, odczucie i pełny `check` u użytkownika na Windowsie); dwie sesje
  według kontraktu, jeśli pracy jest dużo.
- Replay z przewijaniem (snapshoty co 30–60 s + rozkazy, bufor stanów do cofania): pomysł na później.

## Otwarte

- Kandydaci mierzeni osobno; ich połączenie (F6 + W2 + W1b + R4 + P2 + `orderDoneEvery` 3) niezmierzone.
- W1b może się blokować z jednostkami innych grup (nie w macierzy).
- Porażka dowódcy przy celu na skale (`H-n20r5-goalonrock`, rozkaz z pominięciem UI) i przy celu 2 kafle za przeszkodą
  po wyczerpaniu korekt — poprawka „rozkaz nie kończy się bez dowódcy na slocie” nie mierzona.
- Poligon z przyjętymi prędkościami (brak `unit.dat` w chmurze).
- Do decyzji: czy P2 i poprawka końca rozkazu wchodzą też do trybu standardowego (to raczej błędy niż odczucie).
- `tests/sim/terrain_generator_test.cpp:82,123`: kopia w pętli (`const auto` zamiast `const auto&`), błąd pod GCC 13
  (`-Wrange-loop-construct`); MinGW nie zgłasza.

## Następne sesje

1. **Tryb ruchu alternatywnego** (odstępstwo #25): notatka projektowa i ADR trybu (ustawienie meczu, zapis, replay,
   hash, argument uruchomienia) po design review; implementacja kandydatów z
   [movement-recon/README.md](../../recon/movement-recon/README.md) za przełącznikiem; build do testu w grze przez
   użytkownika. Według kontraktu wycinek z nowym ADR-em to dwie sesje; w pierwszej wolno zrobić niezależne od ADR-u
   przejście przełącznika. Start: ten raport, [movement-recon/README.md](../../recon/movement-recon/README.md),
   [ADR-0009](../../../decisions/0009-movement.md).
2. **Walka, część 2** (C1a, C2a od nowa): według [roadmapy](../../../roadmap.md), plan walki z sesji 28.

## Następne briefy

### Mapa kodu trybu ruchu

```
Agent: stack:researcher, model sonnet
Goal: przygotować mapę kodu pod tryb ruchu alternatywnego (odstępstwo #25): gdzie dodać ustawienie meczu przekazywane
  z argumentu uruchomienia do World, zapisane w zapisie gry, replayu i hashu, oraz miejsca, które zmieniają łaty
  eksperymentów.
Read: docs/archive/recon/movement-recon/README.md; docs/archive/recon/movement-recon/patches/exp-walk.diff, exp-assign.diff,
  exp-follow.diff (tylko nagłówki hunków i zmienione funkcje); src/app/src/main.cpp:1-60;
  src/sim/include/kr/sim/world.hpp; src/sim/src/world_save.cpp (Grep: wersja formatu, nagłówek zapisu);
  docs/decisions/0009-movement.md pkt 10.
Constraints: tylko odczyt; bez zmian kodu; mapa w formacie z reguł orkiestratora (path:start-end — symbol — rola — co
  się zmienia), ≤ 6 KB; zapis do docs/archive/recon/movement-recon/code-map.md.
Done when: mapa wskazuje ścieżkę argument → ustawienie meczu → World → zapis/replay/hash oraz każdą funkcję sim, którą
  zmienia F6, W2, W1b, R4, P2 i orderDoneEvery, z ryzykami determinizmu w przypisach.
```

## Stan

- branch: `claude/cool-newton-gs4i9a` (wypchnięta); niezacommitowane zmiany: nie; checks: build Linux `kr_sim_tests`
  i testy `[group]` przechodzą (bez `-Werror`); pełny `check` z kontraktu nie uruchamiany (brak zmian kodu).
