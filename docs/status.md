# Status

Fazy, etapy i plasterki; jedyne miejsce ze stanem realizacji. Rzeczy zauważone, ale niezaplanowane, są w
[backlogu](backlog.md), decyzje w [rejestrze ADR-ów](decisions/README.md), odstępstwa i kierunki produktu w
[deviations.md](design/deviations.md).

## Fazy

| Faza | Zakres | Status |
|---|---|:---:|
| 0–3 | Pierwszy obraz, świat z misji, wojsko, gospodarka | ✓ |
| 4: Pętla gry | Menu główne, start misji z menu, cele misji, ekran zwycięstwa i porażki, menu pauzy z zapisem i wczytaniem, odblokowania budynków, dźwięk | ✓ |
| 5: Przeciwnik | AI ([#10](design/deviations.md#d10)), zdarzenia misji w deklaratywnym formacie, mgła wojny ([#12](design/deviations.md#d12)) | w toku |
| 6: Kampania | Kampanie TSK i TPR: mapa kampanii, briefingi, postęp | |
| Dalej | Własny format mapy, edytor z generatorem map, strategia AI do potyczek, multiplayer, czat głosowy | |

## Faza 5: etapy

| Etap | ADR | Plasterki | Status |
|---|---|:---:|:---:|
| Mgła wojny | [0029](decisions/0029-fog-of-war.md) | 11/11 | ✓ |
| Minimapa | [0032](decisions/0032-minimap.md) | 9/9 | ✓ |
| Kampania (K1–K4) | | 4/4 | ✓ |
| AI przeciwnika | [0030](decisions/0030-enemy-ai.md) | 5/9 | w toku |
| Zdarzenia misji | [0031](decisions/0031-mission-events.md) | 5/10 | w toku |
| Dokumentacja stanu podsystemów | | 0/8 | |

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
| BR | Backlog | Przegląd backlogu (58 pozycji, limit ~40): każda pozycja zaplanuj, zostaw albo usuń; decyzje właściciela | — | ✓ | 159 | |
| S2d | AI | Scenariusz rezerwacji pozycji odpowiadającego oddziału (brakuje po S2c) | 250/45 | ✓ | 159 | · |
| B-022a | Kampania | Id kampanii i misji w zapisie (kontener v5): wczytana misja po zwycięstwie odblokowuje następną | 120/45 | ✓ | 160 | · |
| B-022d | Kampania | Briefing na własnym strumieniu: muzyka wycisza się 2 s, briefing startuje w połowie, potem muzyka wraca na tym samym utworze | 373/100 | ✓ | 160 | · |
| B-022c | Kampania | Szare zaznaczenie listy bez fokusu, nagłówek wyników `RESULTS_X_PADDING` 62→50 | 60/20 | ✓ | 160 | · |
| B-022b | Kampania | Widżet memo w `ui` dla opisu kampanii (samo przewijanie, bez zaznaczania tekstu: wpis w deviations.md) | 400/140 | ✓ | 160 | · |
| B-026 | Zapis | Zapis w tym samym ticku co `destroyHouse` (przed sprzątaniem) nie wczytuje się; znalezione przy teście 14a | 0/20 | ✓ | 160 | · |
| DC | Organizacja | Porządki w dokumentach sterujących projektu i silnika ([decyzje](sessions/2026-12-06-docs-cleanup.md)) | — | ✓ | 161 | |
| T1 | Narzędzia | Odejście od CLion: wygodne, szybkie komendy w terminalu do budowania, uruchamiania i testów; README opisuje nowy sposób | ? | | | |
| B-039 | Ekonomia | Komunikat o głodnym oddziale (tekst 180) w oknie komunikatów z E3: co 10 ticków na grupę, potem co 2400, gdy członek < 360 bez zamówienia jedzenia ([badanie](research/kam-remake/economy-g4-warrior-food.md)) | ? | | | |
| B-057 | UI | Ekran ładowania przy starcie (zaakceptowany w sesji 138): najpierw wpis w deviations.md; okno przed parsowaniem, parsowanie w wątku, upload na GPU porcjami z pompowaniem zdarzeń | ? | | | |
| D1 | Dokumentacja | Indeks `docs/architecture/README.md`; ADR-y zamrożone (zmiana to nowy ADR albo linia „Changed by ADR-XXXX”), szablon `0000`; `overview.md` aktualny | ? | | | |
| D2 | Dokumentacja | Zapis: jak działa teraz, jedna wersja (`sim.md` i ADR-0024: 76, ADR-0029: 83, kod: 87 w `world_save.hpp:20`); przed S3f, który ją podbija | ? | | | |
| S3f | AI | Flaga wiedzy w `FogState` dla AI na TSK i TPR | ~50 | | | |
| S3 | AI | Ataki: `SET_AI_ATTACK`, pula, odpalanie, wybór grup i celów | ~300 | | | |
| S4 | AI | Koszary: import zapasów, wyposażanie, popyt, karmienie | ~300 | | | |
| D3 | Dokumentacja | AI przeciwnika | ? | | | |
| E5b | Zdarzenia | `on attacked` z wiązaniem napastnika, importer P9 (może iść równolegle z AI) | ~150 | | | |
| E6 | Zdarzenia | `fogShare`, `coverFog`, `reveal`, `revealAroundOwn`, importer P4, P5 | ~250 | | | |
| E7 | Zdarzenia | Start `randomCondition` (P3) | ~120 | | | |
| E8 | Zdarzenia | `unitBlock` (P11), `setWareDistribution`, `setHouseAccept` (P2); po plasterkach AI, które szkolą i budują | ~200 | | | |
| D4 | Dokumentacja | Mgła i minimapa | ? | | | |
| D5 | Dokumentacja | Ekonomia | ? | | | |
| D6 | Dokumentacja | Walka i ruch | ? | | | |
| D7 | Dokumentacja | UI, menu, dźwięk | ? | | | |
| D8 | Dokumentacja | Treści i mapa: `content`, `game-map.md` uzgodniony z kodem | ? | | | |
| E4s | Zdarzenia | Spawn oddziału w TSK03 (spawn, potem marsz) | ? | odłożony | | |

Po S4 AI idzie w stronę docelowego AI ([#10](design/deviations.md#d10)): S8t, S9, S5–S7, S8b, S10–S12 z
[ADR-0030](decisions/0030-enemy-ai.md) to wzorzec zachowania, nie plasterki; wejdą tu po projekcie docelowego AI.

## Audyt

Ostatni przegląd kodu: `627dc3c` (01.12, audyt fazy 4, raporty w historii gita). Nieaudytowane: wiersze z `·` oraz
mgła, minimapa i reguły wierzchołka z sesji 142–151; od markera ~14 tys. dodanych linii w `src` i `tests`. Kolejny
audyt na koniec fazy 5.
