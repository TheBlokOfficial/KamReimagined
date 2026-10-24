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

## Odłożone
