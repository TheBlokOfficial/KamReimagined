# 2026-10-24: sesja 34, tryb alternatywny v2, projekt

## Zakres

- W zakresie: zebrać od użytkownika pozostałe reguły do v2 („czego nie chcę”); research technik ruchu oddziału;
  poligon z oddziałem 10×10 i miarą miotania; notatka projektowa v2, design review, ADR-0013; wpis odstępstwa do
  `deviations.md`; lista wycinków implementacji w roadmapie.
- Poza zakresem: implementacja v2 (sesja 35); zmiany w trybie standard i alternative v1 (zamrożone); walka.

## Zrobione

- Reguły v2 od użytkownika: lista zamknięta, wymagania 6–9 (Decyzje użytkownika niżej).
- Research technik ruchu oddziału: [group-movement-algorithms.md](../../../research/tech-stack/group-movement-algorithms.md)
  (przydział wymiennych agentów, PIBT ze swapem, TSWAP, pole odległości, obcy). Pełnych tekstów źródeł nie otwarto
  (WebFetch: błąd DNS), wnioski własne oznaczone **[W]**.
- Poligon (`de2d7e9`): rozmiar 100 (10×10) i miary miotania `reversals`, `backSteps`, `idleTicks` na końcu CSV,
  1302 przebiegi, stare wiersze bez zmian; opis w [proving-ground.md](../../recon/movement-recon/reports/proving-ground.md).
  Punkt odniesienia (standard | alternative v1):

  | miara | standard | alternative v1 |
  |---|---|---|
  | `reversals` / `backSteps`, cała macierz | 16 327 / 21 879 | 13 200 / 10 453 |
  | B n=100 (8 przebiegów), suma `reversals` / `backSteps` | 550 / 714 | 242 / 167 |
  | C n=100 (45 przebiegów), suma `reversals` / `backSteps` | 3529 / 4397 | 1871 / 1248 |
  | `B-n100r10-turn180-formation` `orderDoneTick` | 868 | 351 |
  | `C-n100r10-back3-turn90` `orderDoneTick` | 1183 | 195 |

- Notatka projektowa [alt-movement-v2.md](../../../design/alt-movement-v2.md) (V1–V12), [design review](../../reviews/alt-movement-v2.md)
  (5 keep, 7 replace, Otwarte 1–4 rozstrzygnięte), [ADR-0013](../../../decisions/0013-flow-movement-mode.md) `Accepted`
  z poprawkami review R1–R10.
- Odstępstwo [#26](../../../design/deviations.md) (tryb `Flow`), wycinki F1–F8 w [roadmapie](../../../roadmap.md).

## Decyzje

- Baza sesji: gałąź `claude/busy-mccarthy-kddsj0` przesunięta fast-forwardem na `claude/eager-euler-h76b8j`
  (`bf0ea1b`, stan z sesji 33); wszystkie commity sesji wypchnięte na `claude/busy-mccarthy-kddsj0`.
- Nazwa trybu `Flow` (`--movement-mode flow`), trzecia wartość `MovementMode` obok zamrożonych `Standard`
  i `Alternative` — v2 żyje obok punktów odniesienia, dopóki się nie sprawdzi.
- Model v2 według ADR-0013: przydział węgierski raz na rozkaz dla każdego n, potem zamiany celów (TSWAP) przez
  permutację `members`; jedna trasa grupy, pole Dijkstry w korytarzu i mapy slotów w strefie dojścia jako pamięć
  podręczna poza stanem (epoka przechodności); faza kroków PIBT ze swapem w `updateGroups`; wobec obcych reguły
  `standard` — research i review wskazały tę kombinację jako jedyną spełniającą wymagania 1–9 przy koszcie
  niezależnym od dystansu.
- Wszystkie ustalenia review przyjęte (R1–R10), w tym domknięcie przybyłych kroków w fazie, żeby krok trwał
  10/14 ticków jak w innych trybach.
- ADR-0013 `Accepted` bez pytania użytkownika (kontrakt: decyzja architektoniczna po przeglądzie).
- Harness: `clang-format` tylko na zmienionych liniach `harness.cpp`, bez przeformatowania całego pliku.

## Decyzje użytkownika


- Reguły v2 uzupełniające wymagania 1–5 z sesji 33 (lista zamknięta, więcej reguł użytkownik nie ma):
  6. Członkowie oddziału mogą zamieniać się miejscami (kaflami) w trakcie ruchu.
  7. Przydział slotów jest dowolny: żołnierze są wymienni, liczy się tylko zajęcie szyku. Wyjątek: dowódca ma
     swój stały slot.
  8. Obrót o 180° przez „przelanie się” (każdy na dogodny slot, ostatni rząd staje się pierwszym) jest pożądany,
     bo szybszy niż zachowanie kolejności rzędów.
  9. Marsz jest swobodny i elastyczny: oddział nie musi trzymać szyku w drodze (może się rozciągnąć, np. na
     zwężeniu) i składa się w szyk dopiero na miejscu.
- Skutek dla szkicu z sesji 33: „kotwica szyku jedzie po trasie dowódcy” przestaje być wymogiem marszu. Szyk jest
  celem rozkazu, nie kształtem w drodze.
- Potwierdzenie modelu: sloty żołnierzy dynamiczne poza dowódcą, formowanie zamierzone przez grupę, bez chaosu reguł lokalnych.

## Otwarte

- Widoczny skutek zamiany celów: członek stojący już na slocie przesuwa się w głąb szyku, a przybyły zajmuje jego
  miejsce (ruch zawsze naprzód). Do oceny przez użytkownika w grze po F5.
- Gałąź z sesji 33–34 nie jest na `main`; pełny `check` na Windows/MinGW nieuruchomiony od sesji 33.
- Testy 1–3 w grze obok Remake'a r16397 (z sesji 33) niepowtórzone; po v2 tracą sens dla trybu `standard`.

## Następne sesje

1. **Tryb `Flow`, implementacja** (sesja 35, może zająć dwie): wycinki F1–F8 z [roadmapy](../../../roadmap.md) według
   [ADR-0013](../../../decisions/0013-flow-movement-mode.md). Start: ten raport, ADR-0013, tabela wycinków w roadmapie.
   Implementerzy czytają [review](../../reviews/alt-movement-v2.md) (R1–R10) tylko w zakresie swojego wycinka.
2. **Pomiar i ocena `Flow`**: F8, poligon względem v1 (cel w ADR-0013 pkt 14), potem gra obok Remake'a r16397.
   Decyzja użytkownika o usunięciu `Standard` i `Alternative`.
3. **Walka, część 2**: według [roadmapy](../../../roadmap.md), równolegle, jeśli wycinki nie dotykają ruchu.

## Następne briefy

### F1: tryb `Flow` w świecie i danych

```
Agent: stack:implementer, model opus
Goal: dodać tryb ruchu `Flow` (ADR-0013 pkt 1–3, 13) jako ustawienie meczu z parametrami w danych i nowymi polami
  stanu, bez zachowania ruchu (to F2+). Tryby Standard i Alternative bez zmian co do bajtu.
Read: docs/decisions/0013-flow-movement-mode.md (pkt 1–3, 13); src/sim/include/kr/sim/movement_mode.hpp;
  src/sim/src/group_order.cpp:154-161 (`groupRules`); src/sim/src/world.cpp:425-440 (`visitFields`, walidacja trybu);
  src/sim/include/kr/sim/world_save.hpp:20; tests/sim/world_save_test.cpp:160-175, 295-300 (`kSaveVersions`);
  src/data/include/kr/data/movement_rules.hpp:95-130; src/data/src/movement_rules.cpp:150-225 (`readAlternative`,
  wzór sekcji); assets_src/units/movement.json; src/game/src/application.cpp:110-140, 880-900 (status, `--movement-mode`);
  src/sim/include/kr/sim/group.hpp:20-80 i src/sim/include/kr/sim/unit.hpp:205-240 (`Group::visit`, `MemberOrderTask::visit`).
Constraints: kontrakt .claude/project.md (Kod, Testy, DoD). Sekcja `flow` z kluczami i wartościami z ADR-0013 pkt 3,
  wszystkie wymagane; `groupRules()` w `Flow`: elementy alternative wyłączone, `orderDoneEvery` z `flow`. Pola stanu
  z pkt 13 z `visit` i zerowaniem przy ponownym użyciu slotu puli; wersja zapisu +1. Gałąź feat/sim-flow-mode.
  Środowisko Linux: build i testy jak w raporcie sesji 33 (Decyzje: `-Werror`, `ctest -E kr_core_tests`, zależności
  przez FETCHCONTENT_SOURCE_DIR_* z clone'ów w scratchpadzie). ≤ ~150 linii produkcyjnych.
Done when: build bez ostrzeżeń, szybki zestaw przechodzi; test: zapis-odczyt-hash świata w `Flow`; parser odrzuca
  brak klucza w `flow`; `--movement-mode flow` przyjmowany.
```

### F2: wejście rozkazu `Flow`

```
Agent: stack:implementer, model opus (po F1)
Goal: rozkazy grupy w `Flow` przechodzą jedną procedurą (ADR-0013 pkt 4, 5, 11): szyk docelowy, przydział węgierski
  dla każdego n z `next`, trasa grupy w stanie `Group`, przeliczenie przy zmianie składu, bez `takeMemberOrder`.
Read: docs/decisions/0013-flow-movement-mode.md (pkt 4, 5, 11); docs/archive/reviews/alt-movement-v2.md (V3, V9, R4);
  src/sim/src/group_order.cpp:163-530 (`orderGroupWalk`, `orderGroupFormation`, `issueGroupWalk`:281-, przydział:324,
  `orderMember`, `takeMemberOrder`, `updateGroups`:454); src/sim/src/group_lanes.cpp (trasa grupy v1, wzór).
Constraints: jak F1; ≤ ~120 linii; członkowie po F2 jeszcze stoją (ruch to F3–F4), test tylko przydziału i trasy.
Done when: test przelania przy obrocie 180° (tylny rząd dostaje przód), dowódca na slocie 0, trasa zapisana i odtworzona
  po wczytaniu.
```

## Stan

- gałąź: `claude/busy-mccarthy-kddsj0` (wypchnięta) = `claude/eager-euler-h76b8j` + sesja 34; niezacommitowanych
  zmian brak.
- checks: kod `src/` bez zmian w tej sesji; harness zbudowany na Linuxie (Release), macierz 1302 przebiegów bez
  `NONDETERMINISTIC`; pełny `check` na Windows nieuruchomiony.
