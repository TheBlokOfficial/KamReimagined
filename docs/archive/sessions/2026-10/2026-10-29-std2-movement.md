# 2026-10-29: sesja 51, ruch `standard2` i szturm

## Zakres

- W zakresie: zwiad usterek z gry (ruch `standard2`, szturm) i raport dla użytkownika. Potem naprawy:
  `standard2` jako jedyny tryb ruchu, poprawki szturmu.
- Poza zakresem: sesja przeglądowa walki, poprawki po przeglądzie (sesja 45), porządki worktree.

Wymagania użytkownika z testu gry po sesji 50:

1. `standard2` ma być domyślnym i jedynym trybem, bez flagi. Pozostałe tryby usuwamy.
2. Ruch grupy:
   - bez cofania i kroków w bok;
   - koordynacja grupy;
   - bez niepotrzebnych długich kolumn („sznurków”);
   - omijanie dużych przeszkód całą grupą, po trasie dowódcy;
   - naturalny ruch członków, a nie wszyscy w tę samą stronę naraz.
3. Szturm:
   - brak animacji;
   - przycisk się nie wyłącza;
   - tylny szturmujący wpada na przedniego przy tej samej prędkości.

## Zrobione

- **Zwiad (6 notatek):**
  - [removal-map](../../recon/std2-recon/removal-map.md): mapa usunięcia trybów i podział na wycinki A–D;
  - [order-side](../../recon/std2-recon/order-side.md): `standard2` od strony rozkazu;
  - [walk-side](../../recon/std2-recon/walk-side.md): `standard2` od strony kroków, hipotezy H1–H7;
  - [leader-route](../../recon/std2-recon/leader-route.md): pasy `alternative` i jak je przenieść;
  - [group-walk-start](../../../research/kam-remake/group-walk-start.md): ruch grupy w Remake'u;
  - [storm-issues](../../recon/combat-recon/storm-issues.md): szturm, nasz kod wobec Remake'a.
- **S1, animacja szturmu**, `16d4bd1` (merge `86752b7`):
  - `animationOf(StormAction)` daje `Special` w biegu, a `Walk` w opóźnieniu rzędu i na ostatnim kaflu;
  - test odtwarzający zderzenie tylnego szturmującego, ukryty tagami `[.][storm-repro]`;
  - pliki: `unit.hpp`, `tests/sim/storm_state_test.cpp`, `tests/sim/group_order_test.cpp`.
- **S2, przycisk szturmu**, `5e096c9` (merge `71b5fe7`):
  - przycisk i skrót X są wyszarzone przez stały czas od kliknięcia;
  - czas = opóźnienie ostatniego rzędu + (maks. wytrzymałość − 1) × wolniejszy krok szturmu + krok chodu;
  - czasomierz per grupa w `GameInput`, bez zapisu; odstępstwo #27 w `deviations.md`;
  - pliki: `group_panel.*`, `game_input.*`, `tests/game/group_panel_spec_test.cpp`.
- **M1, `standard2` jedynym trybem: część `sim`**, na gałęzi `feat/movement-std2-only` (`6beb9b5`, `68dc051`),
  bez scalenia:
  - `src/sim` bez Flow/Flow2 i bez `MovementMode`; zamiana slotów działa bezwarunkowo;
  - zapis v18; usunięte `m_passabilityEpoch` i `visitTiles`;
  - zbudowany tylko `kr_sim`.

## Log decyzji

- Usuwamy tryby `standard`, `alternative`, `flow` i `flow2`. Archiwum to historia gita. Zgodnie z rekomendacją
  użytkownika.
- Z `alternative` najpierw przenosimy do reguł sekcji `group` trzy mechanizmy: pasy, `shieldLeader` i `rowDepart`.
  Wszystkie zaczynają wyłączone. Dopiero potem kasujemy resztę.
- Szturm:
  - brak animacji to błąd portu;
  - stop na zajętym kaflu jest zgodny z Remake'iem i zostaje.
- Ruch „jak roboty”: Remake też liczy rozkaz w ten sposób (własny A*, ten sam tick, ten sam kształt remisów). Różnicę
  robią kaskady zamian i kolejność aktualizacji.
- M1 wyczerpał budżet przy ok. 30%. Resztę podzieliłem na M1b (`sim`, zrobione) i M1c (zostaje).
- M2 nie podbija wersji ponad 18, bo v18 nie wyszła poza gałąź; odświeża tylko odcisk schematu.
- S2: przycisk wraca ok. 2 ticki przed realnym końcem biegu (rozkaz wchodzi 1–2 ticki po kliknięciu). Pomijalne.
- deviation: plan skill — etap zwiadu miał niezależne wycinki, plan implementacji powstał po raporcie.

## Decyzje użytkownika

- Plan zwiadu przyjęty.
- Szturm, zderzenie: stop po wpadnięciu na stojącego jest zgodny z Remake'iem. Wpadnięcie tylnego na przedniego przy
  tej samej prędkości na prostej to błąd. Celem jest zgodność z Remake'iem.
- Przycisk szturmu: stały czasomierz równy najdłuższemu możliwemu biegowi. Odstępstwo zaakceptowane.
- Kolumna przesunięta w bok (pasy): na razie nie ruszać. Przesunięcie liczone ze startu psuje się przy ponownym
  rozkazie, gdy grupa jest rozbita.
- Koniec sesji przed M1c z powodu budżetu; bez nowych agentów.

## Otwarte

- Gałąź `feat/movement-std2-only` nie buduje się w całości, dopóki nie przejdzie M1c.
- Zderzenie tylnego szturmującego:
  - przyczyna niepotwierdzona;
  - występuje tylko przy szturmie zarządzonym tuż po marszu (offsety 116–118, 121, 171–174 ticki);
  - hipoteza: licznik opóźnienia rzędu startuje, gdy członek przyjmie rozkaz, a członek w korekcie slotu albo
    w obrocie przyjmuje go później;
  - gałąź `fix/combat-storm-start` jest pusta (agent zatrzymany przed commitem).
- Do sprawdzenia w grze: animacja szturmu, czasomierz przycisku.
- Punkty otwarte z [raportu sesji 50](2026-10-29-combat-impl-11.md) bez zmian.

## Następne sesje

1. **M1c, dokończenie M1** (brief niżej), potem scalenie `feat/movement-std2-only`.
2. **M2:** kasacja `standard` i `alternative` według [removal-map](../../recon/std2-recon/removal-map.md) (wycinki C+D).
   `shieldLeader`, `rowDepart` i pasy przenieść jako reguły sekcji `group`, wyłączone. Zachowanie bez zmian.
3. **M3, naprawa kaskady zamian** ([walk-side](../../recon/std2-recon/walk-side.md), H1–H2):
   - reset licznika po zamianie;
   - zakaz łańcucha zamian;
   - zamiana tylko wtedy, gdy coś daje;
   - testy reguły i hash determinizmu.
4. **M4, pomiar:** `standard2` do harnessu; włączanie pierwszeństwa dowódcy i startu rzędów po jednym; test gracza.
   Rozdzielanie przy przeszkodach zostaje otwarte (pasy wstrzymane decyzją użytkownika).
5. **S1b, zderzenie szturmu:** potwierdzić przyczynę logowaniem w teście `[storm-repro]` i porównać z Remake'iem
   (`KM_UnitWarrior.pas:966-977`, rozkaz szturmu w `KM_UnitGroup.pas`). Naprawić wiernie albo wykazać zgodność.
6. Wpis `standard2` (zamiana slotów) do `deviations.md`. #25 i #26 wycofać razem z kasacją.

## Następne briefy

### M1c

```
Agent: stack:implementer, model opus
Goal: dokończyć M1 — Standard2 jedynym trybem; po M1b (`68dc051`) zostały dane, aplikacja i testy, by gałąź
  feat/movement-std2-only budowała się w całości.
Read: docs/archive/recon/std2-recon/removal-map.md (sekcje „Dane i parsery” — tylko flow, „CLI i gra”, „Zapis”);
  src/data/src/movement_rules.cpp:~156-243 (readFlow), src/data/include/kr/data/movement_rules.hpp:95-136;
  assets_src/units/movement.json:26-49 (tylko `flow`); src/game/include/kr/game/application.hpp:3,56-58,80;
  src/game/src/application.cpp:116-145,369-370,582-589,677,914-927,990; tests/CMakeLists.txt:80-90.
Size: ~-1300 linii testów, małe edycje; czytanie ≈ 30k, szczyt ≈ 80k
Constraints: pracować na gałęzi feat/movement-std2-only (nowy worktree z tej gałęzi; stary worktree
  .claude/worktrees/agent-ae19f6818a73b82bf można usunąć). Usunąć: FlowRules/readFlow i sekcję `flow` (sekcja
  `alternative` zostaje dla M2); flagę --movement-mode (staje się nieznanym argumentem — command_line_test to
  sprawdza; README.md:66); 11 testów flow*/flow2_tswap; przypadki z MovementMode w group_order_test
  i world_save_test; wywołania konstruktora World z trybem. world_save_test: wpis wersji 18 i nowy odcisk.
  Testy group_order oparte o domyślny Standard, które padną przez zamianę slotów: dostosować i wymienić w zwrocie.
  Komentarz ADR-0013 pkt 9 w unit_interaction.cpp:175 zastąpić opisem reguły. Przed worktree: main wypchnięty;
  po scaleniu main (zawiera S1 z testem w group_order_test.cpp) możliwy konflikt w tym pliku.
Done when: pełny build bez ostrzeżeń, szybki zestaw zielony, w src/ i tests/ brak Flow/Flow2/MovementMode/movement-mode.
```

## Stan

- gałąź: `main` = `86752b7` + ten raport i roadmapa, wypchnięte. Niescalone: `feat/movement-std2-only` (`68dc051`,
  niekompletna), `fix/combat-storm-start` (pusta). Zapis na `main`: v17.
- testy: S1 862/862, S2 864/864 (szybki zestaw, każdy w swoim worktree); po obu scaleniach `main` nie przechodził
  ponownie `check` (scalenia bez konfliktów).
- bez przeglądu: `c45fb84..main`, ~4160 linii z sesji 50 + ok. 300 z tej sesji.
