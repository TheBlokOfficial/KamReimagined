# Map P1: `tools/package.ps1` refuses a dirty tree (chore, not a net slice)

Pinned to commit `345ce036` (main, as the brief asks). **Drift:** `.git/refs/heads/main` now reads `dddbece3`
(`.git/logs/HEAD:1490`, a docs commit after the pin). Line numbers are the working tree's. Status row:
`docs/status.md:81` (verbatim):

> | P1 | 8.1 | `tools/package.ps1` odmawia pakowania z brudnego drzewa (paczki release odrzucają buildy dirty) | ? | | | |

(English: `tools/package.ps1` refuses to package from a dirty tree; release packages reject dirty builds.)

**Size: read ~45 / write ~20, sonnet (or the implementer of the chore). Fits.** 65 lines at ~11 tokens = ~0.7k tokens,
far under the ~22k left after the fixed ~88k + ~40k. No split. The change is a `chore`, so it goes straight to `main`
(CLAUDE.md, Commits and branches), not on a feature branch.

**Blocked on an owner decision.** The rule is recommended, not decided: `network-session.md:190-191` says the alternative
(player builds accepting equal dirty labels) "is an owner choice". Do not brief the implementation until the owner
confirms the refusal (see open question 1).

## Where the release rule is stated

No accepted document states the dirty refusal for release packages. The statements are:

- `docs/design/network-session.md:187-191` (verbatim, "Development builds (decided; Review m6)"):

  > **Development builds (decided; Review m6).** Equal build labels join in development builds. A player build
  > (`KR_PLAYER_BUILD`, set by the release package, `CMakeLists.txt:28`; `playerBuild`, `application.hpp:63-64`) refuses a
  > label with `-dirty` or `unknown` as in 2b, so a package from a dirty or git-less tree refuses every joiner, identical
  > copies included (Review S-m6), and `tools/package.ps1` does not check the tree. Recommended: a separate `chore` makes
  > it refuse a dirty tree (the alternative, player builds accepting equal dirty labels, is an owner choice).

- `docs/decisions/0043-network-session-stage-8-1.md:28` (ADR-0043, **Proposed**; verbatim fragment): "Equal labels join in
  development; player builds refuse dirty or unknown labels." Depends on the ADR's acceptance.
- `docs/design/network-session.md:381` (verbatim fragment): "Outside the table, a `chore` makes `tools/package.ps1` refuse a
  dirty tree (section 3)."
- `docs/design/reviews/network-session-review.md:424-429` (S-m6, abridged): "a player package built from a dirty tree cannot
  play multiplayer at all ... `tools/package.ps1` does not check for a dirty tree ... Fix: state it in §3. Add a refusal
  of a dirty tree to `package.ps1` as a separate `chore` ... That second option is an owner choice, so recommend the first."
  `:504`: "S-m6: accepted."
- `docs/status.md:81` (the P1 row above).
- `docs/decisions/0033-releases-and-asset-provenance.md:38-46` (ADR-0033, accepted): a packaged build is marked by
  `KR_PLAYER_BUILD`, set by `tools/package.ps1`. It says nothing about dirty trees.

So the rule is in one Proposed ADR (decision 4), one design note marked "decided" (`network-session.md:187`), and one review
item that the note accepted. **Nothing in code enforces it**: a grep of `src/`, `cmake/`, `tools/` for `dirty` finds the label
writer only (below), and the only `"unknown"` string is the git-less default in `cmake/KrBuildInfo.cmake:4`.

## Current code

`tools/package.ps1:3-10` (header: the package is built from the repository or worktree root, `-S .` is relative to it):

```powershell
# Configures build/package as Release without tests, builds, and runs cpack; the zip lands in build/package. The
# package carries the runtime packs the importer builds from the Remake installation (KR_KAM_REMAKE_DIR, see
# tools/env.ps1), so that installation must be present at build time; the game itself never reads it.
#
# Usage, from the repository or worktree root:
#   tools/package.ps1
#   tools/package.ps1 -BuildDir build/<name>
```

`tools/package.ps1:17-27` (the existing refusal pattern, `throw` after `$ErrorActionPreference = "Stop"`; the mutex is taken
before anything else):

```powershell
$ErrorActionPreference = "Stop"

. (Join-Path $PSScriptRoot "env.ps1")

if (-not (Test-Path (Join-Path $env:KR_KAM_REMAKE_DIR "data/Sprites"))) {
    throw "KR_KAM_REMAKE_DIR is not a KaM Remake installation: $env:KR_KAM_REMAKE_DIR"
}

$mutex = New-Object System.Threading.Mutex($false, "Global\KamReimaginedChecks")
Write-Host "package: waiting for the build queue..."
```

`tools/package.ps1:38-39` (configure; `cmake -S .` runs on every package call, so the label is recomputed each time):

```powershell
    cmake -S . -B $BuildDir -G Ninja -DCMAKE_BUILD_TYPE=Release -DKR_BUILD_TESTS=OFF -DKR_PLAYER_BUILD=ON @deps | Select-Object -Last 1
    if ($LASTEXITCODE -ne 0) { throw "configure failed" }
```

`tools/package.ps1:41-42` (build), `:45` (stale zips removed), `:47-48` (cpack). No `git` call anywhere in `package.ps1`
(grep).

### Where the dirty flag and version stamp are produced

`cmake/KrBuildInfo.cmake:4-20` (verbatim; the only producer of `KR_GIT_DIRTY`):

```cmake
set(KR_GIT_COMMIT "unknown")
set(KR_GIT_DIRTY "false")
find_package(Git QUIET)
if(GIT_FOUND)
    execute_process(COMMAND "${GIT_EXECUTABLE}" rev-parse --short=7 HEAD
            WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
            OUTPUT_VARIABLE git_commit OUTPUT_STRIP_TRAILING_WHITESPACE
            RESULT_VARIABLE git_result ERROR_QUIET)
    if(git_result EQUAL 0 AND git_commit MATCHES "^[0-9a-f]+$")
        set(KR_GIT_COMMIT "${git_commit}")
        execute_process(COMMAND "${GIT_EXECUTABLE}" status --porcelain --untracked-files=no
                WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
                OUTPUT_VARIABLE git_status OUTPUT_STRIP_TRAILING_WHITESPACE
                RESULT_VARIABLE git_status_result ERROR_QUIET)
        if(git_status_result EQUAL 0 AND NOT git_status STREQUAL "")
            set(KR_GIT_DIRTY "true")
        endif()
```

`cmake/KrBuildInfo.cmake:30-34` (the label): `set(KR_VERSION_LABEL "v${PROJECT_VERSION} (${KR_GIT_COMMIT}")`, then
`string(APPEND KR_VERSION_LABEL "-dirty")` when dirty, then `)`. `:35-36` writes `build_info.hpp` from
`src/core/build_info.hpp.in:11` (`inline constexpr const char kVersionLabel[] = "@KR_VERSION_LABEL@";`).

Comment on the label: `src/core/include/kr/core/version.hpp:16` ("with "-dirty" after the commit for a modified tree and
"unknown" without git").

Player-mode switch: `CMakeLists.txt:28` (`option(KR_PLAYER_BUILD ... OFF)`), `src/app/src/main.cpp:65-66`
(`#ifdef KR_PLAYER_BUILD` / `commandLine.options.playerBuild = true;`), `src/game/include/kr/game/application.hpp:63-64`
(`playerBuild` default `false`). None of these checks the label; the game-side player-build label refusal is 8.1e1's row
(`network-session.md:390`, not on main).

Precedent in the tools: `tools/slot.ps1:35-36` (verbatim):

```powershell
$current = (git -C $path branch --show-current)
$dirty = (git -C $path status --porcelain --untracked-files=no)
```

It uses the same porcelain flags as `KrBuildInfo.cmake:14-16`, so a refusal in `package.ps1` built from the same command
gives the same answer as the label. `tools/kr.ps1:56` (`git ls-files --others --exclude-standard`) lists untracked files
for formatting, which shows the repo cares about untracked files in some tools.

## Design for the chore (recommended; not decided)

1. Before the mutex wait, run `git status --porcelain --untracked-files=no` in the same directory `cmake -S .` uses (the
   current directory, per the header's usage), check `$LASTEXITCODE`, and `throw` when the output is not empty.
2. Also refuse when git is missing or `git rev-parse --short=7 HEAD` fails: the label would then read `unknown`, which
   `network-session.md:187-189` and ADR-0043:28 also refuse in a player build. Same message style as `:21-23`.
3. Optional second check after the build (edits made during the build are not in the label; `KrBuildInfo.cmake` reads the
   tree only at configure). Recommend: at least the first check.
4. `tools/README.md:19` has the `package.ps1` entry (Polish, one line). A one-line edit keeps the language; `CLAUDE.md`
   "a small edit keeps a document's language".
5. `network-session.md` section 3 (`:187-191`) and the status row can be updated by the doc-writer after the chore lands.

**Verification (manual, no Catch2).** `package.ps1` is a script, not a sim or parser, so the CLAUDE.md test rules do not
ask for a unit test; the check is a manual run in a dirty and a clean tree. Owner check: a package from a dirty tree stops
with the message before any build starts.

## Open questions and traps

1. **Owner decision (blocking).** Refuse a dirty tree in `package.ps1` (the recommendation), or let player builds accept equal
   dirty labels (`network-session.md:190-191`). The release package is for the owner's private use (`0033:38-40`), so the
   owner may also accept a dirty package for a test. Ask in the message, not with a widget (contract, `## Research and review`).
2. **Untracked files.** The label ignores them (`--untracked-files=no`, `KrBuildInfo.cmake:15`). If the refusal uses the
   same flags, a tree with only a new untracked source file is accepted and labelled clean. That matches the label; it is
   not what "dirty" means to a reader. Recommend the same flags (consistent with the label), and list the gap for the owner.
3. **`unknown` label.** A git-less or failed-`rev-parse` tree gets `unknown` (`KrBuildInfo.cmake:4`). Refuse it too, as the
   spec says (`network-session.md:189`); the chore's text must cover both.
4. **`$ErrorActionPreference = "Stop"` does not stop on a native exit code.** `git` failing returns a non-zero `$LASTEXITCODE`
   and no exception; the check must test `$LASTEXITCODE` (as `package.ps1:39,42,48` do). With `2>&1` on Windows PowerShell,
   a stderr line can raise an error on its own; send stderr to `$null` or capture stdout only.
5. **Cwd.** `cmake -S .` and the header's usage both depend on the current directory being the repository or worktree root. The
   check must run in the same directory, not in `$PSScriptRoot` or `$MainCheckout` (`package.ps1:14`, which is only the
   dependency source).
6. **The label is recomputed on each package run.** `cmake -S . -B` runs every time (`package.ps1:38`), so the configure-time
   read is fresh for a package. The stale-label trap in `KrBuildInfo.cmake:1-3` (a plain edit after configure) matters for
   `check.ps1` builds, not for this chore.
7. **Remake files.** The package also needs the Remake installation (`package.ps1:21-23`); the dirty check does not replace
   the separate P1 risk in `docs/recon/p1-package-recon/mapping.md` (runtime files read from Remake; section 3).
8. **Mutex order.** The check belongs before `WaitOne()` (`package.ps1:25-27`) so a refused package does not queue behind a
   running check; the owner's `check.ps1` runs hold the same mutex.

## Corrections to other maps

- `docs/recon/net8-recon/8.1b-map.md`: the ENet smoke test and `kr_enet` are on main at `345ce036` (see `8.1e0-map.md`).
