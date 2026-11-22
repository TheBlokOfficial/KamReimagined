# 2026-10-24: sesja 36, tryb `Flow`, F5 i F7

## Zakres

- W zakresie: wycinki F5 (zamiany kafli i celów) i F7 (zakończenie rozkazu) trybu `Flow` według
  [ADR-0013](../../../decisions/0013-flow-movement-mode.md), briefów z [raportu sesji 35](2026-10-24-flow-impl.md)
  i [roadmapy](../../../roadmap.md), każdy z review, testami `test-writer`a i poprawkami; potem mapa slotu po korytarzu
  (Otwarte z sesji 35), jeśli starczy sesji.
- Poza zakresem: F6 (obcy), F8 i pomiar, zmiany w trybach `Standard` i `Alternative`, walka.
- Na koniec push na `main` (polecenie użytkownika).

## Zrobione

- **F7, zakończenie rozkazu** (`afe8075`, `ecd8854`): `World::checkFlowOrderDone` wołane z `updateGroups`
  (`checkOrderDone` bez zmian): wykonany, gdy każdy stoi na celu; potencjał grupy, najlepszy potencjał i jego tick,
  stop po `stallTicks` bez poprawy; obrót `turnStay` na celu. `src/sim/src/group_order.cpp`,
  `tests/sim/flow_done_test.cpp`.
- **F5, zamiany** (`3a57988`, `4062c6d`, `a685edc`): zamiana kafli między swoimi (partner nie traci na wartości),
  zamiana celów przez permutację `members` i `orderTile` (bez dowódcy), zamiana zwalnia z zakazu powrotu, swoi się nie
  pchają (`flowGroupmates` w `tryPush`/`getOutOfTheWay`), `World::beginExchange` wydzielone z `updateExchange`.
  `src/sim/src/flow_phase.cpp`, `src/sim/src/unit_interaction.cpp`, `tests/sim/flow_swap_test.cpp`.
- **F7b, mapa podejścia** (`b853acb`, `caf4faf`): członek, którego cel w strefie dojścia jest osiągalny tylko drogą
  przez korytarz (ściana w szyku z luką za marginesem), idzie po mapie podejścia do składowej swojego celu (jedna mapa
  na składową, bloki 8×8, wartość + K) zamiast stać jako korzeń. ADR-0013 pkt 7 uzupełniony.
  `src/sim/src/flow_field.cpp`, `src/sim/include/kr/sim/flow_field.hpp`, `tests/sim/flow_phase_test.cpp`.
- Scalenia do `main`: `36de898` (F7), `18d4bf3` (F5), `2e7b711` (F7b); każdy wycinek po code review i poprawkach.
- Środowisko Linux przygotowane: źródła zależności w `/home/user/deps/*-src`, skrypt `/home/user/deps/configure.sh`
  (kontener ulotny — w nowej sesji do odtworzenia).

## Decyzje

- Środowisko: kontener Linux, przygotowanie przez subagenta (zależności poza repo, skrypt konfiguracji);
  `check` = Debug z `-Werror` i `ctest -E kr_core_tests`, jak w sesji 35.
- F5 i F7 równolegle w osobnych worktree i gałęziach (`feat/sim-flow-swap`, `feat/sim-flow-done`): F7 nie dotyka
  `flow_phase.cpp`. Mapa slotu po korytarzu zmienia `towards()` w `flow_phase.cpp`, więc idzie po F5 jako osobny
  wycinek (F7b).
- Środowisko gotowe: źródła zależności w `/home/user/deps/*-src` (yyjson, stb i Catch2 z `git clone` po tagu lub
  commicie, bo proxy zwraca 403 na archiwa GitHuba), skrypt `/home/user/deps/configure.sh`, nagłówki X11 z apt.
  Na `1f3de7a`: 703/703, w tym 136 pominiętych bez danych gry (`KR_KAM_REMAKE_DIR`).
- F7 (`afe8075` na `feat/sim-flow-done`): osobna ścieżka `checkFlowOrderDone` wołana z `updateGroups`, `checkOrderDone`
  bez zmian. Niejasności ADR-u rozstrzygnięte przez implementera: potencjał z `value(i, next)` z powrotem do
  `fieldValue`, kafel poza korytarzem = `kFlowUnreachable`; obracający się członek liczy się jako na celu; przy
  zatrzymaniu członkowie w trakcie kroku nie obracają się do kierunku szyku.
- deviation: test-writer dla F7 pominięty — implementer pokrył trzy punkty specyfikacji (koniec na celach, stop po
  `stallTicks`, zapis-odczyt w trakcie pomiaru) w 206 liniach, ponad limit testów wycinka (~0,5 × 73); luki ocenia
  review.
- Review F7: bez defektów poprawności; dwie luki testów (przesunięcie stopu przez poprawę przy marszu dłuższym niż
  `stallTicks`, obrót `turnStay` w trakcie rozkazu) idą do implementera sonnet.
- Testy z review F7 (`ecd8854`, +2 przypadki); pełny zestaw 708/708 na gałęzi. Scalenie `feat/sim-flow-done`
  (`36de898`) do gałęzi sesji; `main` dostanie je pushem na końcu.
- F5 (`3a57988` na `feat/sim-flow-swap`): zamiana kafli i celów w `flow_phase.cpp`, `World::beginExchange` wydzielone
  z `updateExchange`, `flowGroupmates` w `tryPush`/`getOutOfTheWay`. Rozstrzygnięcia implementera: zamienia się tylko
  korzeń, zamiana kafli przed pchnięciem PIBT, partner na swoim celu → zamiana celów albo pchnięcie, „najlepszy kafel”
  = pierwszy kandydat, jedna zamiana celów na członka na fazę, `exact` idzie z `orderTile`. Test-writer pominięty jak
  dla F7 (227 linii testów implementera, luki ocenia review).
- Scalenie gałęzi sesji (F7) do `feat/sim-flow-swap` (`c2c8556`, konflikt tylko w `tests/CMakeLists.txt`): build bez
  ostrzeżeń, 711/711.
- Review F5: bez defektów poważnych; jeden drobny błąd (zamiana celów, gdy kandydat 0 to kafel zakazu powrotu —
  członek nie wchodzi na nowy cel, partner zostaje bez planu w tej fazie; poprawka: krok na przejęty cel jest zamianą
  i zwalnia z zakazu) i cztery luki testów (swoi się nie pchają, zamiana po przekątnej, dowódca bez zamiany celu,
  zapis-odczyt w trakcie zamiany). Wszystko do jednego implementera poprawek (sonnet).
- Poprawki F5 (`4062c6d`, `a685edc`): krok na przejęty cel zwalnia z zakazu powrotu, wyparty członek bez planu stoi;
  testy przekątnej, dowódcy i zapisu-odczytu. Test „swoi się nie pchają” pominięty: przed F6 obcy nie pcha członka
  `Flow` (kroki fazy nie idą przez `tryPush`). Diff poprawki obejrzany; 714/714. Scalenie `feat/sim-flow-swap`
  (`18d4bf3`).
- F7b (`b853acb` na `feat/sim-flow-slot-corridor`): cel osiągalny z części strefy tylko drogą przez korytarz trzyma
  mapę po korytarzu (bloki 8×8, tylko dla takich celów), `value()` i `towards()` ją czytają; ADR-0013 pkt 7 +1 zdanie.
  Mapy są pochodne (pamięć podręczna pól), bez zapisu. 715/715. W review: skalowanie pamięci przy wielu odciętych celach.
- Review F7b: poprawne, ale koszt rośnie z liczbą celów × długością korytarza (ściana lub rzeka w strefie odcina
  zwykle wszystkie cele: n = 1000 to ~166 MB i ~1000 Dijkstr w jednym ticku). Decyzja: jedna mapa podejścia na
  składową spójności strefy z przesunięciem K_C (wejście do składowej zawsze obniża wartość, potencjał F7 monotoniczny)
  — ten sam implementer opus (kontekst < 100k, przeprojektowanie zamiast drobnej poprawki); plus odrzucenie mapy,
  która nie dociera do odciętej części, i test zapisu-odczytu.
- Poprawki F7b (`caf4faf`): mapa podejścia na składową, przesunięcie K per cel (największa skończona wartość jego mapy
  slotu), składowe rozpoznane po skończoności map slotów zamiast osobnego flood filla; mapa bez dojścia do odciętej
  części odrzucana. 64 członków: jedna przebudowa ~13 ms (Debug), 2 mapy po ~5 KB. Diff obejrzany; 717/717. Scalenie
  `feat/sim-flow-slot-corridor` (`2e7b711`).

## Decyzje użytkownika

- Na koniec sesji push na `main`; nieprzygotowane środowisko przygotowuje subagent.

## Otwarte

- `checkFlowOrderDone` nie pomija członków `Dying` (`isAlive`), w przeciwieństwie do fazy (`flow_phase.cpp:71`).
  Dziś członkowie grupy nie giną; do wycinków walki.
- Potencjał skacze na granicy strefy dojścia (pole → mapa slotu); według review nie daje fałszywego stopu w 200
  tickach. Do sprawdzenia w pomiarze F8.
- 3 z 3000 losowych startów w ślepym zaułku (jednostki na zachód od ściany, test F5) nie kończą rozkazu w 400 tickach,
  także przed poprawką F5. Do sprawdzenia w F8.
- Brak testu „swoi się nie pchają”: przed F6 obcy nie pcha członka `Flow`. Test należy do F6.
- `opposite()` ma trzy lokalne kopie (`flow_phase.cpp`, `unit_interaction.cpp`, `pathfinder.cpp`); kandydat do
  `direction.hpp`.
- Testy na prawdziwych danych gry (136, w tym `[slow]` kampanii) pominięte na Linuxie bez `KR_KAM_REMAKE_DIR`;
  `kr_core_tests` nie kompiluje się pod GCC/Linux. Pełny `check` na Windows/MinGW nieuruchomiony od sesji 33.

## Następne sesje

1. **Tryb `Flow`, F6 (obcy)**: ADR-0013 pkt 6 i 10, [roadmapa](../../../roadmap.md). Start: ten raport (brief niżej),
   [mapa kodu](../../recon/movement-recon/flow-code-map.md) sekcja F6 (numery linii sprzed F1, kotwiczyć po symbolach).
   Objazd wybiera kafel korytarza o mniejszej wartości `value(i, ·)`, nie pola — członek z mapą podejścia (F7b) ma
   inną skalę.
2. **F8 i pomiar**: harness `--movement-mode flow`, macierz z n = 100, cel z ADR-0013 pkt 14 względem v1; przy okazji
   sprawdzić skok potencjału na granicy strefy i 3 nierozstrzygnięte starty z Otwartych; potem gra obok Remake'a r16397
   i decyzja użytkownika o usunięciu `Standard` i `Alternative`.
3. **Walka, część 2**: według [roadmapy](../../../roadmap.md), równolegle, jeśli wycinki nie dotykają ruchu.

## Następne briefy

### F6: obcy

```
Agent: stack:implementer, model opus
Goal: członek `Flow` wobec obcych (jednostek spoza grupy) według ADR-0013 pkt 10 (i pkt 6 dla objazdu): `interact`
  tylko wobec obcego, adopcja, ominięcie po `strangerWaitTicks` z limitem `detourNodeLimit`, dojście do korytarza.
Read: docs/decisions/0013-flow-movement-mode.md (pkt 6, 8, 10); docs/archive/recon/movement-recon/flow-code-map.md (sekcja
  F6, Przypisy); src/sim/src/flow_phase.cpp (całość); src/sim/src/unit_walk.cpp `updateWalk` (Grep `kFlow`,
  `checkForObstacle`, `smoothDiagSideStep`) i `planRoute`; src/sim/src/unit_interaction.cpp `interact`, `isPushable`,
  `tryExchange`, `flowGroupmates` (Grep); src/sim/include/kr/sim/flow_field.hpp (`value`, `slotMapCovers`).
Constraints: kontrakt; `Standard`/`Alternative` bez zmian co do bajtu; objazd celuje w kafel korytarza o mniejszej
  wartości `value(i, ·)` (nie `fieldValue`); uwagi z review F4: obcy może wejść na przekątną między fazą
  a `updateUnits` (członek czeka na `step == 0` z wolnym `tile`), członek czekający na węźle potrzebuje `routeIndex` 0,
  by `tryExchange` obcego widział jego zamiar; wiersze `interact` 5–7 (dodge/avoid/side step) wobec obcego rozstrzygnąć
  i zapisać w Attention. Linux: konfiguracja jak w Decyzjach tego raportu, `ctest -E kr_core_tests`. ≤ ~220 linii.
  Testy w tests/sim/flow_stranger_test.cpp.
Done when: build bez ostrzeżeń, pełny zestaw przechodzi; testy: obcy stojący na drodze zostaje ominięty po
  `strangerWaitTicks`; obcy idący naprzeciw wymienia się z członkiem; obcy pchający członka nie wypycha nim innego
  członka (swoi się nie pchają, luka z F5); zapis-odczyt w trakcie objazdu daje ten sam hash.
```

## Stan

- gałąź: `main` = scalenia F7, F5, F7b (`2e7b711`) + ten raport; wypchnięte na `main`
  i `claude/quirky-curie-dqxkt1`; niezacommitowanych zmian brak. Gałęzie funkcji lokalne (worktree w `/home/user/wt-*`),
  niewypchnięte.
- checks: Linux Debug z `-Werror`, pełny `ctest -E kr_core_tests` 717/717 na `caf4faf` (gałąź F7b z F5 i F7);
  później tylko scalenie bez konfliktów i dokumentacja. Windows/MinGW nieuruchomiony.
