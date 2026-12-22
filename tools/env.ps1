# Dot-sourced by kr.ps1 and check.ps1: puts the project's build tools on PATH for this session.
#
# Where each tool (cmake, ninja, g++, clang-format, ccache) is looked for, first match wins:
#   1. a toolchain folder named by the KR_TOOLCHAIN environment variable, or by $KrToolchain in the git-ignored
#      tools/toolchain.local.ps1
#   2. the default toolchain folder, D:\Programy\winlibs
#   3. PATH
# The default folder comes before PATH so that a tool some other program put there cannot take over the build.
# A toolchain folder holds every tool in mingw64\bin (the layout the WinLibs zip unpacks to); cmake and ninja may also
# sit in cmake\bin and ninja beside it, as their official zips unpack.

$krRoots = @()
if ($env:KR_TOOLCHAIN) { $krRoots += $env:KR_TOOLCHAIN }
$krLocal = Join-Path $PSScriptRoot "toolchain.local.ps1"
if (Test-Path $krLocal) {
    $KrToolchain = $null
    . $krLocal
    if ($KrToolchain) { $krRoots += $KrToolchain }
}
$krRoots += "D:\Programy\winlibs"

$krBin = @{}
foreach ($tool in @(
        @{ Exe = "cmake.exe"; Subs = "mingw64\bin", "cmake\bin" },
        @{ Exe = "ninja.exe"; Subs = "mingw64\bin", "ninja" },
        @{ Exe = "g++.exe"; Subs = @("mingw64\bin") },
        @{ Exe = "clang-format.exe"; Subs = @("mingw64\bin"); Optional = $true },
        @{ Exe = "ccache.exe"; Subs = @("mingw64\bin"); Optional = $true })) {
    $dir = $krRoots | ForEach-Object { $root = $_; $tool.Subs | ForEach-Object { Join-Path $root $_ } } |
        Where-Object { Test-Path (Join-Path $_ $tool.Exe) } | Select-Object -First 1
    if (-not $dir) {
        $onPath = Get-Command $tool.Exe -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
        if ($onPath) { $dir = Split-Path $onPath.Source }
    }
    if ($dir) {
        $krBin[$tool.Exe] = $dir
    } elseif (-not $tool.Optional) {
        throw "$($tool.Exe) not found (KR_TOOLCHAIN, tools/toolchain.local.ps1, D:\Programy\winlibs, PATH). See tools/README.md."
    }
}
# The compiler's folder leads, so that its runtime DLLs and tools win when the other tools come from elsewhere.
$krDirs = @($krBin["g++.exe"]) + @($krBin.Values) | Select-Object -Unique
$env:PATH = ($krDirs -join ";") + ";" + $env:PATH

# WinLibs' cmake has no list of trusted certificates, so without one it cannot download the dependencies over HTTPS.
# Git ships a list and is needed for the checkout anyway.
if (-not $env:SSL_CERT_FILE -and (Get-Command git -CommandType Application -ErrorAction SilentlyContinue)) {
    $krCerts = Join-Path (git --exec-path) "../../etc/ssl/certs/ca-bundle.crt"
    if (Test-Path $krCerts) { $env:SSL_CERT_FILE = (Resolve-Path $krCerts).Path }
}
if (-not $env:KR_KAM_REMAKE_DIR) { $env:KR_KAM_REMAKE_DIR = "D:\Gry\KaM Remake Beta r16397" }

if ($krBin["ccache.exe"]) {
    # One cache outside every checkout, shared by all slots. BASEDIR makes paths under it relative before hashing, and
    # NOHASHDIR keeps the build directory out of the hash (Debug puts it into debug info), so slots at different paths hit.
    if (-not $env:CCACHE_DIR) { $env:CCACHE_DIR = "D:\ccache" }
    if (-not $env:CCACHE_BASEDIR) { $env:CCACHE_BASEDIR = "D:\Projekty" }
    if (-not $env:CCACHE_NOHASHDIR) { $env:CCACHE_NOHASHDIR = "1" }
    if (-not $env:CCACHE_MAXSIZE) { $env:CCACHE_MAXSIZE = "20G" }
    # A toolchain update replaces the compiler at the same path, so its content, not mtime and size, identifies it.
    if (-not $env:CCACHE_COMPILERCHECK) { $env:CCACHE_COMPILERCHECK = "content" }
}
