# Status

Fazy, etapy i plasterki; jedyne miejsce ze stanem realizacji. Rzeczy zauważone, ale niezaplanowane, są w
[backlogu](backlog.md), decyzje w [rejestrze ADR-ów](decisions/README.md), odstępstwa i kierunki produktu w
[deviations.md](design/deviations.md).

## Fazy

Wersja po zamknięciu fazy według [ADR-0036](decisions/0036-version-numbering-to-1-0.md); obecna 0.3.0.

| Faza | Zakres | Status | Wersja |
|---|---|:---:|:---:|
| 0–3 | Pierwszy obraz, świat z misji, wojsko, gospodarka | ✓ | |
| 4: Pętla gry | Menu główne, start misji z menu, cele misji, ekran zwycięstwa i porażki, menu pauzy z zapisem i wczytaniem, odblokowania budynków, dźwięk | ✓ | |
| 5: Przeciwnik | AI ([#10](design/deviations.md#d10)), zdarzenia misji w deklaratywnym formacie, mgła wojny ([#12](design/deviations.md#d12)); AI i zdarzenia wstrzymane do fazy 12 | ✓ | |
| 6: Fundament | Paczka ZIP, przełącznik dojrzałości, audyt ryzyk, importer zasobów etap 1 | ✓ | 0.2 |
| 7: Pętla meczu | Host w procesie gry, lobby, zwycięstwo, wyniki, rewanż (bez sieci) | ✓ | 0.3 |
| 8: Multiplayer | Lockstep na LAN/IP przez ENet, serwer dedykowany z logami, wykrywanie rozjazdu, powrót do gry, powtórki | w toku | 0.4 |
| 9: Edytor | Własny format mapy, edytor v1 jako plac zabaw dla AI | | 0.5 |
| 10: Autonomiczne AI | AI v1 przez `PlayerView`, turnieje AI kontra AI | | 0.6 |
| 11: Generator | Generator map v1, przeplatany z AI | | 0.7 |
| 12: Kampanie | Rozbudowa edytora, zdarzenia misji, kampanie TSK i TPR | | 0.8 |
| Kandydat | Tylko stabilizacja: pełny audyt, długie biegi determinizmu | | 0.9 |
| Wydanie | | | 1.0 |
| Dalej | Import z oryginału i zamienniki (przy publikacji), serwer pośredniczący, czat głosowy | | |

## Faza 5: etapy

| Etap | ADR | Plasterki | Status |
|---|---|:---:|:---:|
| Mgła wojny | [0029](decisions/0029-fog-of-war.md) | 11/11 | ✓ |
| Minimapa | [0032](decisions/0032-minimap.md) | 9/9 | ✓ |
| Kampania (K1–K4) | | 4/4 | ✓ |
| AI przeciwnika | [0030](decisions/0030-enemy-ai.md) | 12/14 | wstrzymany |
| Zdarzenia misji | [0031](decisions/0031-mission-events.md) | 7/11 | wstrzymany |

## Faza 6: etapy

| Etap | ADR | Plasterki | Status |
|---|---|:---:|:---:|
| Dokumentacja stanu podsystemów | | 5/7 | porzucony (decyzja 16.12) |

## Faza 8: etapy

Projekt całości: [multiplayer.md](design/multiplayer.md), stan wiedzy: [readiness.md](recon/phase8-recon/readiness.md).
Powtórki działają tylko na tym samym buildzie, więc model aktorów (B-085) nie blokuje fazy 8 (właściciel 14.12).

| Etap | ADR | Plasterki | Status |
|---|---|:---:|:---:|
| 8.1 ENet i dwa komputery: dołączenie po IP, lobby, start ze snapshotem hosta, stałe D | [0041](decisions/0041-match-loop-and-multiplayer.md) | 18/18 | ✓ |
| 8.2 Rozłączenie: nakładka oczekiwania, 15 s, porażka | 0041, 0044 | 9/9 | ✓ |
| 8.3 Wykrywanie rozjazdu | 0041 | 4/4 | ✓ |
| 8.4 Adaptacyjne D, pauza i prędkość po sieci | 0041 | 4/4 | ✓ |
| 8.5 Serwer dedykowany, jeden mecz na proces (Linux w B-096) | 0041 | 6/7 | w toku |
| 8.6 Beacon LAN | [0045](decisions/0045-lan-beacon.md) | 0/6 | |
| 8.7 Powtórki | 0041 | 0/? | |
| 8.8 Powrót do gry | 0041 | 0/? | |
| 8.9 Zapis MP, głosowanie o powrót do lobby | 0041 | 0/? | |

## Plasterki

Kolejka: sesja bierze pierwszy niezrobiony. Zrobiony plasterek od razu wychodzi z tabeli (historia w gicie,
zakres audytu w `## Audyt`). Rozmiar `czytanie/pisanie` wpisuje mapowanie; `?` to plasterek niezmapowany.

| # | Etap | Cel | Rozmiar | Status | Sesja | Audyt |
|---|---|---|:---:|:---:|:---:|:---:|
| 8.5e | 8.5 | Osobna paczka serwera z tego samego commita co gra (własny katalog, dane bez grafiki, `MapsMP`, ścieżki względem exe, `KamReimagined-Server.exe` startuje `serve` bez argumentów) | ~600/250 | | | |
| 8.6a | 8.6 | Beacon: kodek, gniazdo UDP (dual-stack), test na pętli zwrotnej ([projekt](design/lan-beacon.md), [mapa](recon/phase8-recon/8.6-map.md)) | 400/500 | | | |
| 8.6b | 8.6 | Beacon: nadawca, słuchacz, `BeaconSnapshot`, wygasanie, limity (wstrzyknięty zegar) | 500/450 | | | |
| 8.6c | 8.6 | Serwer ogłasza się w `runServe`, klucz `beacon`, logi | 1700/300 | | | |
| 8.6d | 8.6 | Gra: lista serwerów z beaconu, kliknięcie dołącza | 1300/200 | | | |
| 8.6e | 8.6 | Gra hostowana lokalnie się ogłasza | 900/150 | | | |
| 8.6f | 8.6 | Panel szczegółów i ping zaznaczonego wpisu | 900/250 | | | |

Sesja 166: kolejność faz 6–12 przyjęta przez właściciela, do elastycznego dostosowania
([ADR-0034](decisions/0034-roadmap-to-1-0.md)); misje, kampanie i skrypty zdarzeń wstrzymane do fazy 12.

## Audyt

Ostatni audyt ryzyk: `8c044cfc` (16.12, po etapie 8.1, sesja 193; raporty w
[recon/phase8-audit-recon/](recon/phase8-audit-recon/)). Pokrył od `40e0da2b`, w krótkim zakresie wskazanym przez
właściciela: bramka tur, protokół i start ze snapshotu, stan `sim` i determinizm; poprawki A1–A3 scalone. Poza
zakresem: render, menu, UI lobby, fuzzing dekodera. Nieaudytowane: wszystko od markera do `main`.

Przegląd pracy z innego narzędzia: commity na `main` po `58e7a6c8` (8.5e i etap 8.6 robione poza Claude Code,
bezpośrednio na `main`). Następna sesja Claude zaczyna od `reviewer` tego zakresu względem kontraktu, CLAUDE.md,
ADR-0045 i `design/lan-beacon.md` (zgodność z kontraktem i specyfikacją, prawdziwość raportów testów: przebieg
`check.ps1`), zanim weźmie kolejkę; poprawki jako plasterki na górze kolejki. Tę notatkę usuwa sesja, która zrobi przegląd.
