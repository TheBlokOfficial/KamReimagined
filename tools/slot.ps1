# Creates or resets one of the three persistent agent worktree slots, <repo root>/.claude/slots/slot1..3.
#
# A slot keeps its path and its build/ directory for good, so its objects stay warm and the absolute __FILE__ paths in
# them stay identical for ccache. Between tasks only the branch changes; build/ is never deleted.
#
# Usage, from any checkout:
#   tools/slot.ps1 -Slot 1 -Branch chore/foo   # claim: create the slot if missing, start <Branch> from -From (default main)
#   tools/slot.ps1 -Slot 1 -Release            # free: detach at main, remove untracked files except build/
# Claiming a slot that still holds a branch or uncommitted work fails; -Force takes it anyway. A branch can be checked
# out in one worktree only, so release a slot once its branch is merged or abandoned.
# Build in a slot with tools/check.ps1 run from the slot; it reuses the main checkout's dependency sources.
param(
    [Parameter(Mandatory)][ValidateRange(1, 3)][int]$Slot,
    [string]$Branch = "",
    [switch]$Release,
    [string]$From = "main",
    [switch]$Force,
    [string]$MainCheckout = (Split-Path -Parent $PSScriptRoot)
)

$ErrorActionPreference = "Stop"
if (-not $Release -and -not $Branch) { throw "give -Branch <name> to claim the slot or -Release to free it" }

$path = Join-Path $MainCheckout ".claude/slots/slot$Slot"
function Invoke-Git {
    git -C $path @args
    if ($LASTEXITCODE -ne 0) { throw "git $($args -join ' ') failed in $path" }
}

if (-not (Test-Path $path)) {
    New-Item -ItemType Directory -Force (Join-Path $MainCheckout ".claude/slots") | Out-Null
    git -C $MainCheckout worktree add --detach $path main
    if ($LASTEXITCODE -ne 0) { throw "git worktree add failed" }
}

$current = (git -C $path branch --show-current)
$dirty = (git -C $path status --porcelain --untracked-files=no)
if (-not $Force) {
    if ($dirty) { throw "slot $Slot has uncommitted changes (use -Force to discard them)" }
    if (-not $Release -and $current) { throw "slot $Slot still holds branch '$current' (release it first, or use -Force)" }
}

Invoke-Git switch --detach --force main
# -e build keeps the warm build directory; everything else untracked, ignored files included, goes.
Invoke-Git clean -fdxq -e build
if (-not $Release) {
    Invoke-Git switch -c $Branch $From
    Write-Host "slot $Slot ($path): branch $Branch from $From"
} else {
    Write-Host "slot $Slot ($path): free, detached at main"
}
