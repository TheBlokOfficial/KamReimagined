# Dot-sourced by kr.ps1 and check.ps1: puts the project's build tools on PATH for this session.
#
# Where each tool (cmake, ninja, g++, clang-format) is looked for, first match wins:
#   1. a toolchain folder named by the KR_TOOLCHAIN environment variable, or by $KrToolchain in the git-ignored
#      tools/toolchain.local.ps1; it holds mingw64\bin, cmake\bin and ninja (the layout the official zips unpack to)
#   2. PATH
#   3. the newest CLion install under D:\Programy\JetBrains (it only has to be installed, not running)

$krRoots = @()
if ($env:KR_TOOLCHAIN) { $krRoots += $env:KR_TOOLCHAIN }
$krLocal = Join-Path $PSScriptRoot "toolchain.local.ps1"
if (Test-Path $krLocal) {
    $KrToolchain = $null
    . $krLocal
    if ($KrToolchain) { $krRoots += $KrToolchain }
}

$krClion = Get-ChildItem "D:\Programy\JetBrains" -Directory -Filter "CLion*" -ErrorAction SilentlyContinue |
    Sort-Object Name -Descending | Select-Object -First 1

$krBin = @{}
foreach ($tool in @(
        @{ Exe = "cmake.exe"; Sub = "cmake\bin"; Clion = "bin\cmake\win\x64\bin" },
        @{ Exe = "ninja.exe"; Sub = "ninja"; Clion = "bin\ninja\win\x64" },
        @{ Exe = "g++.exe"; Sub = "mingw64\bin"; Clion = "bin\mingw\bin" },
        @{ Exe = "clang-format.exe"; Sub = "mingw64\bin"; Clion = "plugins\clion-radler\DotFiles\windows-x64" })) {
    $dir = $krRoots | ForEach-Object { Join-Path $_ $tool.Sub } | Where-Object { Test-Path (Join-Path $_ $tool.Exe) } | Select-Object -First 1
    if (-not $dir) {
        $onPath = Get-Command $tool.Exe -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
        if ($onPath) { $dir = Split-Path $onPath.Source }
    }
    if (-not $dir -and $krClion) {
        $candidate = Join-Path $krClion.FullName $tool.Clion
        if (Test-Path (Join-Path $candidate $tool.Exe)) { $dir = $candidate }
    }
    if ($dir) {
        $krBin[$tool.Exe] = $dir
    } elseif ($tool.Exe -ne "clang-format.exe") {
        throw "$($tool.Exe) not found (KR_TOOLCHAIN, tools/toolchain.local.ps1, PATH, CLion under D:\Programy\JetBrains). See tools/README.md."
    }
}
$env:PATH = (($krBin.Values | Select-Object -Unique) -join ";") + ";" + $env:PATH

if (-not $env:KR_KAM_REMAKE_DIR) { $env:KR_KAM_REMAKE_DIR = "D:\Gry\KaM Remake Beta r16397" }

$krCcache = @($krRoots | ForEach-Object { Join-Path $_ "ccache" }) + @(
    Get-ChildItem "D:\Programy\ccache" -Directory -ErrorAction SilentlyContinue | Sort-Object Name -Descending | ForEach-Object { $_.FullName }
) | Where-Object { Test-Path (Join-Path $_ "ccache.exe") } | Select-Object -First 1
if ($krCcache -and -not (Get-Command ccache.exe -CommandType Application -ErrorAction SilentlyContinue)) {
    $env:PATH = "$krCcache;$env:PATH"
}
if (Get-Command ccache.exe -CommandType Application -ErrorAction SilentlyContinue) {
    # One cache outside every checkout, shared by all slots. BASEDIR makes paths under it relative before hashing, and
    # NOHASHDIR keeps the build directory out of the hash (Debug puts it into debug info), so slots at different paths hit.
    if (-not $env:CCACHE_DIR) { $env:CCACHE_DIR = "D:\ccache" }
    if (-not $env:CCACHE_BASEDIR) { $env:CCACHE_BASEDIR = "D:\Projekty" }
    if (-not $env:CCACHE_NOHASHDIR) { $env:CCACHE_NOHASHDIR = "1" }
    if (-not $env:CCACHE_MAXSIZE) { $env:CCACHE_MAXSIZE = "20G" }
    # The compiler is replaced by a CLion update at the same path, so its content, not mtime and size, identifies it.
    if (-not $env:CCACHE_COMPILERCHECK) { $env:CCACHE_COMPILERCHECK = "content" }
}