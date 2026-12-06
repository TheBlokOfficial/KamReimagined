# Status

Fazy, etapy i plasterki oraz kolejka prac; jedyne miejsce ze stanem realizacji. Rzeczy zauważone, ale niezaplanowane, są w [backlogu](backlog.md), decyzje w [rejestrze ADR-ów](decisions/README.md), odstępstwa i kierunki produktu w [deviations.md](design/deviations.md).

## Fazy

| Faza | Zakres | Status |
|---|---|---|
| 0–3 | Pierwszy obraz, świat z misji, wojsko, gospodarka | ☑ |
| 4: Pętla gry | Menu główne (lista map, wczytaj, opcje, wyjście), start misji z menu, cele misji z `.dat`, ekran zwycięstwa i porażki z powrotem do menu, menu pauzy z zapisem i wczytaniem, drzewo odblokowań budynków jako dane mapy, dźwięk | ☑ |
| 5: Przeciwnik | AI ([#10](design/deviations.md#d10), osobny ADR): jedno AI z mądrzejszą taktyką, postawa i harmonogram ataków z ustawień misji (w TSK i TPR z `SET_AI_*`); zdarzenia misji w deklaratywnym formacie, mgła wojny ([#12](design/deviations.md#d12)) | ◐ |
| 6: Kampania | Kampanie TSK i TPR: mapa kampanii, briefingi, postęp | ☐ |
| Dalej | Własny format mapy, edytor z generatorem map proceduralnych (na nich opiera się rozgrywka) i strategia AI do potyczek na nich, multiplayer, kiedyś czat głosowy | ☐ |

## Faza 5: etapy

| Etap | ADR | Plasterki (done/total) | Status |
|---|---|---|---|
| Mgła wojny | [0029](decisions/0029-fog-of-war.md) | 11/11 | ☑ |
| Minimapa | [0032](decisions/0032-minimap.md) | 9/9 | ☑ |
| Kampania (K1–K4) | brak | 4/4 | ☑ |
| Dokumentacja stanu podsystemów | brak | 0/8 | ☐ |
| Zdarzenia misji | [0031](decisions/0031-mission-events.md) | 5/10 | ◐ |
| AI przeciwnika | [0030](decisions/0030-enemy-ai.md) | 5/19 | ◐ |

## AI przeciwnika: plasterki

| # | Cel | Rozmiar | Status | Sesja | Audyt |
|---|---|---|---|---|---|
| S0a | Wspólna pętla komend dla `GameSession` i `ScenarioRun`, kontrolery po `tick()` | ~250 | ☑ | 154 | · |
| S0b | Szkielet modułu `ai`, `PlayerView`, stan kontrolerów w zapisie | ~300 | ☑ | 154 | · |
| S1a | Import `SET_AI_*`, pierwszy widoczny efekt: grupy AI idą na pozycje obronne | ~300 | ☑ | 155 | · |
| S1b | Reguła obsadzania pozycji, formacja, scenariusze `players[].ai.defence` | ~250 | ☑ | 156 | · |
| S2 | Odpowiedź na atak: `UnitAttacked`, zagrożenia, smycz i rezerwacja pozycji | ~300 | ☑ | 156 | · |
| S2d | Scenariusz rezerwacji pozycji odpowiadającego oddziału (brakuje po S2c) | ? | ☐ | | |
| S3f | Flaga wiedzy w `FogState` dla AI na TSK i TPR | ~50 | ☐ | | |
| S3 | Ataki: `SET_AI_ATTACK`, pula, odpalanie, wybór grup i celów | ~300 | ☐ | | |
| S4 | Koszary: import zapasów, wyposażanie, popyt, karmienie | ~300 | ☐ | | |
| S8t | Burmistrz: szkolenie i naprawy | ~250 | ☐ | | |
| S9 | Popyt na armię i zamówienia broni | ~150 | ☐ | | |
| S5 | T1, T4, T5: siła, odpowiedź proporcjonalna, wsparcie sąsiadów, `tactics.json` | ~200 | ☐ | | |
| S6 | T3: wieże i zagrożenie z dystansu | ~200 | ☐ | | |
| S7 | Mgła: atak czeka na znany cel, zdarzenia ataku przez mgłę | ~150 | ☐ | | |
| S8b | Reszta burmistrza: bramka `NO_BUILD`, planowanie dróg | ~100 | ☐ | | |
| S10 | Rdzeń miasta (bez `NO_BUILD`): pętla budowy, rada, rozmieszczanie | ~300 | ☐ | | |
| S11 | Złoto, żywność, uzbrojenie, pola, przepływ towarów magazynu | ~300 | ☐ | | |
| S12 | Wieże obserwacyjne i skróty dróg | ~200 | ☐ | | |

## Zdarzenia misji: plasterki

| # | Cel | Rozmiar | Status | Sesja | Audyt |
|---|---|---|---|---|---|
| E1 | Wspólny czytnik skryptów, plik zdarzeń v1, importer P6 | ~280 | ☑ | 154 | · |
| E2 | `EventState`, `message`, zapis, słownictwo scenariuszy | ~270 | ☑ | 154 | · |
| E3 | Stos komunikatów i okno, tekst LIBX, róg | ~250 | ☑ | 155 | · |
| E4 | Akcje oddziałów z `OrderSource::Mission`, importer P7, P8 | ~260 | ☑ | 155 | · |
| E4s | Spawn oddziału w TSK03 (spawn, potem marsz) | ? | odłożony | | |
| E5a | JSON `count`/`all`/`any`/`outcome`, importer P10 | ~150 | ☑ | 156 | · |
| E5b | `on attacked` z wiązaniem napastnika, importer P9 | ~150 | ☐ | | |
| E6 | `fogShare`, `coverFog`, `reveal`, `revealAroundOwn`, importer P4, P5 | ~250 | ☐ | | |
| E7 | Start `randomCondition` (P3) | ~120 | ☐ | | |
| E8 | `unitBlock` (P11), `setWareDistribution`, `setHouseAccept` (P2) | ~200 | ☐ | | |

## Dokumentacja stanu podsystemów: plasterki

| # | Cel | Rozmiar | Status | Sesja | Audyt |
|---|---|---|---|---|---|
| D1 | Indeks `docs/architecture/README.md`; ADR-y zamrożone (zmiana to nowy ADR albo linia „Changed by ADR-XXXX” na górze), szablon `0000` zgodny; `overview.md` aktualny | ? | ☐ | | |
| D2 | Zapis: jak działa teraz, jedna wersja (`sim.md` i ADR-0024 mówią 76, ADR-0029 83, kod 87 w `world_save.hpp:20`) | ? | ☐ | | |
| D3 | AI przeciwnika | ? | ☐ | | |
| D4 | Mgła i minimapa | ? | ☐ | | |
| D5 | Ekonomia | ? | ☐ | | |
| D6 | Walka i ruch | ? | ☐ | | |
| D7 | UI, menu, dźwięk | ? | ☐ | | |
| D8 | Treści i mapa: `content`, `game-map.md` uzgodniony z kodem | ? | ☐ | | |

## Kolejka

1. S2d
2. D1
3. D2 (przed S3f, który podbija wersję zapisu)
4. S3f
5. S3
6. S4
7. D3
8. E5b (równolegle z AI)
9. E6
10. E7
11. E8 (po plasterkach AI, które szkolą i budują)
12. D4–D8, po jednym podsystemie na sesję

## Audyt

Ostatni przegląd kodu: `627dc3c` (01.12, audyt fazy 4, raporty w historii gita). Nieaudytowane: wiersze oznaczone `·` oraz mgła, minimapa i reguły wierzchołka z sesji 142–151 (te etapy zamknięto bez osobnych wierszy); od markera ~14 tys. dodanych linii w `src` i `tests`. Kolejny audyt na koniec fazy 5.
