# Session 194 handover: stages 8.2 and 8.3

**Traps.** After a merge inside a slot, detach it (`checkout --detach`). The owner's game locks `build/debug`: agents
use `-BuildDir build/slotN`. `CHANGELOG.md` under `[Unreleased]` still says a disconnected player is defeated at once;
slice 8.2r1 rewrites that line (ADR-0044). `recon/phase8-recon/network-session.md` still states the old disconnect
rule; 8.2r1 updates it. A desync cannot be forced by hand: the hash override (`TickHooks::hashOverride`) is test-only.

**Start with.** 8.2r1 (opus); 8.3c can run beside it in another slot if its files stay disjoint (8.3c: game shell and
`MatchScreen::desyncText()`; 8.2r1: sim, content, `host.cpp`).

Resume phrase: `ruszaj z 8.2r1 i 8.3c`
