# 2026-10-29: sesja 52, `standard2` jedynym trybem i wylot pocisków

## Zakres

- W zakresie:
  - M1c i scalenie `feat/movement-std2-only`;
  - M2, M3 i S1b z [raportu sesji 51](2026-10-29-std2-movement.md);
  - nowe zgłoszenie: pociski kusznika (i być może łucznika oraz procarza) startują ok. 1–2 kafle nad bronią.
- Poza zakresem: M4 (pomiar), sesja przeglądowa, porządki worktree.
- Użytkownik był nieobecny. Decyzje D3 (odczucie rozgrywki, odstępstwa) czekają na niego.

## Zrobione

- **Wylot pocisków**, `ad784ab` (merge `a1abbc3`), dotyczy łucznika, kusznika i procarza:
  - przyczyna z [projectile-launch-offset](../../recon/combat-recon/projectile-launch-offset.md): `screenPoint` mnożył
    naszą wysokość terenu (×1,7 względem Remake'a) przez stałą Remake'a 1/33,333;
  - przez to start i koniec toru na ekranie leżały za wysoko o 0,021 × wysokość Remake'a, np. ok. 1 kafel przy
    wysokości 50;
  - teraz wysokość jest przeliczana tą samą skalą co teren i jednostki;
  - pliki: `src/sim/src/projectile.cpp`, test w `tests/sim/projectile_test.cpp`, zdanie w ADR-0011 pkt 8;
  - limit `heightScale1e4` zmniejszony do 10000, żeby nie przepełniać Q16.16 (`60412d4`).
- **M1c + M1d, `standard2` jedynym trybem**, merge `afd33d7`:
  - usunięte Flow/Flow2, `MovementMode`, flaga `--movement-mode`, 11 testów flow;
  - zapis w wersji 18.
- **M2a, kasacja mechanizmów Alternative, których nie zachowujemy**, merge `d534961`:
  - usunięte `swapStanding`, `inexactTargets` (rezerwacje slotów) i `leaderFinish`/`leaderExtraCorrections`;
  - `swapWithStanding` przemianowany na `swapWithLeader`, bo należy do `shieldLeader`.
- **M2b, reguły w sekcji `group`**, merge `68196d4`:
  - pasy, `shieldLeader` + `leaderSwapAfter` oraz `rowDepart` są polami `data::GroupRules` w `movement.json`;
  - wszystkie przełączniki stoją na `false`;
  - `AlternativeRules`, `EffectiveGroupRules` i `World::groupRules()` usunięte.
- **Dokumenty**, `cd67ba1`:
  - ADR-0012 i ADR-0013 mają status `Superseded`;
  - odstępstwa #25 i #26 wycofane; nowy wpis #28 „standard2, zamiana slotów”, przyjęty;
  - nagłówki „Historyczne” w notatkach trybów.
- **S1b, zderzenie w szturmie**, merge `6c0af73`:
  - to nie błąd portu; Remake zachowuje się tak samo ([storm-collision](../../recon/combat-recon/storm-collision.md));
  - kafel blokuje członek biegnący w poprzek: był w kroku albo nieobrócony, więc biegnie po przekątnej marszu;
  - test `[storm-repro]` źle wskazywał blokującego; poprawiony i odkryty.
- **Szturm porzuca marsz pchniętego**, merge `136df9d`:
  - różnica portu znaleziona w S1b: Remake przy szturmie porzuca też marsz po pchnięciu (`KM_UnitWarrior.pas:966-968`);
  - pliki: `abandon_walk.cpp` (`evenIfPushed`), gałąź Storm w `group_order.cpp`, test w `group_order_test.cpp`.
- **M3, bez kaskady zamian slotów**, merge `82ac7f9`; przyczyny H1–H2 z
  [walk-side](../../recon/std2-recon/walk-side.md). Trzy reguły w `tradeTargetsWithStanding`:
  1. po zamianie licznik interakcji walkera wraca do 0;
  2. pole `MemberOrderTask::traded`: kto się wymienił, nie inicjuje kolejnej zamiany przed dojściem na slot;
  3. zamiana tylko wtedy, gdy stojący jest bliżej celu walkera (`assignmentCost`).
  - Zapis zostaje w wersji 18, z nowym odciskiem. Test: `tests/sim/slot_trade_test.cpp`.

## Log decyzji

- M1c wyczerpał kontekst w połowie. Resztę zrobił M1d w świeżym agencie.
- Poprawka wylotu jest w sim, format zapisu bez zmian:
  - zmienia hash i tick lądowania na zboczach;
  - stare replaye na wzgórzach się nie odtworzą; akceptowalne, bo replaye nie są wydane.
- M2 podzielony na M2a (kasacja) i M2b (przeniesienie reguł). Zapis zostaje w wersji 18, bo v18 nie była wydana:
  zmienia się tylko odcisk.
- S1b szedł równolegle z M2a, każdy w swoim worktree; scalenie bez konfliktu.
- Porzucanie marszu pchniętego przy szturmie naprawione od razu, bo to zgodność z Remake'iem, nie odstępstwo.
  Atak na dom nadal sprawdza `WasPushed`, jak w Remake'u.
- M3 bez design review:
  - reguły dotyczą naszego odstępstwa #28, nie researchu Remake'a, więc bramka kontraktu ich nie obejmuje;
  - kierunek (bez cofania i kroków w bok) użytkownik zadał w sesji 51.
- M3: pierwszy agent zużył budżet na rozpoznanie. Drugi wdrożył reguły według jego planu.
- Pełny `check` po scaleniach uruchamiał orkiestrator na `main`: 789/789, a po M3 i limicie 792/792.

## Decyzje użytkownika

- Brak w tej sesji (użytkownik nieobecny).

## Otwarte

- **Do sprawdzenia w grze** (nic nie było oglądane):
  - wylot pocisków na wzgórzach; na wysokości 0 błędu nie było, więc jeśli przesunięcie widać na płaskim, przyczyna
    jest inna;
  - ruch grupy po M3;
  - szturm pchniętego członka;
  - z sesji 51: animacja szturmu i czasomierz przycisku.
- **Propozycje odstępstw szturmu (D3, nie wdrożone)**, szczegóły w
  [storm-collision](../../recon/combat-recon/storm-collision.md):
  1. członek w drodze na slot albo nieobrócony biegnie w kierunku `group.direction`;
  2. opóźnienie rzędu pomniejszone o ticki czekania na przyjęcie rozkazu.
- **Luki testów M3** (sesja przeglądowa):
  - przypadki (b) i (c) to niezmienniki bez sceny, w której zachodzi zamiana;
  - hash determinizmu marszu 4×5 nie zawiera zamiany: potrzebny scenariusz z przeszkodą albo większą grupą.
- Harness `docs/archive/recon/movement-recon/harness/harness.cpp` dalej używa `MovementMode` i `--movement-mode`. Jest poza
  buildem.
- Komentarze odsyłające do ADR-0012 zostały w kilku miejscach: `group_order.cpp` ~84, ~563, ~850;
  `unit_interaction.cpp` 127, 139, 148; `group_lanes.cpp:13`; `pathfinder.cpp:56`; `pathfinder.hpp` 91, 113;
  `world.cpp:100`; `unit.hpp` ~305.
- `tradeTargetsWithStanding` ma teraz tylko testy z M3.

## Następne sesje

1. **Test użytkownika w grze** z punktów „Otwarte”. Błędy z gry idą do sesji poprawek. Decyzja o dwóch propozycjach
   szturmu.
2. **M4, pomiar ruchu:**
   - harness na `standard2` bez trybu, z przełączaniem reguł sekcji `group`;
   - potem włączanie `shieldLeader` i `rowDepart` po jednym i test gracza;
   - pasy nadal wstrzymane decyzją użytkownika.
   - Czytać: [leader-route](../../recon/std2-recon/leader-route.md) §3, [walk-side](../../recon/std2-recon/walk-side.md)
     §2–4, `docs/archive/recon/movement-recon/harness/`.
3. **Porządek komentarzy ADR-0012** (lista w „Otwarte”): sam opis reguł, mały wycinek sonnet.
4. **Sesja przeglądowa** `c45fb84..main`: walka z sesji 45–50 plus ruch i szturm z sesji 51–52, z lukami testów M3.
5. **Porządki:** ok. 45 starych worktree w `.claude/worktrees` i scalone gałęzie lokalne.

## Stan

- gałąź: `main` = `60412d4` + ten raport i roadmapa, wypchnięte; brak niezacommitowanych zmian. Zapis: v18.
- testy: pełny `ctest --preset debug` 792/792 na `main` (`60412d4`), build bez ostrzeżeń.
- bez przeglądu: `c45fb84..main`, `src`/`tests`/`assets_src`: 103 pliki, +4747/−5923 linii.
