# Roadmapa

Plan pracy na poziomie sesji. Architekt aktualizuje go na koniec każdej sesji. Następna sesja zaczyna się od sekcji
„Następna sesja”. Przebieg prac: raporty w [sessions](sessions/) i [ADR-y](decisions/). Historia sektorów jest
w raportach sesji, nie tutaj.

## Następna sesja (54): kształt trasy A* jak w Remake'u, kierunek szyku strzelców

Stan po sesji 53 ([raport](sessions/2026-10-29-group-rope-detour.md)), która zrobiła test w grze i weryfikację
z kodem Remake'a, bez zmian w kodzie:

- sznurki, czekanie za kolegami i rozłam przy górze to błąd researchu w kształcie trasy A* (ADR-0009 pkt 8,
  [pathfinding.md](research/kam-remake/pathfinding.md) L1);
- strzelcy podchodzą do wroga przez błąd portu w kierunku szyku przy ataku.

Plan i gotowe briefy są w raporcie sesji 53, w sekcjach „Następne sesje” i „Następne briefy”.

## Kolejka

1. Kształt trasy A* jak w Remake'u: specyfikacja kopca, replika, poprawka `pathfinder.cpp`, nowy ADR; test w grze.
2. Kierunek szyku i zasięg strzelców przy ataku (równolegle z pkt 1).
3. Strzelanie przy odwrocie (wierne Remake'owi; wrócić po pkt 1).
4. Decyzja użytkownika o dwóch propozycjach odstępstw szturmu
   ([storm-collision](design/combat-recon/storm-collision.md)).
5. M4: pomiar ruchu w harnessie `docs/design/movement-recon/harness/` (szacunek w raporcie sesji 53).
6. Sesja przeglądowa `c45fb84..main` (walka z sesji 45–50, ruch i szturm z sesji 51–52, luki testów M3).
7. Porządki: komentarze odsyłające do ADR-0012 (lista w [raporcie sesji 52](sessions/2026-10-29-std2-only-projectiles.md)),
   stare worktree w `.claude/worktrees`, scalone gałęzie lokalne.

## Fazy

Kolejność faz to decyzja użytkownika (sesja 53). Faza jest zakończona, gdy jej zakres działa w grze i przeszedł sesję
przeglądową.

| Faza | Cel | Stan |
|---|---|---|
| 0 | Pierwszy obraz z gry: teren z oryginalnej mapy z naszych paczek zasobów | zakończona (sesja 6) |
| 1 | Świat z misji: teren, obiekty mapy, domy, jednostki, zwierzęta, kamera | zakończona (ok. sesje 7–21) |
| 2 | Wojsko: ruch oddziałów, UI w grze i panel oddziału, walka | w toku: poprawki ruchu i strzelców (Kolejka 1–4), sesja przeglądowa |
| 3 | Gospodarka: budowa domów, robotnicy, drogi cywilów, towary i produkcja, magazyn, głód, rynek | nie zaczęta |
| 4 | Grywalna misja: warunki zwycięstwa, skrypty misji, AI przeciwnika ([#10](design/deviations.md)), mgła wojny | nie zaczęta |
| 5 | Pełna gra: menu, zapis i wczytanie z UI, dźwięk, kampania | nie zaczęta |
| później | Edytor map ([#11](design/deviations.md)), multiplayer | — |

## Stan gry

Ostatni przegląd kodu: `c45fb84` (sesja 45; walka C0a–C8a, C12a–C12b; poprawki z przeglądu częściowo otwarte, lista
w [raporcie sesji 45](sessions/2026-10-27-combat-review.md)). Sesja przeglądowa obejmuje `c45fb84..main`
i na końcu przesuwa ten znacznik (kontrakt, Pipeline). Zapis: wersja 18.

| Obszar | Co działa | Dokumenty |
|---|---|---|
| Fundamenty | `core` (Fixed, RNG, hash, archiwa), `data` (czytniki `.rxx`, JSON), `sim` (szkielet encji) | [ADR-0001](decisions/0001-tech-stack.md), [ADR-0002](decisions/0002-simulation-core.md), [ADR-0003](decisions/0003-asset-pipeline.md), [ADR-0005](decisions/0005-json.md); [przegląd rdzenia](design/reviews/simulation-core.md) |
| Teren | model, generator i render terenu z map kampanii; kamera jak w Remake'u | [ADR-0004](decisions/0004-terrain.md), [ADR-0006](decisions/0006-terrain-appearance.md); [przegląd terenu](design/reviews/terrain.md); research: [zasoby terenu](research/kam-remake/terrain-resources.md), [kamera](research/kam-remake/camera.md), [.map](research/kam-remake/map-file.md) |
| Obiekty mapy i skrypt misji | obiekty mapy, nakładki, drogi, pola, czytnik `.dat` misji | research: [obiekty mapy](research/kam-remake/map-objects-render.md), [nakładki](research/kam-remake/tile-overlays.md), [sprite'y obiektów](research/kam-remake/sprites-mapelem.md) |
| Domy | domy z misji (blokady kafli, kolory graczy) | [ADR-0007](decisions/0007-houses.md); [przegląd](design/reviews/houses.md); research: [umieszczenie](research/kam-remake/house-placement.md), [render](research/kam-remake/house-render.md) |
| Jednostki | jednostki, oddziały i zwierzęta z misji | [ADR-0008](decisions/0008-units.md); [przegląd](design/reviews/units.md); research: [rozstawienie](research/kam-remake/unit-placement.md), [render](research/kam-remake/unit-render.md) |
| Ruch | chód, A*, zwierzęta, marsz oddziałów, mijanie, zatory; jedyny tryb `standard2` z zamianą slotów (odstępstwo #28); pasy, `shieldLeader` i `rowDepart` jako wyłączone reguły sekcji `group` w `movement.json` | [ADR-0009](decisions/0009-movement.md); ADR-0012 i ADR-0013 `Superseded`; [przegląd](design/reviews/movement.md); research: [chód](research/kam-remake/unit-walk.md), [ścieżki](research/kam-remake/pathfinding.md), [rozkazy grupy](research/kam-remake/group-orders.md), [zwierzęta](research/kam-remake/animal-movement.md); zwiad: [std2-recon](design/std2-recon/), [movement-recon](design/movement-recon/README.md) |
| Walka | C0a–C12b (sesje 29–50): HP i śmierć, wręcz, strzelcy i pociski, oddział w walce, atak na jednostkę i dom, szturm, UI i render walki | [ADR-0011](decisions/0011-combat.md); [notatka](design/combat.md); mapy kodu [combat-recon](design/combat-recon/); odstępstwa #17–#24 |
| UI w grze | U0–U7 (sesje 22–27): panel, zakładki, zaznaczanie, panel oddziału, marsz myszą; pasek HP, teksty aktywności i „Owner” z walki | [ADR-0010](decisions/0010-in-game-ui.md); [notatka](design/ui.md); [przegląd](design/reviews/ui.md); research `gui-*` w [kam-remake](research/kam-remake/README.md) |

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
- **Ruch jak w Remake'u:** poprawki ruchu szukają najpierw błędu portu lub researchu; żadnych nowych mechanik (pasy,
  mapy kosztów) bez wyraźnej potrzeby (sesja 53).
- **Zasoby:** jedyne źródło to instalacja KaM Remake (wersja zamrożona); importer buduje z niej paczki przy buildzie.
  Projekt prywatny, bez publikacji. [ADR-0003](decisions/0003-asset-pipeline.md).

## Backlog

### Rozgrywka (`sim`)

- Z jednostek: głód, przypisanie obywateli do domów, myśli ([ADR-0008](decisions/0008-units.md), Konsekwencje).
- Z ruchu: drogi cywilów, kolejka tras, wariant hierarchiczny ([ADR-0009](decisions/0009-movement.md), Konsekwencje).
- Z walki ([ADR-0011](decisions/0011-combat.md), Konsekwencje): ruina i ogień zniszczonego domu (ADR domów), wieża
  i kamień z wieży, kolejka zdarzeń dla AI i skryptów, sprawdzenie w r16397 rozkazu wydanego w trakcie szturmu (C72);
  pełny panel domu (C11b dał minimalny: nazwa, Owner, pasek HP); pomysł użytkownika: wzmocnienie friendly fire.
- Z domów: `EnsureWalkable`, śnieg, rynek, stany domu, towary, budowa, uszkodzenia i ogień, „ostatni dom”, właściciel
  kafli, dom jako źródło widzenia ([ADR-0007](decisions/0007-houses.md), Konsekwencje).
- Z sesji 8: bit nakładki w `TerrainDirtyMask`, gdy `sim` zacznie zmieniać nakładki; padające drzewa ze ścinaniem
  ([research](research/kam-remake/map-objects-render.md)).

### Wygląd

- **Płoty pól i winnic:** odłożone do budowy pól przez robotnika, [fences.md](design/fences.md).
- **Wygładzanie animacji** (jak „HD movements” + „HD animations” Remake'a): propozycja, zmienia ADR-0003 pkt 6,
  [animation-interpolation.md](research/kam-remake/animation-interpolation.md).
- **Skala UI w opcjach** (1–4): czeka na decyzję użytkownika, niski priorytet, [deviations.md #16](design/deviations.md).
- **Tryby okna:** pełny ekran i okno bez ramki, z ograniczeniem kursora do okna w pełnym ekranie jak w Remake'u.

### UI: drobne domknięcia

Z [raportu sesji 26](sessions/2026-10-23-ui-u6b.md), „Otwarte” (pozostałe z sesji 17, 18 i 21: w ich raportach):

- brak `sfxCantPlace` (brak dźwięku); deselect podpowiedzi zakładki bez testu; `\n` w tekstach `ui`; hotspot kursora 9;
- `--hand` bez skutku, dopóki misje nie ustawiają kontrolerów rąk;
- skróty z Ctrl na polskim układzie (AltGr);
- `UiSprite` z `tiled`; `addSprites` na pustej klatce;
- `FewerRows`/`MoreRows` w `ui::ArmyButton` to liczba jednostek w rzędzie, nie rzędów (komentarze poprawione, nazwy
  zostały).

### Kamera, infrastruktura, proces

- Kamera: szerokość paska bocznego w widoku kamery w U5 ([ADR-0010](decisions/0010-in-game-ui.md) pkt 5); blokada
  przewijania w pauzie, gdy pojawi się pauza.
- Harness ruchu poza buildem CMake; dalej używa usuniętego `MovementMode` (naprawa w M4).
- Odłożone do czasu, aż będą potrzebne: importer `tools/asset_import` i `assets_src/` w pełnym zakresie, własny format
  mapy, hash hierarchiczny z chunkami `terrainRoot`, research Q-T4/Q-T5/Q6/Q-C5, nity z review RNG,
  `GenerateAddnData` (edytor i mapy bez ADDN).
- Proces, do decyzji architekta: brief recenzenta podaje, że testy przeszły; bez przeglądu małych diffów renderu lub
  danych ([przegląd sesji 12–13](process/optimizer/reviews/2026-10-21-a74a6657.md)).
