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
| 6: Fundament | Paczka ZIP, przełącznik dojrzałości, audyt ryzyk, dokumentacja wiedzy, importer zasobów etap 1 | ✓ | 0.2 |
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
| Dokumentacja stanu podsystemów | | 5/7 | ✓ (D3, D4, D7 w backlogu, B-082) |

## Faza 8: etapy

Projekt całości: [multiplayer.md](design/multiplayer.md), stan wiedzy: [readiness.md](recon/phase8-recon/readiness.md).
Powtórki działają tylko na tym samym buildzie, więc model aktorów (B-085) nie blokuje fazy 8 (właściciel 14.12).

| Etap | ADR | Plasterki | Status |
|---|---|:---:|:---:|
| 8.1 ENet i dwa komputery: dołączenie po IP, lobby, start ze snapshotem hosta, stałe D | [0041](decisions/0041-match-loop-and-multiplayer.md) | 1/? | w toku |
| 8.2 Rozłączenie: nakładka oczekiwania, 15 s, porażka | 0041 | 0/? | |
| 8.3 Wykrywanie rozjazdu | 0041 | 0/? | |
| 8.4 Adaptacyjne D, pauza i prędkość po sieci | 0041 | 0/? | |
| 8.5 Serwer dedykowany, bramka Linux | 0041 | 0/? | |
| 8.6 Beacon LAN | 0041 | 0/? | |
| 8.7 Powtórki | 0041 | 0/? | |
| 8.8 Powrót do gry | 0041 | 0/? | |
| 8.9 Zapis MP, głosowanie o powrót do lobby | 0041 | 0/? | |

## Plasterki

Kolejka: sesja bierze pierwszy niezrobiony. Zrobiony plasterek od razu wychodzi z tabeli (historia w gicie,
zakres audytu w `## Audyt`). Rozmiar `czytanie/pisanie` wpisuje mapowanie; `?` to plasterek niezmapowany.

| # | Etap | Cel | Rozmiar | Status | Sesja | Audyt |
|---|---|---|:---:|:---:|:---:|:---:|
| N1 | 8.1 | Akceptacja [ADR-0043](decisions/0043-network-session-stage-8-1.md) przez właściciela (sesja sieciowa 8.1, snapshot startowy od hosta, B-066) | – | w toku | 189 | |
| 8.1b | 8.1 | `EnetTransport`: nasłuch, łączenie, dwa kanały, rozłączenia, RTT ([mapa](recon/net8-recon/8.1b-map.md)) | 245/600 | | | |
| 8.1c1 | 8.1 | Protokół v4, część 1: `LobbyJoin` z etykietą, odciskiem i hasłem, `PasswordRequired`, `JoinRefused`, `SetPassword`, `locked`, wersja 4 ([mapa](recon/net8-recon/8.1c-map.md)) | 950/550 razem z c2 | | | |
| 8.1c2 | 8.1 | Protokół v4, część 2: `MatchStart` z D, prędkością i `startId`, `MatchSnapshot`, `MatchLoaded`, `StartFailed`, `StartAborted`, `MatchBegin`, `TickDone` ([mapa](recon/net8-recon/8.1c-map.md)) | 950/550 razem z c1 | | | |
| 8.1d1 | 8.1 | `data`: deflate/inflate (zlib) z limitem ([mapa](recon/net8-recon/8.1d-map.md)) | 180/150 | | | |
| 8.1d2 | 8.1 | Snapshot startowy: pakowanie i wczytanie świata, równy hasz z złożonym ([mapa](recon/net8-recon/8.1d-map.md)) | 470/350 | | | |
| 8.1e0 | 8.1 | `PeerRouter`: zdarzenia peerów do lobby ([mapa](recon/net8-recon/8.1e0-map.md)) | 400/370 | | | |
| 8.1e1 | 8.1 | Sprawdzenie dołączenia: hasło, odmowy, etykieta buildu, kick/ban ([mapa](recon/net8-recon/8.1e1-map.md)) | 700/480 | | | |
| 8.1e2 | 8.1 | Tempo i D: `TickDone`, bramka `mayRun`, utrata peera ([mapa](recon/net8-recon/8.1e2-map.md)) | 500/530 | | | |
| 8.1e3a | 8.1 | `LobbyRoom` (`startId`, źródło D, `handOver`), `MatchStarter`, konwersja snapshotu ([mapa](recon/net8-recon/8.1e3-map.md)) | 700/400 | | | |
| 8.1e3b | 8.1 | Kolumny Start/Match w routerze, próbkowanie RTT ([mapa](recon/net8-recon/8.1e3-map.md)) | 700/300 | | | |
| 8.1f1 | 8.1 | Lista serwerów: dołączenie po adresie, okno hasła, ustawienie hasła | ? | | | |
| 8.1f2a | 8.1 | Host nasłuchuje z gry (port 56789) | ? | | | |
| 8.1f2b | 8.1 | Dołączający: połączenie po IP, zdalne lobby (pierwsza ręczna kontrola) | ? | | | |
| 8.1g1 | 8.1 | Sieciowy start meczu ze snapshotu | ? | | | |
| 8.1g2 | 8.1 | Sieciowy mecz: gość bez lokalnego hosta, `TickDone` co tick | ? | | | |
| P1 | 8.1 | `tools/package.ps1` odmawia pakowania z brudnego drzewa (paczki release odrzucają buildy dirty) ([mapa](recon/net8-recon/P1-map.md)) | 45/20 | | | |

Sesja 166: kolejność faz 6–12 przyjęta przez właściciela, do elastycznego dostosowania
([ADR-0034](decisions/0034-roadmap-to-1-0.md)); misje, kampanie i skrypty zdarzeń wstrzymane do fazy 12.

## Audyt

Ostatni audyt ryzyk: `40e0da2b` (14.12, zamknięcie fazy 7, sesje 188–189; raporty w historii gita, katalog
`recon/phase7-audit-recon/`). Pokrył od `35e12fc3`, w zakresie zawężonym przez właściciela do fundamentów, na których
stoją dalsze fazy: stan `sim` w zapisie i haszu, potok hosta (pieczętowanie tur, zapis tur), parsery zapisu i ścieżki
map w zapisie, długi bieg misji z zapisem w połowie. Poza zakresem: render, menu, UI lobby. Nieaudytowane: wszystko
od markera do `main`.
