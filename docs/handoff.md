# Session 198 handover: stage 8.8 design

**In flight.** Nothing. Stage 8.6 is closed, the speed revert is merged, slot 1 is free.

**Traps.** The owner chose variant A for 8.8 (19.12): Remake-style automatic reconnect of a live process after a
network blip, peers resend commands from the last processed tick, no state transfer; a crash is recovered through
the 8.9 return to lobby and MP save. The gap note `recon/phase8-recon/8.8-reconnect-gap.md` was written for full
rejoin with a snapshot (variant B), so only its identity, slot-holding, wait-overlay and catch-up parts apply.
`research/kam-remake/match-reconnect.md` is 11.2 KB, over the 10 KB limit: trim it while writing the design note.
The two-PC LAN test is still deferred by the owner.

**Start with.** A design-only session: queue item 8.8p in `status.md`, then 8.9r and the 8.9 design, each through
the design pipeline (design note, review, ADR) and cut into slices written to the queue with goal, sources and size.
The two designs are independent and can run in parallel; their one seam is the
wait overlay and drop state from 8.2 (reconnect waits on it, the return-to-lobby vote likely starts from it), so the
reviews check both notes agree there and the slices touching it are ordered. The owner will have the slices implemented by another tool, then a later Claude session reviews them as session 198
did. So write each slice self-contained (spec links, files, tests, done criteria), and at the end replace the
`## Audyt` paragraph about the external tool with the new review range: from the last design commit to `main`.

Resume phrase: `projekt 8.8 i 8.9 do plasterków`
