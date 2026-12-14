# Session 190 handover: stage 8.1 implementation

**Traps.** File operations in the main checkout (git merge, `asset_import`, `tools/slot.ps1`) fail under the sandbox
with "Invalid argument" or "cannot copy": run them with the sandbox off. A running `kam_reimagined.exe` from
`build/debug` blocks the asset import. Agents' shells are sandboxed too, so run `tools/check.ps1 -Full` yourself with
`KR_KAM_REMAKE_DIR` set. The
`agent-model: default sonnet` override needs Heliotrop 4.6.0. Its hook returns `updatedInput` without
`permissionDecision`, and it has not been tested live: on the first agent call without `model`, check which model the
agent ran on. Until that check passes, pass `model` explicitly.

**Decided for the briefs (orchestrator, low risk).** 8.1b: `EnetTransport` refuses a wrong protocol version at CONNECT,
so `Connected` carries no payload. Disconnect data puts the reason in the low byte and `version << 8` above it, and
reason enum values are only appended. After `JoinRefused` it disconnects with `enet_peer_disconnect_later`, so the
refusal is delivered. 8.1e2/e3: `Host::addPeer` takes an explicit paced flag, and `handOver`/`MatchStarter` take the
local peer explicitly, because after a promote the room owner can be remote. Peer loss is reported as an event that
the caller reads, with no injected logger. 8.1e3 has no timeout between `MatchStart` and `MatchLoaded` (that goes to
8.2). The 8.1c traps from session 189 still hold: in existing tests the first invalid `LobbyRequestKind` moves from 15
to 16 and the first unknown wire kind from 8 to 16. `MatchStart` defaults are `inputDelay` 2 and `speedTenths` 10. The
implementer chooses the `JoinRefused`/`StartFailed`/`StartAborted` reasons and the `MatchSnapshot` fields and reports
them under Deviations.

**Slot move (accepted by the owner 14.12).** Move the slots into the project at `.claude/slots/slotN`, not
`.claude/worktrees`, because the Agent tool's worktree isolation creates its worktrees there. Add the folder to `.gitignore`, exclude it in CLion (each slot has its own `build/`), and update
`tools/slot.ps1`, the contract and `tools/README.md`. ccache loses its warm absolute paths once. Release the old slots
`D:\Projekty\KamReimagined-slotN` and remove them with `git worktree remove`.

**Start with.** The slot move. Then re-cut the 8.1 queue under the new fit rule (fixed ~40k): merge rows that now fit
one agent, for example 8.1b+8.1e0, 8.1c1+8.1c2, 8.1e3a+8.1e3b and 8.1d2 with what borders it. Then 8.1b. 8.1c1 may run in parallel with 8.1b in a second slot,
if their maps show disjoint files (`tests/CMakeLists.txt` is shared, so expect a trivial merge). 8.1f1–8.1g2 are still unmapped. Map them once 8.1e lands.

Resume phrase: `ruszaj z 8.1b`
