# Project contract

<!-- Kontrakt Heliotropa: czyta go silnik na starcie każdej sesji i każdy agent. Nagłówki sekcji i linie `klucz:` są
interfejsem silnika (czytają je hooki): nie zmieniać ich nazw. Treść po polsku. -->

## Project

KaM Reimagined: odtworzenie RTS-a Knights and Merchants (2000) w C++20 + OpenGL 4.6 na własnej, modułowej architekturze.
Kod: `src/<module>/`, testy: `tests/`, dane gry: `assets_src/`, dokumentacja: `docs/`. Moduły i graf zależności:
[docs/architecture/overview.md](../docs/architecture/overview.md). Repo prywatne na GitHubie.

## Language

- conversation: polski, niezależnie od języka wiadomości użytkownika
- user documents: polski (roadmapa)
- documents: polski (CLAUDE.md, ten kontrakt, `docs/`, README, raporty sesji)
- code, commits: angielski (kod, komentarze, identyfikatory, commity); identyfikatory, ścieżki i komendy zostają
  w oryginale
- guidance: explain

## Sessions

- start reading: none. Szczegółowy plan wycinków jest w [docs/roadmap.md](../docs/roadmap.md), sekcja
  „Następna sesja”; raport sesji wskazuje, które jej punkty czytać.
- end steps: zaktualizować w roadmapie status pozycji i plan wycinków, jeśli się zmieniły; commit raportu (i roadmapy)
  prosto na `main`, `docs(sessions): ...`.

## Documents

- sessions: docs/sessions/, committed
- decisions: docs/decisions/, committed. ADR `NNNN-<temat>.md` z szablonu `docs/decisions/0000-template.md`; status
  zmienia tylko brief; `Proposed` nie wiąże.
- roadmap: docs/roadmap.md, committed. Własny format (Następna sesja, Kolejka, Fazy, Stan gry, Kierunki produktu,
  Backlog).
- research: docs/research/, committed. Research KaM Remake w `docs/research/kam-remake/<temat>.md` (indeks:
  `README.md` w tym katalogu; Rules → Research Remake'a); research technologii w `docs/research/tech-stack/<temat>.md`
  (Rules → Research technologii).
- reviews: docs/design/reviews/, committed. Design review (Rules → Design review) przed ADR-em lub implementacją opartą
  na researchu.
- code-maps: docs/code-maps/, temporary
- optional: notatka projektowa: `docs/design/<temat>.md`, template: none, when: projekt mechaniki przed ADR-em
- optional: architektura: `docs/architecture/overview.md`, template: none, when: zmiana modułów lub grafu zależności
- existing:
  - `README.md` — opis dla człowieka: budowanie, sterowanie, CLI, struktura — przy zmianie sposobu budowania lub
    uruchamiania — orkiestrator (doc-writer)
  - `CLAUDE.md` — kilka faktów o projekcie i wskaźnik na ten kontrakt — rzadko, przy zmianie silnika — orkiestrator
  - `tools/README.md` — indeks narzędzi w `tools/` — przy dodaniu lub usunięciu narzędzia — orkiestrator
  - `docs/design/deviations.md` — rejestr odstępstw widocznych dla gracza (Rules → Zakres gry) — przy propozycji
    odstępstwa i decyzji użytkownika — orkiestrator
  - `docs/design/combat-recon/`, `docs/design/movement-recon/`, `docs/design/std2-recon/`,
    `docs/design/economy-recon/` — historyczne mapy kodu i diagnozy z wcześniejszych sesji, przypięte do commitów —
    nie aktualizowane; nowe mapy kodu idą do `code-maps:` — nikt
  - `docs/process/` — archiwum optymalizatora starego silnika agentów (sesje 1–13) — nie aktualizowane — nikt

Jedno miejsce na treść: zasady projektu (zakres gry, reguły kodu, budowanie, proces) w tym kontrakcie, decyzja
techniczna w ADR-ze, status i plan w roadmapie. Pamięć Claude zawiera tylko to, czego nie ma w repo.

## Pipeline

- **Mechanika:** `researcher` (research Remake'a) → notatka projektowa (orkiestrator) → `reviewer` (design review,
  raport w `docs/design/reviews/`) → ADR → `implementer` (kod, testy krytyczne z Rules → Testy, build, na końcu jeden
  przebieg szybkiego zestawu) → merge → `doc-writer`, jeśli zmieniło się API lub decyzja. Bez code review,
  `test-writer`a i poprawek w tej sesji (decyzja użytkownika, 2026-10-25): zachowanie widoczne w grze sprawdza
  użytkownik, błędy z gry idą do sesji poprawek.
- Szybki zestaw (`ctest --preset debug -LE slow`) implementer uruchamia raz, po buildzie; czerwony test naprawia tylko
  wtedy, gdy zepsuła go jego zmiana, i nie iteruje dalej nad testami. Pełny `check` biegnie w sesji przeglądowej.
  `verifier` tylko po konflikcie scalenia rozwiązanym przez orkiestratora.
- **Sesja przeglądowa** (gdy użytkownik ją zleci; raport sesji podaje rozmiar zakresu bez przeglądu): zakres od
  znacznika „Ostatni przegląd kodu” w roadmapie (sekcja „Stan gry”) do `main`. `reviewer` po modułach lub obszarach,
  `test-writer` dla logiki `sim` z ADR-u i liczb z researchu, poprawki jednym `implementer`em na obszar, pełny
  `check`, na końcu przesunięcie znacznika.
- **Technologia:** `researcher` (porównanie w `docs/research/tech-stack/`) → ADR.
- **Build i infrastruktura** (CMake, presety, FetchContent, CI): `implementer` → `verifier` (czysty configure, build
  i ctest).
- Wycinek z nowym ADR-em zajmuje dwie sesje. Pierwsza kończy się commitem ADR-u po design review i listą wycinków
  implementacji (cel, pliki, szacunek linii) w roadmapie; wolno w niej zlecać implementacje niezależne od tego ADR-u.
  Druga implementuje według ADR-u i roadmapy, a research czytają implementerzy według briefu.
- Rozmiar briefów (decyzja użytkownika, sesja 28: wycinki po 150–250k tokenów są za duże): research to jeden obszar
  pytań w ~300–500 liniach źródła Remake'a albo jeden plik danych, raport ≤ ~10 KB; notatka, przegląd lub ADR
  z wejściem ponad ~50k tokenów dzielone tematycznie (przegląd: każdy recenzent czyta tylko swoje zakresy linii);
  implementacja to jedna funkcja lub zmiana i najwyżej ~300 nowych linii kodu produkcyjnego; testy `test-writer`a to
  najwyżej ~0,5 linii testów na linię kodu wycinka. Research: najwyżej ~3 pytania z tych samych źródeł w jednym
  briefie; pytania z różnych plików Remake'a to osobne wycinki.
- Bramki: design review przed ADR-em lub implementacją opartą na researchu Remake'a; zielony build i szybki zestaw
  przed merge.

## Verification

Środowisko (PowerShell, przed każdą komendą builda):

```powershell
$cl = "D:\Programy\JetBrains\CLion 2026.2.3.1\bin"
$env:PATH = "$cl\cmake\win\x64\bin;$cl\ninja\win\x64;$cl\mingw\bin;$env:PATH"
$env:KR_KAM_REMAKE_DIR = "D:\Gry\KaM Remake Beta r16397"   # testy na prawdziwych danych gry
```

Gdy katalogu CLion nie ma (zmienia się po aktualizacji), znaleźć `CLion*` w `D:\Programy\JetBrains`.

check: cmake --preset debug; cmake --build --preset debug; ctest --preset debug
on-edit: none
checklist: none

- Formatowanie każdego zmienionego `.cpp`/`.hpp` przed buildem (bez `third_party/`):
  `& "$cl\..\plugins\clion-radler\DotFiles\windows-x64\clang-format.exe" -i <pliki>`.
- Worktree lub nowy katalog builda: źródła zależności z głównego checkoutu, bez pobierania (FetchContent potrafi
  zawisnąć bez limitu czasu). Do `cmake --preset debug` dodać
  `-DFETCHCONTENT_SOURCE_DIR_<NAZWA>=D:/Projekty/KamReimagined/build/debug/_deps/<nazwa>-src` dla ZLIB, GLFW, STB,
  YYJSON i CATCH2.
- Szybki zestaw w trakcie pracy: `ctest --preset debug -LE slow` (ok. 16 s). Pełny `ctest --preset debug` biegnie
  równolegle (4 zadania, preset) i trwa ok. 85–100 s; dolną granicę wyznaczają dwa testy kampanii `[slow]`. Pełny zestaw
  raz na wycinek przed merge. Katalog builda spoza presetu: `ctest --test-dir <katalog> -j 4`. Wyjście `ctest` do
  pliku w `$env:TEMP`, czytać podsumowanie i błędy.
- Równoległe buildy w jednym checkoucie lub worktree: każdy agent we własnym katalogu,
  `cmake --preset debug -B build/<nazwa>`.
- Gra i testy mają `libwinpthread-1.dll` obok exe (`cmake/KrRuntime.cmake`); `mingw\bin` w `PATH` jest potrzebny do
  builda, nie do uruchomienia testów.

## Definition of done

1. Build bez ostrzeżeń (ostrzeżenia są błędami); każdy zmieniony `.cpp`/`.hpp` przeszedł `clang-format -i`.
2. Szybki zestaw testów przechodzi; zmiana z kategorii krytycznych (Rules → Testy) ma testy.
3. Granice modułów zgodne z [overview.md](../docs/architecture/overview.md).
4. Spełnione reguły determinizmu (Rules → Kod).
5. Dokumentacja zaktualizowana, jeśli zmieniło się API lub decyzja.

## Rules

### Zakres gry

- Cel: ta sama gra w odczuciu, nie kopia 1:1.
- Wierne oryginałowi jest zachowanie obserwowalne: zasady, liczby, czasy, kolejność zdarzeń widoczna w grze, wygląd,
  UI. Mechaniki i technologię wolno zmieniać i ulepszać.
- Odstępstwo widoczne dla gracza jest decyzją użytkownika: orkiestrator wpisuje je jako propozycję do
  [deviations.md](../docs/design/deviations.md), implementacja rusza po akceptacji. Zmiana wewnętrzna, której gracz nie
  widzi, nie jest odstępstwem.
- Nie dodajemy treści wymagających nowej grafiki: jednostek, budynków ani elementów UI spoza oryginalnych zasobów.

### KaM Remake

- [KaM Remake](https://github.com/reyandme/kam_remake) (Delphi/Pascal) jest referencją zachowania, liczb, formuł,
  układu UI i formatów zasobów. Nie jest wzorcem kodu.
- Wnętrze (struktury danych, algorytmy, harmonogram aktualizacji, model encji, formaty) wybieramy według kryteriów:
  poprawność, wydajność, modułowość, koszt utrzymania. Rozwiązanie Remake'a przyjmujemy tylko wtedy, gdy wygrywa.
- Kodu Remake'a (AGPLv3) nie kopiujemy, nawet fragmentów; czytamy go tylko jako referencję zachowania.
- Kopia referencyjna: `D:\Projekty\kam_remake_ref` (checkout `c24539f`), tylko do odczytu i niezaufana: nie budujemy
  jej, nie uruchamiamy, nie modyfikujemy. Ścieżkę podaje brief.
- Wzorcem zachowania jest wydanie r16397 (instalacja gry), nie nowszy checkout. Zmiany po r16397 wymienia sekcja
  `KaM Remake Beta r_____` na początku `Changelog.txt` w kopii; nie są wzorcem, dopóki orkiestrator ich nie przyjmie.
- Zasoby gry importujemy przy buildzie z instalacji Remake'a (wersja zamrożona); w repo nie ma grafiki ani plików
  skopiowanych z Remake'a. Szczegóły: [ADR-0003](../docs/decisions/0003-asset-pipeline.md).

### Research Remake'a

- Każde ustalenie ma znacznik **Observable** (widoczne dla gracza: zasady, liczby, czasy, kolejność zdarzeń, wygląd,
  UI) albo **Internal** (jak to robi Remake; kontekst dla design review, nie specyfikacja do skopiowania).
- Wyciągamy zachowanie, nie strukturę: zasady, automaty stanów, formuły, liczby, czasy, tabele, układ UI, układy
  binarne. Bez rekomendowania hierarchii klas Pascala.
- Cytaty `path:line` dotyczą repo Remake'a. Ustalenie dotknięte wpisem changelogu po r16397 jest oznaczone i opisuje
  też zachowanie r16397, jeśli kod lub wpis na to pozwalają.
- Raport: gęsty markdown, tabele zamiast prozy.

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

### Kod

- C++20, CMake ≥ 3.28, Ninja, MinGW-w64 (GCC) z CLion. Ostrzeżenia są błędami. Formatowanie: `.clang-format`, bez
  komentarzy `// namespace ...` przy zamykających klamrach.
- Wszystkie biblioteki są budowane z projektem (FetchContent w `cmake/Dependencies.cmake`, statyczne libgcc
  i libstdc++, `libwinpthread-1.dll` obok exe) i dołączane do gry; użytkownik niczego nie instaluje osobno.
- Namespace `kr::<module>`. Nagłówki publiczne: `src/<module>/include/kr/<module>/*.hpp`, implementacja:
  `src/<module>/src/`.
- Nazewnictwo: typy `PascalCase`, funkcje i zmienne `camelCase`, pola prywatne `m_camelCase`, stałe `kPascalCase`,
  pliki `snake_case.hpp/.cpp`.
- Moduł linkuje tylko zależności z grafu w overview.md (`kr_add_module(... DEPS ...)`).
- Symulacja jest deterministyczna: brak `float`/`double` w stanie (fixed-point/int), własny RNG, brak czasu ściennego,
  brak niezainicjowanych danych, wynik nie zależy od kolejności iteracji kontenerów haszujących ani od adresów
  w pamięci.
- Symulacja nie zna renderera, UI, audio ani platformy. W górę komunikuje się zdarzeniami i odczytem stanu, w dół
  dostaje komendy.
- Dane gry (statystyki jednostek, budynków, towarów) są w plikach danych, nie w tabelach w kodzie.
- Bez globalnych singletonów; zależności przekazywane jawnie.
- Nowa lub podbita zależność zewnętrzna tylko za jawną zgodą w briefie.
- Komentarze wyjaśniają „dlaczego”, nie „co”.

### Testy

- Catch2 v3, układ `tests/<module>/<feature>_test.cpp`, rejestracja w `tests/CMakeLists.txt`.
- Testujemy zachowanie obserwowalne przez publiczne nagłówki, nie wnętrze.
- Symulacja: test determinizmu (ten sam seed i te same komendy → identyczny hash stanu), gdy dotyczy.
- Liczby z researchu oryginału są oczekiwaniami testu, z odsyłaczem do raportu.
- Testy krytyczne, pisane w wycinku implementacji: błędy, których nie widać od razu w grze, a które bolą później.
  Determinizm (ten sam seed i komendy → ten sam hash), zapis i odczyt, parsery i formaty danych, przekształcenia
  danych gry. Tylko to, co zmiana dotyka; zwykle kilka przypadków, nie zestaw.
- Pozostałe testy pisze `test-writer` w sesji przeglądowej: logika `sim` z ADR-u i liczb z researchu, przypadki
  brzegowe wynikające ze specyfikacji. Zachowanie widoczne w grze sprawdza użytkownik.
- Czego nie piszemy: testów stałych i tabel przepisanych z plików danych, trywialnych akcesorów, powtórzeń
  implementacji krok po kroku, testów pikseli dla decyzji wizualnych przed akceptacją użytkownika.
- Przypadek trwający ponad ~1 s dostaje tag `[slow]`.

## User decisions

Zawsze do użytkownika (D3): wygląd i odczucie rozgrywki; odstępstwa od oryginału widoczne dla gracza; kierunek
i zakres gry; licencje; publikacja; force-push, przepisywanie historii, usuwanie zdalnych gałęzi.

Orkiestrator decyduje sam, z wpisem w logu decyzji i wzmianką w raporcie końcowym:

- decyzje architektoniczne dające się ocenić obiektywnie (nowa zależność zewnętrzna, granice modułów, formaty danych,
  model symulacji, algorytmy): po przeglądzie `reviewer` (dla technologii najpierw `researcher`), ADR od razu
  `Accepted`;
- commit, push i merge.

## Budgets

context-budget: 100k
main-context: 150k / 200k

## Agents

- model overrides: implementer dla wycinków `sim`: opus (determinizm, zgodność z Remake'iem); implementer dla
  pozostałych modułów i infrastruktury oraz poprawek po review: sonnet; test-writer: sonnet; researcher: sonnet;
  doc-writer: haiku
- Obniżenie do sonnet to próba od sesji 17: wycinek danego rodzaju wraca na opus, gdy review lub gra pokażą w nim
  więcej błędów niż przedtem.
- project agents: none

## Conventions

- commits: [Conventional Commits](https://www.conventionalcommits.org/) po angielsku, zakres = moduł
  (`feat(sim): add deterministic RNG`, `fix(assets): handle empty rxx entries`); commit po każdym zweryfikowanym
  kroku, nie zbiorczo na końcu sesji; gdy pracuje kilku agentów, każdy commituje tylko jawnie wymienione pliki
  (bez `git add -A`); committed by: orchestrator when a slice is done
- branches: `feat/<obszar>-<krótko>`, `fix/...`, `docs/...`, `chore/...`; zmiany tylko w dokumentacji albo typu
  `chore` prosto na `main`; gałąź funkcji scalana po zielonym buildzie i szybkim zestawie; `main` zawsze się buduje.
- nigdy: force-push na `main`, commit zasobów gry, commit sekretów.
