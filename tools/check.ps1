# Builds and tests one build directory, one caller at a time across all worktrees.
#
# Parallel agents in separate worktrees used to build and test at once, splitting the CPU and freezing the desktop.
# A machine-wide mutex queues them so each run finishes at full speed, and below-normal priority (inherited by
# cmake, ninja, gcc and ctest) keeps the desktop responsive while a run is going.
#
# Usage, from the repository or worktree root:
#   tools/check.ps1                         # main checkout: build/debug via presets, quick suite
#   tools/check.ps1 -BuildDir build/<name>  # worktree: configure on first use with the main checkout's dependency sources
#   tools/check.ps1 -Target kam_reimagined -NoTests
#   tools/check.ps1 -Full                   # every test, including slow and gpu
#   tools/check.ps1 -Config release         # build/release (RelWithDebInfo) instead of build/debug
#   tools/check.ps1 -Filter <regex>         # only tests whose name matches
# Tool locations come from tools/env.ps1.
param(
    [ValidateSet("debug", "release")][string]$Config = "debug",
    [string]$BuildDir = "build/$Config",
    [string]$Target = "",
    [switch]$Full,
    [switch]$NoTests,
    [string]$Filter = "",
    [string]$MainCheckout = "D:/Projekty/KamReimagined"
)

$ErrorActionPreference = "Stop"

. (Join-Path $PSScriptRoot "env.ps1")

$mutex = New-Object System.Threading.Mutex($false, "Global\KamReimaginedChecks")
Write-Host "check: waiting for the build queue..."
try { [void]$mutex.WaitOne() } catch [System.Threading.AbandonedMutexException] { }
$priority = (Get-Process -Id $PID).PriorityClass
try {
    (Get-Process -Id $PID).PriorityClass = "BelowNormal"
    Write-Host "check: running in $BuildDir"
    $usePreset = ($BuildDir -eq "build/$Config")

    if ($usePreset) {
        cmake --preset $Config | Select-Object -Last 1
    } elseif (-not (Test-Path "$BuildDir/CMakeCache.txt")) {
        $deps = @("ZLIB", "GLFW", "STB", "YYJSON", "MINIAUDIO", "CATCH2") | ForEach-Object {
            "-DFETCHCONTENT_SOURCE_DIR_$_=$MainCheckout/build/debug/_deps/$($_.ToLower())-src"
        }
        cmake --preset $Config -B $BuildDir @deps | Select-Object -Last 1
        if ($LASTEXITCODE -ne 0) { throw "configure failed" }
    }
    if ($usePreset -and $LASTEXITCODE -ne 0) { throw "configure failed" }

    $buildArgs = if ($usePreset) { @("--build", "--preset", $Config) } else { @("--build", $BuildDir) }
    if ($Target) { $buildArgs += @("--target", $Target) }
    cmake @buildArgs
    if ($LASTEXITCODE -ne 0) { throw "build failed" }

    if (-not $NoTests) {
        $testArgs = if ($usePreset) { @("--preset", $(if ($Full) { $Config } else { "$Config-quick" })) } else { @("--test-dir", $BuildDir, "-j", "4") }
        if (-not $usePreset -and -not $Full) { $testArgs += @("-LE", "slow|gpu") }
        if ($Filter) { $testArgs += @("-R", $Filter) }
        $testArgs += "--no-tests=error"
        $log = Join-Path $env:TEMP ("kr_ctest_" + ($BuildDir -replace '[\\/:]', '_') + ".txt")
        ctest @testArgs > $log 2>&1
        $code = $LASTEXITCODE
        Select-String -Path $log -Pattern "tests passed|\(Failed\)|\(Timeout\)|Total Test time" | ForEach-Object { $_.Line }
        Write-Host "check: full ctest log in $log"
        if ($code -ne 0) { throw "tests failed" }
    }
} finally {
    # In-process callers (kr.ps1) must not leave the game they start next at low priority.
    (Get-Process -Id $PID).PriorityClass = $priority
    $mutex.ReleaseMutex()
    $mutex.Dispose()
}
