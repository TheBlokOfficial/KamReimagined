# tools

Narzędzia pomocnicze projektu.

## Narzędzia

`kr.ps1`: polecenia na co dzień z terminala, `tools/kr.ps1 <czasownik>`: `configure`, `build [cel]`, `run [opcje gry]` (buduje grę przez kolejkę i uruchamia ją z normalnym priorytetem), `test [regex nazwy]` (szybki zestaw; `-Full` całość), `check`, `format [-All]` (clang-format na zmienionych plikach). `-Release` używa `build/release` (RelWithDebInfo), `-BuildDir` innego katalogu (worktree). Opis i alias `kr` w `$PROFILE`: root README, sekcja Building.

`env.ps1`: dołączany (dot-source) przez `kr.ps1` i `check.ps1`; wskazuje narzędzia (cmake, ninja, g++, clang-format) w kolejności: folder z `KR_TOOLCHAIN` albo z `$KrToolchain = "<folder>"` w ignorowanym przez git `tools/toolchain.local.ps1` (układ: `mingw64\bin`, `cmake\bin`, `ninja`), potem `PATH`, potem najnowszy CLion z `D:\Programy\JetBrains` (wystarczy zainstalowany, nie musi być uruchomiony). Brak narzędzia daje czytelny błąd. Ustawia też `KR_KAM_REMAKE_DIR` (domyślnie `D:\Gry\KaM Remake Beta r16397`), jeśli nie jest ustawione; czyta je importer przy budowaniu (i testy porównujące z instalacją), gra już nie.

`check.ps1`: build i testy jednego katalogu budowania, w kolejce na całą maszynę (mutex) i z obniżonym priorytetem, żeby równoległe worktree nie dzieliły procesora; uruchomienie: `tools/check.ps1` (główny checkout, szybki zestaw), `-BuildDir build/<nazwa>` w worktree, `-Config release`, `-Target`, `-NoTests`, `-Full`, `-Filter <regex>`.

Zrzut metryk ruchu ze scenariuszy (ukryty test, poza ctest): zbudować `tools/check.ps1 -BuildDir build/<nazwa> -Target kr_content_tests -NoTests`, ustawić `$env:KR_METRICS='squad_corner,squad_gap1'` (nazwy plików scenariuszy), opcjonalnie `KR_METRICS_TICKS` (długość biegu; dla pliku bez oczekiwań ok. 800) i `KR_METRICS_OUT` (plik wyjściowy), potem `build/<nazwa>/tests/kr_content_tests.exe "[.metrics]"`. Dla każdej grupy: tick ułożenia na miejscach, pierwszy krok, najdłuższy postój, liczba postojów ≥10 i ≥30, odesłania na miejsce, szczyt startów, kroki i zawrócenia.

`package.ps1`: buduje przenośną paczkę `KamReimagined-<wersja>-win64.zip` (wersja z `project(VERSION)`), w tej samej kolejce co `check.ps1`; konfiguruje `build/package` jako Release bez testów, buduje, uruchamia `cpack` i wypisuje ścieżkę zipa; uruchomienie: `tools/package.ps1` (`-BuildDir`). W paczce: exe bez okna konsoli (stderr idzie do `log.txt` obok exe), `libwinpthread-1.dll`, `data/` (z paczkami runtime `data/packs/`), `Maps/` i `Campaigns/`; gra nie czyta w runtime instalacji Remake (ADR-0035), czyta ją tylko importer `asset_import` przy budowaniu (`KR_KAM_REMAKE_DIR` jest potrzebne do konfiguracji i budowy, nie do uruchomienia; reguły w `cmake/KrPackage.cmake`). Paczka tylko do prywatnego użytku (ADR-0033). Zapisy, `settings.json`, `log.txt` i `crash.log` leżą obok exe, więc folder po rozpakowaniu musi być zapisywalny (nie Program Files). Test: rozpakować poza repo, uruchomić bez `KR_KAM_REMAKE_DIR`, w `log.txt` ma być `menu ready`.
Kroki ręcznie, gdyby trzeba je było wykonać bez skryptów (narzędzia na `PATH`, na przykład po `. tools/env.ps1`):

| Krok | Komenda | Czas |
|---|---|---|
| Formatowanie zmienionych `.cpp`/`.hpp` (poza `third_party/`) | `tools/kr.ps1 format` albo `clang-format -i <pliki>` | |
| Szybki zestaw | `ctest --preset debug-quick` | ~13 s na bezczynnej maszynie |
| Pełne sprawdzenie | `cmake --preset debug; cmake --build --preset debug; ctest --preset debug` | build, potem ~160 s ctest |

Drugi katalog budowania (worktree): `cmake --preset debug -B build/<nazwa>`, budowanie `cmake --build <katalog>` (bo
`--preset` odrzuca `-B`), testy `ctest --test-dir <katalog> -j 4`. Źródła zależności bierze z głównego checkoutu, bo
FetchContent potrafi zawisnąć bez timeoutu: dla każdej z ZLIB, GLFW, STB, YYJSON, MINIAUDIO i CATCH2
`-DFETCHCONTENT_SOURCE_DIR_<NAZWA>=D:/Projekty/KamReimagined/build/debug/_deps/<nazwa>-src` (`check.ps1 -BuildDir` robi to sam).
`code_metrics.py` (`tools/agent_usage/`): mierzy modularność kodu i koszt kontekstu pracy w danym miejscu (rozmiary plików i funkcji, domknięcie includów każdego `.cpp`, fan-in/fan-out, dokumentacja interfejsów, historia gita); uruchomienie: `python tools/agent_usage/code_metrics.py --repo . --out <katalog>`, wynik to CSV-y i `summary.md`.

`heat_map.py` (`tools/heat_map/`): mapa cieplna kodu `src/` do ustalania kolejności refaktoryzacji (długość i złożoność cyklomatyczna funkcji oraz duplikaty z `lizard`, macierz dostępu do stanu `World`/`House`/`Unit` per plik `.cpp`, churn, współzmiany i hotspoty z gita); narzędzie deweloperskie, poza budową gry; instalacja `lizard`: `python -m pip install -r tools/heat_map/requirements.txt`; uruchomienie: `python tools/heat_map/heat_map.py --repo . --out <katalog>`, wynik to CSV-y i `summary.md`.

`analyze_transcripts.py` (`tools/agent_usage/`): liczy koszt tokenów z transkryptów sesji i agentów Claude Code (świeże wejście, zapis i odczyt cache, wyjście), przypisuje koszt kontekstu kategoriom treści i wykrywa powtórne odczyty plików; ceny w `pricing.json`; uruchomienie: `python tools/agent_usage/analyze_transcripts.py --projects <katalog sesji> --out <katalog>`, wynik to CSV-y, `summary.json` i `summary.md`.

`market_ratios` (`tools/market_ratios/`): odtwarza offline wzór cen Remake w arytmetyce float32 i zapisuje tabelę przeliczników targu `assets_src/wares/market_ratios.json` wraz z raportem bliskich remisów; uruchomienie: `market_ratios <plik.json>` po zbudowaniu celu `market_ratios`.

`asset_import` (`tools/asset_import/`): przy budowie czyta skrypty Pascala misji kampanii z instalacji Remake (`Campaigns/*/<misja>/<misja>.script`) i zapisuje `data/unlocks/<kampania>/<misja>.unlock.json` (blokady domów, ADR-0026); uruchomienie: `asset_import [--events] <kamDir> <dataDir> <misja>...`, wywoływane przez `src/app/CMakeLists.txt` dla 22 skryptowych misji TSK i TPR (blokady ręki 0; skrypt poza ramą kończy import błędem). Z `--events` zapisuje `data/events/<kampania>/<misja>.events.json` (komunikaty czasowe z `OnTick`, ADR-0031) dla wszystkich 34 misji; misja bez zdarzeń nie dostaje pliku. Tryb `--packs` odrzuca instalację Remake, której pliki wejściowe różnią się rozmiarem lub hashem od `assets_src/import/input_files.json` (błąd wskazuje plik; foldery kopiowane bez zmian nie są objęte). Po przyjęciu nowej wersji Remake odtwarza się zapis: `asset_import --record-inputs <kamDir> <assetsSrc>` (nadpisuje `input_files.json`; szczegóły: [runtime-packs.md](../docs/design/runtime-packs.md), S7).

`no_world_include.cmake` (`tools/ai_boundary/`): pilnuje granicy modułu `ai` (ADR-0030), czyli że nic pod `src/ai` nie włącza `kr/sim/world.hpp` i kontrolery czytają świat tylko przez `sim::PlayerView`; uruchamiany przez ctest jako `ai.boundary.no_world_include` w szybkim zestawie, ręcznie: `cmake -DMODULE_DIR=src/ai -P tools/ai_boundary/no_world_include.cmake`.

Log awarii (`src/platform/src/crash_handler.cpp`): przy awarii gry (naruszenie dostępu, `abort` w tym nieudany `assert`, `std::terminate`) dopisuje się raport do `crash.log` obok `kam_reimagined.exe`: powód, ostatnie wyjście stderr (tekst `Assertion failed: ...`; assert działa tylko w Debug), i stos jako `moduł+RVA` na ramkę (dla ramek z gry dodatkowo `a2l=0xADRES`). Adresy rozwiązuje offline narzędzie z MinGW (ten sam build, który padł): `addr2line -e kam_reimagined.exe -f -C -p -i 0xADRES...` (adresy z `a2l=`; to `0x140000000` + RVA). Ramki wywołujące mają adres cofnięty o 1 bajt, żeby wskazywały wywołanie. Test ręczny, tylko Debug: `kam_reimagined --crash-test=segv|abort|assert|throw`.

Każde nowe narzędzie leży we własnym podkatalogu `tools/<nazwa>/` i dostaje tu wpis: nazwę, podkatalog i jedno zdanie opisu.

`window_spike` (`tools/window_spike/`): tymczasowy spike, samo okno GLFW z hintami gry (bez własnej procedury okna), do porównania animacji maksymalizacji; cel wyłączony domyślnie: `cmake --preset debug -DKR_BUILD_WINDOW_SPIKE=ON`, potem zbudować cel `window_spike`.
