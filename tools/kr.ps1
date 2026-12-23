# Terminal entry point for the everyday commands: configure, build, run, test, check, format.
#
#   tools/kr.ps1 configure              # cmake --preset debug (first use, or after CMake changes)
#   tools/kr.ps1 build [target]         # build everything, or one target
#   tools/kr.ps1 run [game options]     # build the game, then start it; e.g. run --scenario x.json --seed 5
#   tools/kr.ps1 test [name regex]      # quick suite (no slow and gpu cases); -Full runs every test
#   tools/kr.ps1 test -InFile <path>    # the test cases written in one test file
#   tools/kr.ps1 test -Selection        # tests whose name contains the plain text in KR_TEST_SELECTION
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
    [string]$InFile = "",
    [switch]$Selection,
    [Parameter(ValueFromRemainingArguments)]
    [string[]]$Rest = @()
)

$ErrorActionPreference = "Stop"

# A CTest name regex matching the Catch2 test cases written in a source file. CTest knows tests by name, not by file.
function Get-KrTestFilter([string]$Path) {
    $literal = '"(?:\\.|[^"\\])*"'
    $pattern = "(?m)^\s*(?:TEMPLATE_)?TEST_CASE(?:_METHOD\s*\(\s*\w+\s*,|\s*\()\s*((?:$literal\s*)+)"
    $names = foreach ($case in [regex]::Matches((Get-Content -Raw -LiteralPath $Path), $pattern)) {
        # A long name may be split into adjacent string literals.
        $name = -join ([regex]::Matches($case.Groups[1].Value, $literal) |
                ForEach-Object { $_.Value.Substring(1, $_.Value.Length - 2) })
        [regex]::Escape(($name -replace '\\(.)', '$1'))
    }
    if (-not $names) { throw "no test cases in $Path" }
    # The dot ends the module prefix of the CTest name; template test cases carry the type after it. A file under
    # tests/<module>/ has that module's prefix, which lets check.ps1 build that module's tests only.
    $prefix = if ($Path -match '[\\/]tests[\\/]([a-z_]+)[\\/][^\\/]+\.cpp$') { "^$($Matches[1])\.(gpu\.)?" } else { "\." }
    "$prefix($($names -join '|'))( - .*)?$"
}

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
            if ($InFile) { $filter = Get-KrTestFilter (Resolve-Path -LiteralPath $InFile).Path }
            if ($Selection) {
                $text = "$env:KR_TEST_SELECTION".Trim().Trim('"')
                if (-not $text) { throw "KR_TEST_SELECTION is empty" }
                $filter = [regex]::Escape($text)
            }
            & $check -Config $config -BuildDir $BuildDir -Filter $filter -Full:$Full
        }
        "check" {
            & $check -Config $config -BuildDir $BuildDir -Full:$Full
        }
        "format" {
            if (-not $krBin["clang-format.exe"]) { throw "clang-format.exe not found in the toolchain (see tools/README.md)" }
            $files = if ($All) { git ls-files "*.cpp" "*.hpp" } else { git diff --name-only HEAD; git ls-files --others --exclude-standard }
            $files = @($files | Where-Object { $_ -match '\.(cpp|hpp)$' -and $_ -notmatch '^third_party/' -and (Test-Path $_) } | Sort-Object -Unique)
            # Windows limits the length of a command line, which the whole list exceeds.
            for ($i = 0; $i -lt $files.Count; $i += 100) {
                $batch = @($files[$i..([Math]::Min($i + 99, $files.Count - 1))])
                clang-format -i @batch
                if ($LASTEXITCODE -ne 0) { throw "clang-format failed" }
            }
            Write-Host "kr: formatted $($files.Count) files"
        }
    }
} catch {
    Write-Host "kr: $($_.Exception.Message)" -ForegroundColor Red
    exit 1
} finally {
    Pop-Location
}
