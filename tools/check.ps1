# Builds and tests one build directory, with at most three runs at a time across all worktrees.
#
# Parallel agents in separate worktrees used to build and test at once, splitting the CPU and freezing the desktop.
# Three machine-wide mutexes act as a counting limit of 3 concurrent runs: a run takes any free one (a named semaphore
# would keep its count lowered when a run is killed, whereas an abandoned mutex is recovered). Each run caps ninja and
# ctest at half the logical cores: three busy runs then oversubscribe the machine by half, which below-normal
# priority absorbs, while a lone run still gets half the machine and ninja's default of cores+2 is never used.
# Below-normal priority (inherited by cmake, ninja, gcc and ctest) keeps the desktop responsive while runs go.
# KR_JOBS overrides the cap.
#
# Builds and tests the checkout the script itself is in, whatever directory it is called from; -BuildDir is relative to
# that checkout's root.
#
# Usage:
#   tools/check.ps1                         # main checkout: build/debug via presets, quick suite
#   tools/check.ps1 -BuildDir build/<name>  # second build dir: configure on first use with the main checkout's dependency sources
# In any checkout other than $MainCheckout (an agent slot, see tools/slot.ps1) the dependency sources are always the
# main checkout's, whatever the build dir.
#   tools/check.ps1 -Target kam_reimagined -NoTests
#   tools/check.ps1 -Full                   # every test, including slow and gpu
#   tools/check.ps1 -Config release         # build/release (RelWithDebInfo) instead of build/debug
#   tools/check.ps1 -Filter <regex>         # only tests whose name matches; a regex that starts "^<module>\." and has
#                                           # no "|" outside brackets also builds only that module's test executables
# Tool locations come from tools/env.ps1.
param(
    [ValidateSet("debug", "release")][string]$Config = "debug",
    [string]$BuildDir = "build/$Config",
    [string]$Target = "",
    [switch]$Full,
    [switch]$NoTests,
    [string]$Filter = "",
    [string]$MainCheckout = "D:/Projekty/KamReimagined",
    [string]$RemakeDir = ""
)

$ErrorActionPreference = "Stop"

# The test executables that hold every test a name filter can match, or none when that is not certain. A CTest name
# starts with its module ("game.", "render.gpu."), so it is certain only for a filter anchored to one module's prefix
# with no alternative outside brackets, which could match elsewhere.
function Get-KrFilterTargets([string]$Regex) {
    if ($Regex -cnotmatch '^\^([a-z_]+)\\\.') { return }
    $module = $Matches[1]
    $depth = 0
    $inClass = $false
    for ($i = 0; $i -lt $Regex.Length; $i++) {
        $c = $Regex[$i]
        if ($c -eq '\') { $i++ }
        elseif ($inClass) { $inClass = $c -ne ']' }
        elseif ($c -eq '[') {
            # A "]" right after the opening is a member, which this scan does not follow.
            if ($Regex.Substring($i + 1) -match '^\^?\]') { return }
            $inClass = $true
        }
        elseif ($c -eq '(') { $depth++ }
        elseif ($c -eq ')') { $depth-- }
        elseif ($c -eq '|' -and $depth -eq 0) { return }
    }
    $lists = Get-Content -Raw -LiteralPath (Join-Path (Split-Path $PSScriptRoot) "tests/CMakeLists.txt")
    if ($lists -cnotmatch "(?m)^kr_add_tests\($module\s") { return }
    "kr_${module}_tests"
    if ($lists -cmatch "(?m)^add_executable\(kr_${module}_gpu_tests\s") { "kr_${module}_gpu_tests" }
}

# Data directory of the tests: KR_KAM_REMAKE_DIR, else -RemakeDir, else the default of env.ps1 (applied there).
if (-not $env:KR_KAM_REMAKE_DIR -and $RemakeDir) { $env:KR_KAM_REMAKE_DIR = $RemakeDir }
. (Join-Path $PSScriptRoot "env.ps1")
# A missing directory is unset for the run: the data tests then skip, whereas with a wrong path they would fail.
$dataDir = $env:KR_KAM_REMAKE_DIR
$dataDirMissing = -not (Test-Path -LiteralPath $dataDir)
if ($dataDirMissing) { Remove-Item Env:KR_KAM_REMAKE_DIR }

$cores = [Environment]::ProcessorCount
$jobs = if ($env:KR_JOBS) { [int]$env:KR_JOBS } else { [Math]::Max(2, [int][Math]::Floor($cores / 2)) }

$mutexes = 1..3 | ForEach-Object { New-Object System.Threading.Mutex($false, "Global\KamReimaginedChecks$_") }
Write-Host "check: waiting for the build queue..."
$mutexIndex = 0
try { $mutexIndex = [System.Threading.WaitHandle]::WaitAny($mutexes) } catch [System.Threading.AbandonedMutexException] { $mutexIndex = $_.Exception.MutexIndex }
$mutex = $mutexes[$mutexIndex]
$priority = (Get-Process -Id $PID).PriorityClass
# The caller's directory may be another checkout, whose green build would be reported for this one.
Push-Location (Split-Path $PSScriptRoot)
try {
    (Get-Process -Id $PID).PriorityClass = "BelowNormal"
    Write-Host "check: running in $BuildDir"
    $usePreset = ($BuildDir -eq "build/$Config")
    $inMain = ((Get-Location).ProviderPath.TrimEnd('\', '/') -ieq ($MainCheckout -replace '/', '\').TrimEnd('\'))
    $deps = @("ZLIB", "GLFW", "STB", "YYJSON", "MINIAUDIO", "ENET", "CATCH2") | ForEach-Object {
        "-DFETCHCONTENT_SOURCE_DIR_$_=$MainCheckout/build/debug/_deps/$($_.ToLower())-src"
    }
    if (-not $inMain -and -not (Test-Path "$MainCheckout/build/debug/_deps/zlib-src")) {
        throw "dependency sources missing: configure the main checkout's build/debug once (tools/check.ps1 there)"
    }

    if ($usePreset) {
        # The preset reconfigures on every run, so a slot passes the shared sources every time.
        if ($inMain) { cmake --preset $Config | Select-Object -Last 1 } else { cmake --preset $Config @deps | Select-Object -Last 1 }
    } elseif (-not (Test-Path "$BuildDir/CMakeCache.txt")) {
        cmake --preset $Config -B $BuildDir @deps | Select-Object -Last 1
        if ($LASTEXITCODE -ne 0) { throw "configure failed" }
    }
    if ($usePreset -and $LASTEXITCODE -ne 0) { throw "configure failed" }

    $buildArgs = if ($usePreset) { @("--build", "--preset", $Config) } else { @("--build", $BuildDir) }
    $buildArgs += @("-j", $jobs)
    $targets = @(if ($Target) { $Target } elseif ($Filter -and -not $NoTests) { Get-KrFilterTargets $Filter })
    if ($targets) {
        Write-Host "check: building $($targets -join ', ')"
        $buildArgs += @("--target") + $targets
    }
    # The checkout's folder name keeps logs of parallel runs from different checkouts apart.
    $checkoutTag = (Split-Path -Leaf (Get-Location).ProviderPath.TrimEnd('\', '/')) -replace '[^A-Za-z0-9._-]', '_'
    $buildLog = Join-Path $env:TEMP ("kr_build_" + $checkoutTag + "_" + ($BuildDir -replace '[\\/:]', '_') + ".txt")
    cmake @buildArgs > $buildLog 2>&1
    if ($LASTEXITCODE -ne 0) {
        # Show the compiler and linker errors here so nobody needs to bypass the queue to see them.
        $lines = Get-Content $buildLog
        $hits = for ($i = 0; $i -lt $lines.Count; $i++) {
            if ($lines[$i] -match 'error:|\berror\b|undefined reference|FAILED:|ld returned') { $i }
        }
        $keep = [System.Collections.Generic.SortedSet[int]]::new()
        foreach ($i in $hits) {
            for ($j = [Math]::Max(0, $i - 1); $j -le [Math]::Min($lines.Count - 1, $i + 2); $j++) { [void]$keep.Add($j) }
        }
        $excerpt = @($keep | ForEach-Object { $lines[$_] })
        if ($excerpt.Count -eq 0) { $excerpt = @($lines | Select-Object -Last 30) }
        $excerpt | Select-Object -First 60 | ForEach-Object { Write-Host $_ }
        if ($excerpt.Count -gt 60) { Write-Host "check: ... excerpt truncated" }
        Write-Host "check: full build log in $buildLog"
        throw "build failed"
    }
    $lines = Get-Content $buildLog
    $lines | Select-Object -Last 2 | ForEach-Object { Write-Host $_ }

    if (-not $NoTests) {
        $testArgs = if ($usePreset) { @("--preset", $(if ($Full) { $Config } else { "$Config-quick" }), "-j", $jobs) } else { @("--test-dir", $BuildDir, "-j", $jobs) }
        if (-not $usePreset -and -not $Full) { $testArgs += @("-LE", "slow|gpu") }
        if ($Filter) { $testArgs += @("-R", $Filter) }
        $testArgs += "--no-tests=error"
        $log = Join-Path $env:TEMP ("kr_ctest_" + $checkoutTag + "_" + ($BuildDir -replace '[\\/:]', '_') + ".txt")
        ctest @testArgs > $log 2>&1
        $code = $LASTEXITCODE
        Select-String -Path $log -Pattern "tests passed|\(Failed\)|\(Timeout\)|Total Test time" | ForEach-Object { $_.Line }
        Write-Host "check: full ctest log in $log"
        # A skipped test counts as passed in the "tests passed" line, so it is reported on its own.
        $skipped = @(Select-String -Path $log -Pattern "\*\*\*Skipped" | ForEach-Object { $_.Line }).Count
        Write-Host "check: $skipped test(s) skipped"
        if ($skipped -gt 0) {
            $why = if ($dataDirMissing) {
                " Data dir $dataDir is MISSING: set KR_KAM_REMAKE_DIR or -RemakeDir to the Remake installation."
            } else { " The reason of each is in the log." }
            Write-Warning "$skipped test(s) skipped, they never ran.$why"
        }
        if ($code -ne 0) { throw "tests failed" }
    }
} finally {
    # In-process callers (kr.ps1) must not leave the game they start next at low priority.
    (Get-Process -Id $PID).PriorityClass = $priority
    Pop-Location
    $mutex.ReleaseMutex()
    $mutexes | ForEach-Object { $_.Dispose() }
}
