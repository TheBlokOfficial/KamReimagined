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
| 8.2 Rozłączenie: nakładka oczekiwania, 15 s, porażka | 0041 | 0/5 | |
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
| A1 | 8.1 | Audyt: utwardzenie protokołu (zakres `hand`, polityka dołączania w lobby, limit snapshotu, kontrola MatchStart, wersja formatu świata), `overview.md` ([raport](recon/phase8-audit-recon/protocol-snapshot.md)) | ~1000/200 | w toku | 193 | |
| A2 | 8.1 | Audyt: test determinizmu startu ze snapshotu, host + 2 gości po sieci testowej ([raport](recon/phase8-audit-recon/sim-determinism.md)) | ~800/200 | w toku | 193 | |
| A3 | 8.1 | Audyt: host wychodzący z meczu zamraża gości, tury przeciekają do kolejnego meczu ([raport](recon/phase8-audit-recon/turn-gate.md)) | ~1000/200 | w toku | 193 | |
| 8.2a | 8.2 | Rozłączony gracz przegrywa od razu (DefeatHand), komunikat o wyjściu i porażce jak w Remake, limity ENet ponad 15 s ([plasterki](recon/phase8-recon/8.2-slices.md), [mapa](recon/phase8-recon/8.2-defeat-hand-map.md)) | 1200/250 | | | |
| 8.2b | 8.2 | Odrzucanie komend przegranej ręki (B-092), sprzątanie duchów (B-089) | ? | | | |
| 8.2c | 8.2 | Nakładka oczekiwania bez nazw, Wyjście z potwierdzeniem (Wyjście hosta kończy mecz wszystkim) | ? | | | |
| 8.2d | 8.2 | Nazwy oczekiwanych, licznik 15 s, Wyrzuć tylko u hosta z potwierdzeniem | ? | | | |
| 8.2e | 8.2 | Nazwy oczekiwanych w nakładce gościa | ? | | | |

Sesja 166: kolejność faz 6–12 przyjęta przez właściciela, do elastycznego dostosowania
([ADR-0034](decisions/0034-roadmap-to-1-0.md)); misje, kampanie i skrypty zdarzeń wstrzymane do fazy 12.

## Audyt

Ostatni audyt ryzyk: `40e0da2b` (14.12, zamknięcie fazy 7, sesje 188–189; raporty w historii gita, katalog
`recon/phase7-audit-recon/`). Pokrył od `35e12fc3`, w zakresie zawężonym przez właściciela do fundamentów, na których
stoją dalsze fazy: stan `sim` w zapisie i haszu, potok hosta (pieczętowanie tur, zapis tur), parsery zapisu i ścieżki
map w zapisie, długi bieg misji z zapisem w połowie. Poza zakresem: render, menu, UI lobby. Nieaudytowane: wszystko
od markera do `main`.
