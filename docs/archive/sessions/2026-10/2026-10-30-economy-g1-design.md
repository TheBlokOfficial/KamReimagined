# 2026-10-30: sesja 56, notatki projektowe G1 i design review

## Zakres

- W zakresie: dwie notatki projektowe G1 (produkcja, logistyka) z rozstrzygnięciem pytań „Otwarte” z sesji 55;
  sprawdzenie walki wobec cywili; design review per notatka; ADR gospodarki G1.
- Poza zakresem: implementacja G1, mapa kodu i lista wycinków G1, research G2, wojsko, sesja przeglądowa, push.

## Zrobione

- Notatki: [economy-g1-production.md](../../../design/economy-g1-production.md) (dane domów, stan domu, pracownik, cykl
  pracy, drzewa, sprzątanie, testy) i [economy-g1-logistics.md](../../../design/economy-g1-logistics.md) (towary, oferty
  i popyt, koszt, przydział, dostawa, magazyn, trasy po drogach, testy). `4ea7a3b`.
- Design review: [produkcja](../../reviews/economy-g1-production.md) (37 keep, 5 replace, 4 open) i
  [logistyka](../../reviews/economy-g1-logistics.md) (31 keep, 1 replace, 3 open); wszystkie poprawki naniesione
  w notatkach, pytania open rozstrzygnięte. `4ea7a3b`.
- [ADR-0015](../../../decisions/0015-economy-g1.md) (Accepted): wybory wewnętrzne G1; ADR-0002 krok 4 i Q-T4 odsyłają do
  niego. `7f23c6c`.
- Walka a cywile: kod walki obsługuje cywila jako cel (`combat_detect.cpp:148-158`), cywil bez grupy nie szuka wroga
  (`unit_walk.cpp:292`); zmian nie trzeba, warunek w notatce produkcji W9.
- Roadmapa: następna sesja 57, Kolejka bez pozycji notatek.

## Decyzje

- Funkcje Remake'a spoza oryginału (dom zamknięty dla pracownika, punkt ścinki i tryby drwala, tryb „zabierz”, flagi
  magazynu) poza G1 — pętla ich nie potrzebuje (oba przeglądy); czy wejdą później, decyduje użytkownik (Otwarte).
- Dane domów: towary i pracownik w `houses.json`, liczby z `houses.dat`; test twardo tylko `workerType` — Remake
  czyta towary z tabeli w kodzie, nie z dat.
- Oferty i popyt wyliczane z liczników domu i rekordów `Pool<Delivery>` zamiast list Remake'a — bez drugiej
  księgowości, obserwowalnie równoważne w G1 (przegląd logistyki).
- Losowania gospodarki przez bezstanowy `RngKey` z ADR-0002 — liczba ocenianych par nie przestawia losów innych
  systemów, bramka logistyki nie trafia do zapisu.
- Wzrost drzew: koło 200 kubełków zamiast skanu i zamiast kolejki priorytetowej — faza kafla jest stała.
- Drogi: `Passability::WalkRoad` w istniejącym `PassabilityCache`/`WalkConnect` — spójność O(1) bez nowej struktury.
- Logistyka po komendach, sweepie i aktualizacji przechodniości (zmiana kroku 4 ADR-0002) — widzi teren z tego ticku
  i nie musi pomijać usuniętych jednostek.
- Pytania open z przeglądów rozstrzygnięte odczytem Remake'a zamiast nowych wycinków researchu (każde ≤ 60 linii):
  `TreeAge` z mapy (`KM_Terrain.pas:535-538`), sadzenie bez 10 ticków (`KM_UnitTaskMining.pas:299-303`), śmierć
  pracownika (`KM_Units.pas:1416-1419`), liczba możliwych dostaw (`KM_HandLogistics.pas:1360-1387`), przejęcie dostawy
  (`:2090-2125`).
- Poprawiony błąd w researchu E1 (`economy-house-data.md:94`): drwal przy pełnym wyjściu sadzi.
- ADR bez osobnego przeglądu: składa decyzje z dwóch przejrzanych notatek.

## Decyzje użytkownika

- brak w tej sesji

## Otwarte

- Pytanie do użytkownika: czy funkcje Remake'a spoza oryginału KaM (lista w Decyzjach) mają wejść w późniejszym
  sektorze, czy zostają poza grą. Research nie ustalił, które z nich były w oryginale. Rekomendacja: zostawić poza G1
  i rozstrzygać po jednej przy sektorze, który ich dotyczy (G3: tryby drwala; G2/G3: tryby dostawy, flagi magazynu).
- Remisy po slotach puli (wybór domu W2, pierwszy magazyn L25) mogą się różnić od Remake'a po ponownym użyciu
  slotu — do notatki G2.
- Kolejność listy tragarzy i remisy kosztu w Remake'u niesprawdzone (przyjęto sloty puli).

## Następne sesje

1. **G1: mapa kodu i lista wycinków** (sesja 57): dwie mapy kodu (briefy niżej), potem lista wycinków implementacji
   w roadmapie (cel, pliki, szacunek linii, kolejność). Czytać: ten raport, [ADR-0015](../../../decisions/0015-economy-g1.md).
2. **G1: implementacja** według ADR-0015 i notatek, pipeline mechaniki.
3. **Research G2** (budowa, E12–E15 z [remake-inventory.md](../../recon/economy-recon/remake-inventory.md) §3), gdy G1
   jest w implementacji.
4. Wojsko (Backlog), sesja przeglądowa `c45fb84..main`, push — na zlecenie użytkownika.

## Następne briefy

### Mapa kodu G1: rdzeń sim

```
Agent: stack:researcher, model sonnet
Goal: mapa miejsc w sim pod G1, żeby implementerzy nie szukali kodu; wynik idzie do listy wycinków.
Read: docs/decisions/0015-economy-g1.md; docs/archive/recon/economy-recon/code-inventory.md §1-§2;
  src/sim/include/kr/sim/house.hpp:14-34; src/sim/include/kr/sim/unit.hpp:272-526; src/sim/src/world.cpp:300-480,
  :600-630; src/sim/include/kr/sim/world.hpp:60-130, :250-310; src/sim/src/unit_walk.cpp:192-300;
  src/sim/include/kr/sim/pool.hpp:20-60; src/sim/include/kr/sim/passability.hpp; src/sim/include/kr/sim/walk_connect.hpp;
  src/sim/src/passability.cpp:53-134; src/sim/include/kr/sim/terrain.hpp:19-40, :150-170;
  src/sim/include/kr/sim/pathfinder.hpp:100-140; src/core/include/kr/core/random.hpp:40-70 (`RngKey`,
  `RandomStream`) i definicja `sim::RngDomain` (grep w src/sim/include)
Size: 1 mapa, reading ≈ 35k, expected peak ≈ 70k
Constraints: tylko odczyt; zakresy linii, nie całe pliki .cpp; bez kodu Remake'a. Map tylko miejsc z ADR-0015 pkt 3-12
  dotyczących sim (stan domu, Unit::home/insideHouse, nowe UnitTask, fazy ticku, RngKey, TreeAge i koło, Pool<Delivery>,
  Passability::WalkRoad, tryb trasy cywila w pathfinderze, visit/hashState, kWorldSaveVersion, destroyHouse).
Done when: plik docs/archive/recon/economy-recon/g1-code-map-sim.md: jedna linia na miejsce `path:start-end — symbol — rola —
  co się zmienia`, potem przypisy (inwarianty, ryzyka, inne miejsca wywołań); ≤ 8 KB.
Return: format protokołu, ≤200 słów.
```

### Mapa kodu G1: dane, misja, UI

```
Agent: stack:researcher, model sonnet
Goal: mapa miejsc poza rdzeniem sim pod G1: dane, importer, misja, panele, render.
Read: docs/decisions/0015-economy-g1.md; docs/archive/recon/economy-recon/code-inventory.md §1-§2;
  src/data/include/kr/data/house_types.hpp:40-90; src/data/include/kr/data/house_dat.hpp:20-115; assets_src/houses/houses.json
  (pierwsze 60 linii); assets_src/units/units.json (wpisy serf, woodcutter, carpenter); src/game/src/mission_terrain.cpp:140-310;
  src/game/include/kr/game/panel_layout.hpp:30-50; src/ui/include/kr/ui/house_panel.hpp; src/game/include/kr/game/house_panel.hpp;
  src/render/include/kr/render/world_sprite_layer.hpp:15-60
Size: 1 mapa, reading ≈ 30k, expected peak ≈ 65k
Constraints: tylko odczyt; bez kodu Remake'a. Ustalić też: czy units.json ma statystyki obrony i HP cywili; skąd brać
  liczby klatek animacji pracy drwala i czas wejścia/wyjścia z domu (importer unit.dat); w którym pliku .rx są ikony
  towarów 351-378 (importer zasobów, ADR-0003); gdzie wczytać wares.json i plik receptur.
Done when: plik docs/archive/recon/economy-recon/g1-code-map-data-ui.md w formacie mapy kodu (jak wyżej), ≤ 8 KB.
Return: format protokołu, ≤200 słów.
```

## Stan

- gałąź: `main`, czysto po commicie raportu; 17 commitów przed `origin/main` (bez push).
- testy: bez zmian w kodzie; ostatni szybki zestaw 787/787 (sesja 54).
- bez przeglądu: `c45fb84..main` bez zmian w kodzie w tej sesji (+9043/−6163 linii, 161 plików, stan z sesji 55).
