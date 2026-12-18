# Phase 8 readiness recon

Read-only recon at main `50a4190c` (2026-12-14). Citations are `path:line`. "Design" = `docs/design/multiplayer.md`,
"ADR" = `docs/decisions/0041-match-loop-and-multiplayer.md`. Verified = read in the file; Inference = mine.

## 1. What multiplayer.md and ADR-0041 decide, per topic

| Topic | State | Where (heading, line) |
|---|---|---|
| Transport = ENet, `zpl-c` fork pinned by version and hash; owner consents, added in phase 8 not before | Decided | ADR "Decision" 4 (`:27-28`); Design "Decisions" (`:327-333`) |
| `Transport` interface, loopback, host transport-agnostic; ENet transport and LAN beacon in phase 8 | Decided (interface and loopback exist) | Design "Architecture and module placement: The host" (`:78-82`), module table (`:107-111`); ADR 1-2 |
| Dedicated server, headless exe `src/server`, readable logs, same host over ENet | Decided (amends ADR-0034 "relay later"; relay stays later) | ADR 3 (`:26`); Design module table (`:111`); "Phase split" (`:303-306`) |
| Desync detection: client hash every 10th tick in `observe` slot; host ring of own hashes (>= D + drop timeout deep); mismatch freezes match, every peer writes diagnostic save, log both hashes, "desync" message with path | Decided as cadence and reaction; wire message, ring depth and who writes what not specified | Design "Hash and desync" (`:193-203`); ADR 8 (`:38-40`); deviations #85 (`deviations.md:42`) |
| Sub-hash hierarchy to locate a desync | Open, "later diagnostic" (ADR-0002 `:127` planned it) | Design `:202-203` |
| Input delay D: network = Remake's adaptive 2..32 ticks re-evaluated every 40 ticks; solo D = 1; AI commands same D | Sketched (policy named; measurement inputs, RTT source, who decides D not designed) | Design "Command path: Input delay" (`:154-157`); ADR 6; deviations #82 |
| Scheduler invariants (sealed in key order, never rewritten, key = max(hostTick + D, S + 1)) | Decided and implemented | Design `:149-152`; `src/host/include/kr/host/turn_scheduler.hpp:25-33` |
| Waiting overlay, drop after 15 s, drop -> defeat via `DefeatHand{target}` (kNoHand, host-only, append-only variant) | Sketched | Design "Phase split" (`:303-306`), "Match end and rematch" (`:265-268`) |
| Lobby over network: slots, requests, room owner, start, join check (protocol version, build label, rulesFingerprint, map hash), chat | Decided; lobby state and room already coded | Design "Lobby" (`:231-253`), collision 8 (`:170`); `lobby_room.hpp:48` |
| Join by IP, LAN beacon | Sketched in one phrase; beacon is "own UDP broadcast" only in tech note | Design `:303-304`; `docs/research/tech-stack/multiplayer-networking.md` section 5 (`:108-117`) |
| NAT traversal / internet play | Not covered (design says "LAN and IP", no encryption, no relay); ADR 9 only notes a new host behind NAT is often unreachable | Design "Security basics" (`:293`); ADR 9 (`:41-44`) |
| Reconnect / rejoin | Decided as policy (slot kept for the match; peer re-assembles from `MatchStart`, loads host snapshot of key k, gets sealed bundles >= k, catches up at the cap; control back while host has not confirmed the drop). Wire protocol, snapshot transfer and the "host confirms drop" timer not specified | Design "Reconnect" (`:270-277`); ADR 8; deviations #88 (`:48`) |
| No host migration; on in-game host leaving, every client auto-saves at a drained point, resume by load under a new host | Decided | ADR 9; Design `:275-277`; deviations #87 |
| Map download from host | Deferred outside phases 7-8 (but `LobbySlotState.mapBytes*` and `MapMissing/MapProgress` already in the wire, `message.hpp:66-69`, `:107-109`) | ADR 9 (`:43-44`); Design Q12 (`:333`) |
| Replays: container = start snapshot + command log; viewer with no controllers, speed, pause, step, viewpoint choice; every host-run match writes one at the end | Sketched (format exists; viewer UI, file naming, saves-page integration open; ADR-0024 `:53-60` says one saves page, viewer later phase) | Design "Save, load and replays" (`:227-229`); `src/content/src/save_file.cpp:369-389` per Design `:28-29` |
| MP save at a drained point, lobby slots added to session block (container version bump), return to lobby by majority vote | Decided (save part), sketched (vote) | Design `:216-225`; ADR 8 |
| Spectators, `Viewpoint` | Viewpoint done in phase 7 (slice 7.7); spectators listed phase 8, no protocol | Design `:207-212`, `:305` |
| Pause/speed over wire for a remote owner | Open ("wire form comes in phase 8") | Design `:182-183` |
| Linux server + cross-machine determinism gate (Win MinGW vs Linux GCC, hash every 10 ticks) | Decided as a gate; Linux build of asset pipeline unverified | Design "Linux server and determinism gate" (`:279-286`); ADR "Consequences" (`:75`) |
| Security: host stamps hand, drops terrain edits and `DefeatHand`, rate limit, chat cooldown 500 ms, no encryption | Decided | Design `:288-295` |
| Peers assemble the world from `MatchStart` vs. receive host's start snapshot | CONFLICT: Design collision 8 (`:170`) says each peer runs `assembleMatch`; backlog B-066 (`backlog.md:133`) records an owner decision that phase 8 peers get the host's snapshot. Needs an ADR amendment before the first network slice | see section 2 |

## 2. Other documents

- ADR-0034 (`decisions/0034-roadmap-to-1-0.md:51-54`): multiplayer does not start before the risk audit; ENet
  recommended, new dependency needs owner consent in phase 8. Amended by ADR-0041 decision 11.
- ADR-0002 (`:126-127`, `:130-138`): per-tick MP hash and sub-hash descent planned; ADR-0041 11 replaces the per-tick
  hash with the 10-tick cadence. Replay format sketch (`:138`).
- ADR-0024 (`:53-60`): saves and replays share one container; replay viewer is a later phase.
- ADR-0012 (`:30`): alternative movement mode must go into the replay header "when a replay file exists" (check at
  replay slice).
- Tech note `docs/research/tech-stack/multiplayer-networking.md`: ENet vs GNS/Yojimbo/KCP/Asio (section 2), beacon
  (section 5), owner questions (section 7: fork vs upstream, second TCP lobby channel - question 5 still open in the
  note; the ADR picks fork and says nothing on TCP, inference: ENet alone).
- Remake research: `docs/research/kam-remake/match-network.md`, `match-lobby.md`, `match-end.md`; recon
  `docs/recon/net-recon/7.3-map.md` ... `7.5-map.md`, `docs/recon/mp-menu-recon/`, `phase7-audit-recon/host-pipeline.md`.
- No separate ADR or note for dedicated-server operation, reconnect wire protocol, replay viewer, or hash exchange
  (Grep of `docs/decisions` and `docs/design` for replay/rejoin/desync found only the files above).

Backlog items touching phase 8 / multiplayer (`docs/backlog.md`):

- **B-017** (`:54`) in MP, scroll and zoom are blocked on pause unless speed changes allowed (Remake
  `KM_InterfaceGamePlay.pas:3107-3111`).
- **B-066** (`:133`) peers receive the host's start snapshot instead of building locally (owner's decision, AU
  audit); today `--hand` changes hashed controller type and fog; also closes rules-fingerprint gaps.
- **B-085** (`:25-28`) actor model A3/A4 change the save format; decide before phase 8 or replays break.
- **B-088** (`:29`) peacetime, out of scope.
- **B-089** (`:141`) a host-dropped intent stays in the client's in-flight list with its ghost; matters once
  `DefeatHand` or peers exist; `Host::dropped()` is not logged in game.
- **B-092** (`:143-147`) phase 8 gaps from the phase 7 audit: host does not refuse commands from a Lost hand
  (Remake `ALLOWED_AFTER_DEFEAT`); `MatchStart` has no room owner (note: `LobbyState.owner` exists, `message.hpp:77`,
  but `MatchStart` has none, `:157-164`); silent refusal on map-hash mismatch; MP outcome lines lack nicknames.
- Audit line in `status.md:66-67`: risk audit before phase 8, must cover save path prefixes `maps:`, `campaigns:`,
  `mapsmp:` in `src/game/src/shell.cpp`.
- No backlog item carries the words replay, rejoin, desync or ENet beyond the above (Grep).

**B-090** in full (`docs/backlog.md:136-137`):
"(2026-12-14) Owner questions carried unanswered since session 178; decide or drop at the phase 7 close." Sub-bullet:
"The source for the pikemen-vs-cavalry rule in `design/strategy.md`; P7 (b) terrain types from tiles at import; the
start-camera centre check; the builder tower-range rule in `GetOutOfTheWay`; the M1a doorway gap; the package build
log." (Six questions; none is a phase 8 topic.)

**Phase-close rule** (`docs/documents.md:55-56` and `:61`):
- "When a stage closes, its rows leave `## Plasterki` and only its stages row stays; when a phase closes, its stages
  table goes too."
- "At every phase close, and at once when the list passes ~40 items, a review gives each item one verdict: plan, keep or
  delete; an item kept through two reviews and still unplanned is deleted (git keeps it)."
- Contract (`.claude/heliotrop/contract.md:44-49`): a risk audit at the end of each phase, from the `## Audyt` marker to
  `main`, then the marker moves; every end report states the unaudited scope. Status table says phase 7 is "audyt w
  toku" (`status.md:47`).

## 3. Code seams (all verified by reading headers)

**Modules.** `overview.md:51` `net` (core, sim; "real network (ENet) in phase 8"), `:58` `server` (core, data, sim, ai,
content, net, host; headless host and loopback only, hash log line every N ticks), `:56` game lists host and net.
`host` is described at `:40`.

**Transport.** `src/net/include/kr/net/transport.hpp:21-30`: abstract `Transport{send(PeerId, bytes), poll()}`,
reliable ordered per pair, single-threaded. Only implementation `LoopbackEndpoint` (`loopback.hpp:25`), one remote
peer per endpoint. Gaps for a real transport (inference): no connect/disconnect/timeout events, no per-peer RTT or
queue stats (needed for adaptive D, drop after 15 s), no listen/accept, no unreliable channel for the beacon.

**Peer model.** `net::PeerId` is a bare `u32` whose meaning belongs to the owner (`transport.hpp:9-11`). `Host`
(`host.hpp:35`) registers `(Transport&, PeerId, hand)`; `kNoHand` = receive-only peer (spectator seam). Peer ids unique
across transports. `LobbyRoom` (`lobby_room.hpp:57`) registers peers, joined by `LobbyJoin`; `handOver(Host&)`
(`:74`) moves Human slots to the match Host. Solo wiring: `game_session.cpp:41,218`, `lobby_session.cpp:301-313`;
`dev_guest.cpp:31-33` is a loopback second guest for development (the only "second peer" today).

**Messages.** `message.hpp:167-168`: variant of Intent, TurnBundle, LobbyJoin, LobbyRequest, LobbyChatPost,
LobbyStateMsg, LobbyChatLine, MatchStart; `kProtocolVersion = 3` (`:16`). Lobby is already rich (kick, ban, promote,
map-missing/progress, flags, `:94-112`). Missing for phase 8 (verified absent): hash report, desync/diagnostic
notice, reconnect/snapshot request and transfer, drop/disconnect notice, ping/RTT, D change, pause/speed requests
(`Host::requestPause/requestSpeed` are in-process calls, `host.hpp:75-80`), build label and rules fingerprint in
`LobbyJoin` (`:89-92`; host-pipeline.md `:82` says record as open phase 8 slice).

**Scheduler / inbox / seal.** `TurnScheduler` (`turn_scheduler.hpp:33-69`): D at least 1, `setDelay` takes effect
only for later seals, `firstOpenKey`, hold. `TurnInbox` (`turn_inbox.hpp:19-55`): ready/take by key, refuses
duplicates and stale keys; "without bundle k it waits" is implemented at the API level (the audit's first major
finding, host-pipeline.md `:37-51`, evidently led to it; I did not confirm that `GameSession` and `soak.cpp` call
`ready()` before each tick, only that `game_session.cpp` references the loopback). `Host::seal/sealNow`
(`host.hpp:60-64`). `turn_save.hpp:17-29`: `saveTurns`/`restoreTurns` persist D, waiting intents and sealed-ahead
turns (drained-point need from Design `:218-221` is therefore partly met by saving the turns instead).
No sealed-bundle history buffer for catch-up exists yet (inference: reconnect needs one or the command log of the
container).

**Hash API.** `World::hashState(core::StateHasher&)` (`world.hpp:741`), FNV-1a 64 over the full save visit incl. the
pending queue (Design `:26-28`, `world_save.cpp:567`). The only production caller is the soak runner
(`src/server/src/soak.cpp:32-34`, `:169`); label is `tickCount()` after the tick (audit minor, host-pipeline.md
`:114`). `server/soak.hpp:44-46` defines the log line `tick=<n> event=hash hash=<16 hex>`. `rulesFingerprint`
(`save_file.hpp:160-163`) and `SaveHeader::buildId` (`shell.cpp:116`) exist; `core::versionLabel()`
(`src/core/src/version.cpp:14`). No wire message, no ring, no comparison code.

**Server.** `src/server` is only a soak runner (`main.cpp`, `soak.cpp`); no lobby, no network, no peers.

**Replay.** Container with start snapshot and command log exists (`save_file.hpp`, Design `:28-29`); no replay
viewer code (Grep "replay" in `src` hits only save/command-log areas and menu option pages, no player).

**Dependencies.** `cmake/Dependencies.cmake` declares only zlib (`:17`), yyjson (`:42`), miniaudio (`:56`), glfw
(`:79`), Catch2 (`:100`), stb (`:114`). **ENet is not present.** ADR-0041 decision 4 records the owner's consent to
the `zpl-c` fork (tech note: v2.7.3 of 2026-12-01, API may differ from 1.3.x, MinGW build unverified,
`multiplayer-networking.md:36`, `:142`); the CLAUDE.md rule ("a new or bumped dependency needs explicit consent in
the brief") means the brief of the ENet slice must restate that consent and name the pinned tag and hash.

## 4. Proposed cut of phase 8 (PROPOSAL)

Order follows "thin end-to-end path visible in game first, then deepen" (`contract.md:42`).

| Stage | Content | Doc needed |
|---|---|---|
| 8.0 Pre-gates | Risk audit from marker (also required by ADR-0034 `:51` and status `:66`); close B-090; B-085 decision; resolve B-066 vs collision 8 (snapshot or local assemble); Linux GCC build of server closure | ADR-0041 amendment for B-066; owner decisions on B-085, B-090 |
| 8.1 Transport + two-machine path (thin path) | ENet dependency; `EnetTransport` (listen/connect, peer events, RTT) behind `Transport`; `Transport` gains connect/disconnect events; join by IP, lobby over it, start, play with D fixed (e.g. 4), game ticks only on ready bundle; `LobbyJoin` carries build label and fingerprint; host-from-game and a dedicated server main that runs the lobby | Small design note "network transport and session" (variants: events in `Transport` vs a session layer; ENet channels; connection handshake) plus a short ADR-0041 addendum; ENet consent recorded in the brief |
| 8.2 Drop and wait | waiting overlay, 15 s drop timeout, `DefeatHand`, Lost-hand command refusal (B-092), host log lines | Covered by ADR-0041 (design `:303-306`); detail in slice mapping |
| 8.3 Desync detection | hash report message every 10th tick, host ring, freeze, diagnostic saves, message with path; fix hash label (tick vs key) | Covered by ADR-0041 decision 8 / Design `:193-203`; wire format and ring depth go in the mapping, no new ADR |
| 8.4 Adaptive D | RTT measurement, D 2..32 re-evaluated every 40 ticks, `setDelay`, pause/speed wire requests | Design note section (variants for D policy) needed; deviation #82 already covers behaviour |
| 8.5 Dedicated server | headless lobby + match over ENet, room owner, logs, options parser, Linux build and the cross-machine determinism gate | Covered by ADR-0041 3 and Design `:279-286`; operations details (ports, config, saves dir) small note |
| 8.6 LAN beacon | UDP broadcast, server list filled | Covered (tech note section 5); no ADR |
| 8.7 Replays | write container at match end, viewer (speed, pause, step, viewpoint) | Design `:227-229` is sketch only: needs a design note (viewer UI via the one saves page, header contents incl. movement mode, cut with B-085) |
| 8.8 Rejoin | catch-up buffer, snapshot transfer, "host confirms drop" timer, spectators for the non-returning | Needs a design note with variants (snapshot-from-host vs replay-from-start; bundle history size); policy already decided (#88) |
| 8.9 MP save, return-to-lobby vote, host-leave autosave, chat polish, NAT notes | | Partly covered (Design `:216-225`); vote needs a small note |

Runner-up cut (inference): put replays (8.7) right after 8.1 because it needs no network and can run in parallel in a
second slot; I put it later because B-085 must be decided first.

## 5. Not verified

- Whether `GameSession::advance` and `soak.cpp` now gate ticks on `TurnInbox::ready()`.
- ENet zpl-c API and MinGW build; Linux build of the asset pipeline (Design `:283-284`).
- The cost of the full state hash (Design `:196-197`, no benchmark found).
- No Remake source read.
