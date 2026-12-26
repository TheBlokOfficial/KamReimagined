# Rejestr decyzji

Rejestr decyzji architektonicznych (ADR). Każda decyzja to jeden plik: nowy ADR zaczyna się od szablonu
[0000-template.md](0000-template.md) i nazywa się `NNNN-<temat>.md`, np. `0015-economy-g1.md`.

## Obszary i ADR-y

| Obszar | ADR |
|---|---|
| Fundamenty: `core`, `data`, szkielet `sim` | [0001](0001-tech-stack.md), [0002](0002-simulation-core.md), [0003](0003-asset-pipeline.md), [0005](0005-json.md), [0053](0053-standalone-toolchain-and-zed.md) |
| Teren i kamera | [0004](0004-terrain.md), [0006](0006-terrain-appearance.md) |
| Obiekty mapy, drogi, pola, skrypt misji | — |
| Domy z misji | [0007](0007-houses.md) |
| Jednostki, oddziały, zwierzęta | [0008](0008-units.md) |
| Ruch: A*, marsz, mijanie, `standard2` (#28) | [0009](0009-movement.md), [0014](0014-astar-route-shape.md), [0040](0040-group-movement-slot-claim-and-lanes.md) |
| Walka C0a–C12b | [0011](0011-combat.md) |
| UI w grze U0–U7 | [0010](0010-in-game-ui.md) |
| Menu główne, zapisy i ustawienia (faza 4) | [0024](0024-main-menu.md), [0042](0042-menu-navigation.md) |
| Wydania, pochodzenie zasobów, tryb gracza i dewelopera | [0033](0033-releases-and-asset-provenance.md) |
| Mapa drogowa do 1.0 (fazy 6–13) | [0034](0034-roadmap-to-1-0.md), [0050](0050-core-phase-and-generator-before-ai.md), [0051](0051-screen-contract-and-match-launcher.md), [0052](0052-terrain-state.md) |
| Pętla meczu i multiplayer (fazy 7–8) | [0041](0041-match-loop-and-multiplayer.md), [0044](0044-match-outcome-only-from-sim.md), [0045](0045-lan-beacon.md), [0047](0047-match-reconnect.md), [0048](0048-mp-save-and-lobby-return.md), [0049](0049-match-chat.md) |
| Edytor map, format map i gizmo (faza 10) | [0055](0055-own-map-format.md), [0056](0056-gizmo-module.md), [0057](0057-mapdoc-module.md), [0058](0058-ground-under-every-mountain.md), [0059](0059-mining-reveals-the-ground.md), [0060](0060-editor-layers.md), [0061](0061-map-generator.md), [0062](0062-generator-composition-sketch.md), [0063](0063-generator-scenes.md), [0064](0064-generator-elements.md) |
| Paczki zasobów i pochodzenie (A1) | [0035](0035-runtime-packs-and-provenance-manifest.md) |
| Numeracja wersji do 1.0 | [0036](0036-version-numbering-to-1-0.md) |

## Pliki ADR

| ADR | Tytuł | Status |
|---|---|---|
| [0001](0001-tech-stack.md) | Stos technologiczny | Accepted (2026-10-18, rewizja 2) |
| [0002](0002-simulation-core.md) | Fundamenty symulacji | Accepted (2026-10-18, rewizja 2) |
| [0003](0003-asset-pipeline.md) | Pipeline zasobów i własny format | Accepted (2026-10-18, rewizja 4: 2026-10-20) |
| [0004](0004-terrain.md) | Teren: siatka, rodzaje, blendowanie i konwersja map | Accepted (2026-10-18) |
| [0005](0005-json.md) | Biblioteka JSON | Accepted (2026-10-18) |
| [0006](0006-terrain-appearance.md) | Wygląd terenu: warstwy przejść, animacje, mapy oryginału | Accepted (2026-10-18) |
| [0007](0007-houses.md) | Domy: dane, stan w symulacji, wstawienie z misji, render | Accepted (2026-10-20) |
| [0008](0008-units.md) | Jednostki: dane, stan w symulacji, wstawienie z misji, render | Accepted (2026-10-20) |
| [0009](0009-movement.md) | Ruch jednostek: krok, szukanie ścieżki, interakcje, rozkazy grupy, zwierzęta | Accepted (2026-10-21) |
| [0010](0010-in-game-ui.md) | UI w grze: panel boczny, zaznaczanie oddziału, rozkazy myszą | Accepted |
| [0011](0011-combat.md) | Walka: starcie, pociski, śmierć, oddział w walce, atak jednostki i domu, szturm | Accepted (2026-10-24) |
| [0012](0012-alternative-movement-mode.md) | Tryb ruchu alternatywnego | Superseded (wycofany): tryb usunięty w sesji 52 (2026-10-29), wyłączone resztki (pasy, `shieldLeader`, `rowDepart`) 2026-11-22; kod w historii gita |
| [0013](0013-flow-movement-mode.md) | Tryb ruchu oddziałów `Flow` (v2) | Superseded (wycofany): tryb usunięty w sesji 52 (2026-10-29), kod w historii gita |
| [0014](0014-astar-route-shape.md) | Kształt trasy A*: szukanie od jednostki i kopiec jak w Remake'u | Accepted |
| [0015](0015-economy-g1.md) | Gospodarka G1: dom z towarami, cykl pracy, drzewa i logistyka tragarzy | Accepted |
| [0016](0016-scenario-tests-game-speed.md) | Testy scenariuszowe (format, przekład, wykonawca, `--scenario`) i prędkość gry F5–F8 | Accepted (2026-11-01) |
| [0017](0017-scenario-expectations.md) | Oczekiwania (`expect`) i wspólne kontrole w scenariuszach testowych | Accepted (2026-11-01) |
| [0018](0018-economy-g2.md) | Gospodarka G2: plany, robotnicy, place budowy, drogi i pola, UI budowy | Accepted (2026-11-05) |
| [0019](0019-economy-g3.md) | Gospodarka G3: łańcuchy produkcji, zamówienia, złoża, pola, zwierzęta | Accepted (2026-11-10) |
| [0020](0020-economy-g4.md) | Gospodarka G4: szkoła, koszary, kondycja, karczma, myśli, karmienie wojska | Accepted (2026-11-14) |
| [0021](0021-economy-g5.md) | Gospodarka G5: targ, rozdział towarów, statystyki, pełny panel domu | Accepted (2026-11-15) |
| [0022](0022-content-module.md) | Moduł `content`: import misji, scenariusze i ich słowniki | Accepted (2026-11-20) |
| [0023](0023-house-roles.md) | Role domów: rodzaj dostawy i struktury stanu ról | Accepted (2026-11-21) |
| [0024](0024-main-menu.md) | Menu główne: ekrany, moduł `menu`, zapisy, ustawienia, składanie meczu | Accepted (2026-11-22) |
| [0025](0025-mission-goals.md) | Cele misji jako warunki AND/OR, koniec misji, ekran wyników | Accepted (2026-11-30) |
| [0026](0026-house-unlock.md) | Drzewo odblokowań domów jako dane misji: reguły, import, zapis | Accepted (2026-11-30) |
| [0027](0027-ingame-menu.md) | Menu w grze i pauza z powodami | Accepted (2026-11-30) |
| [0028](0028-sound.md) | Dźwięk: miniaudio, moduł `audio`, efekty i muzyka | Accepted (2026-11-30) |
| [0029](0029-fog-of-war.md) | Mgła wojny: grupy mgły, stan w `sim`, widok gracza na teren, plasterki | Accepted (2026-12-02) |
| [0030](0030-enemy-ai.md) | AI przeciwnika: AI jako gracz poza symulacją, moduł `ai`, `PlayerView`, stan kontrolera w zapisie, mgła, taktyka, zaopatrzenie armii, budowa miasta | Accepted (2026-12-04) |
| [0031](0031-mission-events.md) | Zdarzenia misji: format deklaratywny z importu skryptów TSK/TPR, komunikaty | Accepted (2026-12-02) |
| [0032](0032-minimap.md) | Minimapa: kadr z odkrytego obszaru, obraz z CPU jako tekstura, prezentacja bez stanu w `sim` | Superseded in part by 0037 (2026-12-04) |
| [0033](0033-releases-and-asset-provenance.md) | Wydania, pochodzenie zasobów i przełącznik dojrzałości (tryb gracza i dewelopera) | Accepted (2026-12-07) |
| [0034](0034-roadmap-to-1-0.md) | Mapa drogowa do 1.0: kolejność faz 6–12, priorytet gry rywalizacyjnej | Accepted (2026-12-07) |
| [0035](0035-runtime-packs-and-provenance-manifest.md) | Paczki uruchomieniowe `KRPK` i manifest pochodzenia zasobów | Accepted (2026-12-08) |
| [0036](0036-version-numbering-to-1-0.md) | Numeracja wersji do 1.0: faza = wersja minor, 0.9 kandydat, 1.0 wydanie | Accepted (2026-12-08) |
| [0037](0037-dynamic-view.md) | Dynamiczny widok: obszar kamery i kadr minimapy (zastępuje część 0032) | Accepted (2026-12-09), superseded in part by 0038 i 0039 |
| [0038](0038-camera-area-is-minimap-frame.md) | Obszar kamery jest kadrem minimapy (zastępuje część 0037) | Accepted (2026-12-09), superseded in part by 0039 |
| [0039](0039-classic-minimap-only.md) | Tylko klasyczna minimapa: obszar kamery i kadr to cała mapa (zastępuje dynamiczny widok z 0037 i 0038) | Accepted (2026-12-09) |
| [0040](0040-group-movement-slot-claim-and-lanes.md) | Ruch grupy: przydział slotów wg głębokości, potem start wg rzędu; pasy wycofane (odstępstwo #80 od 0009) | Accepted (2026-12-10) |
| [0041](0041-match-loop-and-multiplayer.md) | Pętla meczu i multiplayer z blokadą kroków (fazy 7–8): host, moduły `net`, `host`, `server`, serwer dedykowany, ENet | Accepted (2026-12-10) |
| [0042](0042-menu-navigation.md) | Nawigacja menu: `switch` z małym rdzeniem (tabela celów Wstecz, wspólna ścieżka Wstecz, jedna reguła Esc), bez stosu historii i interfejsu stron | Accepted (2026-12-13) |
| [0043](0043-network-session-stage-8-1.md) | Sesja sieciowa, etap 8.1: migawka startowa hosta, transport ENet, dołączanie, start, tempo, opóźnienie D (zmienia 0041) | Accepted (2026-12-14) |
| [0044](0044-match-outcome-only-from-sim.md) | Wynik meczu tylko z symulacji i z własnej komendy gracza: utrata połączenia nie jest porażką, `Surrender`, `HandLeft` (zmienia 0041) | Accepted (2026-12-17) |
| [0045](0045-lan-beacon.md) | Wykrywanie serwerów w sieci lokalnej: beacon UDP wysyłany co ~2 s na port 56790, wygasanie po 6 s, zamiast zapytania i odpowiedzi jak w Remake'u | Accepted (2026-12-18), changed by 0046 |
| [0046](0046-lan-details.md) | Szczegóły i rzeczywisty ping wybranego serwera LAN przez unicast UDP na port źródłowy ogłoszenia (zmienia 0045) | Accepted (2026-12-19) |
| [0047](0047-match-reconnect.md) | Powrót do meczu po utracie połączenia (etap 8.8): ten sam proces wraca sam, slot Away wstrzymuje mecz do Drop, pierścień tur na hoście, klucz powrotu, protokół 12 (zmienia 0041, 0044) | Accepted (2026-12-19) |
| [0048](0048-mp-save-and-lobby-return.md) | Zapis MP i głosowanie o powrót do lobby (zmienia 0041) | Accepted (2026-12-19) |
| [0049](0049-match-chat.md) | Czat w meczu: jeden wspólny log lobby-mecz, relay przez wiadomości czatu lobby, komunikaty systemowe jako linie czatu, panel jak w Remake'u | Accepted (2026-12-20) |
| [0050](0050-core-phase-and-generator-before-ai.md) | Rdzeń jako osobna faza 9, generator przed AI: fazy 9–13 (zmienia 0034) | Accepted (2026-12-21) |
| [0051](0051-screen-contract-and-match-launcher.md) | Kontrakt ekranów (stos) i MatchLauncher; edytor jako ekran, przepływ jak w Remake'u | Accepted (2026-12-21) |
| [0052](0052-terrain-state.md) | TerrainState: jeden właściciel terenu, jeden prostokąt zmian, bez zmiany zapisu i skrótu stanu | Accepted (2026-12-21) |
| [0053](0053-standalone-toolchain-and-zed.md) | Samodzielny toolchain WinLibs i edytor Zed zamiast CLion (zmienia 0001) | Accepted (2026-12-22) |
| [0054](0054-scope-of-1-0.md) | Zakres 1.0 to kompletna potyczka: przycięta faza 9, mały edytor, generator, AI; kampanie po 1.0 (zmienia 0034, 0050, 0051) | Accepted (2026-12-22) |
| [0055](0055-own-map-format.md) | Własny format map i warstwy terenu `ground` i `target` | Accepted (2026-12-22) |
| [0056](0056-gizmo-module.md) | Moduł `gizmo`: warstwy debugowe na mapie | Accepted (2026-12-22) |
| [0057](0057-mapdoc-module.md) | Moduł `mapdoc`: dokument mapy w edytorze (zmienia 0051, 0054) | Accepted (2026-12-22) |
| [0058](0058-ground-under-every-mountain.md) | Grunt pod każdą górą, nie tylko pod kamieniem i węglem (zmienia 0055) | Accepted (2026-12-22) |
| [0059](0059-mining-reveals-the-ground.md) | Wydobycie odsłania grunt spod złoża: osiadanie góry kamienia, grunt po węglu, miejsce kopalni obok węgla | Accepted (2026-12-22) |
| [0060](0060-editor-layers.md) | Warstwy w edytorze map: stos krajobrazu w pliku `.kredit`, gra czyta mapę jak dotąd | Accepted (2026-12-23) |
| [0061](0061-map-generator.md) | Generator map, pierwsza wersja: najpierw plan regionów z barierami, moduł `mapgen`, podzakładka terenu | Superseded by 0064 (2026-12-26) |
| [0062](0062-generator-composition-sketch.md) | Szkic kompozycji przed planem generatora: rozrzucone miejsca z grafem sąsiedztwa, najpierw duży element, bez rozpoznawalnej siatki | Superseded by 0064 (2026-12-26) |
| [0063](0063-generator-scenes.md) | Sceny generatora: złoża startowe planowane razem z krajobrazem przed terenem, węgiel wstęgą na ziemi przy kopalniach, ta sama ilość w każdym domu | Superseded by 0064 (2026-12-26) |
| [0064](0064-generator-elements.md) | Generator z osobnych elementów wywoływanych po kolei, zaczynając od łąki; równa ilość spokojnego gruntu dla każdego gracza | Accepted (2026-12-26) |
