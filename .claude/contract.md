# Project contract

## Workflow
<!-- How review, tests, verification and commits run here. -->

- **Mechanika:** `researcher` (research Remake'a) → notatka projektowa (orkiestrator) → `reviewer` (design review) →
  ADR → `implementer` (kod, testy krytyczne, build, na końcu jeden przebieg szybkiego zestawu) → merge → `doc-writer`,
  jeśli zmieniło się API lub decyzja. Bez code review, `test-writer`a i poprawek w tej sesji: zachowanie widoczne
  w grze sprawdza użytkownik, błędy z gry idą do sesji poprawek.
- Implementer uruchamia szybki zestaw raz, po buildzie; czerwony test naprawia tylko wtedy, gdy zepsuła go jego zmiana,
  i nie iteruje dalej nad testami. `verifier` tylko po konflikcie scalenia rozwiązanym przez orkiestratora.
- **Sesja przeglądowa** (na zlecenie użytkownika): zakres od znacznika „Ostatni przegląd kodu” w roadmapie do `main`.
  `reviewer` po modułach lub obszarach, `test-writer` dla logiki `sim` z ADR-u i liczb z researchu, poprawki jednym
  `implementer`em na obszar, pełny check, na końcu przesunięcie znacznika. Raport końcowy każdej sesji podaje rozmiar
  zakresu bez przeglądu.
- **Technologia:** `researcher` (porównanie w `docs/research/tech-stack/`) → ADR.
- **Build i infrastruktura** (CMake, presety, FetchContent): `implementer` → `verifier` (czysty configure, build
  i ctest).
- Wycinek z nowym ADR-em zajmuje dwie sesje. Pierwsza kończy się commitem ADR-u po design review i listą wycinków
  implementacji (cel, pliki, szacunek linii) w roadmapie; wolno w niej zlecać implementacje niezależne od tego ADR-u.
  Druga implementuje według ADR-u i roadmapy, a research czytają implementerzy według briefu.
- Bramki: design review przed ADR-em lub implementacją opartą na researchu Remake'a; zielony build i szybki zestaw
  przed merge.
- Rozmiar wycinków:
  - research: jeden obszar pytań w ~300–500 liniach źródła Remake'a albo jeden plik danych, najwyżej ~3 pytania
    z tych samych źródeł, raport ≤ ~10 KB; pytania z różnych plików Remake'a to osobne wycinki;
  - notatka, przegląd lub ADR z wejściem ponad ~50k tokenów: podział tematyczny (recenzent czyta tylko swoje zakresy
    linii);
  - implementacja: jedna funkcja lub zmiana, najwyżej ~300 nowych linii kodu produkcyjnego;
  - testy `test-writer`a: najwyżej ~0,5 linii testów na linię kodu wycinka.
- Modele: `implementer` dla `sim` — opus; pozostali `implementer`zy, `test-writer`, `researcher` — sonnet;
  `doc-writer` — haiku. Rodzaj wycinka wraca na opus, gdy review lub gra pokażą w nim więcej błędów niż przedtem.
- Commity robi orkiestrator po każdym zweryfikowanym wycinku, nie zbiorczo na końcu sesji; każdy commit obejmuje tylko
  jawnie wymienione pliki (bez `git add -A`). Push na `origin` i merge też orkiestrator; wymienia je w raporcie
  końcowym.

## Checks
<!-- Check commands; optional line "on-edit: <command> {file}" runs after each file edit, written at the start of a line. -->

Środowisko (PowerShell, przed każdą komendą builda):

```powershell
$cl = "D:\Programy\JetBrains\CLion 2026.2.3.1\bin"
$env:PATH = "$cl\cmake\win\x64\bin;$cl\ninja\win\x64;$cl\mingw\bin;$env:PATH"
$env:KR_KAM_REMAKE_DIR = "D:\Gry\KaM Remake Beta r16397"   # testy na prawdziwych danych gry
```

Gdy katalogu CLion nie ma (zmienia się po aktualizacji), znaleźć `CLion*` w `D:\Programy\JetBrains`.

- Pełny check: `cmake --preset debug; cmake --build --preset debug; ctest --preset debug` (ok. 85–100 s, 4 zadania;
  dolną granicę wyznaczają dwa testy kampanii `[slow]`).
- Szybki zestaw: `ctest --preset debug -LE slow` (ok. 16 s).
- Formatowanie każdego zmienionego `.cpp`/`.hpp` przed buildem (bez `third_party/`):
  `& "$cl\..\plugins\clion-radler\DotFiles\windows-x64\clang-format.exe" -i <pliki>`.
- Wyjście `ctest` do pliku w `$env:TEMP`; czytać podsumowanie i błędy.
- Worktree lub nowy katalog builda: źródła zależności z głównego checkoutu, bez pobierania (FetchContent potrafi
  zawisnąć bez limitu czasu). Do `cmake --preset debug` dodać
  `-DFETCHCONTENT_SOURCE_DIR_<NAZWA>=D:/Projekty/KamReimagined/build/debug/_deps/<nazwa>-src` dla ZLIB, GLFW, STB,
  YYJSON i CATCH2.
- Równoległe buildy w jednym checkoucie: każdy agent we własnym katalogu, `cmake --preset debug -B build/<nazwa>`;
  testy z takiego katalogu: `ctest --test-dir <katalog> -j 4`.
- Gra i testy mają `libwinpthread-1.dll` obok exe; `mingw\bin` w `PATH` jest potrzebny do builda, nie do uruchomienia
  testów.

Definition of done:

1. Build bez ostrzeżeń (ostrzeżenia są błędami); każdy zmieniony `.cpp`/`.hpp` przeszedł `clang-format -i`.
2. Szybki zestaw przechodzi; zmiana z kategorii krytycznych (CLAUDE.md, Testy) ma testy.
3. Granice modułów zgodne z [overview.md](../docs/architecture/overview.md).
4. Spełnione reguły determinizmu (CLAUDE.md, Kod).
5. Dokumentacja zaktualizowana, jeśli zmieniło się API lub decyzja.

## Documents
<!-- Paths of the documents the engine works through: status, decisions, handover notes, roadmap, others. -->

- Status: [docs/roadmap.md](../docs/roadmap.md). Na końcu sesji commit prosto na `main`.
- Notatki przekazania: `docs/sessions/`, commitowane. Starsze pliki w tym katalogu to archiwalne raporty sesji.
- Decyzje: `docs/decisions/NNNN-<temat>.md` z szablonu `docs/decisions/0000-template.md`, indeks
  `docs/decisions/README.md`. Status ADR-u zmienia tylko brief; `Proposed` nie wiąże.
- Odstępstwa widoczne dla gracza: [docs/design/deviations.md](../docs/design/deviations.md).
- Kierunki produktu: [docs/design/product-directions.md](../docs/design/product-directions.md).
- Research: KaM Remake w `docs/research/kam-remake/<temat>.md` (indeks: `README.md` w tym katalogu); technologie
  w `docs/research/tech-stack/<temat>.md`.
- Notatka projektowa mechaniki przed ADR-em: `docs/design/<temat>.md`; design review: `docs/design/reviews/`.
- Mapy kodu: `docs/code-maps/`, tymczasowe.
- Aktualizować przy zmianie: `README.md` (budowanie lub uruchamianie), `tools/README.md` (narzędzia),
  `docs/architecture/overview.md` (moduły lub graf zależności).
- Historyczne, nieaktualizowane: `docs/design/*-recon/` (mapy kodu i diagnozy przypięte do commitów), `docs/process/`
  (archiwum starego procesu agentów, sesje 1–13).

## User decisions
<!-- What the user decides beyond the engine's list. -->

- Wygląd i odczucie rozgrywki.
- Odstępstwa od oryginału widoczne dla gracza; zmiana wewnętrzna, której gracz nie widzi, nie jest odstępstwem.
- Kierunek i zakres gry.
- Licencje i publikacja.
- Bez użytkownika (orkiestrator decyduje i wymienia w raporcie końcowym): commit, push na `origin`, merge; decyzje
  architektoniczne dające się ocenić obiektywnie (nowa zależność zewnętrzna, granice modułów, formaty danych, model
  symulacji, algorytmy) po przeglądzie `reviewer` (dla technologii najpierw `researcher`), z ADR-em od razu `Accepted`.

## Overrides
<!-- Only values that differ from the defaults, each at the start of a line: "context-budget: <tokens>", "main-context: <notice> / <hard>". -->

## Notes
<!-- Free; anything else the engine should know. -->

### Research Remake'a

- Każde ustalenie ma znacznik **Observable** (widoczne dla gracza: zasady, liczby, czasy, kolejność zdarzeń, wygląd,
  UI) albo **Internal** (jak to robi Remake; kontekst dla design review, nie specyfikacja do skopiowania).
- Wyciągamy zachowanie, nie strukturę: zasady, automaty stanów, formuły, liczby, czasy, tabele, układ UI, układy
  binarne. Bez rekomendowania hierarchii klas Pascala.
- Cytaty `path:line` dotyczą repo Remake'a. Ustalenie dotknięte wpisem changelogu po r16397 jest oznaczone i opisuje
  też zachowanie r16397, jeśli kod lub wpis na to pozwalają.
- Ścieżkę kopii referencyjnej podaje brief. Raport: gęsty markdown, tabele zamiast prozy.

### Research technologii

Kryteria: dopasowanie do izometrycznego RTS-a 2D na sprite'ach (tysiące sprite'ów, teren kaflowy, deterministyczna
symulacja lockstep, UI wyglądające jak oryginał), integracja z CMake i CLion, wsparcie Windows, jakość API, utrzymanie,
licencja, rozmiar. Projekt hobbystyczny, prywatny, najpierw Windows.

### Design review

Dla każdego elementu projektu z briefu:

1. Klasyfikacja: Observable albo Internal (struktury danych, algorytmy, harmonogram, model encji, formaty, algorytm
   RNG, wątki).
2. Internal zgodny z Remake'iem: czy to najlepszy wybór przy determinizmie, modułowości, testowalności, wydajności na
   mapach 1024×1024, multiplayerze i replayach oraz prostocie. Jeśli nie, alternatywa z identycznym zachowaniem
   obserwowalnym, z nazwaną techniką.
3. Observable: czy projekt je zachowuje i co przypiąć testem z liczbami z oryginału.
4. Ukryte sprzężenia: wybór wewnętrzny przeciekający do zachowania widocznego, i jak zachować efekt bez sprzężenia.
5. Bez zmian rozgrywki dla samej zmiany; ulepszenia widoczne tylko jako propozycje do `deviations.md`.

Werdykt per element: **keep**, **replace** (z propozycją) albo **open** (z konkretnym pytaniem). Propozycje według
wpływu, z kosztem i ryzykiem; wygrywa najprostsze rozwiązanie wyraźnie lepsze. Recenzent czyta dokumenty z briefu
i fragmenty researchu, nie kod Remake'a.
