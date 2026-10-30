# Rozpoznanie KaM Remake

Wiedza o referencyjnym [KaM Remake](https://github.com/reyandme/kam_remake) (Delphi/Free Pascal, ~190k LOC w `src/`
bez bibliotek zewnętrznych). Pierwsza analiza objęła commit `c24539f` (2026-10-17).

**Lokalna kopia referencyjna:** `D:\Projekty\kam_remake_ref` (checkout `c24539f`, poza repo, tylko do odczytu).
Agentom podajemy tę ścieżkę w briefie. Nie budujemy jej, nie uruchamiamy i nie modyfikujemy.

**Wersja wzorcowa to wydanie r16397** (instalacja gry, [ADR-0003](../../decisions/0003-asset-pipeline.md) pkt 3), nie
checkout `c24539f`, który jest nowszy. Zmiany po r16397 wymienia sekcja `KaM Remake Beta r_____` na początku
`Changelog.txt` w kopii referencyjnej; zachowanie z tych wpisów nie jest wzorcem, dopóki architekt go nie przyjmie.

Raporty pisze agent `researcher` (lub agenci badawczy). Odwołania `path:line` dotyczą repo KaM Remake.

| Raport | Temat |
|---|---|
| [architecture.md](architecture.md) | Struktura kodu, moduły, globalny stan, sprzężenia, czego unikać i co warto zachować |
| [data-formats.md](data-formats.md) | Formaty zasobów: sprite'y, palety, teren, mapy, misje, definicje, dźwięki, zapisy |
| [simulation.md](simulation.md) | Tick, determinizm, multiplayer, encje, ekonomia, pathfinding, walka, render, skrypty |
| [terrain-pace.md](terrain-pace.md) | Faza skanu terenu (`TERRAIN_PACE=200`, `f(idx) = idx mod 200`), zanik, wzrost i odczyty `JamMeter`, co jeszcze robi skan |
| [gui-fonts.md](gui-fonts.md) | Czcionki: formaty `.fnt`/`.fntx`, metryki, reguły rysowania tekstu (wyrównanie, `\|`, tagi koloru, zawijanie) |
| [gui-widgets.md](gui-widgets.md) | Rysowanie przycisków, bevelu, obrazów, paska procentowego i podpowiedzi; kursory (sprite'y `GUI.rxx`, hotspoty, selektor kierunku) |
| [gui-gameplay-layout.md](gui-gameplay-layout.md) | Panel boczny w grze (sprite'y, pozycje, zakładki, strony), rozdzielczość bez skali UI, znaczniki zaznaczenia w świecie |
| [gui-unit-panel.md](gui-unit-panel.md) | Panel jednostki i oddziału: układ, przyciski armii z modyfikatorami i klawiszami, aktywność przycisków, odświeżanie, łączenie |
| [gui-selection-orders.md](gui-selection-orders.md) | Zaznaczanie klikiem, hit-test, rozkaz marszu z wyborem kierunku PPM, atak, kursory w świecie, informacja zwrotna |
| [combat-fight.md](combat-fight.md) | Pojedyncze starcie: automat akcji walki (wręcz i strzał z miejsca), czasy faz w tickach, obrót, warunki przerwania, trafienie i obrażenia (formuła, RNG, obrona, premia przeciw konnym, atak od tyłu ×5), HP i regeneracja, śmierć, liczby do testów |
| [combat-warrior.md](combat-warrior.md) | Wojownik w walce: wykrywanie wrogów (zasięgi, okresy, kolejność skanu), losowy wybór celu, śledzenie celu, wyjście z walki i powrót do formacji, miękkie reguły M1–M11, liczby do testów |
| [combat-group.md](combat-group.md) | Walka oddziału: atak na jednostkę (melee: podejście, śledzenie, łańcuch celu; strzelcy: stanowisko), atak na dom, szturm, stan „w walce” (okresy 5/6/7 ticków, napastnicy), reakcja na atak, śmierć członka i zmiana dowódcy, liczby do testów |
| [combat-projectiles.md](combat-projectiles.md) | Pociski strzelców i wieży: prędkość, czas lotu, celowanie i rozrzut, trafienie, obrażenia, pocisk chybiony, zasięg, kolejność RNG, użycia float |
| [combat-house-attack.md](combat-house-attack.md) | Atak domu: automat `TaskAttackHouse` (wręcz i strzelcy), obrażenia i zdrowie domu, `Demolish`, mieszkańcy i atakujący, przerwanie, liczby do testów |
| [combat-alliances.md](combat-alliances.md) | Sojusze rąk: komenda misji `!SET_ALLIANCE` (składnia, wiersz bieżącej ręki), domyślna relacja (różne ręce wrogami, ręka sojusznikiem sama dla siebie), asymetria macierzy, zwierzęta zawsze sojusznikiem, dane z map kampanii r16397 |
| [combat-tiebreaks.md](combat-tiebreaks.md) | Remisy walki: następca chorążego i `GetNearestMember` (ścisłe `<`, kwadrat odległości kafli, najniższy indeks), hit-test lądowania pocisku (okno 4×4, umierający jest kandydatem), środek i bramki szukania wroga przez łucznika |
| [combat-archer-house-route.md](combat-archer-house-route.md) | Cel marszu strzelca atakującego dom: parametry `Route_Make` (d = 10,99, najbliższa komórka jako estymata), warunek końca A* (Euklides po komórkach domu, `<=`, pierwszy węzeł w zasięgu), strzelec za blisko (`Stay(20)`) |
| [combat-ui-hp-owner.md](combat-ui-hp-owner.md) | UI walki: brak paska HP jednostki (pasek w panelu to Condition, HP ma tylko dom), podpowiedź flagi „Owner: %s” (tekst 1113) w panelu, kolejność wyboru nazwy ręki |
| [group-walk-start.md](group-walk-start.md) | Start marszu grupy: cel i trasa każdego członka (własne A\* do własnego miejsca, Hungarian), brak opóźnień i losowości w rozkazie, kształt pierwszych kroków A\*, kolizje na kaflach (zwolnienie kafla przy starcie kroku), brak szyku względem dowódcy w marszu, co zapobiega kolumnie |
| [gui-texts.md](gui-texts.md) | Teksty `.libx` (format, języki, język zastępczy), id nazw jednostek i zwojów, id tekstów panelu oddziału |
| [economy-house-data.md](economy-house-data.md) | Dane domów (E1): wejścia i wyjścia po slotach, pracownik, koszty, parametry pracy, drzewo odblokowań |
| [economy-wares.md](economy-wares.md) | Towary (E2): 28 towarów, grupy i aliasy, ceny rynkowe, koszty uzbrojenia, ikony i teksty |
| [economy-work-plan.md](economy-work-plan.md) | Plan pracy (E3): cykl drwala i tartaku w tickach, brak pracy, wybór drzewa; skrót pozostałych domów |
| [economy-work-task.md](economy-work-task.md) | Zadanie pracy (E4): automat faz z czasami, odłożenie wyniku i odpoczynek, przerwania |
| [economy-citizen-home.md](economy-citizen-home.md) | Obywatel i dom (E5): `FindHome`, komunikat „nieobsadzony”, dom zamknięty dla pracownika, zniszczenie domu |
| [economy-house-wares.md](economy-house-wares.md) | Towary w domu (E6): sloty wejścia i wyjścia, oferta, `WareOrder`, tryby dostawy |
| [economy-house-demand.md](economy-house-demand.md) | Popyt domu (E7): zapas docelowy z proporcji, zużycie wejść, `UpdateState`, kolejność zdarzeń tartaku |
| [economy-logistics-offers.md](economy-logistics-offers.md) | Logistyka (E8): cykl życia oferty i popytu, warunki `ValidDelivery`, rodzaje i ważność popytu |
| [economy-logistics-cost.md](economy-logistics-cost.md) | Logistyka (E9): wzór kosztu pary, kary i preferencje, szum, zamiana na lepszy popyt |
| [economy-logistics-assign.md](economy-logistics-assign.md) | Logistyka (E10): przydział tragarzy, takt logistyki ręki, porzucanie dostaw, kolejność zdarzeń |
| [economy-delivery-task.md](economy-delivery-task.md) | Dostawa (E11): fazy zadania tragarza, dostawa do jednostki i budowy, porzucenie w każdej fazie |
| [economy-trees.md](economy-trees.md) | Drzewa i ryby (E17): wybór drzewa i miejsca sadzenia, wycinka i pień, łowiska |
| [economy-store.md](economy-store.md) | Magazyn (E18): liczniki bez limitu, flagi „nie przyjmuj/nie wydawaj”, zniszczenie, wiele magazynów |
