# ADR-0053: A standalone WinLibs toolchain and the Zed editor

- **Status:** Accepted
- **Date:** 2026-12-22
- **Decided by:** user (see [contract](../../.claude/heliotrop/contract.md), section User decisions)

## Context
The compiler, CMake, Ninja, the debugger and clang-format came from the CLion installation. The owner works in the Zed
editor and no longer wants the build to depend on CLion or anything bundled with it.

## Decision
The toolchain is the WinLibs distribution (GCC 16, UCRT, POSIX threads) unpacked to `D:\Programy\winlibs`, which holds
every tool in `mingw64\bin`: the compiler, CMake, Ninja, GDB, LLDB, clangd, clang-format and ccache. `tools/env.ps1`
looks in `KR_TOOLCHAIN` or `tools/toolchain.local.ps1`, then in that folder, then on `PATH`. Nothing looks for CLion.

The executables are linked with `-static`, so no compiler runtime DLL is shipped beside them or in the release packages.

The Zed configuration is committed (`.clangd`, `.zed/settings.json`, `.zed/tasks.json`, `.zed/debug.json`), machine paths
included. Tasks go through `tools/kr.ps1`, so the editor and the terminal run the same commands. Debugging uses GDB over
its debug adapter protocol, with CodeLLDB as the fallback.

## Alternatives considered
- **Keep CLion installed only as a source of tools:** ties the compiler version to IDE updates and keeps a product
  nobody opens.
- **Separate official downloads (CMake, Ninja, LLVM, a GCC build):** several versions to keep matched by hand.
- **MSVC:** a second compiler and standard library to port to, with no gain for the game.
- **`libwinpthread-1.dll` beside the executables instead of `-static`:** was only needed because a blanket `-static` did
  not link with CLion's MinGW.

## Consequences
The toolchain is updated by hand, by replacing the folder. A build directory configured with another compiler keeps its
path in the CMake cache and has to be deleted once. Another machine needs the same folder, or `KR_TOOLCHAIN` for the
scripts and its own paths in `.zed/settings.json`.
