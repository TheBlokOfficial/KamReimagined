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

Kolejka: sesja bierze pierwszy niezrobiony. Zrobiony plasterek od razu wychodzi z tabeli (historia w gicie,
zakres audytu w `## Audyt`). Rozmiar `czytanie/pisanie` wpisuje mapowanie; `?` to plasterek niezmapowany.

| # | Etap | Cel | Rozmiar | Status | Sesja | Audyt |
|---|---|---|:---:|:---:|:---:|:---:|
| AU | Audyt | Audyt ryzyk od markera do `main` (procedura w kontrakcie); przed multiplayerem | — | | | |
| P2 | Wydania | Przełącznik gracz/deweloper: `--dev` i opcja, poziom dojrzałości obszarów, wyszarzone kampanie, multiplayer, potyczka | ? | | | |
| A1 | Zasoby | Importer etap 1: wszystkie odczyty Remake'a w runtime przez importer (sprite'y, definicje, `tiles.json`, paleta, czcionki, teksty, dźwięki, muzyka; [mapa P1](recon/p1-package-recon/mapping.md)), pochodzenie każdego wpisu w manifeście; kilka plasterków, najpierw mapowanie | ? | | | |
| D9 | Dokumentacja | `deviations.md` odchudzony do jednej tabeli; kierunki produktu do ADR-ów | — | | | |
| D5 | Dokumentacja | Ekonomia; przed autonomicznym AI | — | | | |
| D6 | Dokumentacja | Walka i ruch; przed autonomicznym AI | — | | | |
| D8 | Dokumentacja | Treści i mapa: `content`, `game-map.md` uzgodniony z kodem; pod generator map | — | | | |
| D4 | Dokumentacja | Mgła i minimapa | — | | | |
| D3 | Dokumentacja | AI przeciwnika: krótko, co z modułu `ai` zostaje dla autonomicznego AI | — | | | |
| D7 | Dokumentacja | UI, menu, dźwięk | — | | | |
| F-164c | Symulacja | Brakujący scenariusz F-164 dla ścieżki logistyki (głodny tragarz w domu wysłany przez przebieg logistyki); prawdopodobnie nowe słownictwo `units[].insideHouse` ([handover](recon/f164-occupancy-recon/fix-handover.md)) | ? | | | |

Sesja 166: kolejność faz 6–12 przyjęta przez właściciela, do elastycznego dostosowania
([ADR-0034](decisions/0034-roadmap-to-1-0.md)); misje, kampanie i skrypty zdarzeń wstrzymane do fazy 12.

## Audyt

Ostatni przegląd kodu: `627dc3c` (01.12, audyt fazy 4, raporty w historii gita). Nieaudytowane: wszystko od markera
do `main` (~14 tys. dodanych linii w `src` i `tests`): mgła, minimapa i reguły wierzchołka z sesji 142–151,
B-022a–d (kampania) i B-026 (zapis) z sesji 160 oraz plasterki sesji 154–166 (lista wierszy z `·` w `status.md` w
commicie `3494cbe0`). Kolejny audyt: AU, na początek fazy 6.
