# Summarises Claude Code session transcripts (main session + subagents) into a compact markdown report:
# tokens, model calls, tool usage, duration and the largest tool results. Used by the process-optimizer agent
# so it never has to read raw transcripts.
#
# Usage: powershell -File tools/session-metrics/session_metrics.ps1 [-SessionId <uuid>] [-Top 8]
# Without -SessionId the most recently modified session of this project is used.
#
# Excerpt mode (bounded by -MaxChars):
#   -Brief <agent>              full first prompt of one agent ('main' or a prefix of the id from the metrics table)
#   -Find <regex> [-Agent <a>]  matches with surrounding text in prompts, messages, tool inputs and results
param(
    [string]$SessionId,
    [int]$Top = 8,
    [string]$Brief,
    [string]$Find,
    [string]$Agent,
    [int]$MaxChars = 4000,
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

function Get-Text($content) {
    if ($null -eq $content) { return '' }
    if ($content -is [string]) { return $content }
    return (@($content | Where-Object { $_.text } | ForEach-Object { $_.text }) -join "`n")
}

function Get-AgentName($file) {
    if ($file -eq $mainFile) { return 'main' }
    return [IO.Path]::GetFileNameWithoutExtension($file) -replace '^agent-', ''
}

# Searchable texts of one transcript entry: user prompts, assistant text, tool inputs and tool results.
function Get-EntryTexts($e) {
    if ($e.type -eq 'user') {
        if ($e.message.content -is [string]) { return @($e.message.content) }
        return @($e.message.content | Where-Object { $_.type -eq 'tool_result' } | ForEach-Object { Get-Text $_.content })
    }
    if ($e.type -eq 'assistant') {
        return @($e.message.content | ForEach-Object {
            if ($_.type -eq 'text') { $_.text } elseif ($_.type -eq 'tool_use') { $_.input | ConvertTo-Json -Compress -Depth 5 }
        })
    }
    return @()
}

if ($Brief -or $Find) {
    $target = if ($Brief) { $Brief } else { $Agent }
    $out = New-Object System.Text.StringBuilder
    foreach ($file in $files | Where-Object { -not $target -or (Get-AgentName $_) -like "$target*" }) {
        $name = Get-AgentName $file
        foreach ($line in [IO.File]::ReadLines($file)) {
            if ($out.Length -ge $MaxChars) { break }
            $e = $line | ConvertFrom-Json
            if ($Brief) {
                if ($e.type -eq 'user') { [void]$out.Append("## Brief: $name`n`n$(Get-Text $e.message.content)`n"); break }
                continue
            }
            foreach ($text in Get-EntryTexts $e) {
                if (-not $text) { continue }
                $shownUntil = -1
                foreach ($m in [regex]::Matches($text, $Find)) {
                    if ($out.Length -ge $MaxChars) { break }
                    if ($m.Index -lt $shownUntil) { continue }
                    $start = [math]::Max(0, $m.Index - 200)
                    $snippet = $text.Substring($start, [math]::Min($text.Length - $start, $m.Index - $start + $m.Length + 200))
                    $shownUntil = $start + $snippet.Length
                    [void]$out.Append("- [$name $($e.type) $($e.timestamp)] ...$($snippet -replace '\s+', ' ')...`n")
                }
            }
        }
    }
    $s = $out.ToString()
    if (-not $s) { $s = 'No match.' }
    if ($s.Length -gt $MaxChars) { $s = $s.Substring(0, $MaxChars) + "`n[truncated at $MaxChars chars]" }
    $s
    return
}

$rows = @()
$bigResults = @()
foreach ($file in $files) {
    $name = Get-AgentName $file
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
