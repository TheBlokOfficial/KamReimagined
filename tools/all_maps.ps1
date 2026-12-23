# Runs the tests over every installed Remake map ([all-maps], hidden from ctest), shared between parallel processes.
#
#   tools/all_maps.ps1             # builds the tests, then half of the logical cores as processes
#   tools/all_maps.ps1 -Parts 4
#
# Each process takes its own part of the maps (KR_MAPS_PART) and its own temporary directory, because the tests write
# copies of maps under fixed names there. Prints one line per part, the output of a failed one, and exits 1 on a failure.
param([ValidateRange(1, 64)][int]$Parts = [Math]::Max(1, [int]([Environment]::ProcessorCount / 2)))

$ErrorActionPreference = "Stop"
. (Join-Path $PSScriptRoot "env.ps1")

& (Join-Path $PSScriptRoot "check.ps1") -Target kr_mapdoc_tests -NoTests
if ($LASTEXITCODE -ne 0) { exit 1 }

$exe = Join-Path (Split-Path -Parent $PSScriptRoot) "build\debug\tests\kr_mapdoc_tests.exe"
$work = Join-Path ([IO.Path]::GetTempPath()) "kr_all_maps_$PID"
$started = Get-Date
$runs = foreach ($i in 0..($Parts - 1)) {
    $dir = Join-Path $work $i
    New-Item -ItemType Directory -Force $dir | Out-Null
    $log = Join-Path $dir "log.txt"
    $process = Start-Process $exe '"[all-maps]"' -PassThru -NoNewWindow -RedirectStandardOutput $log `
        -RedirectStandardError (Join-Path $dir "err.txt") `
        -Environment @{ KR_MAPS_PART = "$i/$Parts"; TEMP = $dir; TMP = $dir }
    $null = $process.Handle # keeps the exit code readable after the process ends
    $process.PriorityClass = "BelowNormal"
    [pscustomobject]@{ Part = $i; Process = $process; Log = $log }
}

$failed = 0
foreach ($run in $runs) {
    $run.Process.WaitForExit()
    $code = $run.Process.ExitCode
    if ($code -ne 0) {
        $failed++
        Get-Content $run.Log
    }
    $summary = Get-Content $run.Log | Where-Object { $_ -match "assertion|skipped" } | Select-Object -Last 1
    "all_maps: part $($run.Part)/$Parts exit $code, $summary"
}
"all_maps: $Parts parts, $failed failed, $([int]((Get-Date) - $started).TotalSeconds) s"
if ($failed -eq 0) { Remove-Item -Recurse -Force $work } else { "all_maps: logs in $work" }
exit ($failed -eq 0 ? 0 : 1)
