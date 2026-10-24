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

## Odłożone

