# Status

Fazy, etapy i plasterki; jedyne miejsce ze stanem realizacji. Rzeczy zauważone, ale niezaplanowane, są w
[backlogu](backlog.md), decyzje w [rejestrze ADR-ów](decisions/README.md), odstępstwa i kierunki produktu w
[deviations.md](design/deviations.md).

## Fazy

| Faza | Zakres | Status |
|---|---|:---:|
| 0–3 | Pierwszy obraz, świat z misji, wojsko, gospodarka | ✓ |
| 4: Pętla gry | Menu główne, start misji z menu, cele misji, ekran zwycięstwa i porażki, menu pauzy z zapisem i wczytaniem, odblokowania budynków, dźwięk | ✓ |
| 5: Przeciwnik | AI ([#10](design/deviations.md#d10)), zdarzenia misji w deklaratywnym formacie, mgła wojny ([#12](design/deviations.md#d12)); zamykana z AI i zdarzeniami wstrzymanymi | w toku |
| 6: Fundament | Paczka ZIP, przełącznik dojrzałości, audyt ryzyk, dokumentacja wiedzy, importer zasobów etap 1 | w toku |
| 7: Pętla meczu | Lobby, presety startu, zwycięstwo, wyniki, rewanż | |
| 8: Multiplayer | Lockstep na LAN/IP, wykrywanie rozjazdu, powtórki | |
| 9: Edytor | Własny format mapy, edytor v1 jako plac zabaw dla AI | |
| 10: Autonomiczne AI | AI v1 przez `PlayerView`, turnieje AI kontra AI | |
| 11: Generator | Generator map v1, przeplatany z AI | |
| 12: Kampanie | Rozbudowa edytora, zdarzenia misji, kampanie TSK i TPR | |
| Dalej | Import z oryginału i zamienniki (przy publikacji), serwer pośredniczący, czat głosowy | |

## Faza 5: etapy

| Etap | ADR | Plasterki | Status |
|---|---|:---:|:---:|
| Mgła wojny | [0029](decisions/0029-fog-of-war.md) | 11/11 | ✓ |
| Minimapa | [0032](decisions/0032-minimap.md) | 9/9 | ✓ |
| Kampania (K1–K4) | | 4/4 | ✓ |
| AI przeciwnika | [0030](decisions/0030-enemy-ai.md) | 12/14 | wstrzymany |
| Zdarzenia misji | [0031](decisions/0031-mission-events.md) | 7/11 | wstrzymany |
| Dokumentacja stanu podsystemów | | 2/8 | w toku |

## Plasterki

Etapy w toku. Zrobione na górze (zostają do zamknięcia etapu ze względu na audyt), niezrobione w kolejności
kolejki: sesja bierze pierwszy niezrobiony. Rozmiar `czytanie/pisanie` wpisuje mapowanie; `?` to plasterek
niezmapowany. Audyt: `·` to zrobione, a nieaudytowane.

| # | Etap | Cel | Rozmiar | Status | Sesja | Audyt |
|---|---|---|:---:|:---:|:---:|:---:|
| S0a | AI | Wspólna pętla komend dla `GameSession` i `ScenarioRun`, kontrolery po `tick()` | ~250 | ✓ | 154 | · |
| S0b | AI | Szkielet modułu `ai`, `PlayerView`, stan kontrolerów w zapisie | ~300 | ✓ | 154 | · |
| E1 | Zdarzenia | Wspólny czytnik skryptów, plik zdarzeń v1, importer P6 | ~280 | ✓ | 154 | · |
| E2 | Zdarzenia | `EventState`, `message`, zapis, słownictwo scenariuszy | ~270 | ✓ | 154 | · |
| S1a | AI | Import `SET_AI_*`, grupy AI idą na pozycje obronne | ~300 | ✓ | 155 | · |
| E3 | Zdarzenia | Stos komunikatów i okno, tekst LIBX, róg | ~250 | ✓ | 155 | · |
| E4 | Zdarzenia | Akcje oddziałów z `OrderSource::Mission`, importer P7, P8 | ~260 | ✓ | 155 | · |
| S1b | AI | Reguła obsadzania pozycji, formacja, scenariusze `players[].ai.defence` | ~250 | ✓ | 156 | · |
| S2 | AI | Odpowiedź na atak: `UnitAttacked`, zagrożenia, smycz i rezerwacja pozycji | ~300 | ✓ | 156 | · |
| E5a | Zdarzenia | JSON `count`/`all`/`any`/`outcome`, importer P10 | ~150 | ✓ | 156 | · |
| S2d | AI | Scenariusz rezerwacji pozycji odpowiadającego oddziału (brakuje po S2c) | 250/45 | ✓ | 159 | · |
| B-039a | Ekonomia | Głodny oddział w `sim`: licznik grupy (co 10 ticków, potem co 2400, gdy członek < 360 bez zamówienia jedzenia), zdarzenie, zapis v88, scenariusze ([badanie](research/kam-remake/economy-g4-warrior-food.md), [mapa](recon/b039-hungry-recon/mapping.md)) | 340/300 | ✓ | 162 | · |
| B-039b | Ekonomia | Panel dziennika jak w Remake z komunikatem o głodnym oddziale (tekst 180, ikona, róg, klik zaznacza oddział i centruje kamerę), tylko lokalny gracz, ostatnie 8 wpisów; po B-039a ([mapa](recon/b039-hungry-recon/B-039b-mapping.md)) | 450/270 | ✓ | 162 | · |
| B-039c | Ekonomia | Dziennik komunikatów w zapisie (kontener v6), jak w Remake ([mapa](recon/b039-hungry-recon/B-039cd-mapping.md)) | 350/120 | ✓ | 162 | · |
| B-039d | Ekonomia | Spacja centruje na ostatnim alarmie, potem na najnowszym nieprzeczytanym wpisie dziennika, jak w Remake | 150/60 | ✓ | 162 | · |
| B-057a | UI | Ekran ładowania (zaakceptowany w sesji 138): wpis #70 w deviations.md, okno przed parsowaniem, parsowanie w wątku, strona ładowania ze statusem, pompowanie zdarzeń, czasy faz na stderr ([mapa](recon/b057-loading-recon/mapping.md)) | ~55k/25k | ✓ | 162 | · |
| D1 | Dokumentacja | Indeks `docs/architecture/README.md`; ADR-y zamrożone (zmiana to nowy ADR albo linia „Changed by ADR-XXXX”), szablon `0000`; `overview.md` aktualny | — | ✓ | 162 | |
| D2 | Dokumentacja | Zapis: jak działa teraz, jedna wersja (`sim.md` i ADR-0024: 76, ADR-0029: 83, kod: 87 w `world_save.hpp:20`); przed S3f, który ją podbija | — | ✓ | 162 | |
| S3f | AI | Flaga wiedzy w `FogState` dla każdej ręki AI (Remake: AI ignoruje mgłę przy wyborze celów, nie w walce), zapis v89 ([mapa](recon/s3f-fog-recon/mapping.md)) | 650/85 | ✓ | 163 | · |
| S3a | AI | Dane i import `SET_AI_ATTACK`: `AiAttack` w `AiSetup`, parser COPY/CLEAR, zapis setupu v2 (czyta v1), klucz `attacks` w scenariuszu ([mapa](recon/ai-recon/s3-mapping.md)) | 450/230 | ✓ | 163 | · |
| E5b-1 | Zdarzenia | `sim`: filtr `on attacked` z wiązaniem napastnika, akcje `halt`/`attackUnit`; `when` opcjonalne w pliku; scenariusz, zapis v90 ([mapa](recon/mission-events-recon/e5b-map.md)) | 330/190 | ✓ | 163 | · |
| E5b-2 | Zdarzenia | Importer P9 (TSK01 OnUnitAttacked): reakcja prawej armii wroga w TSK01; po E5b-1 ([mapa](recon/mission-events-recon/e5b-map.md)) | 260/150 | ✓ | 164 | · |
| S3b | AI | Ataki klasycznego AI: pula grup, odpalanie, wybór celu (metryka i kolejność z Remake), atak bez celu się zużywa, stan kontrolera v4, oczekiwanie `attacking` na dom, dwa scenariusze ([mapa](recon/ai-recon/s3-mapping.md)) | 650/330 | ✓ | 164 | · |
| S3c | AI | Brakujące scenariusze ataków (odpalenie na COUNTER, TakeAll, pozostałe rodzaje celu, atak bez celu), wiersze `players[].ai.attacks` w README scenariuszy | 400/250 | ✓ | 164 | · |
| S4a | AI | Import zapasów koszar: `ADD_WEAPON`, `ADD_WARE_TO_LAST` do koszar (broń), test parsera ([mapa](recon/ai-recon/s4-mapping.md)) | 350/150 | ✓ | 164 | · |
| S4b | AI | `AiSetup` v3: `ARMY_TYPE`, `EQUIP_RATE*`, `MAX_SOLDIER`, `NO_BUILD`; import i klucze scenariusza | 350/150 | ✓ | 164 | · |
| F-164 | Symulacja | Crash na Barbarians (`--seed 16615264269372111346`): siatka zajętości rozjechana z jednostkami. Przyczyna: wyjście z domu po skosie rozpoczęte poza aktualizacją jednostki zajmowało wierzchołek dwa razy ([diagnoza](recon/f164-occupancy-recon/diagnosis.md)); czas wyjścia bez zmian, scenariusz ścieżki głodu, sprawdzenie zajętości co tick w scenariuszach | — | ✓ | 165 | · |
| F-164b | Platforma | Obsługa awarii: `crash.log` obok gry z powodem, tekstem asercji i stosem (`addr2line`, opis w `tools/README.md`), bez nowej biblioteki ([mapa](recon/f164b-crash-recon/mapping.md)) | 110/190 | ✓ | 165 | · |
| S4c-1 | AI | Strona `sim` S4c: flaga `hungryOnly` w `OrderGroupFeed` (karmienie AI nie czyści winnych), `RngDomain::Ai` przez `PlayerView` (ADR-0030), odczyty koszar i wojowników w drodze, zapis v91, scenariusze ([handover](recon/ai-recon/S4c-handover.md); mapa S4c w `s4-mapping.md` myli się w trzech punktach) | ? | ✓ | 165 | · |
| V0 | Wydania | Wersja `0.1.0` z `project()`, etykieta w menu i w `crash.log`, `CHANGELOG.md`, tag `v0.1.0` ([ADR-0033](decisions/0033-releases-and-asset-provenance.md)) | — | ✓ | 166 | · |
| P1 | Wydania | Przenośny ZIP: `tools/package.ps1`, install + CPack, Release bez konsoli ([mapa](recon/p1-package-recon/mapping.md)) | ? | w toku | 166 | |
| P2 | Wydania | Przełącznik gracz/deweloper: `--dev` i opcja, poziom dojrzałości obszarów, wyszarzone kampanie, multiplayer, potyczka | ? | | | |
| AU | Audyt | Audyt ryzyk od markera do `main` (procedura w kontrakcie); przed multiplayerem | — | | | |
| A1 | Zasoby | Importer etap 1: wszystkie odczyty Remake'a w runtime przez importer (sprite'y, definicje, `tiles.json`, paleta, czcionki, teksty, dźwięki, muzyka; [mapa P1](recon/p1-package-recon/mapping.md)), pochodzenie każdego wpisu w manifeście; kilka plasterków, najpierw mapowanie | ? | | | |
| D9 | Dokumentacja | `deviations.md` odchudzony do jednej tabeli; kierunki produktu do ADR-ów | — | | | |
| D5 | Dokumentacja | Ekonomia; przed autonomicznym AI | — | | | |
| D6 | Dokumentacja | Walka i ruch; przed autonomicznym AI | — | | | |
| D8 | Dokumentacja | Treści i mapa: `content`, `game-map.md` uzgodniony z kodem; pod generator map | — | | | |
| D4 | Dokumentacja | Mgła i minimapa | — | | | |
| D3 | Dokumentacja | AI przeciwnika: krótko, co z modułu `ai` zostaje dla autonomicznego AI | — | | | |
| D7 | Dokumentacja | UI, menu, dźwięk | — | | | |
| F-164c | Symulacja | Brakujący scenariusz F-164 dla ścieżki logistyki (głodny tragarz w domu wysłany przez przebieg logistyki); prawdopodobnie nowe słownictwo `units[].insideHouse` ([handover](recon/f164-occupancy-recon/fix-handover.md)) | ? | | | |
| S4c-2 | AI | Kontroler: wyposażanie w koszarach (popyt, 10 losowań, zegary żelaza/skóry), wywołania karmienia, stan v5 (tylko dwa zegary), scenariusze; brief w handoverze | ~350/260 | wstrzymany | | |
| E7a | Zdarzenia | Start `randomCondition` (P3, 24 misje TSK/TPR, [użycie wzorców](recon/mission-events-recon/pattern-usage.md)) ([mapa](recon/mission-events-recon/e7-map.md)); WIP na `feat/events-e7a-random-condition`, niezbudowany | 480/180 | wstrzymany | | |
| E7b | Zdarzenia | Importer P3; po E7a | 260/110 | wstrzymany | | |
| E6a | Zdarzenia | `sim`: `coverFog`, `reveal`, `revealAroundOwn`, maska „nie dziel mgły z” per ręka (P4: sojusznicy w 7 z 11 misji), zapis v92 ([mapa](recon/mission-events-recon/e6-map.md)) | 370/110 | wstrzymany | | |
| E6c1 | Zdarzenia | Klucze pliku zdarzeń dla akcji mgły i `fogShare`; po E6a | 445/170 | wstrzymany | | |
| E6c2 | Zdarzenia | Treść i scenariusze akcji mgły; po E6c1 | 300/230 | wstrzymany | | |
| E6b | Zdarzenia | Importer P4, P5 (`at` = X−1, Y−1); po E6c1 | 420/230 | wstrzymany | | |
| E8 | Zdarzenia | `unitBlock` (P11), `setWareDistribution`, `setHouseAccept` (P2) | ~200 | wstrzymany | | |
| E4s | Zdarzenia | Spawn oddziału w TSK03 (spawn, potem marsz) | ? | wstrzymany | | |

Sesja 166: kolejność faz 6–12 przyjęta przez właściciela, do elastycznego dostosowania
([ADR-0034](decisions/0034-roadmap-to-1-0.md)); misje, kampanie i skrypty zdarzeń wstrzymane do fazy 12.

## Audyt

Ostatni przegląd kodu: `627dc3c` (01.12, audyt fazy 4, raporty w historii gita). Nieaudytowane: wiersze z `·`, mgła,
minimapa i reguły wierzchołka z sesji 142–151 oraz B-022a–d (kampania) i B-026 (zapis) z sesji 160; od markera ~14 tys. dodanych linii w `src` i `tests`. Kolejny
audyt na koniec fazy 5.
