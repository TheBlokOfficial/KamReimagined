# Session 194 handover: stages 8.2 and 8.3

**In flight.** Slice 8.3b runs in `.claude/slots/slot1` on `feat/game-desync-detect` (nothing committed at handover).
If the session ended before its agent returned, check the slot: committed and green means merge; uncommitted work
means a new 8.3b brief that names the slot's diff as a start, or reset the slot and rerun from the brief's sources
(`recon/phase8-recon/8.3-map.md`, `research/tech-stack/state-hash-cost.md`). 8.3a left `Host::recordHash`, `receive(StateHash)`, `takeDesyncs()`;
the Match-phase filter in `src/host/src/peer_router.cpp` (~:290) still drops `StateHash`. Desync outranks every other
halt state in `chooseHalt`.

**Traps.** After a merge inside a slot, detach it (`checkout --detach`). The owner's game locks `build/debug`: agents
use `-BuildDir build/slotN`. `CHANGELOG.md` under `[Unreleased]` still says a disconnected player is defeated at once;
slice 8.2r1 rewrites that line (ADR-0044). `recon/phase8-recon/network-session.md` still states the old disconnect
rule; 8.2r1 updates it.

**Start with.** Finish 8.3b, then 8.2r1 (opus, after 8.3b because both touch `host.cpp`), then 8.3c, which can run
beside 8.2r1 if its files stay disjoint.

Resume phrase: `ruszaj z 8.3b i 8.2r1`
