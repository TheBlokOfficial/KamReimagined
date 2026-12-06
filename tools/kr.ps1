# Terminal entry point for the everyday commands: configure, build, run, test, check, format.
#
#   tools/kr.ps1 configure              # cmake --preset debug (first use, or after CMake changes)
#   tools/kr.ps1 build [target]         # build everything, or one target
#   tools/kr.ps1 run [game options]     # build the game, then start it; e.g. run --scenario x.json --seed 5
#   tools/kr.ps1 test [name regex]      # quick suite (no slow and gpu cases); -Full runs every test
#   tools/kr.ps1 check                  # build and quick suite, the same as tools/check.ps1
#   tools/kr.ps1 format [-All]          # clang-format on changed .cpp/.hpp files, or on all with -All
#
# -Release switches to build/release (RelWithDebInfo). -BuildDir uses another directory (a worktree).
# build, run and test wait in the machine-wide queue of check.ps1; the game itself starts at normal priority.
param(
    [Parameter(Mandatory, Position = 0)]
    [ValidateSet("configure", "build", "run", "test", "check", "format")]
    [string]$Verb,
    [switch]$Release,
    [switch]$Full,
    [switch]$All,
    [string]$BuildDir = "",
    [Parameter(ValueFromRemainingArguments)]
    [string[]]$Rest = @()
)

$ErrorActionPreference = "Stop"
. (Join-Path $PSScriptRoot "env.ps1")
$check = Join-Path $PSScriptRoot "check.ps1"
$config = if ($Release) { "release" } else { "debug" }
if (-not $BuildDir) { $BuildDir = "build/$config" }

Push-Location (Split-Path $PSScriptRoot)
try {
    switch ($Verb) {
        "configure" {
            cmake --preset $config -B $BuildDir
            if ($LASTEXITCODE -ne 0) { throw "configure failed" }
        }
        "build" {
            $target = if ($Rest) { $Rest[0] } else { "" }
            & $check -Config $config -BuildDir $BuildDir -Target $target -NoTests
        }
        "run" {
            & $check -Config $config -BuildDir $BuildDir -Target kam_reimagined -NoTests
            $exe = Join-Path $BuildDir "src/app/kam_reimagined.exe"
            Write-Host "kr: starting $exe"
            & $exe @Rest
        }
        "test" {
            $filter = if ($Rest) { $Rest[0] } else { "" }
            & $check -Config $config -BuildDir $BuildDir -Filter $filter -Full:$Full
        }
        "check" {
            & $check -Config $config -BuildDir $BuildDir -Full:$Full
        }
        "format" {
            if (-not $krBin["clang-format.exe"]) { throw "clang-format.exe not found in the toolchain (see tools/README.md)" }
            $files = if ($All) { git ls-files "*.cpp" "*.hpp" } else { git diff --name-only HEAD; git ls-files --others --exclude-standard }
            $files = @($files | Where-Object { $_ -match '\.(cpp|hpp)$' -and $_ -notmatch '^third_party/' -and (Test-Path $_) } | Sort-Object -Unique)
            if ($files) { clang-format -i @files }
            Write-Host "kr: formatted $($files.Count) files"
        }
    }
} catch {
    Write-Host "kr: $($_.Exception.Message)" -ForegroundColor Red
    exit 1
} finally {
    Pop-Location
}
