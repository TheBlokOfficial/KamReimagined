# 2026-10-28: sesja 46, walka, część 7

## Zakres

- W zakresie: mapy kodu C6 i C7a (briefy z [raportu sesji 44](2026-10-27-combat-impl-6.md)), potem implementacja
  C6 i C7a równolegle (wersje zapisu: C6 v13, C7a v14, jeśli zmieniają zapis); C8b, jeśli starczy sesji.
- Poza zakresem: poprawki po przeglądzie (brief w [raporcie sesji 45](2026-10-27-combat-review.md)), `standard2`,
  porządki worktree.

## Log decyzji

- Numer sesji 46: raport przeglądu z 2026-10-27 ma już numer 45.
- Brief mapy C6 rozszerzony o dwa punkty z raportu 45 („Odłożone”): zmiana celu w `FightAction` bez `attackingUnit`
  i wezwania ofiary; brak bramki `¬inFight` przy kontroli co 6 ticków.
- Wersje zapisu: C7a v13 (mapa C7a gotowa pierwsza), C6 v14, jeśli zmienia układ; drugi scalany przelicza wiersz
  odcisków.
- C7a: nazwa `OrderGroupAttackUnit` z ADR-u pkt 15; `orderTileSet` i `orderFacing` dodane od razu z `targetUnit`,
  `targetGroup`, `followTicker` — jeden bump zapisu.
- C7a: grupy dystansowe odrzucają komendę do C7b — bez tego łucznicy szliby wręcz.
- C7a: `AttackUnit` traktowany jak `WalkTo` w porównaniach Flow, pasów i wymiany (`isMarchOrder`) — grupa melee
  maszeruje w szyku do celu; wyjątki implementer zgłasza.
- C6 według mapy: C6a (cykl dystansowy, bez zapisu) równolegle z C7a-1; C6b (`lastShotTick`, przeładowanie, v14)
  i C6c (`endFight → faceDir`, bramka `¬inFight`) jednym wycinkiem po C6a — te same pliki.
- C6: zmiana celu w `FightAction` bez `attackingUnit` i wezwania ofiary zostaje — research opisuje tylko
  `OnPickedFight`, `Locked`, `delay = -1`. Pęd w `AbandonWalkAction` zostaje 0 (research: tylko marsz i szturm).
- C6: wyjątek `faceDir == dirNA` w S9 przesunięty do C10 (test C10a), bo wymaga nowej wartości kierunku.
- C7a podzielone: C7a-1 (komenda, pola, zapis, rozkaz, Halt) teraz; C7a-2 (faza 4a, śledzenie celu) po scaleniu C7a-1.

## Odłożone
