# ADR-0001: Stos technologiczny

- **Status:** Proposed
- **Data:** 2026-10-18
- **Poziom decyzji:** D2

## Kontekst
Nowa gra RTS 2D (izometryczne sprite'y, siatka kafli), tysiące jednostek, deterministyczna symulacja (lockstep, replaye),
zasoby z KaM Remake. Platforma docelowa: Windows. Użytkownik zaproponował C++ + OpenGL.

## Decyzja (proponowana)

| Obszar | Wybór | Uzasadnienie |
|---|---|---|
| Język | **C++20** | Dojrzałe wsparcie w MSVC (koncepty, `std::span`, `std::format`), bez ryzyk połowicznego C++23. |
| Build | **CMake ≥ 3.28 + Ninja + presets** | Standard branżowy, dobre wsparcie IDE i agentów. |
| Zależności | **vcpkg (manifest mode)** | Powtarzalne wersje, integracja z CMake, wszystko poniżej jest w vcpkg. |
| Kompilator | **MSVC** (później clang-cl do tidy/sanitizerów) | Natywny na Windows. |
| Platforma | **SDL3** | Okno, kontekst GL, wejście, timery, ścieżki, okna dialogowe w jednym. Pełniejsza niż GLFW. |
| Grafika | **OpenGL 4.5 core** + loader **glad2** | DSA upraszcza kod; renderer schowany za własnym API, więc podmiana backendu jest możliwa. |
| Matematyka (render) | **glm** | Tylko w render/ui. Symulacja używa własnego fixed-point z `core`. |
| Audio | **miniaudio** (+ stb_vorbis) | Jedna biblioteka: miksowanie, WAV/OGG, brak DLL (zastępuje BASS i libzplay z Remake'a). |
| Kompresja | **zlib** | Wymagana przez archiwa `.rxx` i zapisy. |
| UI deweloperskie | **Dear ImGui** | Debug overlay, inspektor encji, narzędzia. UI gry: własne, w stylu KaM. |
| Logowanie | **spdlog** | Szybkie, z `std::format`/fmt. |
| Testy | **Catch2 v3** | Prosty, dobra integracja z CTest. |

Konwencje i wymuszanie granic modułów: `CLAUDE.md`, `cmake/KrModule.cmake`.

## Rozważone alternatywy
- **GLFW** zamiast SDL3: tylko okno i wejście, audio i reszta osobno. Odrzucone.
- **Vulkan/bgfx**: dla gry 2D z prostymi sprite'ami to nadmiar złożoności. Zostaje jako opcja dzięki abstrakcji renderera.
- **OpenGL 3.3**: szersza kompatybilność, ale bez DSA. Docelowy sprzęt (Windows, współczesne GPU) ma 4.5.
- **Conan / FetchContent**: vcpkg jest prostszy w tym zestawie bibliotek. FetchContent zostaje dla pojedynczych przypadków.
- **Silnik (Godot/Unity)**: sprzeczne z celem (własna architektura, pełna kontrola nad determinizmem).

## Decyzje odłożone (osobne ADR-y)
- Model encji symulacji (ECS/EnTT vs własne pule), format definicji gry, język skryptów misji, biblioteka sieciowa.

## Konsekwencje
- Trzeba zainstalować VS Build Tools (C++), CMake i Ninja (są w VS) oraz vcpkg.
- Po akceptacji: `build-doctor` dodaje `vcpkg.json`, toolchain w presetach i Catch2 w `tests/`.
