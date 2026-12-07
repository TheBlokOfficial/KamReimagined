# F-164b mapping: crash handler (stack to a log file)

Slice (docs/status.md:63): "Obsluga awarii: przy crashu stos wywolan (z symbolami, gdy sa) do pliku logu obok gry, bez
nowej biblioteki". Motivation: F-164 (docs/status.md:62), an assert in `src/sim/src/world.cpp:1043`.

Size: **read/write = ~110/~190** lines, plus ~40k build/test/fix. Fits one sonnet agent; no split.

## 1. Entry points, module graph, logging conventions

Entry points (verified by Grep `int main`):
- Game: `src/app/src/main.cpp:9` (`kam_reimagined`). Console subsystem: no `-mwindows` / `WIN32_EXECUTABLE` anywhere in
  CMake, so stderr exists.
- Tools: `tools/asset_import/src/main.cpp`, `tools/market_ratios/main.cpp`, `tools/window_spike/main.cpp`. Out of scope.

Module graph (docs/architecture/overview.md:45 and :56):
```
| `platform` | Okno, kontekst GL, wejscie, czas, system plikow, watki (GLFW) | core |
| `app` | `main()`, konfiguracja (sciezki z `platform::installDir`), zlozenie zaleznosci | game, platform |
```
Fit: new file pair in `platform` (OS-specific, depends only on core; already includes `<windows.h>` in
`src/platform/src/install_dir.cpp:5-7`). `app` calls it first thing in `main`. `platform::installDir()` gives the
"next to the exe" directory, so no new dependency.

Logging convention: no logger. Only `std::fprintf(stderr, "warning: ...")` / `"error: ..."` (e.g.
`src/app/src/main.cpp:14`, `src/game/src/application.cpp:51,329`, `src/content/src/world_assembly.cpp:96`). No log files.

## 2. Verbatim excerpts

`src/app/src/main.cpp:1-25`
```cpp
#include <kr/game/application.hpp>
#include <kr/platform/install_dir.hpp>

#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

int main(int argc, char** argv) {
    const std::vector<std::string_view> args(argv + (argc > 0 ? 1 : 0), argv + argc);
    auto commandLine = kr::game::parseCommandLine(args);
    if (!commandLine.ok()) {
        const std::string usage(kr::game::kCommandLineUsage);
        std::fprintf(stderr, "error: %s\n%s\n", commandLine.error.c_str(), usage.c_str());
        return 2;
    }
    if (const auto installDir = kr::platform::installDir(); !installDir.empty()) {
        commandLine.options.dataDir = installDir / "data";
        ...
    }
    return kr::game::runApplication(commandLine.options);
}
```

`src/platform/CMakeLists.txt:1-19`
```cmake
kr_add_module(platform
        DEPS core
        SOURCES
        src/input.cpp
        src/install_dir.cpp
        src/recycle.cpp
        src/window.cpp)
...
# SHFileOperationW (recycle bin) lives in shell32; window placement and DWM attributes in user32 and dwmapi.
if(WIN32)
    target_link_libraries(kr_platform PRIVATE shell32 user32 dwmapi)
endif()
```
Precedent: system DLL import libs are already linked per module (shell32, user32, dwmapi).

`src/platform/include/kr/platform/install_dir.hpp:7-9`
```cpp
// Directory of the running executable, where the game's data, maps, settings and saves live. Empty when
// the operating system cannot tell; callers then fall back to the working directory.
[[nodiscard]] std::filesystem::path installDir();
```

`CMakeLists.txt:16-22` (runtime) and `CMakePresets.json:14,20` (build types)
```cmake
if(MINGW)
    add_link_options(-static-libgcc -static-libstdc++)
```
Presets: `debug` = Debug, `release` = RelWithDebInfo. CMake defaults: Debug `-g`, RelWithDebInfo `-O2 -g -DNDEBUG`.
No `-s` strip flag anywhere (Grep). Consequence: **`assert` is compiled out in RelWithDebInfo (NDEBUG)**, so the F-164
assertion only fires in Debug builds; the exe keeps DWARF and a COFF symbol table in both.

Spec row: docs/status.md:63 (quoted above). Warnings are errors (`cmake/KrModule.cmake:14-16`), so handler code must be
`-Wconversion`-clean; casts of `DWORD`/`PVOID` need care.

## 3. Feasible approach, no new library (from knowledge of the Win32/MinGW runtime; NOT built or run here)

Install in `kr::platform::installCrashHandler(const std::filesystem::path& logPath)`, called first in `main`:

1. `SetUnhandledExceptionFilter(filter)`: access violation, illegal instruction, stack overflow (needs reserved stack
   via `SetThreadStackGuarantee`, optional), divide by zero. kernel32, linked by default.
2. `std::signal(SIGABRT, handler)`: `assert` -> `_assert` -> `abort()`. In the MinGW C runtime `abort()` does
   `raise(SIGABRT)` and then terminates without raising an SEH exception, so the unhandled-exception filter does NOT
   see it. The signal handler runs on the aborting thread, so the stack is the assert's. Also `SIGFPE`/`SIGILL`/`SIGSEGV`
   as a fallback.
3. `std::set_terminate(handler)`: unhandled C++ exception, throw from `noexcept`; libstdc++ calls `terminate` ->
   `abort`, so (2) would also catch it, but terminate gives the chance to log `current_exception()` `what()`.
4. `_set_abort_behavior`/`_set_invalid_parameter_handler`: optional, skip.
5. Handler body: open the log with `CreateFileW` + `WriteFile` (avoid heap and stdio where possible), write a header
   (exception code/signal, thread id, build type), walk the stack, write, `FlushFileBuffers`, then terminate with
   `TerminateProcess`/`_exit(3)` (do not return from an access-violation filter).

Stack walk without dbghelp (recommended): loop `RtlLookupFunctionEntry` + `RtlVirtualUnwind` (ntdll via kernel32,
x64 unwind data `.pdata`, which GCC on Win64 emits). Start from `ExceptionInfo->ContextRecord` for SEH, from
`RtlCaptureContext` for signal/terminate. `CaptureStackBackTrace` is simpler but in an SEH filter it starts in the
handler's stack (frames of `KiUserExceptionDispatcher` first); acceptable, the loop with the context record is exact.

Each frame is logged as `module+0xOFFSET (abs 0xADDR)` using `GetModuleHandleExW(FROM_ADDRESS|UNCHANGED_REFCOUNT)` and
`GetModuleFileNameW`; log also the exe image base (`GetModuleHandleW(nullptr)`) so the line is reproducible.

### Symbols (decision, see 6)
- GCC emits DWARF (`-g`); dbghelp reads PDB natively, DWARF not, so `SymFromAddr` gives no names for DWARF-only
  code. dbghelp can read the COFF symbol table of an unstripped MinGW exe (function names without line numbers);
  this is **unverified**, treat as a bonus only.
- Reliable path: raw addresses in the log, resolved offline with
  `addr2line -e kam_reimagined.exe -f -C -p <abs addresses>` (binutils from the CLion MinGW; needs the exact build that
  crashed, so the log should also hold the exe's timestamp or size; a build id is not available by default).
- Optional cheap improvement: the handler could pre-read nothing; do not parse DWARF in-process (too large).

## 4. Capturing the assertion message

`_assert(msg, file, line)` in the MinGW runtime prints `Assertion failed: <expr>, file <f>, line <n>` to stderr (the
F-164 report text matches, docs/status.md:62), then `abort()`. The message is therefore not available in the SIGABRT
handler. Options:
- A. Tee stderr: at install, `CreatePipe`, `SetStdHandle(STD_ERROR_HANDLE)`, `_open_osfhandle` + `dup2` onto fd 2, and a
  reader thread that writes to the original stderr and to the log (rotating `crash.log` is only created on a crash; the
  tee would keep a ring of the last N KB in memory and dump it in the handler). Console output keeps working, the
  assertion text lands in the crash log. ~50 extra lines; asynchronous, so the handler must wait briefly (e.g.
  `Sleep(50)`) for the reader to drain.
- B. `freopen(stderr)` to the log file at start: trivial (3 lines), but the console shows nothing (the owner runs from
  CLion and reads stderr). Not recommended.
- C. Own `_assert`/`KR_ASSERT` macro: replacing the CRT symbol is fragile with the import library; a project macro
  means touching ~60 `assert(` sites (Grep in `src/`). Not recommended for this slice.
Recommendation: A, with the ring buffer held in a static array (no heap use in the handler). Unverified on this
toolchain; the implementer should check that `fd 2` redirection also captures `std::fprintf(stderr, ...)` from other
threads (it should).

## 5. Test

No automated test is critical: handlers are a one-off platform shim, nothing in saves, determinism or parsers (CLAUDE.md
Tests). Manual check for the owner: a hidden `--crash-test=segv|abort|assert|throw` handled in `app/main.cpp` before
`parseCommandLine` (otherwise the game's parser rejects it, see `main.cpp:11-16`), only compiled when `!NDEBUG` or
always, owner's call. Owner runs a Debug build with each kind, opens `crash.log` next to the exe, checks the header, the
frames, and that `addr2line` resolves the top frame to `main.cpp`. For `assert`: the log holds the `Assertion failed`
line when option A is used.

## 6. Decisions for the owner

1. **dbghelp.dll**: it is a Windows system DLL, no new library to ship (Dependencies.cmake only governs fetched
   libraries; system libs already linked in `src/platform/CMakeLists.txt:17-19`), but it adds nothing for DWARF.
   Recommendation: do not link it; the RtlVirtualUnwind walk plus offline `addr2line` needs only kernel32. Runner-up:
   dbghelp `StackWalk64` + `SymFromAddr` for COFF names (needs `dbghelp` in the `if(WIN32)` link line).
2. Tee stderr (A) vs. crash log without the assert text (stack only). Recommendation: A.
3. Where: `crash.log` next to the exe (`installDir()`), overwritten per crash or appended. Recommendation: append, with
   a timestamp (`GetSystemTime`; wall-clock is allowed outside the sim).
4. Hidden `--crash-test` switch in main.cpp (see 5). Recommendation: yes, Debug only.

## 7. Size

Read beyond excerpts: ~0 (excerpts above total ~110 lines; the implementer may skim `install_dir.cpp:1-34`, 34 lines).
Write: `crash_handler.hpp` ~20, `crash_handler.cpp` ~150 (handlers, unwind, module lookup, tee), `main.cpp` +~10,
`src/platform/CMakeLists.txt` +1, status/docs ~5. Total ~190. Row size: `110/190`. Agent: sonnet (platform, not sim).
