# Session 195 handover: stage 8.5 dedicated server

**Traps.** The 8.5 map (`recon/phase8-recon/8.5-map.md`) gives sizes like "14k/9k", which are not line counts (8.5a
is ~450 lines of code); its 8.5e/8.5f slices left for backlog B-096. Remeasure 8.5a–8.5d in lines and split what does
not fit before 8.5a may head the queue. After a merge inside a slot, detach it. The owner's game locks `build/debug`:
agents use `-BuildDir build/slotN`. `.claude/heliotrop/returns/implementer-8.4d.md` could not be deleted (path
protected); delete it by hand.

**Decided by the owner (17.12), recorded only as deviation #101, not yet in a design note or ADR.** Stage 8.5 is a dedicated server build that runs one
match per process, without rooms; rooms are cut out of every place that offers them today (Remake has up to 16). The
server announces itself in the in-game server list, and locally created games announce there too (the list is empty
today; the LAN beacon is 8.6, best right after 8.5). Linux and Docker are low priority (B-096), but the server must not
block them: no Windows-only APIs outside `platform`, and the server target builds without renderer, UI and audio.
Defaults taken from the map's recommendations: own `key=value` log lines, owner handoff as in Remake (first human,
passed on) in 8.5c; master-server announce, HTML status and address bans stay out of 8.5.

**Start with.** Record the decisions above in the design (a `multiplayer.md` section or an ADR; B-092's "no room owner" bullet is stale per the 8.5 map), remeasure
and resize 8.5a–8.5d, then 8.5a (opus).

Resume phrase: `ruszaj z 8.5`
