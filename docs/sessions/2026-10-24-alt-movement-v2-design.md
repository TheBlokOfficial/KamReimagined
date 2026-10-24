# 2026-10-24: sesja 34, tryb alternatywny v2, projekt

## Zakres

- W zakresie: zebrać od użytkownika pozostałe reguły do v2 („czego nie chcę”); research technik ruchu oddziału;
  poligon z oddziałem 10×10 i miarą miotania; notatka projektowa v2, design review, ADR-0013; wpis odstępstwa do
  `deviations.md`; lista wycinków implementacji w roadmapie.
- Poza zakresem: implementacja v2 (sesja 35); zmiany w trybie standard i alternative v1 (zamrożone); walka.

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

## Log decyzji

- Baza sesji: gałąź `claude/busy-mccarthy-kddsj0` przesunięta fast-forwardem na `claude/eager-euler-h76b8j`
  (`bf0ea1b`, raport sesji 33), bo tam jest stan z sesji 33; push na `claude/busy-mccarthy-kddsj0`.

- Poligon (`de2d7e9`): rozmiar 100 (10×10) i miary miotania `reversals`, `backSteps`, `idleTicks` na końcu CSV;
  1302 przebiegi, stare wiersze bez zmian. Punkt odniesienia dla v2 (standard | alternative v1), sumy całej macierzy
  `reversals/backSteps/idleTicks`: 16327/21879/1519870 | 13200/10453/1418935; n=100 B+C `orderDoneTick` suma
  w `bc100_table.md` (scratchpad). Najgorsze n=100: `B-turn180-formation` 868 | 351, `C-back3-turn90` 1183 | 195.
  Bez przeformatowania całego `harness.cpp` (clang-format tylko na zmienionych liniach).

## Odłożone
