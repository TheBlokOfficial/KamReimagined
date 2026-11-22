# 2026-10-24: sesja 37, tryb `Flow`, F6, F8 i pomiar

## Zakres

- W zakresie: F6 (obcy) według briefu z [raportu sesji 36](2026-10-24-flow-swap-done.md), F8 (harness
  `--movement-mode flow`, scenariusze z ADR-0013 pkt 14) i pomiar względem v1. Tanio: sektor nie jest priorytetem.
- Poza zakresem: usunięcie `Standard`/`Alternative` (decyzja użytkownika po grze obok Remake'a), walka.

## Zrobione

- **F8, harness** (`7e7ff0b`, scalenie `2ecdf95`): `--movement-mode flow`, `--flow-scenarios` (X-lone10, X-headon,
  X-narrow, X-rot90/180-n100, zapis z domem w korytarzu), kolumna `stalls`, budowanie na Windows `build.ps1`.
  `docs/archive/recon/movement-recon/harness/`.
- **F6, obcy** (`5c98324`, `f88ee1f`, scalenie `8a7a6a2`): wobec obcego wymiana, pchnięcie albo czekanie; po
  `strangerWaitTicks` objazd wielocelową Dijkstrą z limitem `detourNodeLimit`; członek spoza korytarza dochodzi do
  niego od razu; wiersze 5–7 `interact` pominięte dla `kFlow`; `checkFlowOrderDone` pomija nie-`isAlive`. Czeka
  i omija także członek planowany jako popychany (przód kolumny), co usunęło zakleszczenie dwóch oddziałów czołem
  w czoło. ADR-0013 pkt 6 i 10 doprecyzowane. `src/sim/src/flow_phase.cpp`, `unit_walk.cpp`, `unit_interaction.cpp`,
  `tests/sim/flow_stranger_test.cpp`. Pełny `ctest` na Windows 764/764.
- **Pomiar** ([proving-ground.md](../../recon/movement-recon/reports/proving-ground.md), sekcja „Flow (F1–F7, sesja 37)”,
  sprzed poprawek F6). Rodziny B i C, n = 100, flow wobec alternative:

  | Kryterium pkt 14 | flow / alternative | Spełnione |
  |---|---|---|
  | suma `orderDoneTick` | 14403 / 14349 (+0,4%) | nie, o włos |
  | `reversals` | −38,6% (cel −50%) | nie |
  | `backSteps` | +152% | nie |
  | timeouty, zatrzymania pkt 12 | 0 / 0 | tak |
  | `idleTicks` (poza kryteriami) | −66% | — |

  Scenariusze dodatkowe X-lone10, zapis z domem, X-narrow, X-rot90/180: tak. Po poprawkach F6 X-headon kończy się
  w 540 tickach (jak alternative), H-n30r10-twogroups-gap1 w 1983 (alternative 1296, wcześniej timeout); w całej
  macierzy 0 timeoutów.
- **Niezależna propozycja algorytmu** ([group-movement-proposal.md](../../recon/movement-recon/group-movement-proposal.md),
  po angielsku): agent opus odcięty od repo, tylko abstrakcja problemu. Przydział z kosztem kwadratu drogi po polu
  (CAPT/SCRAM) i krokowanie TSWAP (zamiana celów ze swoim stojącym na slocie, rotacja celów w cyklu czekających)
  zamiast PIBT; reszta (pole, mapy slotów, obcy, monitor postępu) jak we `Flow`.

## Decyzje

- deviation: pipeline (test-writer) — F6: testy pisze implementer (Done when wymienia cztery), jak w sesji 36;
  polecenie użytkownika, by domknąć tanio.
- deviation: model reviewera — review F6 na sonnet zamiast domyślnego; koszt.
- deviation: code review F8 pominięte — narzędzie pomiarowe w `docs/`, nie kod gry; diff obejrzany przez orkiestratora.
- F6 i F8 równolegle w osobnych worktree; `main` scalony do gałęzi F6, by review i pomiar szły równolegle na niej.
- Review F6 (sonnet): bez blockerów i defektów determinizmu, `Standard`/`Alternative` nietknięte; drobne ustalenia
  (wygaśnięcie objazdu przy drugim obcym, skala celu Dijkstry dla `cutOff`, stracony tick, A* w ADR-ze, dwie luki
  testów) poprawione.
- Poprawki F6 przez implementera opus (nie sonnet z kontraktu): zator czołowy z pomiaru wymagał diagnozy mechaniki.
  Przyczyna: korzeniem PIBT jest tył kolumny, przód planowany jako popychany stał bez `waitOn`, więc obcy nie widział
  jego zamiaru i `tryExchange` nie zachodził. Zegar czekania uwzględnia też tick wejścia obcego z innej grupy `Flow`
  (bez nowego stanu) — wydłużyło H-twogroups z 1725 do 1983, ale chroni wymianę czołową.
- deviation: język dokumentów — propozycja algorytmu zostaje po angielsku jako zewnętrzny materiał wejściowy;
  tłumaczenie nic nie wnosi.

## Decyzje użytkownika

- Po poprawkach F6 scalenie i zamknięcie sektora `Flow` mimo niespełnionych kryteriów pkt 14; dalej decyduje test
  użytkownika w grze, bez wycinka strojenia w tej sesji.
- Kierunek strojenia (pomysły użytkownika): zamiana celów zamiast pchnięcia między swoimi (żołnierze grupy są wymienni)
  i zajmowanie najpierw najdalszych slotów. Potwierdzone przez niezależną propozycję (TSWAP, koszt kwadratowy).

## Test użytkownika (po zamknięciu sesji)

- `Flow` szybszy od trybu `standard` (Remake) we wszystkich sprawdzonych sytuacjach.
- Nienaturalne kaskady: jeden żołnierz, przechodząc, przesuwa naraz rząd 4–5 swoich o kafel (do tyłu albo w bok).
  Pchnięcia PIBT między swoimi — dokładnie to, co T1 usuwa (zamiana celów zamiast pchnięcia).
- Obrót o 180°: szyk gotowy, ale dowódca idzie kolumną na front i każdy napotkany żołnierz schodzi mu z drogi,
  pchając kolejnych; bałagan znika po ~2 s, ale wygląda źle. Dowódca ma stały slot, więc potrzebuje zamiany kafli
  (krok wymiany) z napotkanym swoim zamiast pchnięcia.
- Prośba użytkownika: T1 jako osobny tryb (`flow2`) obok `Flow`, żeby móc porównywać oba, bez dużej ilości kodu.

## Dogrywka: `flow2` (po teście, na prośbę użytkownika)

- T1a (`6b0d2e8` na `feat/sim-flow2-mode`): `MovementMode::Flow2` + `isFlowMode`, CLI, harness, README, zapis; 765/765.
  Koszt przydziału już jest kwadratowy we wszystkich trybach (`formation_assignment.cpp:60-65`, Round(Sqr(10·octile))
  jak w Remake'u), więc tej zmiany nie ma. Decyzja: T1 = sam TSWAP; drogowy koszt per slot (Dijkstra na slot poza
  strefą) za drogi wobec zysku.
- T1b (opus, ten sam worktree): TSWAP i wymiana kafli dowódcy pod warunkiem `Flow2`.
- Błąd z gry (screen użytkownika): żołnierze idą bokiem wzdłuż szyku do linii ostatniego rzędu i dopiero wracają.
  Przyczyna (zwiad sonnet, z kodu): poza strefą dojścia (`formationMargin` 2) kandydaci kroku sortowani tylko po polu
  wieloźródłowym (odległość do najbliższego celu szyku, `flow_field.cpp:152`, `flow_phase.cpp:207-213, 294`), więc
  członek schodzi do najbliższego rogu szyku, a dopiero w strefie mapa slotu go zawraca. Poprawka po T1b, w obu
  trybach: poza pokryciem mapy slotu pierwszy klucz = odległość oktylna do własnego slotu (`orderTile`), drugi = pole;
  warunek `value < member.value` zostaje (pole maleje, bez cykli).
- T1b (`5540a21`, partial, ~110k kontekstu ponad budżet 90k): TSWAP w `flow2` (zamiana celów ze stojącym na celu,
  czekanie zamiast pchnięcia, rotacja cyklu po łańcuchu `wanted` ≤ 32 ogniw, wymiana kafli dowódcy, ADR-0013 pkt 15);
  767/767. Odstępstwa: kafel zwalniany w tej samej fazie zajmowany tick później; dodana wymiana swojego z dowódcą
  stojącym na celu (inaczej korytarz się blokuje). Brak testów obrotu 180° i cyklu (świata z cyklem nie udało się
  zbudować). Ryzyko: wymiana dowódcy ze swoim może oscylować w zatorze. W głównym checkoucie zostawił nieśledzoną
  kopię `flow_phase.cpp` jako `tests/sim/flow2_tswap_test.cpp` — usunięta.
- Poprawka prowadzenia polem + test obrotu 180° (`8756018`, sonnet): sortowanie kandydatów poza mapą slotu po
  odległości oktylnej do `orderTile`, potem pole; 769/769. Objawu nie odtworzono w testach (blok, kolumna z boku, rząd);
  w zatłoczonym obrocie 90° flow2 lepiej (46→32 kroków ponad prostą), flow gorzej (42→51). Decyzja użytkownika:
  bez testu regresji, sprawdzi w grze.
- Pomiar `flow2` (`2c45c43`, sekcja „flow2 (TSWAP, sesja 37)” w proving-ground.md), B+C n = 100 wobec alternative:
  suma `orderDoneTick` −12,6%, `reversals` −97%, `backSteps` −90%, 0 timeoutów — tak; zatrzymania 2 (C turn180) — nie.
  W całej macierzy 31 zatrzymań (flow i v1: 24; nowe głównie back3 z obrotem 90/180°). `idleTicks` ×1,9 wobec flow.
  Wspólna poprawka prowadzenia polem poprawiła też `flow`: czas 11946, `reversals` 810 (kryteria tak), `backSteps`
  wciąż +43% wobec v1.
- Review gałęzi `flow2` (sonnet): bez blockerów; rotacja cyklu, zamiana celów, determinizm i zapis poprawne. Drobne:
  `tswapStep` ignoruje `back` i strażników `value`/`noReturnTicks` przy wymianie z dowódcą → możliwe wahanie dowódca–swój
  (`flow_phase.cpp:242-245, 365-374`); cykl liczy każdego `Unplanned` jako czekającego, `wanted` nie zna sortowania
  oktylnego (`:400-440`); brak testów `rotateCycle` i wymian z dowódcą. Poprawki razem z ustaleniem diagnozy przesunięcia
  do przodu (screen 2), jeden implementer na gałąź.
- Diagnoza marszu do przodu (screen 2, sonnet, probe w scratchpadzie): odtworzone na `main` — blok 4×10, rozkaz o K
  kafli na S lub W: przy K=8 na S 26/40 członków zawraca (bokiem do kolumny brzegowej i z powrotem), K=12 na W 40/40.
  Przyczyna ta sama co wyżej (pole wieloźródłowe poza mapą slotu); przydział nie przetasowuje (0 poza indeksem).
  Na gałęzi `flow` czysto (dokładnie K kroków), `flow2` łagodny narzut (+1 krok, po przekątnej 10/40 o 1–2 kroki,
  rozkazy łańcuchowe 81 zamiast 48 ticków) — przyczyna niebadana. Gracz testował build `main` bez poprawki.
- Poprawki review (`1e81683`, sonnet): `back` w `tswapStep` (bez wahania dowódca–swój), `wanted()` sortuje jak `plan`
  (wspólne `offSlotMap`, `slotDistance`), `waiterAt` liczy czekającego tylko bez wolnego lepszego kafla; testy
  regresji bloku 4×10 (S 8, W 12) i dowódcy zablokowanego przez swojego; 771/771. Diff obejrzany. Test regresji ma
  zmierzone luzy: `flow` W 12 — 11 kroków zwiększa odległość (do +6 na członka), `flow2` S 8 — jeden członek +3
  (rozbieżne z probe'em, który dla gałęzi pokazał 0/40). Test rotacji cyklu pominięty (przydział nie krzyżuje celów).
- Scalenie `feat/sim-flow2-mode` do `main` (`0dfd244`, baza = `main`, bez konfliktów); build `main` dla testu gracza.

## Otwarte

- Pomiar `flow` w `proving-ground.md` (sekcja „Flow”) jest sprzed poprawek F6 i prowadzenia polem; aktualne liczby obu
  trybów w sekcji „flow2 (TSWAP, sesja 37)”.
- `flow2`: 2 zatrzymania w B+C n = 100 (C-n100r10-fwd3-turn180, C-n100r10-side8-turn180), w całej macierzy 31
  (flow i v1: 24), głównie przestawienia back3 z obrotem 90/180°; `idleTicks` ×1,9 wobec `flow`; narzut +1–3 kroków
  po przekątnej i w marszu prosto (test regresji ma luz +3).
- `flow` W 12 (blok 4×10): 11 kroków zwiększa odległość do slotu (test ma luz +6); probe pokazał 0/40 — rozbieżność
  do wyjaśnienia, jeśli gracz to zobaczy.
- Rotacja celów w cyklu (`rotateCycle`) bez testu: przydział nie daje skrzyżowanych celów, świata z cyklem nie zbudowano.
- D i H: przebiegi kończące z członkiem na osiągalnym slocie poza slotem (alternative 0).
- Test objazdu przy drugim obcym sprawdza tylko nowy objazd, nie dojście (stop po `stallTicks` przychodzi wcześniej).
- Wyścig po przekątnej z review F4 zostaje: poprawka wymaga zmiany ADR-0013 pkt 8 (wejście w wierzchołek w fazie).
- Build Release (GCC 15) pada na fałszywych ostrzeżeniach `-Werror` w `flow_phase.cpp` (array-bounds,
  stringop-overflow); Debug czysty. Harness buduje się z `-O1`.
- `opposite()` w trzech kopiach (z sesji 36).

- Test gracza `flow2` po scaleniu (screeny w rozmowie, nie w repo), diagnoza dopiero w następnej sesji:
  - **Hardlock na starcie:** dowódca stoi tuż przed swoim slotem, swój stoi pod nim, nikt się nie rusza i nie
    zamienia. Podejrzenie: strażnik `!back` z poprawki `1e81683` w `tswapStep` (`flow_phase.cpp`, wymiany z dowódcą)
    blokuje wymianę na zawsze, gdy jedyny kafel do celu to kafel z ostatniego kroku; albo `walksOn(j)` prawdziwe
    dla swojego, który i tak nie ruszy.
  - **Marsz kilka kafli do przodu:** tylne rzędy obchodzą blok bokami i stają w kolumnach po obu stronach. Podejrzenie:
    odstępstwo T1b od reguły 3 (członek wchodzi na gorszy od najlepszego wolny kafel zamiast czekać na swojego, który
    idzie) razem z kluczem oktylnym; TSWAP każe czekać.
  - Obserwacja gracza z Remake'a: przednie rzędy ruszają minimalnie wcześniej, więc tylne wchodzą na zwalniane kafle
    płynnie, bez zatrzymania. Kandydat na poprawkę: start rozłożony po głębokości w kierunku marszu (przód pierwszy)
    albo wejście za swoim na kafel zwalniany w tym samym kierunku (dziś T1b zajmuje go tick później — stop-and-go).
    Przed implementacją sprawdzić w researchu Remake'a, skąd bierze się to opóźnienie i ile wynosi (Observable).
  - Pytanie gracza: czy zamiany celów nie nałożyć na `standard` zamiast budować na `Flow`. Kwadratowy koszt przydziału
    `standard` już ma (Remake). Brakuje tylko reguły: zamiast pchnąć swojego stojącego na slocie, zamienić z nim cele
    (obaj liczą trasę od nowa). Tani eksperyment: tryb `standard2` = `standard` + ta reguła w `interact`, ~50 linii,
    porównanie w grze z `flow2`. Ryzyko z sesji 33: zmiany reguł lokalnych `standard` dawały wyniki niestabilne.
  - Gracz: w grze `standard` (Remake) remisuje albo wygrywa z `flow2` (wbrew pomiarowi harnessu, gdzie `flow2` jest
    o 12,6% szybszy od v1 — harness porównywał z `alternative`, nie ze `standard`). `flow` był szybszy od `standard`.
    Kierunek: `standard2` jako główny kandydat.
  - `standard2` (`91515dd` na `main`, opus): `tradeTargetsWithStanding` w `unit_interaction.cpp`, wołane z `tryPush`
    tylko w `Standard2` — idący (nie pchany, nie dowódca) zamienia się slotem i `orderTile`/`exact` ze stojącym na swoim
    slocie członkiem tej grupy; obaj `pending = Walk`, trasy z `takeMemberOrder`. deviation (decyzja użytkownika): bez
    testów, bez `ctest`, bez review; tylko build. Brak w harnessie. Do następnej sesji: testy i review, jeśli tryb
    zostaje.

- **Wynik gracza:** `standard2` najlepszy ze wszystkich trybów (`alternative`, v2, `flow`, `flow2`) i lepszy od
  `standard` (Remake). Mała reguła na wiernej mechanice wygrała z ~10 sesjami własnych systemów ruchu.

- Pełny `ctest` na `main` po `standard2`: 770/771; padał tylko test zapisu z bajtem „nieznanego trybu” 4, który jest
  teraz `Standard2` — poprawiony na 5 (`world_save_test.cpp`), test przechodzi.
- **Decyzja użytkownika (koniec sesji):** gracz używa `standard2` na co dzień i sprawdza jego niezawodność. Pozostałe
  tryby na razie bez zmian. Później: zarchiwizować je za specjalną opcją albo usunąć, jeśli ich kod będzie przeszkadzał
  w utrzymaniu. Utwardzenie `standard2` nie jest pilne; następna sesja wraca do walki.

## Następne sesje

0. **Walka, część 2** według [roadmapy](../../../roadmap.md) — następna sesja.
0b. **`standard2`, gdy gracz potwierdzi niezawodność** (bez terminu): testy reguły zamiany slotu (zamiana ze stojącym
   na slocie, brak wahania, dowódca pcha, obcy bez zmian, zapis-odczyt-hash), review, `standard2` w harnessie
   i pomiar wobec `standard`, wpis do [deviations.md](../../../design/deviations.md); potem decyzja użytkownika o trybie
   domyślnym i archiwizacji albo usunięciu `alternative`, `flow`, `flow2`. Punkty 1–2 niżej mają sens tylko, jeśli Flow
   zostaje.
   Usterki `standard2` zgłoszone przez gracza (do tego samego wycinka):
   - **Rozdzielanie się grupy przy omijaniu przeszkody** (np. góry): część idzie lewą stroną, część prawą. W `alternative`
     i `Flow` załatane wspólną trasą grupy (ADR-0012, ADR-0013 pkt 5–6); `standard2` liczy trasę każdemu osobno.
     Kandydat: członkowie trzymają się korytarza trasy dowódcy, jak w `alternative`.
   - **Dowódca psuje płynność:** w walce o kolejny kafel zostaje w tyle, potem przepycha się przez grupę na front.
     Kandydat: pierwszeństwo dowódcy (swoi zawsze ustępują mu kafla i wymiany, dowódca nie czeka na swoich), może też
     start dowódcy przed resztą.

1. **Test gracza `flow` wobec `flow2`** (`--movement-mode flow` / `flow2`, build `main`): czy znikły kaskady pchnięć,
   przepychanie dowódcy przy obrocie 180° i zbaczanie do ostatniego rzędu. Wynik decyduje o wyborze jednego trybu
   i usunięciu pozostałych (`Standard`, `Alternative`, przegrany z pary Flow) — decyzja użytkownika.
2. **Domknięcie wybranego trybu** (jeśli test pokaże usterki): zatrzymania `flow2` przy obrocie 180° z przestawieniem
   do tyłu, narzut kroków; dane w sekcji „flow2” proving-ground.md i w Otwartych.
3. **Walka, część 2**: według [roadmapy](../../../roadmap.md).

## Następne briefy

Brak: następny wycinek zależy od testu gracza.

## Stan

- gałąź: `main` = F8, F6 (`8a7a6a2`), `flow2` z poprawkami (`0dfd244`), `standard2` (`91515dd`), poprawka testu
  zapisu + ten raport; niewypchnięte. Gałęzie
  `feat/tools-harness-flow`, `feat/sim-flow-stranger`, `feat/sim-flow2-mode` scalone, lokalne.
- checks: Windows/MinGW Debug, pełny `ctest` 771/771 na `1e81683` (baza = `main`, scalenie bez konfliktów); build
  `main` po scaleniu bez ostrzeżeń.
