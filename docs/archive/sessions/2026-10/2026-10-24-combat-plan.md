# 2026-10-24: sesja 28 — plan sektora walki

## Zakres

Według [raportu sesji 27](2026-10-23-ui-closures.md), „Następne sesje” pkt 1: pierwsza z dwóch sesji wycinka
z ADR-em. Research Remake'a → notatka → design review → ADR walki `Accepted` → wycinki implementacji w roadmapie.

- W zakresie: rozkaz ataku (jednostka, dom), wejście w walkę i wyjście z niej, walka wręcz, strzelcy i pociski, HP
  i śmierć, śledzenie celu i `AbandonWalk`, szturm, wymagania walki wobec panelu oddziału.
- Poza zakresem: implementacja (sesja 29, potwierdzone przez użytkownika), AI przeciwnika, mgła wojny.

## Zrobione

- **Research Remake'a** (`2242584`): [combat-fight.md](../../../research/kam-remake/combat-fight.md) (starcie, obrażenia,
  HP, śmierć), [combat-warrior.md](../../../research/kam-remake/combat-warrior.md) (wykrywanie, wybór celu, miękkie reguły
  M1–M11), [combat-group.md](../../../research/kam-remake/combat-group.md) (oddział, atak, szturm),
  [combat-projectiles.md](../../../research/kam-remake/combat-projectiles.md),
  [combat-house-attack.md](../../../research/kam-remake/combat-house-attack.md); wpisy w README katalogu.
- **Notatka projektowa** [combat.md](../../../design/combat.md): elementy E1–E16, testy C1–C78, miękkie reguły S1–S23,
  `combat.json`, kandydaci K1–K11.
- **Design review** w trzech częściach: [stan, RNG, pociski](../../reviews/combat-state.md),
  [pojedynczy wojownik](../../reviews/combat-fighter.md), [oddział, rozkazy, dom](../../reviews/combat-group.md).
- **[ADR-0011](../../../decisions/0011-combat.md) `Accepted`** (`83ca2ba`): 18 punktów, zmiany w ADR-0002/0007/0008/0009/0010,
  domyślne decyzje do czasu researchu (Konsekwencje). Odstępstwa #17–#24 w [deviations.md](../../../design/deviations.md).
- **Roadmapa**: sekcja „Następna sesja (29)” — research R1–R4 i wycinki C0a–C12b (≤ ~300 linii), ścieżka krytyczna.
- **Kontrakt**, Pipeline → Rozmiar briefów: limity researchu (obszar pytań, ~300–500 linii źródła, raport ≤ ~10 KB),
  podział dokumentów z wejściem > ~50k tokenów, implementacja ≤ ~300 linii.

## Log decyzji

- Research w czterech wycinkach: statystyki walki już wczytuje `data::readUnitDat` ze `statPatches`, więc
  `KM_ResUnits.pas` tylko przez Grep w wycinku akcji walki; szturm i śmierć dołączone do wycinków grupy i akcji.
  Połączenie pocisków z atakiem domu okazało się błędem (189k tokenów).
- Changelog kopii: sekcja `r_____` to linie 17–22, bez wpisów o walce; wpisy o walce od linii 24 należą do r16397, więc
  kod `c24539f` jest dla walki wzorcem.
- deviation: notatkę projektową pisze orkiestrator — szkic napisał `doc-writer` (opus) z pięciu raportów (~137 KB),
  orkiestrator nadał 11 założeń i ocenił wynik. Koszt mimo to 250k tokenów.
- Design review w trzech równoległych częściach, każda tylko na swoich zakresach linii notatki (90–100k tokenów każda).
- Wszystkie werdykty `replace` i poprawki `keep*` przyjęte (m.in. `max(def + shield, 1)` w obrażeniach pocisku,
  osobna faza regeneracji, `startTick` śmierci, `mayAutoEngage` jako jedyne miejsce odstępstwa „wyjście z wymuszonej
  walki”, `lastEvents()` tylko dla prezentacji, `Stay(max(N,1))` i zablokowane postoje przy domu, zdrowie rynku
  w `houses.json`, `Halt` w ataku, Hungarian dla łuczników).
- Q1 śmierć od T+1; Q2 faza `(tick + slot) mod 6` (samo `bornTick` zsynchronizowałoby jednostki misji); łuk pocisku
  w stanie; `fullyRevealed` = prawda do ADR-u mgły.
- Domyślne wartości `doc-writer`a w ADR-ze przyjęte: `heightScale = 0,03`, zdarzenie #17 z dźwiękiem `sfxCantPlace`,
  #19 marsz na kafel w odległości 4–10,99, #20 w fazie 6 ticków, #22 pole `Group::pruneGrace`.
- Wycinki z notatki (C0–C12, do ~480 linii) podzielone w roadmapie na 23 wycinki ≤ ~300 linii.

## Decyzje użytkownika

- Wycinki agentów po 150–250k tokenów są za duże: dzielić drobniej (kontrakt zaktualizowany).
- Wady projektu oryginału poprawiamy od razu jako odstępstwa: #17 (K1) sygnał przy cichym porzuceniu ataku przez
  łuczników, #18 (K2) ponowienie ataku domu, #19 (K3) strzelec za blisko domu cofa się, #20 (K6) zmiana celu z cywila
  na wojownika, #21 (K7) dokładna predykcja po przekątnej, #22 (K8) napastnicy przez jeden okres, #23 (K9) zwierzęta
  i zwłoki nie pochłaniają pocisków, #24 (K10) licznik procarza, warunkowo.
- Jak r16397: friendly fire (mechanika ceniona; wzmocnienie to pomysł na później) i nieprzerywalny szturm (zamierzony).
  Wyjście z wymuszonej walki zostaje kandydatem.
- Implementacja w następnej sesji.

## Otwarte

- **Ruina zniszczonego domu — czeka na użytkownika.** ADR-0011 (Konsekwencje) przyjmuje tymczasową lukę: dom znika
  bez ruiny i ognia do ADR-u domów. Alternatywa: sama ruina już w sektorze walki (dopisać do C8b).
- Pytania research/pomiar z ADR-0011, Konsekwencje (tabela) — R1–R4 w roadmapie, `Count(Work)` w C3a.
- Z sesji 27, bez zmian: [overview.md](../../../architecture/overview.md) „148 map, warstwy przejść ma 5” kontra ADR-0006;
  `units/unreferenced/<id>` kontra research; pusty katalog `.claude/worktrees/agent-ab900baebc1f29e3e` do ręcznego
  usunięcia.

## Następne sesje

1. **Implementacja walki, część 1**: research R1–R4, wycinki C0a–C2b według [roadmapy](../../../roadmap.md), „Następna sesja
   (29)”. Najpierw zapytać o ruinę, jeśli użytkownik nie odpowiedział. Czytać: roadmapa (sekcja 29), briefy niżej.
2. Kolejne części walki: C3a–C12b (~2–3 sesje).
3. Tryby okna i skala UI (#16) — backlog, niski priorytet.

## Następne briefy

Na starcie równolegle: R1–R4 (szablon jak R1, pytania i cele z tabeli roadmapy; każdy osobny raport
`docs/research/kam-remake/combat-<temat>.md` ≤ ~8 KB, README dopisuje orkiestrator) i C0a.

### R1: sojusze w skrypcie misji

```
Agent: stack:researcher, model sonnet
Goal: jak misja r16397 ustala sojusze rąk (komenda skryptu, domyślne relacje, symetria) — przed wycinkiem C0b.
Read: D:\Projekty\kam_remake_ref\src\scripting\ lub src\mission\ — Grep `ALLIANCE|SET_ALLIANCE|Alliances` (czytać
      tylko trafione procedury); docs/research/kam-remake/README.md (format); docs/decisions/0011-combat.md:47-51.
Constraints: kontrakt, Rules → Research Remake'a; jeden obszar pytań, ≤ ~500 linii źródła; raport ≤ ~8 KB; README
      nie edytować (zwrócić wiersz); kopia Remake'a tylko do odczytu.
Done when: docs/research/kam-remake/combat-alliances.md: składnia komendy, parametry, domyślna relacja rąk bez
      komendy, symetria, ręka natury i zwierzęta; liczby z map kampanii, jeśli łatwo dostępne.
```

### C0a: dane walki

```
Agent: stack:implementer, model sonnet
Goal: plik `assets_src/units/combat.json` i `data::readCombatRules` z walidacją zakresów; definicje typów jednostek
      uzupełnione o cechy walki (dystansowy, konny, `Count` animacji Work/Die z `unit.dat`); `maxHealth` domów,
      z kosztami rynku w `houses.json` (rynek nie ma rekordu w `houses.dat`).
Read: docs/decisions/0011-combat.md:121-132 (pkt 13), 168-171 (pkt 17); docs/design/combat.md:494-512 (§5 dane);
      docs/archive/reviews/combat-state.md (Grep `§5`); wzór: src/data/include/kr/data/movement_rules.hpp,
      src/data/src/movement_rules.cpp, assets_src/units/movement.json; src/data/include/kr/data/{unit_types,unit_dat,
      house_types}.hpp; assets_src/houses/houses.json.
Constraints: kontrakt (Kod, Testy, Verification); tylko moduł `data`, `assets_src` i testy `tests/data/`; bez `sim`;
      ≤ ~300 linii produkcyjnych; gałąź `feat/combat-data`; testy parsera i walidacji, liczby z §5.
Done when: build bez ostrzeżeń, `ctest --preset debug -LE slow` przechodzi; test na prawdziwych danych
      (`KR_KAM_REMAKE_DIR`) wypisuje `Count(Work/Die)` per typ i kierunek do raportu zwrotnego (pytanie Q5 przed C3a).
```

## Stan

- branch: `main` (`83ca2ba` przed commitem raportu); `main` niewypchnięty.
- checks: bez zmian w kodzie w tej sesji; ostatni pełny ctest 672/672 (sesja 27).
