# ADR-0041: Match loop and lockstep multiplayer (phases 7 and 8)

- **Status:** Accepted
- **Changed by:** [ADR-0043](0043-network-session-stage-8-1.md), [ADR-0044](0044-match-outcome-only-from-sim.md),
  [ADR-0047](0047-match-reconnect.md), [ADR-0048](0048-mp-save-and-lobby-return.md)
- **Date:** 2026-12-10
- **Decided by:** user (owner, 2026-12-10; every recommendation of the note's open questions accepted, plus the host-leave
  auto-save and the AI observation rule below)
- **Design:** [multiplayer.md](../design/multiplayer.md) (facts, architecture, command path, slices; review in
  [multiplayer-review.md](../design/reviews/multiplayer-review.md))

## Context
[ADR-0034](0034-roadmap-to-1-0.md) puts the match loop in phase 7 and lockstep multiplayer in phase 8. The simulation is
lockstep-ready (command codec, stateless RNG, full state hash, replay container), but the shell is not: input enters the
live world with no target tick, pause and speed are per machine, and `GameSession` needs a renderer. The design note
settles how the two phases fit together; this ADR records the decisions and the documentation corrections they require.

## Decision
1. **Host.** One transport-agnostic `host` owns a match: lobby state, turn scheduler, controller set, authority sim and
   logs. Solo is the host in the game process over a loopback transport and shares the client's world; a dedicated server
   is the same host in a headless executable. Clients run the sim and render, never AI. Clients send intents without a
   hand; the host stamps the hand and puts the intent into a turn bundle keyed like the command log.
2. **Modules.** `net` is reworked (messages, `Transport`, loopback; ENet and LAN beacon in phase 8), `host` and the
   `server` executable (`src/server`) are new; `game` gains `host` and `net`; the `ai` link of `content`
   moves to `host` (`content` keeps the loop with an injected controller source). Dependencies are in the design note
   and are written into `overview.md` by the implementing slice. An own logger in `core` replaces the unconfirmed spdlog
   of ADR-0001.
3. **Dedicated server in phase 8** (amends ADR-0034 "relay server later"); a relay stays later.
4. **Transport.** ENet, the `zpl-c` fork pinned to a version and hash. The owner consents to the dependency; it is added
   in phase 8, not before.
5. **No AI slot before phase 10.** Phases 7-8 offer Human, Open and Closed slots only; no temporary classic controller
   in skirmish slots. The `AI` slot kind arrives in phase 10 with our own AI and plugs into the host's controller set.
   Missions keep `ClassicController` (phase 12). Start presets of ADR-0034 are dropped: the start is what the map
   defines, as in Remake. Peacetime is out of scope (backlog B-088).
6. **Controller commands** take the same input delay as human intents (Remake: none, the AI acts inside the tick); solo
   keeps one tick. Declared as deviation #82.
7. **MP maps.** No `.script`, no coop or AI-only locations, licence files checked. Imported at build time from the frozen
   install per [ADR-0003](0003-asset-pipeline.md) and [ADR-0035](0035-runtime-packs-and-provenance-manifest.md)
   (a `MapsMP/` provenance row next to the `Maps/` row); never committed, since Remake's game files are not committed.
8. **Hash, save, reconnect.** The state hash is compared every 10 ticks (per tick only after a benchmark). A desync
   freezes the match with diagnostic saves and a message. An MP save is written by the host at a drained point (no sealed
   bundles ahead). A reconnecting player gets control of their hand back while the host has not confirmed the drop.
9. **No host migration.** A new host behind NAT is often unreachable over the internet, and Remake has none. Instead,
   when the in-game host leaves, every client writes an automatic save of the match at a drained point; the match
   resumes by loading it under a new host. A map download from the host comes later, outside phases 7-8: both sides
   need the same map files.
10. **Requirement for the phase-10 AI.** It plans from what it observes in `PlayerView`, not from what it sent. A sent
    command is an intent with a deadline; an intent not visible in the view after the deadline expires and is
    re-planned. Nothing is "rejected" by the host: for example a house site taken first by another player simply fails
    in the sim.
11. **Documentation corrections** (the implementing slices edit the files; the frozen ADRs get only a "Changed by" line):
    - [ADR-0030](0030-enemy-ai.md): `content` does link `ai` (`controller_set`); after this ADR the link is `host`'s.
      The AI uses the sim's stateless `RngDomain::Ai`, not its own seeded RNG; the controller has neither the equipping
      nor the 108-tick mayor that ADR-0030 lists.
    - [ADR-0002](0002-simulation-core.md): `ai` state is outside the world hash (controller state is saved beside the
      world blob); commands issued for tick N are applied mid-tick N+1, not in tick N; the per-tick multiplayer hash is
      replaced by decision 8 (no production hash call exists yet).
    - [ADR-0001](0001-tech-stack.md): logging is an own logger in `core`, not spdlog.
    - [ADR-0034](0034-roadmap-to-1-0.md): relay becomes the phase 8 dedicated server; AI slots move to phase 10; start
      presets are dropped.
    - `overview.md`: `net` responsibilities, `game` links, the logger in `core` and the new modules. `world.hpp`'s
      comment that queued commands are not state is wrong (they are saved and hashed) and is fixed with the host slice.

## Alternatives considered
- Classic AI in skirmish slots from phase 7 → most MP maps lack `SET_AI_*` lines, so it would sit passive, and it needs
  throwaway rules that phase 10 replaces.
- AI on every peer (no delay for controllers) → rejected by ADR-0030: one call boundary and AI determinism everywhere.
- Upstream ENet 1.3.18 → the fork is maintained and pinned.
- Host migration → see decision 9.
- Two worlds in solo, or a "sealed bundles" block in the save → more code for no gain over a shared world and a
  drained-point save.
- Relay server only → the owner wants a headless server with readable logs.

## Consequences
- Phase 7 needs no network and delivers a lobby page, host over loopback, shared pause/speed and match end; phase 8 adds
  transport, the server, drop handling, replay viewer, reconnect and spectators. Slices are in the design note.
- Before network play: a cross-machine determinism gate (Windows MinGW and Linux GCC) and a risk audit of the sim.
- Player-visible differences are entered in [deviations.md](../design/deviations.md) (#82-#89).
- The AI of phase 10 must follow decision 10; the host needs no change for it.
