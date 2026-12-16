# Phase 8.1 audit 3/3: sim state and determinism

Scope: git diff 40e0da2b..main, sim, save/load, match host pipeline. Verdict: approve with fixes (0 blocker, 1 major, 3 minor).

## Facts
- src/sim, src/core, src/ai, src/server: NO changes since the marker. No sim state field was added or changed, so there is nothing to save/load/hash-check. The save format is unchanged (saves.md needs no change).
- New: content/start_snapshot (packStartSnapshot/loadStartSnapshot) reuses sim::saveWorld/loadWorld and World::hashState, adds deflate (data) and a host-side wire form. The loader verifies the tick-0 state hash against the snapshot (start_snapshot.cpp:58).
- No float/double or hashed-container iteration in sim state or the host pipeline: host uses only std::map keyed by tick (turn_inbox.hpp:54) and a sorted vector (lobby_room.cpp:403). unordered_map in game/lobby_session.hpp:138 is lookup-only. steady_clock in game_session.cpp:308 is fog animation only (comment says so). Float use in game_session is render only.
- Peer/slot ordering: the host seats hands and writes playerColors/startTiles into the snapshot; the guest reads them from the snapshot (guest_start.cpp), so ordering does not depend on connection order on the guest. AI controllers run on the host only (game_session.cpp:108-115) and reach guests as commands in turns, so no controller state needs to be in the snapshot.

## Tests present
- tests/content/start_snapshot_test.cpp:133 : snapshot loaded into a rules world matches the assembled world hash tick by tick over kTicks with a command script, and the saved bytes match at the end. Skips without KR_KAM_REMAKE_DIR.
- tests/content/host_pacing_run_test.cpp:267 [determinism]: host + remote ends fed only by turns, per-tick hash equality, delayed/reordered wire, D=2,3. Remote end is built from the scenario, not from a snapshot.
- tests/game/guest_start_test.cpp: guest world hash equals host snapshot hash at tick 0; refusals.
- Existing mid-game save/load: tests/content/controller_save_test.cpp:90 (resume at tick 40, build_road_work), sim/world_save_test, mission_determinism_test. Unchanged by 8.1; fine.

## Findings
1. [major] tests (missing critical test) : no test joins snapshot start with the paced turn pipeline. Missing: "a guest started from a start snapshot stays in step with the host through the real turn exchange". Precisely: assemble a lobby match (as start_snapshot_test.cpp:138), packStartSnapshot, encode/decode through start_snapshot_wire, loadGuestStart/loadStartSnapshot into the guest world, then run host (Host + TurnInbox, PeerRouter, MatchStarter, with the delayed/reordering Wire from host_pacing_run_test.cpp:65) and the guest world fed only by TurnBundles, with a command script from both hands; compare stateHash after every tick, tagged [determinism]. Two peers (host + 2 guests, different hands) preferably. Today the snapshot path (start_snapshot_test) and the turn path (host_pacing_run_test) are tested separately; the join of the two (e.g. hand-owner of commands, rng state restored by loadWorld while peers consume turns, a command enqueued before tick 0 during the load window) is not. Fix: add tests/content/snapshot_peers_run_test.cpp, register in tests/CMakeLists.txt, reuse helpers from host_pacing_run_test.cpp (move Wire/PeerEnd to tests/support/).
2. [minor] src/net/include/kr/net/message.hpp (no hash in turn messages) : there is no runtime state-hash exchange between peers, so a desync after tick 0 is silent; the net overview row still says "later checksums". Failure: any future nondeterminism shows as diverging games without a diagnostic. Suggested fix: out of 8.1 if intended; record it explicitly in the stage notes or add a periodic hash field to TurnBundle/ack.
3. [minor] docs/architecture/overview.md:40 : stale. Says net is "for now only loopback, depends on core and sim" (true deps are core sim plus thirdparty enet, CMake ok, but the text lacks ENet transport) and host "depends on core, sim and net; ai will join in 7.4". Actual host DEPS (src/host/CMakeLists.txt:2): core data sim ai content net. Fix: rewrite the host sentence to "core, data, sim, ai, content, net" and net to mention ENet transport; check row at overview.md:51-52 the same way (row 51 says "real network (ENet) in phase 8", now present).
4. [minor] docs/architecture/sim.md and overview.md : since the marker docs/architecture sub-trees (combat, content, economy, movement, about 5.7k lines) were deleted and links removed (overview.md:4, sim.md:66-100). Not 8.1 work; confirm intentional. Nothing documents the start snapshot (content/start_snapshot) or tick order relative to turn start; sim tick order itself did not change so sim.md is correct on that.

## Not checked
Render, menu, UI; ENet transport internals (other audits).
