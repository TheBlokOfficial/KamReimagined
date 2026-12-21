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
| 5: Przeciwnik | AI ([#10](design/deviations.md#d10)), zdarzenia misji w deklaratywnym formacie, mgła wojny ([#12](design/deviations.md#d12)); AI i zdarzenia wstrzymane do fazy 13 | ✓ | |
| 6: Fundament | Paczka ZIP, przełącznik dojrzałości, audyt ryzyk, importer zasobów etap 1 | ✓ | 0.2 |
| 7: Pętla meczu | Host w procesie gry, lobby, zwycięstwo, wyniki, rewanż (bez sieci) | ✓ | 0.3 |
| 8: Multiplayer | Lockstep na LAN/IP przez ENet, serwer dedykowany z logami, wykrywanie rozjazdu, powrót do gry | w toku | 0.4 |
| 9: Rdzeń | Po audycie fazy 8, według [decyzji właściciela](design/core-split.md) i [rekonesansu rdzenia](recon/phase9-recon/core-files.md): kontrakt ekranu w `Shell` (ADR), ścieżki z `Application`, `MatchLauncher`, multiplayer z `Shell` do `MultiplayerSession`, `TerrainState` i odchudzenie nagłówków zamiast pełnego podziału `World` | | |
| 10: Edytor | [Decyzje właściciela](design/editor-generator.md); moduł nakładek (gizmo) `overlay`: przechodniość i flagi kafli, siatka, wysokość i rodzaj, trasy i zajętość jednostek, potem warstwy AI i generatora, rysowane na mapie i minimapie (ADR; [przegląd](research/kam-remake/debug-tools.md); przełączniki w edytorze zawsze, w meczu po fladze, w MP nigdy); projekt formatu mapy z warstwami terenu (grunt pod złożem i wysokości docelowe w stanie `sim`, pełny stos w mapie; import map Remake'a wylicza je raz) i semantyką terenu ([kafle](research/kam-remake/terrain-tiles.md), [nasz teren](recon/phase9-recon/terrain-and-closure.md)); `WorldBuilder` z formatem; edytor v1 z paneli gry (stawia od razu zamiast planu), nie kopia edytora Remake'a | | 0.5 |
| 11: Generator | Generator map v1 jako osobny moduł ([decyzje właściciela](design/editor-generator.md#generator)): kompozycja od układu graczy w dół, warstwy podglądane w edytorze i na minimapie, płaska woda, wysokości późno i z uwzględnieniem przekątnej kafla, analiza korpusu map ręcznych (graf przejść, nachylenia) | | 0.6 |
| 12: Autonomiczne AI | AI v1 przez `PlayerView` z mapą możliwości kafli, turnieje AI kontra AI, powtórki ([projekt](design/replays.md)) | | 0.7 |
| 13: Kampanie | Rozbudowa edytora, zdarzenia misji, kampanie TSK i TPR | | 0.8 |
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
| 8.5 Serwer dedykowany, jeden mecz na proces (Linux w B-096) | 0041 | 7/7 | ✓ |
| 8.6 Beacon LAN | [0045](decisions/0045-lan-beacon.md), [0046](decisions/0046-lan-details.md) | 9/9 | ✓ |
| 8.8 Powrót do gry | [0047](decisions/0047-match-reconnect.md) | 5/5 | ✓ |
| 8.9 Zapis MP, głosowanie o powrót do lobby | [0048](decisions/0048-mp-save-and-lobby-return.md) | 13/13 | ✓ |
| 8.10 Czat w meczu: jedna historia z lobby, komunikaty systemowe jako linie czatu | [0049](decisions/0049-match-chat.md) | 10/10 | ✓ |

## Plasterki

Kolejka: sesja bierze pierwszy niezrobiony. Zrobiony plasterek od razu wychodzi z tabeli (historia w gicie,
zakres audytu w `## Audyt`). Rozmiar `czytanie/pisanie` wpisuje mapowanie; `?` to plasterek niezmapowany.

| # | Etap | Cel | Rozmiar | Status | Sesja | Audyt |
|---|---|---|:---:|:---:|:---:|:---:|

Sesja 166: kolejność faz 6–12 przyjęta przez właściciela, do elastycznego dostosowania
([ADR-0034](decisions/0034-roadmap-to-1-0.md)); misje, kampanie i skrypty zdarzeń wstrzymane do fazy 13. Sesja 206 (właściciel 21.12): rdzeń jako osobna faza 9,
generator przed AI, więc edytor, generator, AI i kampanie mają teraz numery 10–13; nowy ADR zmieniający ADR-0034 na
początku fazy 9 poprawi numery faz w dokumentach.

## Audyt

Marker: `8c044cfc` (16.12, raporty w [recon/phase8-audit-recon/](recon/phase8-audit-recon/)). Nieaudytowane od
markera do `main`: rozłączenia i powrót do gry, wykrywanie rozjazdu, adaptacyjne D, pauza i prędkość, serwer
dedykowany, LAN, zapisy MP i powrót do lobby, czat, UI lobby, pola tekstowe.
