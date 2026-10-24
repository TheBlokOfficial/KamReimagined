# 2026-10-24: sesja 36, tryb `Flow`, F5 i F7

## Zakres

- W zakresie: wycinki F5 (zamiany kafli i celów) i F7 (zakończenie rozkazu) trybu `Flow` według
  [ADR-0013](../decisions/0013-flow-movement-mode.md), briefów z [raportu sesji 35](2026-10-24-flow-impl.md)
  i [roadmapy](../roadmap.md), każdy z review, testami `test-writer`a i poprawkami; potem mapa slotu po korytarzu
  (Otwarte z sesji 35), jeśli starczy sesji.
- Poza zakresem: F6 (obcy), F8 i pomiar, zmiany w trybach `Standard` i `Alternative`, walka.
- Na koniec push na `main` (polecenie użytkownika).

## Log decyzji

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

## Odłożone

- `checkFlowOrderDone` nie pomija członków `Dying` (`isAlive`), w przeciwieństwie do fazy (`flow_phase.cpp:71`);
  dziś członkowie grupy nie giną — do wycinków walki.
- Potencjał skacze na granicy strefy dojścia (pole → mapa slotu); recenzent szacuje, że nie daje fałszywego stopu
  w 200 tickach. Sprawdzić w pomiarze F8.
- `opposite()` ma trzecią lokalną kopię (`flow_phase.cpp`, obok `unit_interaction.cpp` i `pathfinder.cpp`) —
  kandydat do `direction.hpp`.
- Brak testu „swoi się nie pchają” (wymaga pchnięcia przez obcego) — do F6.
- 3 z 3000 losowych startów w ślepym zaułku (jednostki na zachód od ściany) bez końca po 400 tickach, także przed
  poprawką F5 — sprawdzić przy F8 albo po F7b.
- Objazdy (ADR-0013 pkt 6, 10, F6) wybierają kafel korytarza o mniejszej wartości pola; dla członków z mapą podejścia
  muszą użyć `value(i, ·)`, nie pola (uwaga z review F7b).
