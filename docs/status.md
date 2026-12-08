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
| A1 | Zasoby | Importer etap 1: wszystkie odczyty Remake'a w runtime przez importer (sprite'y, definicje, `tiles.json`, paleta, czcionki, teksty, dźwięki, muzyka; [mapa P1](recon/p1-package-recon/mapping.md)), pochodzenie każdego wpisu w manifeście; [ADR-0035](decisions/0035-runtime-packs-and-provenance-manifest.md), [nota](design/runtime-packs.md), [mapa](recon/a1-importer-recon/mapping.md); plasterki S1–S7 poniżej | — | | | |
| A1-S2a | Zasoby | Ładunki trzech `.dat` (`mapelem`, `houses`, `units`) w paczce: `visit`, `operator==`, testy równoważności; bez zmian w runtime; opus, ~120k | 1300/560 łącznie S2a–c | | | |
| A1-S2b | Zasoby | Kafle w paczce, loadery z paczki (`loadSimData`, `loadImportData`), 7 plików testów, `tiles.json` poza paczką gry; opus, ~123k | jw. | | | |
| A1-S2c | Zasoby | Odcisk reguł `rulesFingerprint(dataDir, packDir)` z ładunków paczki (stare zapisy niezgodne), `.dat` poza paczką gry; opus, ~114k | jw. | | | |
| A1-S3 | Zasoby | Sprite'y: sześć paczek, loadery z `packDir`, `.rxx` nie jest już dostarczane | 250/500 | | | |
| A1-S4 | Zasoby | Teksty (JSON per język, `locales.json`) i czcionki w paczce, ładowanie z `packDir` | 350/600 | | | |
| A1-S5 | Zasoby | Dźwięki i muzyka: paczka banku dźwięków, kopiowane drzewa WAV/muzyki z wierszami manifestu | 200/400 | | | |
| A1-S6 | Zasoby | Usunięcie `kamDir` (`resolveKamDir`, `--kam-dir`, błąd startu), README i dokumentacja narzędzi | 150/300 | | | |
| A1-S7 | Zasoby | (opcjonalnie) Rozmiary i skróty plików wejściowych w `assets_src/import/`, importer odrzuca inną wersję | 150/200 | | | |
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

Ostatni audyt ryzyk: `35e12fc3` (07.12, AU, sesja 167; raporty w historii gita, katalog `recon/au-audit-recon/`).
Pokrył od `627dc3c`: stan `sim` w zapisie i haszu, zagrożenia determinizmu w `sim`, `ai`, `content` i `data`, parsery
danych, długi bieg misji z AI, zdarzeniami i mgłą dynamiczną z zapisem w połowie. Poza zakresem z założenia: render,
menu i UI. Przegląd determinizmu nie przeczytał dokładnie plików bez trafień wyszukiwania. Nieaudytowane: wszystko od
markera do `main`.
