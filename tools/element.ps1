# One lit sheet to judge what the map generator lays: a place on a hand-made map, a player's start, a place far from
# every start, and the same place on two more seeds, all through the map editor at one zoom.
#
#   tools/element.ps1 [-Seed n] [-Players n] [-At x,y] [-Out <dir>]
#
# -At takes the place of the one far from every start. The pictures go to screenshots/generator/meadow where the
# checkout has a screenshots folder, else to mapgen-out/meadow. Builds mapgen and the game in build/release first.
# The hand-made map is read from the installed game (KR_KAM_REMAKE_DIR); nothing of it is copied into the repository.
param(
    [uint64]$Seed = 1,
    [int]$Players = 4,
    [int[]]$At = @(),
    [string]$Out = ''
)

$ErrorActionPreference = 'Stop'
# env.ps1 sets variables of its own, so the checkout's path is taken after it.
. (Join-Path $PSScriptRoot 'env.ps1')
$root = Split-Path $PSScriptRoot
Add-Type -AssemblyName System.Drawing

if (-not $Out) {
    $folder = (Test-Path (Join-Path $root 'screenshots')) ? 'screenshots/generator/meadow' : 'mapgen-out/meadow'
    $Out = Join-Path $root $folder
}
New-Item -ItemType Directory -Force $Out | Out-Null
$Out = (Resolve-Path $Out).Path

foreach ($target in 'mapgen', 'kam_reimagined') {
    & (Join-Path $PSScriptRoot 'check.ps1') -Config release -Target $target -NoTests
    if ($LASTEXITCODE -ne 0) { throw "building $target failed" }
}
$mapgen = Join-Path $root 'build/release/tools/mapgen/mapgen.exe'
$game = Join-Path $root 'build/release/src/app/kam_reimagined.exe'

$maps = Join-Path $Out 'maps'
$lines = & $mapgen --seed "$Seed..$($Seed + 2)" --players $Players --out $maps
if ($LASTEXITCODE -ne 0) { throw "mapgen failed: $lines" }
$lines | Write-Host
$first = $lines | Select-String "^seed $Seed,.* size (\d+):" | Select-Object -First 1
$size = [int]$first.Matches[0].Groups[1].Value
$starts = @($lines | Select-String '^start \d+: (\d+),(\d+)' | Select-Object -First $Players | ForEach-Object {
        , @([int]$_.Matches[0].Groups[1].Value, [int]$_.Matches[0].Groups[2].Value)
    })

if ($At.Count -ne 2) {
    # The starts are the same for every seed, so one far place serves them all. It stays far enough inside the map
    # for the view not to be pushed back.
    $best = -1
    for ($y = 24; $y -le $size - 24; $y += 4) {
        for ($x = 24; $x -le $size - 24; $x += 4) {
            $near = ($starts | ForEach-Object { ($x - $_[0]) * ($x - $_[0]) + ($y - $_[1]) * ($y - $_[1]) } |
                    Measure-Object -Minimum).Minimum
            if ($near -gt $best) { $best = $near; $At = @($x, $y) }
        }
    }
}

function Get-Map($s) {
    $name = "seed-$s-p${Players}t0-$size"
    Join-Path $maps "$name/$name.krmap"
}

# The part of a 1920x1080 editor window that shows the map and nothing else.
function Save-Shot($Map, $Picture, $X, $Y) {
    $raw = "$Picture.raw.png"
    $arguments = "--editor `"$Map`" --camera $X,$Y,0.7421 --window-size 1920x1080 --frames 30 --screenshot `"$raw`""
    $run = Start-Process $game $arguments -Wait -PassThru
    if ($run.ExitCode -ne 0) { throw "screenshot of $Map failed ($($run.ExitCode))" }
    $source = [System.Drawing.Image]::FromFile($raw)
    $target = [System.Drawing.Bitmap]::new(1020, 722)
    $g = [System.Drawing.Graphics]::FromImage($target)
    $g.DrawImage($source, [System.Drawing.Rectangle]::new(0, 0, 1020, 722),
        [System.Drawing.Rectangle]::new(564, 189, 1020, 722), 'Pixel')
    $g.Dispose(); $source.Dispose()
    $target.Save($Picture); $target.Dispose()
    Remove-Item $raw
}

# Two pictures to a row, each under its label.
function Save-Sheet($Picture, $Items) {
    $w = 1020; $h = 722; $title = 46; $gap = 8
    $rows = [math]::Ceiling($Items.Count / 2)
    $sheet = [System.Drawing.Bitmap]::new(2 * $w + $gap, $rows * ($h + $title + $gap) - $gap)
    $g = [System.Drawing.Graphics]::FromImage($sheet)
    $g.Clear([System.Drawing.Color]::Black)
    $font = [System.Drawing.Font]::new('Segoe UI', 18, [System.Drawing.FontStyle]::Bold)
    for ($i = 0; $i -lt $Items.Count; $i++) {
        $x = ($i % 2) * ($w + $gap); $y = [math]::Floor($i / 2) * ($h + $title + $gap)
        $g.DrawString($Items[$i][0], $font, [System.Drawing.Brushes]::White, $x + 8, $y + 2)
        $image = [System.Drawing.Image]::FromFile($Items[$i][1])
        $g.DrawImage($image, [System.Drawing.Rectangle]::new($x, $y + $title, $w, $h))
        $image.Dispose()
    }
    $g.Dispose()
    $sheet.Save($Picture); $sheet.Dispose()
}

$hand = Join-Path $env:KR_KAM_REMAKE_DIR 'MapsMP/Complication in Simplicity/Complication in Simplicity.map'
$items = @(
    @('hand-made: Complication in Simplicity', (Join-Path $Out 'hand-made.png'), $hand, 128, 126),
    @("seed ${Seed}: start of player 1", (Join-Path $Out 'start.png'), (Get-Map $Seed), $starts[0][0], $starts[0][1]),
    @("seed ${Seed}: $($At[0]),$($At[1])", (Join-Path $Out 'far.png'), (Get-Map $Seed), $At[0], $At[1]))
foreach ($s in ($Seed + 1), ($Seed + 2)) {
    $items += , @("seed ${s}: $($At[0]),$($At[1])", (Join-Path $Out "seed-$s.png"), (Get-Map $s), $At[0], $At[1])
}
foreach ($item in $items) { Save-Shot $item[2] $item[1] $item[3] $item[4] }
Save-Sheet (Join-Path $Out 'sheet.png') $items
"sheet: $(Join-Path $Out 'sheet.png')"
