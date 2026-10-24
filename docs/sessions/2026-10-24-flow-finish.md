# 2026-10-24: sesja 37, tryb `Flow`, F6, F8 i pomiar

## Zakres

- W zakresie: F6 (obcy) według briefu z [raportu sesji 36](2026-10-24-flow-swap-done.md), F8 (harness
  `--movement-mode flow`, scenariusze z ADR-0013 pkt 14) i pomiar względem v1. Tanio: sektor nie jest priorytetem.
- Poza zakresem: usunięcie `Standard`/`Alternative` (decyzja użytkownika po grze obok Remake'a), walka.

## Zrobione

- **F8, harness** (`7e7ff0b`, scalenie `2ecdf95`): `--movement-mode flow`, `--flow-scenarios` (X-lone10, X-headon,
  X-narrow, X-rot90/180-n100, zapis z domem w korytarzu), kolumna `stalls`, budowanie na Windows `build.ps1`.
  `docs/design/movement-recon/harness/`.
- **F6, obcy** (`5c98324`, `f88ee1f`, scalenie `8a7a6a2`): wobec obcego wymiana, pchnięcie albo czekanie; po
  `strangerWaitTicks` objazd wielocelową Dijkstrą z limitem `detourNodeLimit`; członek spoza korytarza dochodzi do
  niego od razu; wiersze 5–7 `interact` pominięte dla `kFlow`; `checkFlowOrderDone` pomija nie-`isAlive`. Czeka
  i omija także członek planowany jako popychany (przód kolumny), co usunęło zakleszczenie dwóch oddziałów czołem
  w czoło. ADR-0013 pkt 6 i 10 doprecyzowane. `src/sim/src/flow_phase.cpp`, `unit_walk.cpp`, `unit_interaction.cpp`,
  `tests/sim/flow_stranger_test.cpp`. Pełny `ctest` na Windows 764/764.
- **Pomiar** ([proving-ground.md](../design/movement-recon/reports/proving-ground.md), sekcja „Flow (F1–F7, sesja 37)”,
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
- **Niezależna propozycja algorytmu** ([group-movement-proposal.md](../design/movement-recon/group-movement-proposal.md),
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

## Otwarte

- Pomiar w `proving-ground.md` jest sprzed poprawek F6; nowe wyniki pełnej macierzy:
  `%TEMP%\claude\...\scratchpad\measure\fix-final-all\baseline.csv` (ulotne). Do powtórzenia w wycinku strojenia.
- D i H: 14 przebiegów kończy z członkiem na osiągalnym slocie poza slotem (alternative 0).
- Test objazdu przy drugim obcym sprawdza tylko nowy objazd, nie dojście (stop po `stallTicks` przychodzi wcześniej).
- Wyścig po przekątnej z review F4 zostaje: poprawka wymaga zmiany ADR-0013 pkt 8 (wejście w wierzchołek w fazie).
- Build Release (GCC 15) pada na fałszywych ostrzeżeniach `-Werror` w `flow_phase.cpp` (array-bounds,
  stringop-overflow); Debug czysty. Harness buduje się z `-O1`.
- `opposite()` w trzech kopiach (z sesji 36).

## Następne sesje

1. **Test użytkownika**: gra z `--movement-mode flow` obok Remake'a r16397. Wynik decyduje: wycinek strojenia (2),
   zostawienie `Flow` jak jest albo usunięcie `Standard`/`Alternative`.
2. **Strojenie `Flow`, T1** (gdy cofanie razi): koszt przydziału = kwadrat drogi po polu, zamiana celów zamiast pchnięcia
   między swoimi według TSWAP. Brief niżej.
3. **Walka, część 2**: według [roadmapy](../roadmap.md).

## Następne briefy

### T1: kwadrat drogi i TSWAP

```
Agent: stack:implementer, model opus
Goal: tryb `flow2` obok `Flow` (wspólny kod, przełączniki zamiast kopii), który zmniejsza cofanie (`backSteps`,
  `reversals`) do celu ADR-0013 pkt 14 i usuwa kaskady pchnięć widoczne w teście użytkownika: przydział slotów
  z kosztem kwadratu drogi po polu, zamiana celów ze swoim zamiast pchnięcia PIBT według TSWAP, dowódca zamienia się
  kaflami z napotkanym swoim zamiast go pchać.
Read: docs/design/movement-recon/group-movement-proposal.md (całość, ~12 KB); docs/decisions/0013-flow-movement-mode.md
  pkt 5, 8, 9; src/sim/src/flow_phase.cpp (całość); przydział węgierski w src/sim/src/group_order.cpp (Grep
  `hungarian`); docs/design/movement-recon/reports/proving-ground.md sekcja „Flow (F1–F7, sesja 37)”.
Constraints: kontrakt; `Standard`/`Alternative` bez zmian co do bajtu; zamiana celów tylko ze swoim stojącym na slocie
  albo w wykrytym cyklu czekających (bez oscylacji), dowódca ze stałym slotem pcha jak dziś; obcy (F6) bez zmian;
  koszt kwadratowy w int64 bez przepełnienia; ADR-0013 pkt 5 i 9 doprecyzować; ≤ ~200 linii produkcyjnych.
Done when: build bez ostrzeżeń, pełny zestaw przechodzi; harness (`build.ps1`, `--movement-mode flow
  --flow-scenarios`) przed i po: B+C n = 100 — `reversals` i `backSteps` co najmniej o połowę mniejsze niż alternative,
  suma `orderDoneTick` nie większa, 0 timeoutów; X-headon i X-rot90/180 nie gorsze; wyniki dopisane do proving-ground.md.
```

## Stan

- gałąź: `main` = F8 (`2ecdf95`) + F6 z poprawkami i pomiarem (`8a7a6a2`) + ten raport; niewypchnięte. Gałęzie
  `feat/tools-harness-flow` i `feat/sim-flow-stranger` scalone, lokalne.
- checks: Windows/MinGW Debug, pełny `ctest` 764/764 na `f88ee1f` (gałąź F6 ze scalonym `main`); scalenie do `main`
  bez konfliktów.
