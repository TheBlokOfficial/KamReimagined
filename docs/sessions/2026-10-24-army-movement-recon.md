# Sesja 30: zwiad ruchu wojska

## Zakres

- W zakresie: opis obecnej logiki ruchu grup (marsz, obrót, zmiana pozycji z obrotem, omijanie przeszkód i gór)
  w naszym `sim` na tle Remake'a; bezgłowy poligon scenariuszy w scratchpadzie (poza repo) na buildzie Linux
  w chmurze; macierz wariantów (liczebność, szerokość szyku, kąt obrotu, dystans, teren); pomiary i wskazanie
  konfiguracji, w których wojsko porusza się lepiej.
- Poza zakresem: zmiany w `src/` i `tests/`, wycinki implementacji, ADR-y.

## Log decyzji

- deviation: build na Linuksie zamiast check z kontraktu (Windows/MinGW) — sesja w chmurze; zależności przez git
  (`FETCHCONTENT_SOURCE_DIR_YYJSON/STB`, archiwa GitHuba blokuje proxy), GLFW bez backendów X11/Wayland,
  `KR_WARNINGS_AS_ERRORS=OFF` lokalnie (GCC 13 `-Wrange-loop-construct` w `tests/sim/terrain_generator_test.cpp:82,123`);
  testy `[group]` przechodzą.
- wymóg użytkownika: dowódca oddziału się nie zmienia (rola nie przechodzi na innego członka), więc to ta sama
  jednostka fizycznie dochodzi na swój slot na nowym froncie; poligon mierzy to osobno, a każda proponowana
  konfiguracja lub strategia musi ten warunek spełniać.
- baseline poligonu: 1187 przebiegów, deterministyczne; prędkości przyjęte (brak unit.dat w chmurze: Speed 24, rycerz 40);
  „skała” = nadpisanie bazy kafla, „góra” = Stone + wysokości; trybu „za dowódcą” w sim nie ma.
- faza 2 w trzech równoległych wycinkach: strategie rozkazów i warianty danych (harness), eksperymenty z przydziałem
  slotów (P1-P3) i z interakcjami/prędkością/korektami (W1-W4) w odłączonych worktree w scratchpadzie, bez commitu —
  eksperyment wewnętrzny, odwracalny.
- od użytkownika: wszystkie jednostki poza konnicą mają tę samą prędkość (konnica szybsza), drzewa i kamienie nie są
  przeszkodami (brak kolizji); założenia poligonu pasują; H12 i W3 (mieszane prędkości w grupie) odpadają.

## Odłożone

- `tests/sim/terrain_generator_test.cpp:82,123`: kopia w pętli z structured bindings, błąd pod GCC 13 na Linuksie
  (`const auto&` zamiast `const auto`).
