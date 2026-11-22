# 2026-10-21: sesja 17 — W7: komendy rozkazów grupy

## Zakres

Według [raportu sesji 16](2026-10-21-merge-interp-w6.md), „Następne sesje” pkt 2. Wybrany mały wycinek, bo budżet był
mały:

- W7: komendy `OrderGroupWalk`, `OrderGroupHalt`, `OrderGroupFormation` w `sim::Command`, kodek komend, ręka nadawcy
  i jej kontroler, `OrderSource` wyprowadzany z kontrolera, bramka `acceptsGroupOrder`, puste `combatHooks`; testy
  T15, T16.

Poza zakresem: W8, długi z roadmapy pkt 3, komendy z UI (zaznaczanie), ustawianie kontrolerów rąk z misji w `game`.

## Zrobione

- **W7 scalone** (`55fd6d2`) według [ADR-0009](../../../decisions/0009-movement.md) pkt 6–7 i
  [przeglądu ruchu](../../reviews/movement.md) §8, §9.3:
  - **Komendy i kolejka.** Trzy komendy rozkazów grupy są dopisane do `Command`. Kolejka przechowuje
    `IssuedCommand{hand, command}`, nowe jest `World::enqueue(hand, command)`.
  - **Walidacja komendy.** Grupa musi żyć, ręka nadawcy musi być właścicielem grupy, kafel musi leżeć na mapie
    i bramka musi przepuścić rozkaz. Odrzucona komenda nic nie zmienia.
  - **Kontroler ręki.** `HandController` (`Human`/`Ai`) jest stanem świata: wchodzi do zapisu i hasha. Ustawia go
    `setHandController`, a `orderSourceOf` wyprowadza z niego `OrderSource`.
  - **Bramka rozkazów.** `GroupOrderContext` i `acceptsGroupOrder` mają reguły z §8.1. `World::groupOrderContext`
    bierze `ranged` z `groupType` w danych.
  - **Kodek komend.** `encodeCommands` i `decodeCommands`: najpierw u32 z liczbą komend, potem dla każdej u8 ręki,
    u8 alternatywy i pola. Zniekształcone wejście jest odrzucane.
  - **Haki walki.** Puste haki: `checkForFight` co `fightCheckEvery` ticków od `bornTick` oraz `checkForEnemy` członka
    co 6 ticków, gdy akcję można przerwać (zablokowanego `Stay` nie można).
  - **Pliki.** `src/sim/include/kr/sim/{command,command_codec,group_order_gate,world}.hpp`,
    `src/sim/src/{command_codec,group_order_gate,group_order,unit_walk,world}.cpp`,
    `tests/sim/{command_codec,group_order}_test.cpp`.
- Testy: T15 (pełna tabela bramki), komendy od właściciela i odrzucone (inna ręka, brak ręki, nieistniejąca grupa,
  kafel poza mapą → hash bez zmian), kontrolery w zapisie i hashu, T16 (powtórzenie i zamiana rąk dają identyczny
  przebieg). Test-writer nie znalazł defektów.
- Pełny `check` przed merge: 470/470, z testami `[slow]`.

## Decyzje

- Wybrany W7 zamiast W8, bo przy 16% budżetu potrzebny był jeden mały wycinek `sim`.
- **Ręka nadawcy.** Obok `enqueue(command)` (edycja terenu, bez ręki) jest `enqueue(hand, command)`. Rozkaz bez ręki
  albo od ręki, która nie jest właścicielem grupy, jest odrzucany. Nadawcę zna transport (lockstep), nie pole komendy:
  w MP nie ufamy klientowi (§8.1).
- **Kontroler ręki.** Kontroler jest stanem świata w zapisie i hashu, domyślnie `Human`. Format zapisu świata zmienił
  się bez wersjonowania, co przyjęto, bo zapisanych gier jeszcze nie ma.
- **Okres kontroli wroga.** Okres 6 jest stałą w kodzie (`kEnemyCheckEvery`, `unit_walk.cpp`). Do `movement.json`
  przeniesie go ADR walki.
- **Uwagi z code review.** Przyjęte 2 z 3. Zablokowany `Stay` nie jest przerywalny. Rezerwacja w dekoderze jest
  ograniczona przez minimalny rozmiar komendy (10 B). Do tego wyrównany komentarz w `world.hpp`. Trzecia uwaga (faza
  `% 6`) odłożona do ADR-u walki, bo hak jest pusty. Poprawki obejrzane w diffie.

## Decyzje użytkownika

- Brak w tej sesji.

## Otwarte

- **Faza kontroli wroga.** `checkForEnemy` liczy fazę od globalnego ticku (`m_tick % 6`). W Remake'u jest to
  `fTicker mod 6` ([group-orders.md](../../../research/kam-remake/group-orders.md):174). Jeśli `fTicker` jest liczony per
  wojownik od narodzin, ADR walki potrzebuje ticku narodzin jednostki w zapisie. Sprawdzić przed ADR-em walki.
- **Ustawianie kontrolerów.** `game` jeszcze nie ustawia kontrolerów rąk, wszystkie są `Human`. Trzeba je ustawić przy
  imporcie misji, gdy dojdzie AI.
- **Martwa grupa w testach.** Testy nie mają publicznego sposobu na zabicie grupy. Przypadek „martwa grupa” używa
  nieistniejącego id.
- **Stan z sesji 16.** Bez zmian: zatory grup w kampanii czekają na W8, a ocena wizualna W3 i marszu należy do
  użytkownika.

## Następne sesje

1. **W8: mijanie i spychanie**: grupy z kampanii dochodzą do celu; podnieść liczby ukończonych rozkazów w teście
   kampanii. Podzielić na wycinki ≤ ~600 linii przed startem. Start: [roadmapa](../../../roadmap.md) pkt 4 (tabela W),
   [przegląd ruchu](../../reviews/movement.md) §5, [ADR-0009](../../../decisions/0009-movement.md),
   [raport sesji 16](2026-10-21-merge-interp-w6.md) „Otwarte”.
2. **Długi:** roadmapa pkt 3. Wersjonowanie zapisu świata jest pilniejsze, bo W7 zmienił format. Do tego
   przyspieszenie testów kampanii, usunięcie `chore/static-runtime`, starych gałęzi `worktree-agent-*` i katalogu
   `build/tests-w7`.
3. **Wygładzanie animacji** (roadmapa pkt 4) po W8.
4. **Płoty pól i winnic**: mały wycinek renderu i importu `GUI.rxx`. Start: [roadmapa](../../../roadmap.md) pkt 6.
   Pomysł „wojsko w dowolnym budynku” jest w pkt 7.

## Stan

- `main`: `55fd6d2` + ten raport i roadmapa, nie wypchnięte. Testy: 470/470 (pełny `check` na gałęzi W7 przed merge,
  `main` bez innych zmian).
- Gałąź `feat/movement-w7` usunięta po merge. Zostają gałęzie lokalne `chore/static-runtime` i `worktree-agent-*`.
