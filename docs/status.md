# Status

Fazy, etapy i plasterki; jedyne miejsce ze stanem realizacji. Rzeczy zauważone, ale niezaplanowane, są w
[backlogu](backlog.md), decyzje w [rejestrze ADR-ów](decisions/README.md), odstępstwa i kierunki produktu w
[deviations.md](design/deviations.md).

## Fazy

Wersja po zamknięciu fazy według [ADR-0036](decisions/0036-version-numbering-to-1-0.md); obecna 0.2.1.

| Faza | Zakres | Status | Wersja |
|---|---|:---:|:---:|
| 0–3 | Pierwszy obraz, świat z misji, wojsko, gospodarka | ✓ | |
| 4: Pętla gry | Menu główne, start misji z menu, cele misji, ekran zwycięstwa i porażki, menu pauzy z zapisem i wczytaniem, odblokowania budynków, dźwięk | ✓ | |
| 5: Przeciwnik | AI ([#10](design/deviations.md#d10)), zdarzenia misji w deklaratywnym formacie, mgła wojny ([#12](design/deviations.md#d12)); AI i zdarzenia wstrzymane do fazy 12 | ✓ | |
| 6: Fundament | Paczka ZIP, przełącznik dojrzałości, audyt ryzyk, dokumentacja wiedzy, importer zasobów etap 1 | ✓ | 0.2 |
| 7: Pętla meczu | Host w procesie gry, lobby, zwycięstwo, wyniki, rewanż (bez sieci) | w toku | 0.3 |
| 8: Multiplayer | Lockstep na LAN/IP przez ENet, serwer dedykowany z logami, wykrywanie rozjazdu, powrót do gry, powtórki | | 0.4 |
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

## Faza 7: etapy

| Etap | ADR | Plasterki | Status |
|---|---|:---:|:---:|
| Pętla meczu ([projekt](design/multiplayer.md)) | [0041](decisions/0041-match-loop-and-multiplayer.md) | 20/34 | w toku |

## Plasterki

Kolejka: sesja bierze pierwszy niezrobiony. Zrobiony plasterek od razu wychodzi z tabeli (historia w gicie,
zakres audytu w `## Audyt`). Rozmiar `czytanie/pisanie` wpisuje mapowanie; `?` to plasterek niezmapowany.

| # | Etap | Cel | Rozmiar | Status | Sesja | Audyt |
|---|---|---|:---:|:---:|:---:|:---:|
| 7.3a | Faza 7 | `net`: wiadomości i transport loopback ([mapa](recon/net-recon/7.3-map.md)) | 490/350 | | | |
| 7.3c | Faza 7 | Widoki oczekujących komend czytają zakres kolejki; może iść równolegle z 7.3a ([mapa](recon/net-recon/7.3-map.md)) | 750/120 | | | |
| 7.3b | Faza 7 | Harmonogram `host` i sprawdzenie bez grafiki: każdy scenariusz daje ten sam hasz przez hosta; opus, ciasno ([mapa](recon/net-recon/7.3-map.md)) | 800/470 | | | |
| 7.3d | Faza 7 | Gra przechodzi na intencje, D = 1, klucz komendy `tickCount()+D-1`, intencje w drodze wpisywane do kolejki świata przy zapisie (format zapisu bez zmian); opus; w grze ma działać jak dotąd ([mapa](recon/net-recon/7.3-map.md)) | 900/235 | | | |
| 7.3e | Faza 7 | Stan lobby (gracze, ustawienia, czat) przez hosta, Start uruchamia mecz; testowy gość tylko w buildzie deweloperskim, jeśli mapowanie pokaże, że jest tani (wtedy 9a/9b sprawdzalne w fazie 7, inaczej w fazie 8) | ? | | | |
| 7.1b-9a | Faza 7 | Menu gracza w lobby; wyciszenie zapisane, filtr czatu z 7.3 (L6; [mapa](recon/mp-menu-recon/7.1b-9-map.md); po 7.3, żeby było widoczne) | 1000/215 | | | |
| 7.1b-9b | Faza 7 | Pobieranie mapy: przycisk i pasek kilobajtów jak w Remake (L6; [mapa](recon/mp-menu-recon/7.1b-9-map.md); po 7.3, żeby było widoczne) | 800/170 | | | |
| 7.4 | Faza 7 | Zestaw kontrolerów AI przenosi się do hosta; `content` traci link do `ai` | ? | | | |
| 7.5 | Faza 7 | Wspólna pauza, prędkość i wstrzymanie po wyniku jako żądania do hosta | ? | | | |
| 7.6 | Faza 7 | Drużyny, kolory, losowe lokacje, gotowość w stanie lobby | ? | | | |
| 7.7 | Faza 7 | `Viewpoint` zamiast `localHand`; oglądanie po porażce | ? | | | |
| 7.8 | Faza 7 | Sprawdzanie celów czeka, aż każda ręka postawi pierwszy magazyn (Remake); scenariusz | ? | | | |
| 7.9 | Faza 7 | Koniec meczu w formie MP; powrót do lobby zachowuje sloty z nowym seedem | ? | | | |
| 7.10 | Faza 7 | Host bez grafiki (`server` bez sieci): długi bieg determinizmu, logi, hasz co 10 ticków | ? | | | |

Sesja 166: kolejność faz 6–12 przyjęta przez właściciela, do elastycznego dostosowania
([ADR-0034](decisions/0034-roadmap-to-1-0.md)); misje, kampanie i skrypty zdarzeń wstrzymane do fazy 12.

## Audyt

Ostatni audyt ryzyk: `35e12fc3` (07.12, AU, sesja 167; raporty w historii gita, katalog `recon/au-audit-recon/`).
Pokrył od `627dc3c`: stan `sim` w zapisie i haszu, zagrożenia determinizmu w `sim`, `ai`, `content` i `data`, parsery
danych, długi bieg misji z AI, zdarzeniami i mgłą dynamiczną z zapisem w połowie. Poza zakresem z założenia: render,
menu i UI. Przegląd determinizmu nie przeczytał dokładnie plików bez trafień wyszukiwania. Nieaudytowane: wszystko od
markera do `main`. Przed fazą 8 (lockstep) audyt ryzyk od markera (właściciel zgodził się 10.12).
