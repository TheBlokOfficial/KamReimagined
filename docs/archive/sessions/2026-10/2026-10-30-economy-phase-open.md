# 2026-10-30: sesja 55, zamknięcie fazy 2, otwarcie fazy 3 (Gospodarka)

## Zakres

- W zakresie: zamknięcie fazy 2 w roadmapie (decyzja użytkownika), otwarte sprawy fazy 2 do backlogu; ADR kształtu
  trasy A* (brief z sesji 54); otwarcie fazy 3: inwentaryzacja gospodarki w Remake'u i w naszym kodzie, plan sektorów
  fazy 3, research pierwszej pętli G1.
- Poza zakresem: implementacja gospodarki, poprawki ruchu (czekanie za kolegami), sesja przeglądowa, M4.

## Zrobione

- Faza 2 zakończona, faza 3 w toku; otwarte sprawy wojska w [roadmapie](../../../roadmap.md), Backlog → „Wojsko: otwarte po
  fazie 2”.
- [ADR-0014](../../../decisions/0014-astar-route-shape.md) (Accepted): kształt trasy A* jak w Remake'u; ADR-0009 pkt 8
  oznaczony jako zastąpiony, ADR-0011 pkt 13 poprawiony. `2f86d19`.
- Inwentaryzacje: [remake-inventory.md](../../recon/economy-recon/remake-inventory.md) (12 podsystemów S1–S12, 25
  wycinków researchu E1–E25, pierwsza pętla) i [code-inventory.md](../../recon/economy-recon/code-inventory.md) (co
  istnieje, punkty rozszerzeń `path:linie`, luki i ryzyka).
- Sektory fazy 3 G1–G5 w roadmapie (sekcja „Faza 3: sektory”).
- Research G1, 13 raportów `docs/research/kam-remake/economy-*.md` (E1–E11, E17, E18), wpisane w
  [indeks](../../../research/kam-remake/README.md). `df679eb`.

## Log decyzji

- Otwarte sprawy fazy 2 (czekanie za kolegami, strzelanie przy odwrocie, odstępstwa szturmu, M4, sesja przeglądowa,
  porządki) przeniesione z Kolejki do Backlogu → Wojsko; sesja przeglądowa tylko na zlecenie użytkownika.
- Otwarcie fazy 3 od inwentaryzacji (Remake + nasz kod, dwa równoległe wycinki researchera), bo zakres gospodarki jest
  za duży na plan sektorów bez mapy źródeł.
- ADR-0014 bez design review: dokumentuje implementację zatwierdzoną w grze (sesja 54), brief z raportu sesji 54.
  `unitPenalty` i `lane` w `pathfinder.cpp` są sprzed sesji 54 (revert cofnął tylko dane i omijanie); bez zmian.
- Faza 3 w sektorach G1–G5; G1 = pierwsza pętla drwal → tartak → magazyn z tragarzem, domy gotowe z misji, budowa
  dopiero w G2 — najkrótsza droga do widocznej gospodarki. Kolejność G2–G5 to propozycja do zmiany przez użytkownika.
- Research G1 w 13 równoległych wycinkach, każdy jeden zakres źródła; indeks README uzupełnia orkiestrator na końcu.
- `economy-trees.md` ma 12,5 KB (limit ~10 KB) — zostaje bez przycinania; pozostałe raporty 7,9–10,8 KB.

## Decyzje użytkownika

- Faza 2 zakończona, faza 3 (Gospodarka) otwarta.
- Takt logistyki tragarzy niezależny od liczby graczy: odstępstwo #31, przyjęte bez przeglądu (wariant architekta).

## Otwarte

Pytania do notatek projektowych G1 (z researchu):

- Takt logistyki: rozstrzygnięty, [odstępstwo #31](../../../design/deviations.md) (logistyka w każdym ticku, przeliczana
  po zmianie; budżet na tick dopiero po pomiarze).
- Dane domów: Remake bierze wejścia/wyjścia i odblokowania z tabeli w kodzie `HOUSE_DAT_X` (E1), nie z `houses.dat`,
  który czyta nasz importer — sprawdzić zgodność albo przenieść tabelę do `assets_src`. Liczby kosztów, `ResProductionX`
  i `WorkerRest`: tekstowy eksport `D:\Gry\KaM Remake Beta r16397\Export\houses.dat.csv`.
- Dom zamknięty dla pracownika (`IsClosedForWorker`, E4/E5) to funkcja Remake'a — czy była w oryginale KaM; jeśli nie,
  decyzja użytkownika jak przy odstępstwach.
- Pułapki Remake'a do nieprzenoszenia, jeśli gracz ich nie widzi: `PickOrder` zmniejsza `WareOrder` przed walidacją
  planu pracy (E6); podwójne `AbandonDelivery`, gdy brak magazynu (E11).
- Liczby z `unit.dat` niepotwierdzone (czas wejścia/wyjścia z domu ~10 ticków, klatki animacji pracy) — E4, E11.
- Walka a cywile: `UnitKind::Warrior` w `group_combat.cpp:25`, `combat_detect.cpp:148`, `combat_fight.cpp:102`;
  `checkForEnemy` biegnie dla każdej jednostki — sprawdzić przed implementacją G1 (brief niżej).
- Import ikon towarów (351–378, plik `.rx` do ustalenia) — przy panelu domu G1.
- Z sesji 54: wojsko czeka za kolegami, rozłam przy górze, strzelcy po śmierci celu — Backlog → Wojsko.

## Następne sesje

1. **Notatki projektowe G1 i design review**: dwie notatki (orkiestrator): produkcja
   (`docs/design/economy-g1-production.md`: E1, E3, E4, E5, E6, E7, E17) i logistyka
   (`docs/design/economy-g1-logistics.md`: E2, E8, E9, E10, E11, E18), z rozstrzygnięciem pytań z „Otwarte”; potem
   `reviewer` per notatka i ADR gospodarki G1. Czytać: ten raport, [code-inventory.md](../../recon/economy-recon/code-inventory.md),
   raporty `economy-*.md` (sekcje „Dla projektu” i tabele Observable).
2. **G1: mapa kodu i lista wycinków implementacji** w roadmapie (Kolejka pkt 2), po ADR-ze.
3. **Research G2** (budowa, E12–E15 z [remake-inventory.md](../../recon/economy-recon/remake-inventory.md) §3), gdy G1
   jest w implementacji.
4. Wojsko (Backlog), sesja przeglądowa `c45fb84..main`, push — na zlecenie użytkownika.

## Następne briefy

### Walka a cywile

```
Agent: stack:researcher, model sonnet
Goal: przed gospodarką G1 ustalić, czy nasz kod walki może zaatakować lub obsłużyć cywila (tragarz, drwal) jak
  wojownika albo się na nim wywrócić; wynik idzie do notatki projektowej G1.
Read: src/sim/src/group_combat.cpp (okolice :25), src/sim/src/combat_detect.cpp (okolice :148),
  src/sim/src/combat_fight.cpp (okolice :102) — zakresy ±40 linii; docs/archive/recon/economy-recon/code-inventory.md §3
Size: 1 pytanie, reading ≈ 10k, expected peak ≈ 30k
Constraints: tylko odczyt; zakresy linii, nie całe pliki; zachowanie Remake'a wobec cywili tylko z
  docs/research/kam-remake/combat-warrior.md (bez kodu Remake'a)
Done when: odpowiedź: które ścieżki walki obejmują cywila (wykrywanie, cel, obrażenia, śmierć), gdzie założenie
  „tylko wojownik” jest twarde, co trzeba zmienić dla G1 (path:line)
Return: format protokołu, ≤200 słów, bez pliku
```

## Stan

- gałąź: `main`, czysto po commicie raportu; 15 commitów przed `origin/main` (bez push).
- testy: bez zmian w kodzie w tej sesji; ostatni szybki zestaw 787/787 (sesja 54).
- bez przeglądu: `c45fb84..main`, 161 plików, +9043/−6163 linii (ta sesja: tylko dokumenty).
