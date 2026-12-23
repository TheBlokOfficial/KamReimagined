# Builds the portable game and server zips (ADR-0033), one caller at a time like check.ps1.
#
# Configures build/package as Release without tests, builds, and runs cpack; both zips land in build/package. The
# package carries the runtime packs the importer builds from the Remake installation (KR_KAM_REMAKE_DIR, see
# tools/env.ps1), so that installation must be present at build time; the game itself never reads it.
#
# Usage, from the repository or worktree root:
#   tools/package.ps1
#   tools/package.ps1 -BuildDir build/<name>
# Named parameters only: a bare word such as `run` would otherwise become the build directory.
[CmdletBinding(PositionalBinding = $false)]
param(
    [string]$BuildDir = "build/package",
    [string]$MainCheckout = "D:/Projekty/KamReimagined"
)

$ErrorActionPreference = "Stop"

. (Join-Path $PSScriptRoot "env.ps1")

# Player builds refuse a build label ending in "-dirty" or "unknown", so a package from such a tree could join nobody.
# Same git commands and flags as cmake/KrBuildInfo.cmake, run in the directory `cmake -S .` configures. Native failures
# do not raise under $ErrorActionPreference, so the exit codes are tested.
if (-not (Get-Command git -ErrorAction SilentlyContinue)) {
    throw "package refused: git is not available, the build label would read 'unknown'"
}
$null = git rev-parse --short=7 HEAD 2>$null
if ($LASTEXITCODE -ne 0) {
    throw "package refused: not a git checkout with a commit, the build label would read 'unknown'"
}
$treeStatus = git status --porcelain --untracked-files=no 2>$null
if ($LASTEXITCODE -ne 0) {
    throw "package refused: git status failed, the build label would read 'unknown'"
}
if ($treeStatus) {
    throw "package refused: the working tree has uncommitted changes to tracked files (the build label would end in '-dirty'); commit or stash them"
}

if (-not (Test-Path (Join-Path $env:KR_KAM_REMAKE_DIR "data/Sprites"))) {
    throw "KR_KAM_REMAKE_DIR is not a KaM Remake installation: $env:KR_KAM_REMAKE_DIR"
}

$mutex = New-Object System.Threading.Mutex($false, "Global\KamReimaginedChecks")
Write-Host "package: waiting for the build queue..."
try { [void]$mutex.WaitOne() } catch [System.Threading.AbandonedMutexException] { }
$priority = (Get-Process -Id $PID).PriorityClass
try {
    (Get-Process -Id $PID).PriorityClass = "BelowNormal"
    Write-Host "package: running in $BuildDir"

    # Dependency sources from the main checkout when it has them (FetchContent can hang without a timeout).
    $deps = @("ZLIB", "GLFW", "YYJSON", "MINIAUDIO", "ENET") | ForEach-Object {
        $source = "$MainCheckout/build/debug/_deps/$($_.ToLower())-src"
        if (Test-Path $source) { "-DFETCHCONTENT_SOURCE_DIR_$_=$source" }
    }
    # CMake keeps the compiler a build directory was first configured with, whatever PATH says, and an IDE that opened
    # the directory leaves its own there. Its libraries do not link with this build, so such a directory starts afresh.
    $fresh = @()
    $cache = Join-Path $BuildDir "CMakeCache.txt"
    if (Test-Path $cache) {
        $cached = Select-String -Path $cache -Pattern '^CMAKE_CXX_COMPILER:\w+=(.+)$' | Select-Object -First 1
        $wanted = $krBin["g++.exe"].Replace("\", "/")
        if ($cached -and (Split-Path $cached.Matches[0].Groups[1].Value).Replace("\", "/") -ne $wanted) {
            Write-Host "package: $BuildDir was configured with another compiler, configuring it afresh"
            $fresh = @("--fresh")
        }
    }
    cmake @fresh -S . -B $BuildDir -G Ninja -DCMAKE_BUILD_TYPE=Release -DKR_BUILD_TESTS=OFF -DKR_PLAYER_BUILD=ON @deps | Select-Object -Last 1
    if ($LASTEXITCODE -ne 0) { throw "configure failed" }

    cmake --build $BuildDir
    if ($LASTEXITCODE -ne 0) { throw "build failed" }

    Push-Location $BuildDir
    try {
        $root = (Get-Location).Path.Replace("\", "/")
        $versionLine = Select-String -Path CMakeCache.txt -Pattern '^CMAKE_PROJECT_VERSION:STATIC=(.+)$'
        if (-not $versionLine) { throw "missing CMake project version" }
        $version = $versionLine.Matches[0].Groups[1].Value
        foreach ($component in "Unspecified", "Server") {
            $prefix = if ($component -eq "Server") { "KamReimagined-Server" } else { "KamReimagined" }
            $name = "$prefix-$version-win64"
            if (Test-Path -LiteralPath "$name.zip") { Remove-Item -LiteralPath "$name.zip" }
            cpack -G ZIP -D "CPACK_INSTALL_CMAKE_PROJECTS=$root;KamReimagined;$component;/" -D "CPACK_PACKAGE_FILE_NAME=$name" | Select-Object -Last 3
            if ($LASTEXITCODE -ne 0) { throw "cpack failed for $component" }
            if (-not (Test-Path -LiteralPath "$name.zip")) { throw "cpack produced no $name.zip" }
        }
    } finally { Pop-Location }
} finally {
    (Get-Process -Id $PID).PriorityClass = $priority
    $mutex.ReleaseMutex()
    $mutex.Dispose()
}
