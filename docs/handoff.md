# Session 191 handover: stage 8.1 end game

**Traps.** File operations in the main checkout (git merge, `tools/slot.ps1`, `tools/check.ps1`) need the sandbox off.
Data tests skip silently without `KR_KAM_REMAKE_DIR` (ctest counts a skip as a pass): before merging a slice that touches
the start path, run `tools/check.ps1 -Full` yourself with it set to `D:\Gry\KaM Remake Beta r16397`. Maps of game-wiring
slices (g1a, g1b) underestimated the reading: both returned partial and needed a continuation agent, so brief 8.1g2 as
two parts up front or expect a continuation. A ban holds a `PeerId`, so a banned player who reconnects is let in (spec
defers it to 8.5/8.6); the owner's two-computer check will show it. Slot3 still holds the merged `feat/host-pacing`;
reassign it with `-Force`.

**For 8.1g2.** The developer guest is a stand-in (`PeerRouter::addStandIn`): it answers `MatchLoaded` but is never handed
to the host, never paced and not counted as a human, so pause and speed stay allowed. The guest's `GameSession` holds at
tick 0 (`holdTicks()`); g2 releases it under the tick gate. Move the gate into a GL-free class and test host vs guest
state hash per tick (orchestrator decision).

**Start with.** 8.1g2, then 8.1h (doc-writer), then P2.

Resume phrase: `ruszaj z 8.1g2`
