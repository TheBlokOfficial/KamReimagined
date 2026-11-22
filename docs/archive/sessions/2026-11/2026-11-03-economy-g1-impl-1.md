# 2026-11-03: sesja 57, mapy kodu G1 i pierwsze wycinki implementacji

## Zakres

- W zakresie: dwie mapy kodu G1, kolejka wycinków w roadmapie, wycinki G1-1 (dane), G1-3 (drogi) i początek G1-5
  (stadia drzew w danych).
- Poza zakresem: reszta kolejki G1, research G2, wojsko, sesja przeglądowa.

## Zrobione

- Mapy kodu: [g1-code-map-sim.md](../../recon/economy-recon/g1-code-map-sim.md) i
  [g1-code-map-data-ui.md](../../recon/economy-recon/g1-code-map-data-ui.md); kolejka w roadmapie. `b5b56d5`.
- G1-3 drogi: `Passability::WalkRoad`, `RouteMode {Free, Road, RoadLeadIn}` zapisany w `WalkAction`,
  `World::walkUnitTo(..., RouteMode)`, `World::roadConnected`, R5 (omijanie z kosztem `offRoad`), R6 (+unit za idącą
  jednostkę na drodze), zapis v19, testy `road_route_test.cpp`. `766aa5a`, `d37a5ca`.
- G1-1 dane: `wares.json` i `data/ware_types.hpp`; w `houses.json` `inputs`, `outputs`, `worker`, `accepts`
  (magazyn `any`, koszary `arms`), `overrides` (rybak); `work_plans.json` i `data/work_plans.hpp` z
  `houseEconomyTable` (dat + JSON + nadpisania); `SimData` ma `wares`, `workPlans`, `houseEconomy`; test na
  prawdziwych danych przypina tartak (klatki 30/10/30, 306 ticków, 2 deski, odpoczynek 49). `db0b2fb`, `edb92fe`.
- G1-5 część danych: `TreeSpecies {age1, age2, age3, full, fall, stump}` w `MapObjectRuleTable::trees`, 13 gatunków
  w `map_objects.json`. `1b46885`.
- Szybki zestaw 831/831 na `main` `1b46885`.

## Decyzje

- Czas wejścia i wyjścia z domu = jeden krok marszu (`UnitDefinitions::stepTicks`), z E11 (`economy-delivery-task.md`
  przypis pod tabelą faz); nic nowego w danych.
- Numeracja towarów i `workerType` w `houses.dat` równa naszym id, więc test D3 porównuje też sloty towarów (dat
  i `houses.json` zgodne dla wszystkich 28 rekordów).
- Dowolny towar (magazyn) i grupa uzbrojenia (koszary) to pole domu `accepts`, nie pseudo-towary w slotach.
- Drwal: klatki pracy z `unitCombatTraits().workCount` (Work rekordu 1: N..NW = 8, 10, 1, 10, 1, 10, 1, 10);
  ścinanie i sadzenie to ta sama akcja `Work`, sadzenie twarzą na N.
- Wycinki pomniejszone do ≤ ~150 linii z faktami w briefie: trzy z czterech wycinków ~250 linii wróciły częściowe.
- Testy: wycinki piszą tylko testy krytyczne (CLAUDE.md); testy logiki z §10/§11 notatek idą do sesji przeglądowej.
  ADR-0015 „Konsekwencje” mówi, że są częścią definicji ukończenia — CLAUDE.md jest nowszy i wygrywa.

## Decyzje użytkownika

- brak w tej sesji

## Otwarte

- Spójność sieci dróg: u nas 8 sąsiadów, w Remake'u `wcRoad` 4 (`pathfinding.md:126`, niesprawdzone w grze); do
  decyzji, gdy pętla ruszy w grze.
- Rynek nie ma `accepts`: research nie podaje reguły (G5).
- Gatunek sadzonki w Remake'u zależy od id kafla, a `sim` zna tylko rodzaje narożników: mapowanie w danych w G1-7a.

## Następne sesje

1. **G1: implementacja, ciąg dalszy** według kolejki w [roadmapie](../../../roadmap.md), od G1-5a. Czytać: ten raport,
   [ADR-0015](../../../decisions/0015-economy-g1.md), mapy kodu.
2. Research G2, wojsko, sesja przeglądowa — na zlecenie użytkownika.

## Następne briefy

### G1-5a: wiek i wzrost drzew

```
Agent: heliotrop:implementer, model opus; gałąź feat/economy-g1-trees
Goal: TreeAge i wzrost (T7-T9 notatki produkcji), bez ścinania i sadzenia (G1-5b).
Facts: gatunki w data::MapObjectRuleTable::trees (map_object_rules.hpp, TreeSpecies age1..full, fall, stump);
  map_objects.json trafia dziś tylko do ImportData (world_assembly.cpp:132) — loadSimData też musi go czytać i podać
  sim::TreeRules do buildWorld / konstruktora World (nowy ostatni parametr, także World::visit przy wczytaniu). Misja
  ustawia obiekty przed zbudowaniem World, więc konstruktor wylicza wiek T8 (Age1→1, Age2→12, Age3→25, Full→40; obiekt
  wspólny Age3/Full → 40). Progi 12/25/40 do danych. Faza kafla idx mod 200, koło 200 kubełków odtwarzane
  w rebuildCaches, nie zapisywane; posortowany wektor (idx, wiek) w visit i hashState. Wzrost przed updateUnits:
  własny TerrainDirty (nowa maska Object, jeśli trzeba) scalony z dirty przy m_passability.update (world.cpp ~458).
  Bump kWorldSaveVersion + wiersz w world_save_test.cpp.
Tests: zapis/odczyt z rosnącymi drzewami, po wczytaniu N ticków ten sam hash co oryginał.
Size: ≤ ~150 linii produkcyjnych; czytać tylko edytowane miejsca.
```

## Stan

- gałąź: `main` `1b46885`, czysto; 6 commitów przed `origin/main`, push na koniec sesji.
- testy: szybki zestaw 831/831.
- bez przeglądu: `c45fb84..main` +17988/−9258 linii, 280 plików (w tej sesji +1877/−92, 38 plików).
