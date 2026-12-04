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
| [asset-inventory.md](asset-inventory.md) | Inwentarz zasobów: co jest na dysku i skąd czytać (dla ADR-0003) |
| [original-assets.md](original-assets.md) | Zasoby z samej oryginalnej instalacji KaM: co da się odtworzyć, a czego nie |
| [simulation.md](simulation.md) | Tick, determinizm, multiplayer, encje, ekonomia, pathfinding, walka, render, skrypty |
| [terrain-pace.md](terrain-pace.md) | Faza skanu terenu (`TERRAIN_PACE=200`, `f(idx) = idx mod 200`), zanik, wzrost i odczyty `JamMeter`, co jeszcze robi skan |
| [terrain.md](terrain.md) | Teren (odpowiedzi do ADR-0004): komórka logiczna (kafel, nie wierzchołek), wysokości rogów, przechodniość |
| [terrain-addn-conversion.md](terrain-addn-conversion.md) | Konwersja kafli na rodzaje wierzchołków: `GenerateAddnData` i chunk `ADDN/TILE` |
| [terrain-mask-selection.md](terrain-mask-selection.md) | Wybór wyglądu kafla z czterech rodzajów rogów: Combo kontra warstwy masek |
| [terrain-mask-sprites.md](terrain-mask-sprites.md) | Sprite'y przejść terenu: kafel bazowy AND maska, mapowanie `genInfo` |
| [terrain-render-layers.md](terrain-render-layers.md) | Rysowanie kafla terenu: warstwy, blending, animacje, światło wody |
| [terrain-resources.md](terrain-resources.md) | Złoża, pola i spłaszczanie terenu pod domem (Q1, Q2, Q7) |
| [tile-overlays.md](tile-overlays.md) | Nakładki kafli (overlay): drogi, etapy kopania, pola |
| [map-file.md](map-file.md) | Plik `.map`: odczyt bajt po bajcie (nagłówek, kafle, stopka, wymiary) |
| [sprites-mapelem.md](sprites-mapelem.md) | Sprite'y obiektów mapy (`Trees.rxx`) i `mapelem.dat`: nazwy semantyczne |
| [map-objects-render.md](map-objects-render.md) | Rysowanie obiektów mapy: drzewa, kamienie, krzewy, zboże, winorośl |
| [camera.md](camera.md) | Kamera: zoom, granice, klawisze, przewijanie |
| [sprites-houses.md](sprites-houses.md) | Sprite'y domów (`Houses.rxx`): nazwy semantyczne dla importera |
| [house-placement.md](house-placement.md) | Gotowy dom z misji (`SET_HOUSE`): parametry, obrys, efekty na terenie |
| [house-render.md](house-render.md) | Rysowanie gotowego domu na mapie (bez UI, budowy, śniegu, ognia) |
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
| [sprites-units.md](sprites-units.md) | Sprite'y jednostek (`Units.rxx`): nazwy semantyczne z `unit.dat` |
| [unit-placement.md](unit-placement.md) | Jednostki i grupy z komend misji (`SET_UNIT`, `SET_GROUP`): rozstawienie, stan początkowy |
| [unit-render.md](unit-render.md) | Rysowanie jednostek stojących i idących (flaga grupy, zwierzęta) |
| [group-orders.md](group-orders.md) | Rozkazy ruchu oddziału: rozkaz ruchu grupy (Q1) |
| [unit-walk.md](unit-walk.md) | Chód jednostki (WalkTo): krok między kaflami i prędkość |
| [unit-walk-animation.md](unit-walk-animation.md) | Animacja chodu: pozycja tick po ticku, Remake kontra nasz kod |
| [animation-interpolation.md](animation-interpolation.md) | Wygładzanie animacji (interpolated animations): opcja „HD animations”, odczyt |
| [animal-movement.md](animal-movement.md) | Ruch zwierząt: błądzenie kafel po kaflu, bez celu i postoju |
| [pathfinding.md](pathfinding.md) | Pathfinding jednostek: algorytm i przełącznik (A*, JPS, droga) |
| [group-walk-start.md](group-walk-start.md) | Start marszu grupy: cel i trasa każdego członka (własne A\* do własnego miejsca, Hungarian), brak opóźnień i losowości w rozkazie, kształt pierwszych kroków A\*, kolizje na kaflach (zwolnienie kafla przy starcie kroku), brak szyku względem dowódcy w marszu, co zapobiega kolumnie |
| [gui-texts.md](gui-texts.md) | Teksty `.libx` (format, języki, język zastępczy), id nazw jednostek i zwojów, id tekstów panelu oddziału |
| [economy-house-data.md](economy-house-data.md) | Dane domów (E1): wejścia i wyjścia po slotach, pracownik, koszty, parametry pracy, drzewo odblokowań |
| [economy-wares.md](economy-wares.md) | Towary (E2): 28 towarów, grupy i aliasy, ceny rynkowe, koszty uzbrojenia, ikony i teksty |
| [economy-work-plan.md](economy-work-plan.md) | Plan pracy (E3): cykl drwala i tartaku w tickach, brak pracy, wybór drzewa; skrót pozostałych domów |
| [economy-work-task.md](economy-work-task.md) | Zadanie pracy (E4): automat faz z czasami, odłożenie wyniku i odpoczynek, przerwania |
| [economy-woodcutter-render.md](economy-woodcutter-render.md) | Drwal przy drzewie (G1-10b, EN): klatki zamachu i sadzenia, padające drzewo (mapelem, długość, pniak, dźwięk), warstwa ręki per faza |
| [economy-house-go-in-out.md](economy-house-go-in-out.md) | Wejście i wyjście z domu (GoInOut): kafle, czas, widoczność, wyjście boczne; luka względem naszego kodu; animacje drwala (EN) |
| [economy-citizen-home.md](economy-citizen-home.md) | Obywatel i dom (E5): `FindHome`, komunikat „nieobsadzony”, dom zamknięty dla pracownika, zniszczenie domu |
| [economy-house-wares.md](economy-house-wares.md) | Towary w domu (E6): sloty wejścia i wyjścia, oferta, `WareOrder`, tryby dostawy |
| [economy-house-demand.md](economy-house-demand.md) | Popyt domu (E7): zapas docelowy z proporcji, zużycie wejść, `UpdateState`, kolejność zdarzeń tartaku |
| [economy-logistics-offers.md](economy-logistics-offers.md) | Logistyka (E8): cykl życia oferty i popytu, warunki `ValidDelivery`, rodzaje i ważność popytu |
| [economy-logistics-cost.md](economy-logistics-cost.md) | Logistyka (E9): wzór kosztu pary, kary i preferencje, szum, zamiana na lepszy popyt |
| [economy-logistics-assign.md](economy-logistics-assign.md) | Logistyka (E10): przydział tragarzy, takt logistyki ręki, porzucanie dostaw, kolejność zdarzeń |
| [economy-delivery-task.md](economy-delivery-task.md) | Dostawa (E11): fazy zadania tragarza, dostawa do jednostki i budowy, porzucenie w każdej fazie |
| [economy-trees.md](economy-trees.md) | Drzewa i ryby (E17): wybór drzewa i miejsca sadzenia, wycinka i pień, łowiska |
| [game-speed.md](game-speed.md) | Prędkość gry (F5-F8 = x1/x3/x6/x10): konfiguracja, interwał tiku 100 ms, nadrabianie opóźnienia (do 101 tików na wywołanie), wskaźnik w UI, pauza, MP/powtórka, zapis, tryby "jak najszybciej" |
| [fisher-trip.md](fisher-trip.md) | Rybak (G3 #11, EN): ticki udanego połowu, kroki w domu (brak, odpoczynek 50 ticków), nieudany połów (powrót `Walk`, bez towaru) i zmiana celu |
| [economy-g4-school.md](economy-g4-school.md) | Szkoła (E19, EN): kolejka 6 miejsc, 14 jednostek, 164 ticki szkolenia, złoto przy ukończeniu, wyjście absolwenta, anulowanie |
| [economy-g4-barracks.md](economy-g4-barracks.md) | Koszary (G4, EN): towary wojenne, rekruci, wyposażenie i koszty, nowy oddział i punkt zbiórki, panel koszar |
| [economy-g4-rally-flag.md](economy-g4-rally-flag.md) | Punkt zbiórki koszar (G4, EN): sprite 249 rxGui, kropkowana linia, tylko przy zaznaczeniu, PPM i dźwięk błędu, kasowanie przez kafel pod wejściem |
| [economy-g4-condition.md](economy-g4-condition.md) | Kondycja (E21, EN): spadek 1 na 10 ticków, kondycja startowa, progi głodu, śmierć z głodu, lista myśli |
| [economy-g4-inn.md](economy-g4-inn.md) | Karczma (E20, EN): kiedy jednostka idzie jeść, wybór karczmy, 6 miejsc, kolejność i wartość jedzenia, 116 ticków posiłku, pętla głodnego wyjścia |
| [economy-g4-warrior-food.md](economy-g4-warrior-food.md) | Karmienie wojska (G4, EN): rozkaz „Feed”, popyt na wojownika, dostawa tragarza, napełnienie do 2700, komunikat głodu |
| [economy-g4-people-ui.md](economy-g4-people-ui.md) | UI G4 (EN): panel szkoły, karczma bez własnego panelu i jedzący w świecie, dymki myśli (sprite'y, animacja, położenie) |
| [economy-house-panel-layout.md](economy-house-panel-layout.md) | Panel domu (G1-10a): nagłówek, wiersze wejść i wyjść towarów (pozycje, ikony, liczba jako ikony), panel magazynu (siatka 5 x 6, "-" i "10k"), stany i odświeżanie co 100 ms |
| [economy-g5-market.md](economy-g5-market.md) | Targ (G5, EN): kurs wymiany (cena docelowa x 2,2, `Round`, pień->ruda złota 3), zużycie i produkcja, limit 10 w drodze, anulowanie i zmiana, komendy (kwota 0-999, mnożniki), panel (siatka 28, sloty, etykiety, teksty 364-367, 603, 604, 615) |
| [economy-store.md](economy-store.md) | Magazyn (E18): liczniki bez limitu, flagi „nie przyjmuj/nie wydawaj”, zniszczenie, wiele magazynów |
| [economy-construction-assign.md](economy-construction-assign.md) | Budowa (E12, EN): listy zadań budowy i ich cykl życia, przydział robotników (koszt, limity, kolejność), takt przydziału |
| [economy-construction-road-field.md](economy-construction-road-field.md) | Budowa (E13, EN): droga, pole i winnica — fazy, ticki, animacje, zużycie towaru, przerwania |
| [economy-construction-house.md](economy-construction-house.md) | Budowa (E14, EN): przygotowanie placu, postęp drewno→kamień, robotnicy na budowie, ukończenie, naprawa |
| [economy-construction-hit-ticks.md](economy-construction-hit-ticks.md) | Dokładny cykl uderzenia robotnika (EN): 11 ticków na uderzenie, zmiana miejsca L+1, kolejność akcji i zadań w ticku |
| [economy-construction-placement.md](economy-construction-placement.md) | Budowa (E15, EN): warunki planu domu, drogi i pola, znaczniki, usuwanie planów, blokady domów |
| [gui-build-menu.md](gui-build-menu.md) | Menu budowy (EN): układ zakładki, tryby kursora (droga, pole, winnica, dom, usuwanie), przeciąganie, dźwięki, komendy |
| [construction-render.md](construction-render.md) | Rysowanie budowy (EN): podgląd pod kursorem, plany i płotki, dom w budowie (maski drewna i kamienia), animacje robotnika |
| [sprite-soft-shadows.md](sprite-soft-shadows.md) | Miękkie cienie sprite'ów (EN): szachownica `$FF000000` w `.rxx`, konwerter `KM_SoftShadows` (blur 2,0, alfa 150), wypalone offline w `_a.rxx`/`.rxa`, ustawienie `AlphaShadows`, które ID GUI, stan u nas |
| [economy-g5-distribution.md](economy-g5-distribution.md) | Proporcje dystrybucji towarów (G5, EN): 16 pól i domyślne wartości, zakres 0..5, skrypt i zapis, limit popytu i zdejmowanie popytu, szum `Rnd(16-3*distr)` w ofertach (także place budowy warsztatów), strona proporcji w UI |
| [economy-g5-stats.md](economy-g5-stats.md) | Strona statystyk w grze (G5, EN): 13 wierszy domów i jednostek, znaczenie liczb (ukończone, w budowie, w szkoleniu), podświetlenie braku pracowników, klik centruje na domu, liczniki ręki i kiedy rosną, inni odbiorcy liczników |
| [economy-g5-house-panel.md](economy-g5-house-panel.md) | Pełny panel domu (G5, EN): tryb dostawy (ikony 37/38/664, cykl LPM/PPM, 10 ticków zwłoki, TakeOut), zamknięcie dla pracownika (trójkąt 49), naprawa (39/40), wyburzenie z potwierdzeniem, stany panelu (budowa, głodny, brak pracownika, uszkodzony), strona drwala |
| [economy-g5-townhall-gold.md](economy-g5-townhall-gold.md) | Złoto ratusza (G5, EN): limit startowy max(5, najwyższy koszt) = 8, popyt (w drodze liczy się do limitu, do 30 niezaspokojonych), odmowa przy `zapas + w drodze > limit`, zmiana limitu w panelu i skryptem |
| [plan-markup-geometry.md](plan-markup-geometry.md) | Geometria znaczników planów i płotków (EN): dwa pasy na kafel (droga 105, zboże 107, winorośl 108), lina domu 105/117, płotki 461-467, wierzchołki, wysokości, UV, reguła krawędzi, kolejność względem mgły |
| [menu-shell.md](menu-shell.md) | Powłoka menu (EN): strony i nawigacja z Esc, panel 1024×768 na kafelkowym tle GUIMain #17, strona główna i Jeden gracz (przyciski, TX), ekran ładowania i błędu, start misji i powrót na stronę Jeden gracz |
| [menu-single-map.md](menu-single-map.md) | Lista map jednego gracza (EN): kolumny, filtr typu mapy, opis, minimapa, lokacja i kolor, cele, sojusze, sortowanie, pamięć wyboru, skąd pola (`.dat`, `.map`, `.txt`, `.libx`) |
| [menu-load-save.md](menu-load-save.md) | Ekran wczytania i zapis (EN): kolumny listy, usuwanie z potwierdzeniem, metadane i ważność zapisów, nazwy zapisów w grze, nadpisywanie, autozapis co 600 ticków, 5 w rotacji |
| [mission-goals.md](mission-goals.md) | Cele misji (EN): `!ADD_GOAL`/`!ADD_LOST_GOAL` (parametry, 5 obsługiwanych warunków, ignorowane status i komunikat), cele domyślne, kontrola co 27 ticków na rękę, porażka ma pierwszeństwo, brak opóźnienia ekranu końca, pokonana ręka zostaje na mapie |
| [house-unlock.md](house-unlock.md) | Drzewo odblokowań domów (EN): tabela rodzic -> dzieci (tylko Magazyn na starcie, bez ponownej blokady po zburzeniu), komendy misji BLOCK_HOUSE / RELEASE_HOUSE / RELEASE_ALL_HOUSES / BLOCK_UNIT i pierwszeństwo, Karczma, zablokowany dom w menu (sprite 41, tekst 156, bez komunikatu) |
| [gui-ingame-menu.md](gui-ingame-menu.md) | Menu w grze i pauza (EN): zakładka Menu (Zapis, Wczytaj, Ustawienia, Wyjdź z misji, bez Restartu), strona wyjścia z pytaniem, menu nie pauzuje, pauza klawiszem P (nakładka, TX 181 i 338, blokada wejścia), zapis i wczytanie w trakcie gry vs ekran wczytania w menu |
| [mission-end.md](mission-end.md) | Koniec misji jednego gracza (EN): okno zwycięstwa i porażki (pauza, "Continue playing"), ekran wyników w grze (10 liczb, 4 wykresy, przyciski wg wyniku, TX), ścieżka powrotu do menu, co jest zapamiętane |
| [sound.md](sound.md) | Dźwięk i muzyka (EN): `sounds.dat` bajt po bajcie, głosy i alerty jako pliki WAV, 24 utwory, kiedy gra który dźwięk, zasięg 32 kafli, 32 sloty i limity, głosy rozkazów, kolejność i wyciszanie muzyki, głośność i wyciszenie |
| [fog-of-war-model.md](fog-of-war-model.md) | Mgła wojny, model symulacji (EN): tablica na hand po wierzchołkach 0..255, tryb statyczny (domyślny: odkryte raz na zawsze, próg 80) i dynamiczny (opcja serwera), koło `dx²+dy² <= R²`, zasięgi widzenia jednostek (4/9/zwiadowca 13) i domów (targ 10), kiedy odkrywa (zmiana kafla, ukończenie domu), komenda `!CLEAR_UP`, sojusznicy (`ShareFOW`), cheat, zapis, zapytania symulacji (wróg widziany tylko z odkrytego kafla, strzelec porzuca cel w mgle, plany budowy) |
| [fog-of-war-player.md](fog-of-war-player.md) | Mgła wojny oczami gracza (EN): rysowanie (mnożenie rampą 256x1 po spritach, czerń, gradient na kaflu, pierścień +5 kafli), minimapa, brak animacji odkrycia w trybie statycznym, wejście i rozkazy w mgle, przecieki sondujące (PPM na ukryty dom, strzałka kierunku, przechodniość nieodkrytych kafli, punkt zbiórki), dźwięki wyciszane tylko przy 255, komunikaty i alerty |
| [menu-options.md](menu-options.md) | Opcje i plik ustawień (EN): kontrolki menu i gry, bez OK/Anuluj, kiedy działają, plik XML, domyślne wartości, podział na ekran, wejście, dźwięk i rozgrywkę |
| [campaign-scripts-difficulty.md](campaign-scripts-difficulty.md) | Skrypty kampanii TSK i TPR oraz trudność (EN): 14 wzorców zdarzeń (wiadomości w tickach, fale i ataki, mgła, odblokowania domów, AI), 7 poziomów trudności w `difficulty.script` i `.txt` (w r16397 tylko mdNormal, więc gałęzie Easy/Hard martwe), co musi przeżyć jako dane misji |
| [ai-army-behaviour.md](ai-army-behaviour.md) | Armia komputera (EN): obrona (reakcja na atak, promień, pościg bez smyczy, powrót, uzupełnianie, szkolenie), składanie i wykonanie ataku (cele, takt 27 ticków), słabości (wabienie jednym łucznikiem), brak mgły w AI |
| [ai-town-building.md](ai-town-building.md) | Klasyczne AI, budowa miasta i zaopatrzenie armii (EN): takt Mayor 108 ticków, kolejka porad Balance (rdzeń, materiały, złoto, jedzenie, broń), miejsca budowy, drogi i skróty, przepływ towarów, zamówienia broni, wyposażanie koszar, rekruci, ile rąk kampanii TSK/TPR faktycznie buduje (10 + 7) |
| [mission-messages.md](mission-messages.md) | Wiadomości w grze (EN): stos ikon skryptu (sprite'y 491-495, 33 ikony, kolejność od dołu, róg gain 4, otwarcie/zamknięcie/usunięcie PPM) kontra log domów i oddziałów (ostatnie 8, odczytane/nieodczytane, gain 2), okno 600x190 (układ, Go to, teksty 168-173), tekst `<$k>`/`<%k>` i `Format`, cele nie dają wiadomości, co już mamy (AlertTracker, róg), reguła Lost tylko dla logu |
| [minimap.md](minimap.md) | Minimapa (EN): piksel na pole, panel 176×176 z zachowaniem proporcji, co 10 ticków; kolory właściciela dróg i domów, pól nie rysuje; własność dróg i pól bez skutków w rozgrywce |
| [mission-script-timing.md](mission-script-timing.md) | Czas skryptów misji (EN): `GameTime` w pierwszym `OnTick` = 1 (tick N = nasz `tickCount()` N), `OnMissionStart` w ticku 0, OnTick przed jednostkami; `OnUnitAttacked` przy wystrzale / zamachu wręcz (przed obrażeniami), nie na domach; `HouseAt` w TSK02/TSK08 = startowy Magazyn gracza 0 |
| [ai-mission-settings.md](ai-mission-settings.md) | Ustawienia AI z misji (EN): komendy `SET_AI_*` (składnia, domyślne, zakresy), użycie w kampaniach TSK/TPR (liczby), jak sterują atakami, pozycjami obrony, szkoleniem i NO_BUILD; co importer już czyta |
| [ai-no-build.md](ai-no-build.md) | Klasyczne AI z `SET_AI_NO_BUILD` (EN): co flaga wyłącza (tylko planowanie domów, przepływu towarów i dróg), co dalej działa (szkoła, naprawy, zamówienia broni, koszary, karmienie) |
| [mission-matrix/](mission-matrix/README.md) | Macierz misji TSK i TPR (EN): ręce AI, pozycje obronne, ataki, miasta AI, zdarzenia skryptów i plasterki AI/zdarzeń, po których każda misja jest grywalna |
