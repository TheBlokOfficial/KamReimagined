# Roadmapa

Plan pracy na poziomie sesji. Architekt aktualizuje go na koniec każdej sesji. Następna sesja zaczyna się od sekcji „Następna sesja”. Przebieg prac: raporty w [sessions](sessions/) i [ADR-y](decisions/).

## Następna sesja (28): plan sektora walki

Decyzja użytkownika (sesja 27): kolejny sektor to walka. Sesja 28 jest pierwszą z dwóch sesji wycinka z nowym ADR-em
(kontrakt, Pipeline): research Remake'a → notatka `docs/design/combat.md` → design review → ADR walki `Accepted` →
lista wycinków implementacji (cel, pliki, szacunek linii) w tej sekcji. Start: [raport sesji
27](sessions/2026-10-23-ui-closures.md).

Zakres do zbadania (Observable, liczby i czasy z r16397):
- rozkaz ataku: prawy przycisk na wrogu (dziś `GroupMarch::start` odmawia, „atak to ADR walki”), atak domu;
- wejście oddziału w walkę: wykrywanie wrogów w pobliżu, samoczynne starcie, wyjście z walki (miękka reguła,
  „Kierunki produktu”);
- walka wręcz: trafienie, obrażenia, obrona, premie typów jednostek, kolejność i czasy animacji;
- strzelcy: zasięg, pociski, celność, czas lotu;
- punkty życia i kondycja, śmierć (animacja, usunięcie z grupy), śledzenie celu i `AbandonWalk` (z ADR-0009);
- panel oddziału: pasek HP, teksty aktywności poza 196/197, podpowiedź flagi „Owner”.

Research: jeden moduł na brief (kontrakt, Rozmiar briefów). Kandydaci w kopii referencyjnej:
`src/units/actions/KM_UnitActionFight.pas`, `src/units/KM_UnitWarrior.pas`, `src/units/KM_UnitGroup.pas` (część
o ataku), `src/KM_Projectiles.pas`, `src/units/tasks/KM_UnitTaskAttackHouse.pas`, statystyki w
`src/res/KM_ResUnits.pas`; istniejące: [rozkazy grupy](research/kam-remake/group-orders.md),
[chód](research/kam-remake/unit-walk.md).

## Stan gry

Faza 0 („pierwszy obraz z gry”: teren z oryginalnej mapy z naszych paczek zasobów) spełniona w sesji 6.

| Obszar | Co działa | Dokumenty |
|---|---|---|
| Fundamenty | `core` (Fixed, RNG, hash, archiwa), `data` (czytniki `.rxx`, JSON), `sim` (szkielet encji) | [ADR-0001](decisions/0001-tech-stack.md), [ADR-0002](decisions/0002-simulation-core.md), [ADR-0003](decisions/0003-asset-pipeline.md), [ADR-0005](decisions/0005-json.md); [przegląd rdzenia](design/reviews/simulation-core.md) |
| Teren | model, generator i render terenu z map kampanii; kamera jak w Remake'u | [ADR-0004](decisions/0004-terrain.md), [ADR-0006](decisions/0006-terrain-appearance.md); [przegląd terenu](design/reviews/terrain.md); research: [zasoby terenu](research/kam-remake/terrain-resources.md), [kamera](research/kam-remake/camera.md), [.map](research/kam-remake/map-file.md) |
| Obiekty mapy i skrypt misji | obiekty mapy, nakładki, drogi, pola, czytnik `.dat` misji | research: [obiekty mapy](research/kam-remake/map-objects-render.md), [nakładki](research/kam-remake/tile-overlays.md), [sprite'y obiektów](research/kam-remake/sprites-mapelem.md) |
| Domy | domy z misji (blokady kafli, kolory graczy) | [ADR-0007](decisions/0007-houses.md); [przegląd](design/reviews/houses.md); research: [umieszczenie](research/kam-remake/house-placement.md), [render](research/kam-remake/house-render.md) |
| Jednostki | jednostki, oddziały i zwierzęta z misji | [ADR-0008](decisions/0008-units.md); [przegląd](design/reviews/units.md); research: [rozstawienie](research/kam-remake/unit-placement.md), [render](research/kam-remake/unit-render.md) |
| Ruch | W1–W9: chód, A*, zwierzęta, marsz oddziałów, mijanie, rozładowanie zatorów | [ADR-0009](decisions/0009-movement.md); [przegląd](design/reviews/movement.md); research: [chód](research/kam-remake/unit-walk.md), [ścieżki](research/kam-remake/pathfinding.md), [rozkazy grupy](research/kam-remake/group-orders.md), [zwierzęta](research/kam-remake/animal-movement.md) |
| UI w grze | U0–U7 (sesje 22–27): panel, zakładki, zaznaczanie, panel oddziału, marsz myszą | [ADR-0010](decisions/0010-in-game-ui.md); [notatka](design/ui.md); [przegląd](design/reviews/ui.md); research `gui-*` w [kam-remake](research/kam-remake/README.md) |

Ustalenia przekrojowe architekta: [overview.md](architecture/overview.md).

## Kierunki produktu (decyzje użytkownika)
- **AI przeciwnika:** przebudowa, [deviations.md #10](design/deviations.md). Własny ADR przed implementacją.
- **Edytor map:** generatory plus ręczne wykończenie, [#11](design/deviations.md). Wymaga własnego formatu mapy.
- **Mgła wojny:** dynamiczna, [#12](design/deviations.md); bez implementacji. Do tego czasu kod dotykający widoczności
  zostawia na nią miejsce: widoczność per gracz i kafel jako dwa stany (odkryty na zawsze, widoczny teraz), a `render`
  i UI pytają o nią przez widok tylko do odczytu, bez flagi „odkryty” w danych encji.
- **Miękkie reguły rozgrywki** (np. kiedy oddział wchodzi w walkę i czy może z niej wyjść): implementacja jak
  w oryginale, ale każda taka reguła to jedna wymienna funkcja lub parametr danych, bez rozproszenia po kodzie ruchu
  i walki. Kandydat na odstępstwo: wyjście z wymuszonej walki ([deviations.md](design/deviations.md), kandydaci).
- **Zasoby:** jedyne źródło to instalacja KaM Remake (wersja zamrożona); importer buduje z niej paczki przy buildzie.
  Projekt prywatny, bez publikacji. [ADR-0003](decisions/0003-asset-pipeline.md).

## Backlog

### Rozgrywka (`sim`)
- Z jednostek: głód, przypisanie obywateli do domów, myśli, pasek HP ([ADR-0008](decisions/0008-units.md), Konsekwencje).
- Z ruchu: drogi cywilów, szturm i atak, kolejka tras, wariant hierarchiczny; śledzenie celu i `AbandonWalk` w ADR-ze walki ([ADR-0009](decisions/0009-movement.md), Konsekwencje).
- Z domów: `EnsureWalkable`, śnieg, rynek, stany domu, towary, budowa, uszkodzenia i ogień, „ostatni dom”, właściciel kafli, dom jako źródło widzenia ([ADR-0007](decisions/0007-houses.md), Konsekwencje).
- Z sesji 8: bit nakładki w `TerrainDirtyMask`, gdy `sim` zacznie zmieniać nakładki; padające drzewa ze ścinaniem ([research](research/kam-remake/map-objects-render.md)).

### Wygląd
- **Płoty pól i winnic:** odłożone do budowy pól przez robotnika, [fences.md](design/fences.md).
- **Wygładzanie animacji** (jak „HD movements” + „HD animations” Remake'a): propozycja, zmienia ADR-0003 pkt 6, [animation-interpolation.md](research/kam-remake/animation-interpolation.md).
- **Skala UI w opcjach** (1–4): czeka na decyzję użytkownika, niski priorytet, [deviations.md #16](design/deviations.md).
- **Tryby okna:** pełny ekran i okno bez ramki, z ograniczeniem kursora do okna w pełnym ekranie jak w Remake'u.

### UI: drobne domknięcia
Z [raportu sesji 26](sessions/2026-10-23-ui-u6b.md), „Otwarte” (pozostałe z sesji 17, 18 i 21: w ich raportach):
- brak `sfxCantPlace` (brak dźwięku); deselect podpowiedzi zakładki bez testu; `\n` w tekstach `ui`; hotspot kursora 9;
- `--hand` bez skutku, dopóki misje nie ustawiają kontrolerów rąk;
- skróty z Ctrl na polskim układzie (AltGr);
- `UiSprite` z `tiled`; `addSprites` na pustej klatce;
- podpowiedź flagi „Owner” i teksty aktywności poza 196/197: zablokowane przez `sim` (brak nazw rąk i stanów walki);
- `FewerRows`/`MoreRows` w `ui::ArmyButton` to liczba jednostek w rzędzie, nie rzędów (komentarze poprawione, nazwy zostały).

### Kamera, infrastruktura, proces
- Kamera: szerokość paska bocznego w widoku kamery w U5 ([ADR-0010](decisions/0010-in-game-ui.md) pkt 5); blokada przewijania w pauzie, gdy pojawi się pauza.
- Odłożone do czasu, aż będą potrzebne: importer `tools/asset_import` i `assets_src/` w pełnym zakresie, własny format mapy, hash hierarchiczny z chunkami `terrainRoot`, research Q-T4/Q-T5/Q6/Q-C5, nity z review RNG, `GenerateAddnData` (edytor i mapy bez ADDN).
- Proces, do decyzji architekta: brief recenzenta podaje, że testy przeszły; bez przeglądu małych diffów renderu lub danych ([przegląd sesji 12–13](process/optimizer/reviews/2026-10-21-a74a6657.md)).
