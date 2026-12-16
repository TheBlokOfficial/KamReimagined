# Phase 8 audit, risk 2: wire protocol and start snapshot

Scope: git diff 40e0da2b..main. Files read: net/message.cpp+hpp, net/enet_transport.cpp, host/lobby_room.cpp, host/start_snapshot_wire.cpp, content/start_snapshot.cpp, game/guest_start.cpp, game/shell.cpp:1160-1190, sim/command_codec.cpp, core/binary_stream.cpp, sim/world_save.cpp (bounds), tests/net/message_test.cpp.

Verdict: approve with fixes. 0 blocker, 0 major, 4 minor, 2 uncertain.

## What is sound
- Decoder (message.cpp): every field read through BinaryReader (sticky error, `take` bounds-checked, length prefix restored on underflow); strings capped at 255, slot counts at 12, hands at kMaxPlayers, enums range-checked, ack count checked against remaining/4 before reserve, snapshot world length checked against remaining bytes by readBytes, trailing bytes refused. Tests cover prefix, trailing byte, bounds, bad enums, huge ack count, fake world length.
- Snapshot path: guest inflates with a 64 MiB output cap, loads into a world built from its own rules, then recomputes the state hash and compares to the host's tick-0 hash (start_snapshot.cpp:58). The host itself also plays from `loadStartSnapshot(packStartSnapshot(...))` (shell.cpp:1171-1176), so a loader asymmetry shows on the host first. Rules fingerprint and map hash are checked before load. loadWorld bounds terrain edge, counts and pending commands. Equality of the world with the host's is therefore provable by hash.
- Handshake: ENet connect data carries the protocol version (enet_transport.cpp:67) and refuses before any layer sees the peer; every message also starts with the version byte; the LobbyJoin carries build label and rules fingerprint, checked in lobby_room.cpp:157-167.

## Findings

1. [minor] src/host/src/lobby_room.cpp:157 - label and fingerprint checks run only when `m_policy` is set, and only `shell.cpp:756` sets it. A LobbyRoom built elsewhere (the 8.5 dedicated server, tests, any new embedder) accepts any build and any rules data, which then desync from tick 0 or load a snapshot that RulesMismatch refuses late. Fix: make the policy a constructor argument (no default) of LobbyRoom, or make the dedicated-server entry fail to start without it; keep an explicit "no checks" value for tests.

2. [minor] src/net/include/kr/net/enet_transport.hpp:16 and message.hpp:61 - kMaxSnapshotBytes equals kMaxPacketBytes (16 MiB), but a snapshot packet is the world plus a header of tens of bytes, so a world at the cap passes the decoder bound yet `send` returns false (enet_transport.cpp:177) and the guest never gets a snapshot. Also, ENet reassembles any packet up to 16 MiB from any connected peer, joined or not, on every lane: a stranger can make the host buffer 16 MiB per peer slot and, sending a MatchSnapshot kind, have `decodeSnapshot` copy 16 MiB (message.cpp:298) only for LobbyRoom::receive to drop it. Fix: set kMaxPacketBytes = kMaxSnapshotBytes + 4096 (or lower the snapshot cap by that), and in LobbyRoom::poll (lobby_room.cpp:117) reject `received.bytes.size() > 64 KiB` before decodeMessage, since the host never accepts a snapshot or a bundle from a guest; apply the same on 8.5 for the server's pre-join state.

3. [minor] src/game/src/guest_start.cpp:34-45 - the snapshot is cross-checked with the MatchStart only by mapKey and (via loadStartSnapshot) mapHash. MatchStart.fightMode against snapshot.mode, and slots/hands against the world's players, are not compared; the state hash covers the world only, not MatchStart fields (inputDelay, speedTenths, slot->hand map). A host bug there yields a guest with different hand assignments and no error. Fix: in loadGuestStart compare `start.fightMode == (snapshot.mode == Fight)` and refuse with StartFailedReason::Decode; for 8.3, put the MatchStart's slot/hand/delay fields into the first desync-detection hash input or send them in the hash exchange.

4. [minor] src/content/src/start_snapshot.cpp / net MatchSnapshot - the snapshot is world bytes plus colours and tiles only; its format version is whatever kWorldSaveVersion (header inside the deflated bytes) says, and it is not named in the wire. Two builds with the same label cannot differ, so today this is fine, but 8.5 (server built separately) and 8.7 (replay file starting from a snapshot) will persist or relay snapshots across builds: the first world-save version bump makes an old replay fail as Corrupt, not as UnsupportedVersion. Fix: add a u32 `worldVersion` to MatchSnapshot (new protocol version) and map UnsupportedVersion from loadWorld to a distinct StartSnapshotStatus; document it in docs/architecture/saves.md.

## Uncertain
5. [uncertain] src/net/src/message.cpp:26,50 - sim::decodeCommands does not range-check `hand` (command_visit.hpp:167 reads a raw u8). Host stamps hands from the peer's slot, so Intent is safe; a guest receiving a TurnBundle from a malicious host could get hand >= kMaxPlayers. Check that World::enqueue/apply rejects it; if not, reject in decodeBundle (hand < kMaxPlayers or kNoHand).

6. [uncertain] lobby_room.cpp:128-146 - a peer that connects and never sends LobbyJoin stays registered with no timeout and holds an ENet slot; relevant to 8.5 (maxPeers exhaustion) and 8.2 (join timeout). Not verified whether ENet's own connect/timeout reaps an idle but responsive peer (it does not).

## Missing tests
- No byte-level fuzz or random-mutation test of decodeMessage (the prefix and trailing-byte cases cover the structure, not random flips); a seeded loop of 10k single-byte mutations of each sample message, asserting no crash and re-encode equality when it decodes, is cheap and is the right guard for later wire changes.
- No test that a MatchSnapshot with a valid wire form but a corrupt world reaches StartFailed Decode on a guest end to end (loadStartSnapshot is tested for it; guest_start_test not checked for this).
- No test for the lobby_room policy-less path (finding 1).
