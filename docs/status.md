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
| 8: Multiplayer | Lockstep na LAN/IP przez ENet, serwer dedykowany z logami, wykrywanie rozjazdu, powrót do gry | w toku | 0.4 |
| 9: Edytor | Najpierw podział `World` na stany domen za fasadą (kroki 4–5 [sim.md](architecture/sim.md), [ocena i pomiar czasu budowania](recon/world-split-recon/assessment.md)) po audycie fazy 8, tak by wywołujący dołączali tylko swoje domeny zamiast `world.hpp`; potem własny format mapy, edytor v1 jako plac zabaw dla AI | | 0.5 |
| 10: Autonomiczne AI | AI v1 przez `PlayerView`, turnieje AI kontra AI, powtórki ([projekt](design/replays.md)) | | 0.6 |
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
| 8.5 Serwer dedykowany, jeden mecz na proces (Linux w B-096) | 0041 | 7/7 | ✓ |
| 8.6 Beacon LAN | [0045](decisions/0045-lan-beacon.md), [0046](decisions/0046-lan-details.md) | 9/9 | ✓ |
| 8.8 Powrót do gry | [0047](decisions/0047-match-reconnect.md) | 0/5 | |
| 8.9 Zapis MP, głosowanie o powrót do lobby | [0048](decisions/0048-mp-save-and-lobby-return.md) | 0/12 | |
| 8.10 Czat w meczu: jedna historia z lobby, komunikaty systemowe jako linie czatu ([ustalenia](recon/phase8-recon/chat-lobby-vs-match.md)) | | 0/? | |

## Plasterki

Kolejka: sesja bierze pierwszy niezrobiony. Zrobiony plasterek od razu wychodzi z tabeli (historia w gicie,
zakres audytu w `## Audyt`). Rozmiar `czytanie/pisanie` wpisuje mapowanie; `?` to plasterek niezmapowany.

| # | Etap | Cel | Rozmiar | Status | Sesja | Audyt |
|---|---|---|:---:|:---:|:---:|:---:|
| 8.8a1 | 8.8 | `Host`: slot Away, pierścień zapieczętowanych tur, przepięcie slotu na nowe połączenie ([§9](design/match-reconnect.md#slice-88a1-host)) | 600/300 | | | |
| 8.8a2 | 8.8 | Protokół 12, klucz powrotu z lobby, router trzyma slot Away i przyjmuje `Rejoin` ([§9](design/match-reconnect.md#slice-88a2-wire-room-and-router)) | 1600/700 | | | |
| 8.8b | 8.8 | Gość sam łączy się ponownie i gra dalej; nakładka ponownego łączenia i odmowy ([§9](design/match-reconnect.md#slice-88b-guest-return)) | 1800/650 | | | |
| 8.8c | 8.8 | Komunikaty 739 i 741 przez jedno ujście komunikatów gracza ([§9](design/match-reconnect.md#slice-88c-notices)) | 800/150 | | | |
| 8.8d | 8.8 | Serwer dedykowany: Drop właściciela pokoju, bez automatycznego wyrzucania, koniec meczu po 60 s, gdy wszyscy ludzie są Away ([§9](design/match-reconnect.md#slice-88d-dedicated-server)) | 1600/450 | | | |
| 8.8s | 8.8 | Dokumenty: sekcja „Reconnect” w [multiplayer.md](design/multiplayer.md) i [network-session.md](design/network-session.md) (gdzie mówi, że rozłączony gracz nie wraca, i opis snapshotu powrotu) zgodne z ADR-0047; tylko dokumenty | 400/80 | | | |
| 8.9a | 8.9 | Kontener zapisu v9: blok meczu sieciowego ([§9](design/mp-save-lobby.md#89a-container-v9)) | 1300/400 | | | |
| 8.9b | 8.9 | Host zapisuje mecz sieciowy do `SavesMP`, bez autozapisu w ticku 0 ([§9](design/mp-save-lobby.md#89b-host-saves-a-network-match)) | 1000/400 | | | |
| 8.9c1 | 8.9 | Tryb zapisu w lobby: protokół i pokój ([§9](design/mp-save-lobby.md#89c1-lobby-save-mode-wire-and-room)) | 900/500 | | | |
| 8.9c2 | 8.9 | Tryb zapisu w lobby: menu „Zapisana” i powłoka ([§9](design/mp-save-lobby.md#89c2-lobby-save-mode-menu-and-shell)) | 450/200 | | | |
| 8.9d | 8.9 | Start meczu z zapisu u hosta i gości ([§9](design/mp-save-lobby.md#89d-start-from-a-save)) | 1100/500 | | | |
| 8.9e1 | 8.9 | Głosowanie o powrót: liczenie u hosta i protokół ([§9](design/mp-save-lobby.md#89e1-vote-logic-and-wire)) | 1000/600 | | | |
| 8.9e2 | 8.9 | Przycisk głosowania i komunikaty 796–800 ([§9](design/mp-save-lobby.md#89e2-vote-ui-and-notices)) | 500/250 | | | |
| 8.9f | 8.9 | Powrót do lobby bez rozłączania graczy ([§9](design/mp-save-lobby.md#89f-return-keeping-the-peers)) | 450/200 | | | |
| 8.9g | 8.9 | Przegłosowany powrót zapisuje `paused` i otwiera go w lobby ([§9](design/mp-save-lobby.md#89g-vote-return-with-paused)) | 900/400 | | | |
| 8.9h | 8.9 | Zapisy gości, w tym po utracie hosta ([§9](design/mp-save-lobby.md#89h-guest-saves)) | 1000/400 | | | |
| 8.9i | 8.9 | Serwer dedykowany: `paused` z głosowania i powrót ([§9](design/mp-save-lobby.md#89i-dedicated-server)) | 800/400 | | | |
| 8.9j | 8.9 | Start bez nieobecnych zapisanych graczy (`sim`; najpierw badanie Remake i mapowanie w sesji Claude, inne narzędzie tu staje) ([§9](design/mp-save-lobby.md#89j-absent-saved-humans)) | ? | | | |
| 8.10p | 8.10 | Badanie i notatka projektowa czatu w meczu na bazie [ustaleń](recon/phase8-recon/chat-lobby-vs-match.md); ujście `MatchScreen::postPlayerNotice` staje się liniami czatu, co zdejmuje odstępstwo P1; wpisy P1–P7 i #98 w [deviations.md](design/deviations.md) (sesja Claude) | ? | | | |

Sesja 166: kolejność faz 6–12 przyjęta przez właściciela, do elastycznego dostosowania
([ADR-0034](decisions/0034-roadmap-to-1-0.md)); misje, kampanie i skrypty zdarzeń wstrzymane do fazy 12.

## Audyt

Ostatni audyt ryzyk: `8c044cfc` (16.12, po etapie 8.1, sesja 193; raporty w
[recon/phase8-audit-recon/](recon/phase8-audit-recon/)). Pokrył od `40e0da2b`, w krótkim zakresie wskazanym przez
właściciela: bramka tur, protokół i start ze snapshotu, stan `sim` i determinizm; poprawki A1–A3 scalone. Poza
zakresem: render, menu, UI lobby, fuzzing dekodera. Nieaudytowane od markera do `main` są rozłączenia, wykrywanie
rozjazdu, adaptacyjne D, pauza i prędkość, serwer dedykowany z paczką, ogłoszenia, lista, szczegóły i ping serwerów LAN oraz prędkości x1/x3/x6/x10.

Praca z innego narzędzia nad 8.8 i 8.9a–i, od commitu z ADR-0047 i ADR-0048 (sesja 200) do `main`, do przejrzenia w
sesji Claude przed 8.9j (wzorem [przeglądu 8.5e–8.6e](recon/phase8-audit-recon/ext-tool-review.md)).
