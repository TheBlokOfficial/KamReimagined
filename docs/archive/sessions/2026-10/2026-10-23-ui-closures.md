# 2026-10-23: sesja 27 — UI w grze: domknięcia; roadmapa; kierunek walka

## Zakres

Według [raportu sesji 26](2026-10-23-ui-u6b.md), „Następne sesje” pkt 1: domknięcia UI (kursor w trakcie wyboru
kierunku, podpowiedzi, podświetlenie kafla). W trakcie sesji doszły: przewijanie krawędzią ekranu, odchudzenie
roadmapy, wybór kolejnego sektora. Poza zakresem: podpowiedź flagi „Owner” i teksty aktywności (zablokowane przez
`sim`), skala UI (#16), płoty pól.

## Zrobione

- **Kursor i podpowiedzi** (`feat/ui-closures`, merge `ad04c0e`): `platform::Window::setCursorConfined` (Win32
  `ClipCursor`, ponawiane w `pollEvents`, zwalniane po utracie fokusu i z oknem); kursor zamknięty w oknie w trakcie
  wyboru kierunku i przeciągania mapy środkowym (wcięcie 1 px), jak Remake; pusty pasek podpowiedzi w trakcie wyboru
  kierunku (`UiTree::hintText`/`setHintsEnabled`, test w `tests/game/panel_ui_test.cpp`); podświetlenie kafla
  i wierzchołka tylko z `--terrain-editor`. Pliki: `src/platform/{include/kr/platform/window.hpp,src/window.cpp}`,
  `src/ui/{include/kr/ui/widgets.hpp,src/widgets.cpp}`, `src/game/src/{panel_ui,application}.cpp`.
- **Przewijanie krawędzią ekranu** (`feat/ui-edge-scroll`, merge `cd386a6`): pozycja kursora systemowego także poza
  oknem, przycięta do granic monitora (okno zmaksymalizowane) albo prostokąta monitorów, na które okno zachodzi;
  pas 4 px przy krawędzi ekranu, nie okna; tylko z fokusem (Remake: `KM_Viewport.pas:401-431`,
  `KM_Main.pas:801-850`). `Window::screenPointer`, `Window::screenBounds` (z pamięcią podręczną), czysta funkcja
  `edgeScroll(PointerPosition, ScreenBounds)` w `src/game/{include/kr/game/camera.hpp,src/camera.cpp}`, testy
  w `tests/game/camera_test.cpp`. [ADR-0010](../../../decisions/0010-in-game-ui.md) pkt 5 zaktualizowany.
  Użytkownik sprawdził w grze.
- **Roadmapa** (`90ea53b`, `445cd23`): z ~265 do 81 linii — następna sesja, stan gry, kierunki, backlog jednolinijkowy.
  Ustalenia architekta przeniesione do [overview.md](../../../architecture/overview.md) („Ustalenia przekrojowe”), płoty do
  [fences.md](../../../design/fences.md), liczby z kampanii i odłożone prace do „Konsekwencji” ADR-0007/0008/0009, propozycja
  wygładzania animacji do [animation-interpolation.md](../../../research/kam-remake/animation-interpolation.md). Historia
  usunięta (zapisem są raporty sesji i ADR-y).

## Log decyzji

- Bez `test-writer`a przy obu wycinkach UI: ~100–280 linii poza `sim`, zachowanie platformowe bez testu
  automatycznego; testy dopisali implementerzy. (deviation: pipeline test-writer — koszt startu agenta większy niż
  wartość testów)
- Poprawka z review `feat/ui-closures` (dwa `ClipCursor` na klatkę) zrobiona przez orkiestratora (`fde56a2`).
- Granice ekranu w pamięci podręcznej odświeżanej z callbacków okna, monitora i fokusu (review: zapytania sterownika
  co klatkę). Globalny licznik zmian monitorów w `window.cpp`: callback monitora GLFW nie ma wskaźnika użytkownika.
- W trakcie wyboru kierunku kursor jest zamknięty w oknie, więc krawędź ekranu poza oknem wtedy nie przewija — tak
  samo jak w Remake'u.
- Roadmapę przebudował `doc-writer` na sonnet zamiast haiku. (deviation: model doc-writera — wierne przeniesienie
  treści między dokumentami wymaga precyzji)
- Pełny ctest: 668/668 na `feat/ui-closures`, 672/672 na `feat/ui-edge-scroll` ze scalonym `main` (różnica do
  obecnego `main`: tylko dokumentacja).

## Decyzje użytkownika

- Stałe więzienie kursora w oknie odrzucone po próbie (wciągało kursor z paska tytułu, łapało go przy przypadkowym
  wejściu); zamiast tego przewijanie krawędzią ekranu jak w Remake'u. Bez odstępstwa.
- Roadmapa: tylko plan, stan i backlog; treść przenoszona tam, gdzie należy, albo usuwana, gdy jest duplikatem.
- Kolejny sektor: walka. Sesja 28 przygotowuje plan (research, notatka, przegląd, ADR).

## Otwarte

- [overview.md](../../../architecture/overview.md), „Ustalenia przekrojowe”: „148 map, warstwy przejść ma 5” kontra
  ADR-0006 „139 z 148 map ma warstwy” — wyjaśnić; nazwa `units/unreferenced/<id>` kontra research
  `units/_unreferenced/NNNN.png` — sprawdzić przy importerze.
- Pusty katalog `.claude/worktrees/agent-ab900baebc1f29e3e` (był katalogiem roboczym sesji, nie dało się go usunąć);
  usunąć ręcznie, git go już nie śledzi.
- Drobne domknięcia UI: [roadmapa](../../../roadmap.md), Backlog.

## Następne sesje

1. **Plan sektora walki** (pierwsza z dwóch sesji wycinka z ADR-em): research Remake'a → notatka
   `docs/design/combat.md` → design review → ADR walki `Accepted` → lista wycinków w roadmapie. Czytać:
   [roadmapa](../../../roadmap.md), „Następna sesja (28)”; briefy niżej.
2. Tryby okna (pełny ekran, bez ramki) i skala UI (#16, czeka na decyzję) — backlog, niski priorytet.

## Następne briefy

Pierwsze dwa researche są niezależne i mogą biec równolegle. Kolejne (każdy osobny brief, ten sam szablon):
`src/units/KM_UnitGroup.pas` (tylko rozkazy ataku i wybór celu grupy; plik ma 2215 linii — czytać przez Grep
`Attack|Fight|Enemy|Target`), `src/KM_Projectiles.pas` (405 linii), `src/units/tasks/KM_UnitTaskAttackHouse.pas`
(178 linii), statystyki walki w `src/res/KM_ResUnits.pas`.

### Research: akcja walki

```
Agent: stack:researcher, model sonnet
Goal: zachowanie pojedynczego starcia w KaM Remake r16397 jako specyfikacja dla ADR-u walki.
Read: D:\Projekty\kam_remake_ref\src\units\actions\KM_UnitActionFight.pas (329 linii, całość);
      docs/research/kam-remake/README.md (format i znaczniki); docs/research/kam-remake/unit-walk.md (styl, nazwy ticków).
Constraints: kontrakt, Rules → Research Remake'a (Observable/Internal, path:line, tabele); wzorcem jest r16397 —
      sprawdzić sekcję `KaM Remake Beta r_____` w Changelog.txt kopii; kodu nie kopiować.
Done when: docs/research/kam-remake/combat-fight.md zawiera: automat stanów starcia, kolejność i czasy faz (ticki),
      trafienie i obrażenia (formuła, losowanie, obrona, premie typów), obrót do celu, zakończenie walki, śmierć celu;
      wpis w README.md.
```

### Research: wojownik w walce

```
Agent: stack:researcher, model sonnet
Goal: kiedy wojownik wchodzi w walkę, jak wybiera i śledzi cel, kiedy z niej wychodzi (Remake r16397).
Read: D:\Projekty\kam_remake_ref\src\units\KM_UnitWarrior.pas (947 linii; części o walce, celu, strzelaniu,
      `AbandonWalk`, śledzeniu jednostki); docs/research/kam-remake/group-orders.md (istniejące ustalenia rozkazów);
      docs/decisions/0009-movement.md, Konsekwencje (śledzenie celu i `AbandonWalk` czekają na ADR walki).
Constraints: jak wyżej; bez części ekonomicznej i ruchu już opisanego w unit-walk.md.
Done when: docs/research/kam-remake/combat-warrior.md zawiera: wykrywanie wrogów (zasięg, częstotliwość, kolejność),
      wybór celu wręcz i dystansowego, śledzenie celu, wyjście z walki, interakcję z rozkazem grupy; wpis w README.md.
```

## Stan

- branch: `main` (`b0844ff` przed commitem tego raportu); gałęzie `feat/ui-closures`, `feat/ui-edge-scroll` i ich
  worktree usunięte; `main` niewypchnięty.
- checks: pełny ctest 672/672 na drzewie `feat/ui-edge-scroll` ze scalonym `main`; `main` buduje się.
