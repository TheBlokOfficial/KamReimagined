# Windows/MinGW counterpart of build.sh: builds the libs of this checkout in build/harness, then the harness.
#   .\build.ps1 [-Out harness.exe]
# Run it from any directory; deps come from the main checkout's FetchContent sources (no download).
# Debug with -O1 on purpose: GCC 15 at -O2/-O3 reports false stringop-overflow/array-bounds in
# src/sim/src/flow_phase.cpp (warnings are errors), the contract's debug build does not.
param([string]$Out = "$PSScriptRoot\harness.exe")
$ErrorActionPreference = "Stop"
$root = (Resolve-Path "$PSScriptRoot\..\..\..\..").Path
$cl = (Get-ChildItem "D:\Programy\JetBrains" -Filter "CLion*" | Sort-Object Name | Select-Object -Last 1).FullName + "\bin"
$env:PATH = "$cl\cmake\win\x64\bin;$cl\ninja\win\x64;$cl\mingw\bin;$env:PATH"
$b = "$root\build\harness"
$deps = "D:/Projekty/KamReimagined/build/debug/_deps"
if (-not (Test-Path "$b\build.ninja")) {
    $src = @("ZLIB=zlib", "GLFW=glfw", "STB=stb", "YYJSON=yyjson", "CATCH2=catch2") | ForEach-Object {
        $n, $d = $_ -split "="; "-DFETCHCONTENT_SOURCE_DIR_$n=$deps/$d-src" }
    cmake -S $root -B $b -G Ninja -DCMAKE_BUILD_TYPE=Debug "-DCMAKE_CXX_FLAGS=-O1" -DFETCHCONTENT_FULLY_DISCONNECTED=ON @src
}
cmake --build $b --target kr_sim kr_data kr_core kr_yyjson kr_zlib
g++ -std=c++20 -O2 -Wall -static-libgcc -static-libstdc++ "-I$root/src/core/include" "-I$root/src/data/include" `
    "-I$root/src/sim/include" "$PSScriptRoot\harness.cpp" -o $Out `
    "$b\src\sim\libkr_sim.a" "$b\src\data\libkr_data.a" "$b\src\core\libkr_core.a" "$b\libkr_yyjson.a" "$b\libkr_zlib.a"
# The exe needs libwinpthread-1.dll beside it (cmake/KrRuntime.cmake does the same for the game).
Copy-Item "$cl\mingw\bin\libwinpthread-1.dll" (Split-Path -Parent $Out) -Force

