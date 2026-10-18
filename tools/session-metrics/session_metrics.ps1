# Summarises Claude Code session transcripts (main session + subagents) into a compact markdown report:
# tokens, model calls, tool usage, duration and the largest tool results. Used by the session-doctor agent
# so it never has to read raw transcripts.
#
# Usage: powershell -File tools/session-metrics/session_metrics.ps1 [-SessionId <uuid>] [-Top 8]
# Without -SessionId the most recently modified session of this project is used.
param(
    [string]$SessionId,
    [int]$Top = 8,
    [string]$ProjectDir = "$env:USERPROFILE\.claude\projects\D--Projekty-KamReimagined"
)
$ErrorActionPreference = 'Stop'

if (-not $SessionId) {
    $latest = Get-ChildItem $ProjectDir -File -Filter *.jsonl | Sort-Object LastWriteTime -Descending | Select-Object -First 1
    $SessionId = $latest.BaseName
}
$mainFile = Join-Path $ProjectDir "$SessionId.jsonl"
$files = @($mainFile) + @(Get-ChildItem (Join-Path $ProjectDir "$SessionId\subagents") -Filter *.jsonl -ErrorAction SilentlyContinue | ForEach-Object FullName)

function Get-TextLength($content) {
    if ($null -eq $content) { return 0 }
    if ($content -is [string]) { return $content.Length }
    $sum = 0
    foreach ($c in $content) { if ($c.text) { $sum += $c.text.Length } }
    return $sum
}

$rows = @()
$bigResults = @()
foreach ($file in $files) {
    $name = if ($file -eq $mainFile) { 'main' } else { [IO.Path]::GetFileNameWithoutExtension($file) -replace '^agent-', '' }
    $seen = @{}; $toolNames = @{}; $toolCounts = @{}
    $inTok = 0; $cacheWrite = 0; $cacheRead = 0; $outTok = 0; $calls = 0; $peak = 0
    $first = $null; $last = $null; $model = ''; $task = ''
    foreach ($line in [IO.File]::ReadLines($file)) {
        $e = $line | ConvertFrom-Json
        if ($e.timestamp) {
            $t = [datetime]$e.timestamp
            if (-not $first) { $first = $t }
            $last = $t
        }
        if ($e.type -eq 'user' -and -not $task -and $e.message.content -is [string]) {
            $task = ($e.message.content -replace '\s+', ' ')
            if ($task.Length -gt 70) { $task = $task.Substring(0, 70) + '...' }
        }
        if ($e.type -eq 'assistant') {
            foreach ($c in $e.message.content) {
                if ($c.type -eq 'tool_use') {
                    $toolNames[$c.id] = $c.name
                    $toolCounts[$c.name] = 1 + [int]$toolCounts[$c.name]
                }
            }
            # One API response is split into several lines (one per content block) that repeat the same usage.
            $id = $e.message.id
            if ($id -and -not $seen.ContainsKey($id) -and $e.message.usage) {
                $seen[$id] = $true
                $u = $e.message.usage
                $calls++; $model = $e.message.model
                $inTok += [long]$u.input_tokens; $cacheWrite += [long]$u.cache_creation_input_tokens
                $cacheRead += [long]$u.cache_read_input_tokens; $outTok += [long]$u.output_tokens
                $ctx = [long]$u.input_tokens + [long]$u.cache_creation_input_tokens + [long]$u.cache_read_input_tokens
                if ($ctx -gt $peak) { $peak = $ctx }
            }
        }
        if ($e.type -eq 'user' -and $e.message.content -isnot [string]) {
            foreach ($c in $e.message.content) {
                if ($c.type -eq 'tool_result') {
                    $len = Get-TextLength $c.content
                    $bigResults += [pscustomobject]@{ Agent = $name; Tool = $toolNames[$c.tool_use_id]; KChars = [math]::Round($len / 1000, 1) }
                }
            }
        }
    }
    $minutes = if ($first) { [math]::Round(($last - $first).TotalMinutes, 1) } else { 0 }
    $tools = ($toolCounts.GetEnumerator() | Sort-Object Value -Descending | ForEach-Object { "$($_.Key) x$($_.Value)" }) -join ' '
    $rows += [pscustomobject]@{
        Agent = $name; Model = $model; Calls = $calls; PeakCtxK = [math]::Round($peak / 1000)
        InputK = [math]::Round(($inTok + $cacheWrite + $cacheRead) / 1000); CacheReadPct = if (($inTok + $cacheWrite + $cacheRead) -gt 0) { [math]::Round(100 * $cacheRead / ($inTok + $cacheWrite + $cacheRead)) } else { 0 }
        OutputK = [math]::Round($outTok / 1000, 1); Minutes = $minutes; Tools = $tools; Task = $task
    }
}

"# Session metrics: $SessionId"
""
"PeakCtxK = largest single-call context (what the harness reports as agent tokens). InputK = all input tokens over all calls (incl. cache reads)."
""
"| Agent | Model | Calls | PeakCtxK | InputK | Cache read % | OutputK | Min | Tools | Task (first prompt) |"
"|---|---|---|---|---|---|---|---|---|---|"
foreach ($r in $rows) {
    "| $($r.Agent) | $($r.Model) | $($r.Calls) | $($r.PeakCtxK) | $($r.InputK) | $($r.CacheReadPct) | $($r.OutputK) | $($r.Minutes) | $($r.Tools) | $($r.Task -replace '\|', '/') |"
}
""
"## Largest tool results (top $Top)"
""
"| Agent | Tool | K chars |"
"|---|---|---|"
$bigResults | Sort-Object KChars -Descending | Select-Object -First $Top | ForEach-Object { "| $($_.Agent) | $($_.Tool) | $($_.KChars) |" }
