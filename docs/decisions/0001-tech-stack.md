# ADR-0001: Stos technologiczny

- **Status:** Accepted (2026-10-18, rewizja 2 po uwagach użytkownika)
- **Changed by:** ADR-0041
- **Changed by:** ADR-0053
- **Data:** 2026-10-18
- **Poziom decyzji:** D2

## Kontekst
- **Gra:** RTS 2D (izometryczne sprite'y, siatka kafli), tysiące jednostek, deterministyczna symulacja.
- **Środowisko:** Windows, IDE JetBrains CLion.
- **Wymagania użytkownika:**
  - C++ + OpenGL
  - GLFW zamiast SDL
  - gra samowystarczalna: wszystkie zależności dostarczane razem z grą, nic nie instaluje się osobno

## Decyzja

| Obszar | Wybór | Uzasadnienie |
|---|---|---|
| Język | **C++20** | Dojrzałe wsparcie w GCC (koncepty, `std::span`, `std::format`). |
| Toolchain | **MinGW-w64 (GCC) + CMake + Ninja z CLion** | Dołączone do CLion, zero instalacji, debugowanie przez GDB. |
| Build | **CMake ≥ 3.28 + presets** | Natywnie w CLion. |
| Zależności | **CMake FetchContent** (wersje przypięte do tagów) | Biblioteki budowane ze źródeł razem z grą, bez zewnętrznego menedżera i tripletów MinGW. |
| Dystrybucja | **Statyczne `libgcc`/`libstdc++`**, `libwinpthread-1.dll` dołączany obok exe (bez ogólnego `-static`) | Gra = exe + DLL runtime + dane. Jedyna zależność systemowa to sterownik GPU (OpenGL). |
| Okno/wejście | **GLFW 3.4** | Preferencja użytkownika. Lekkie, stabilne. Audio i reszta osobno. |
| Grafika | **OpenGL 4.6 core** + loader **glad2** | 4.6 obsługują wszystkie aktualne sterowniki na Windows. Renderer schowany za własnym API. |
| Matematyka (render) | **glm** | Tylko render i UI. Symulacja używa fixed-point z `core`. |
| Audio | **miniaudio** | Jedna biblioteka header-only: miksowanie, WAV z pamięci, OGG/MP3, panning. Bez DLL. |
| Kompresja | **zlib** | Wymagana przez archiwa `.rxx`/`.rxa`. |
| Obrazy | **stb_image** | PNG (zasoby źródłowe, narzędzia). |
| Testy | **Catch2 v3** | Integracja z CTest i runnerem testów w CLion. |
| Logowanie | **spdlog** (do potwierdzenia przy pierwszym użyciu) | Szybkie, wygodne formatowanie. |

**Odłożone do chwili, gdy moduł ich potrzebuje:**
- UI narzędziowe (Dear ImGui lub inne); dotyczy tylko narzędzi deweloperskich, UI gry jest własne
- język skryptów misji
- biblioteka sieciowa
- format definicji gry

## Rozważone alternatywy
- **SDL3:** pełniejsza (audio, gamepady), ale użytkownik woli GLFW, a audio pokrywa miniaudio.
- **MSVC (VS Build Tools):** wymaga dodatkowej instalacji, a nie daje nam przewagi, bo symulacja w fixed-point nie zależy od kompilatora.
- **vcpkg / Conan:** dodatkowe narzędzie, a triplety MinGW w vcpkg są społecznościowe. FetchContent wystarcza przy kilku bibliotekach.
- **OpenGL 4.5:** brak powodu, by nie brać 4.6.
- **Vulkan / bgfx:** nadmiar złożoności dla gry 2D.

## Konsekwencje
- Pierwsze zależności (Catch2) dodaje `build-doctor` przez FetchContent w `cmake/Dependencies.cmake`.
- zlib v1.3.2 (statycznie, własny target ze źródeł, linkowany przez `data`) i stb_image (przypięty commit, tylko testy) dodane w `cmake/Dependencies.cmake` (decyzja D2).
- Pierwsza konfiguracja pobiera i buduje źródła bibliotek, więc trwa dłużej.
