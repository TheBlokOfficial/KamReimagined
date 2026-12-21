# Phase 8 audit, risk 3: data parsers and untrusted input

Scope: `git diff 8c044cfc..main -- src`, parsing code only. Read: net/beacon_codec.cpp, beacon.cpp,
beacon_socket.cpp, lan_details.cpp, lan_client.cpp, message.cpp (diff in range), enet_transport.cpp (diff);
host/lobby_room.cpp (poll, receive, join, apply, applyRowEdit, applyOwnerOnly, enterSaveMode, deliver),
peer_router.cpp:405-555, host.cpp:70-137; server/serve_options.cpp, main.cpp, lobby_server.cpp,
server_match.cpp:190-207; content/save_file.cpp (diff); game/lan_room.cpp, lobby_session.cpp (wire to menu),
shell.cpp:75-79, 940-1000, 1434-1475; ui/edit_box.cpp, text_layout.cpp:30-154; platform/input.cpp onChar;
menu/lobby_chat.cpp, chat_panel.cpp. Prior reports (protocol-snapshot.md, ext-tool-review*.md) not redone.

Not covered: none (the guest's network-save load and the lobby_room test coverage are under Remaining checks).

Verdict: approve with fixes. 0 blocker, 1 major, 5 minor, 1 uncertain.

## What is sound

- Beacon (beacon_codec.cpp): size cap before reading, magic + beacon version, exact length, name length equals
  the remaining bytes, enum, player counts and UTF-8 (`validLanText` refuses controls, overlongs, surrogates,
  > U+10FFFF) all checked; listener caps entries (256, 8 per address), datagrams per poll (64), drops own
  instance and other protocol versions. Tested (beacon_test.cpp: malformed headers, exact lengths, UTF-8).
- LAN details (lan_details.cpp, lan_client.cpp): request is exactly 1200 bytes with zero padding (no
  amplification: reply is smaller), reply bounded to kMaxLanReplyBytes, player count <= 12, every label checked
  for length and UTF-8, trailing bytes refused, reply matched by 64-bit random nonce, instance, port and source;
  replies rate-limited to 32/s. Flag ids from the wire are whitelisted against locale flags (lan_room.cpp:25-29),
  and LAN names/map names have `|` and colour tags neutralised (lan_room.cpp:34-44). Well tested.
- Message decoder additions (message.cpp): saved hands <= kMaxPlayers with hand/location bounds, offered saves
  <= 64, chat target < 12, Waiting hands bounded, snapshot turns <= kMaxSnapshotTurns with consecutive keys,
  overflow-safe tick arithmetic and hand bound; PeerStatus/DropRequest/VoteState hands bounded; JoinAccepted key
  != 0; every message ends with `finish` (no trailing bytes). Tests cover prefixes, trailing bytes and bounds.
- Saved lobby: a SetSave name must be one of the offered stems (lobby_room.cpp:477-482), offered stems come from
  the directory listing, so a peer cannot steer `lobbySavePath` outside SavesMP. `enterSaveMode`
  (lobby_room.cpp:95-112) re-validates every container field the container reader leaves unbounded.
- MP save container (save_file.cpp): rows <= kMaxPlayers, no repeated hand, kind bounded, header and session hand
  must agree, session block length checked against the file's remaining bytes before allocating. Tested
  (save_file_bounds_test.cpp).
- Text input: keyboard and paste accept only ASCII 0x20-0x7E (input.cpp:90-93, edit_box.cpp:77-85), so a local
  edit never holds broken UTF-8. The text layout decodes malformed UTF-8 to U+FFFD without reading past the end
  (text_layout.cpp:36-62). Sprite ids from the wire go through `guiMain`, which range-checks.
- Server log values escape quotes, backslashes and control bytes (lobby_server.cpp:37-51).

## Findings

1. [major] src/server/src/lobby_server.cpp:356-375 (with :100-104), src/host/src/lobby_room.cpp:765-767 and
   src/server/src/server_match.cpp:202-205 - the dedicated server writes one log line per received chat post,
   decoded from the raw tap before the router checks that the sender joined or the in-match rate limit
   (`kMinPostGapMs`) applies; the lobby relay has no rate limit at all; and in a match every `StateHash` with a
   wrong hash for one of the 16 recorded ticks adds a `DesyncNotice` and an `event=desync` line
   (host.cpp:81-83, 113-115), repeatable without limit. Failure: any client that completes the ENet connect (only
   the protocol byte is checked) sends `LobbyChatPost` packets of 255 bytes in a loop; each becomes a ~300-byte
   log line, so a few thousand packets per second fill the server's disk (the log is only truncated at start),
   and reconnecting after the pending limit keeps it going. In the lobby, the same loop from a joined peer is
   also relayed to every player. Fix: log chat in `LobbyRoom::deliver` only for accepted posts (drop the chat
   branch of `logEntry`), add a per-peer minimum gap in the lobby `relay` as `relayInMatch` has, and in
   `Host::compareHash` record a desync only once per (peer, ticks) and log only the first per peer.

2. [minor] src/host/src/peer_router.cpp:474-481 and src/server/src/lobby_server.cpp:100-104, 370 - the router
   decodes every Data packet of any connected member (also one that never joined) with no size cap; the cap of
   prior finding protocol-snapshot #2 exists only in `LobbyRoom::poll` (lobby_room.cpp:247), which the router
   bypasses. On the server the tap also copies each packet and `logEntry` decodes it a second time. Failure: a
   stranger sends 16 MiB `MatchSnapshot` packets; per packet the server holds the ENet buffer, the tap copy, and
   two decoded world copies (about 64 MiB) before dropping it; several connections multiply this. Fix: in
   `PeerRouter::route` Data case, before `decodeMessage`, drop packets larger than 64 KiB unless the phase is
   Match and the sender is a match slot (the host never accepts a snapshot or bundle from a peer at all, so 64 KiB
   always is simplest); in `Tap::poll` keep only Connected/Disconnected entries and small Data.

3. [minor] src/menu/src/chat_panel.cpp:79, src/menu/src/room_settings.cpp:68, src/menu/src/server_windows.cpp:106
   (limit `kEditDefaultMax = 256`, src/ui/include/kr/ui/widgets.hpp:557) against the wire limit
   `kMaxLobbyText = 255` (src/net/src/message.cpp:67-74). Failure: a player who types or pastes 256 characters
   into the chat sends a post the host's decoder refuses: the line is gone with no feedback; a 256-character
   room password is refused the same way, so the room stays open while the owner believes it locked; a joiner's
   256-character password makes the LobbyJoin undecodable and the join waits until its timeout. Fix: set these
   three edits to `net::kMaxLobbyText` (or a menu constant of 255 with a static_assert against it), and add a test
   that the chat edit's limit does not exceed the wire limit.

4. [minor] src/host/src/lobby_room.cpp:293 and :791 - the host checks only the byte length of a joiner's name and
   of chat text; it accepts an empty name, control bytes, invalid UTF-8 and `|`, which the local edits never
   produce (Ansi7 without `|`, Chat without `|`). Every client renders names inside `[$..]name[]` and joins chat
   lines with `|` (lobby_chat.cpp:22-24, 73-85), so `|` starts a new line. Failure: a modified client posts
   `hi|[$FFFFFF]Server: the host left` or joins with such a name; every peer shows a forged line in the chat log
   (and in the players panel); a name with invalid UTF-8 shows as U+FFFD and is blanked in LAN details
   (`lanLabel`). Fix: in `LobbyRoom::join` refuse an empty name or one failing `net::validLanText` or containing
   `|`; in `deliver` refuse text containing `|` or failing `validLanText` (colour tags stay allowed, as the
   local chat edit allows them).

5. [minor] src/server/src/serve_options.cpp:123-131 - `applyServeConfig` does not skip a UTF-8 byte order mark.
   Failure: the operator edits `server.properties` in an editor that saves UTF-8 with BOM (Windows Notepad
   before 1903, many others on request); the first line becomes key `\xEF\xBB\xBFport`, the server exits with code
   2 and "unknown option". Fix: at the start of `applyServeConfig`, `if (text.starts_with("\xEF\xBB\xBF"))
   text.remove_prefix(3);`, and add the case to the config test in tests/server/lobby_server_test.cpp:261.

## Uncertain

6. src/server/src/main.cpp:117, 119 and serve_options.cpp:169 - `std::filesystem::path::string()` on Windows
   converts to the ANSI code page; under libstdc++ (MinGW) a character outside it throws, uncaught here. Failure
   (not reproduced): the server unpacked into a folder whose name has characters outside the system code page
   terminates at the first `config_created` log line. Fix: log `path.u8string()` (converted to std::string) or
   wrap in a helper that never throws.

## Considered, not a finding

- `GameSpeed` accepts tenths 1..255 while `MatchStart` bounds speed to kMin..kMaxSpeedTenths; pinned by a test
  ("GameSpeed round trips 1..255") and sent only by the host, so left as a decision.
- `TickDone` from a peer can claim any tick; it only raises that peer's own `ticksDone` (max), and the turn ring
  keeps keys from the lowest peer, so a liar hurts only itself.
- `LobbyJoin.flag` (u32) is relayed unchecked but every consumer goes through `guiMain`'s range check.

## Missing critical tests

- Router: a Data packet over the cap from a connected, unjoined member is dropped before decoding (finding 2).
- Server: chat posts from an unjoined peer and repeated chat/hash posts from a joined one produce bounded log
  lines (finding 1).
- LobbyRoom: join with an empty name, a name with `|`, a control byte or invalid UTF-8 is refused; chat text
  with `|` or invalid UTF-8 is refused; chat text of exactly 255 bytes passes (finding 4).
- UI/wire limit: the chat and password edits cannot hold more than `kMaxLobbyText` (finding 3).
- Config file: a leading UTF-8 BOM, a line `=value` (empty key) and `port=99999999999` (from_chars overflow) are
  handled (finding 5; the latter two are believed correct by reading).
- Carried over, still absent: a seeded random-mutation loop over `decodeMessage`, `decodeBeacon`,
  `decodeLanReply` and the save readers (no crash; re-encode equals input when it decodes). No such test exists
  in tests/.

## Remaining checks

Read: game/shell.cpp:1340-1415 (`pollRemote` tail, `startGuestMatch`), game/guest_start.cpp (whole),
game/remote_lobby.cpp:200-311 (`handleStart`, `takeSnapshot`, `reportLoad`), host/start_snapshot_wire.cpp
(whole), content/start_snapshot.cpp (whole), net/message.cpp:327-380 (`decodeSnapshot`), host/turn_inbox.hpp;
tests/game/guest_start_test.cpp:129-213, tests/game/match_pacer_test.cpp:610-731, tests/server/
lobby_server_test.cpp:157-180, tests/host/lobby_room_test.cpp (every case listed, 332-631 in full),
tests/host/join_check_test.cpp:122-200, tests/host/peer_router_test.cpp case list.

### Guest's network-save load: sound

The guest never reads a save file in this path: the host's save arrives as a `MatchSnapshot` (deflated world,
tick, sealed turns) and is loaded like a fresh start.
- Truncation and lengths: `decodeSnapshot` caps the world at kMaxSnapshotBytes before copying, bounds hand
  count <= kMaxPlayers, turns <= kMaxSnapshotTurns with an overflow-safe `tick + turns`, requires consecutive
  keys from tick + 1, bounds every command's hand and refuses trailing bytes. Inflation is capped at
  kMaxStartSnapshotWorldBytes (TooLarge, tested in start_snapshot_test.cpp:219); a truncated world is refused
  (tested, guest_start_test.cpp:179).
- Version and identity: world format version, rules fingerprint (missing one refused too), map key against the
  start, map content hash against the local file, mode, input delay, and the loaded world's state hash and tick
  all checked before anything is kept (guest_start.cpp:19-60); the seated hands must exist in the snapshot and
  not repeat (:38-49); `startTiles[hand]` is indexed by a hand the MatchStart decoder bounds to < 12.
- Stale or foreign snapshots: kept only for the running start's id, once (remote_lobby.cpp:260); `StartAborted`
  clears it.
- Half-applied state: `loadGuestStart` is pure; on any failure `startGuestMatch` changes no shell state before
  returning (shell.cpp:1373-1379) and answers StartFailed once (`m_reported`); the host's StartAborted brings
  the guest back to the lobby. Success path is the only one that touches `m_saveTemplate`/`m_match`.
- Resumed-save happy path guest + host in step: match_pacer_test.cpp:618-731.

### Findings

7. [minor] tests/server/lobby_server_test.cpp:167-169 - the server tests' guest rebuilds the turn inbox itself
   instead of using the guest's loader, and its `resumed` rule lacks the input-delay-1 clause of
   src/game/src/guest_start.cpp:63. Failure: a server test that resumes a save taken at tick 0 with input delay 1
   (a delay only a save can carry; `enterSaveMode` allows 1) starts its guest's inbox at key 0 while the world
   already holds turn 0, so the guest waits forever for a bundle the server never sends, and the test fails or
   times out although the real guest would run; conversely a change to the real rule is never exercised against
   the dedicated server. Fix: move the inbox construction of guest_start.cpp:61-73 into a host-module function
   (e.g. `host::snapshotInbox(const net::MatchSnapshot&, std::uint8_t inputDelay)` returning
   `std::optional<TurnInbox>`) and call it from both `loadGuestStart` and the test guest.

No other defects found in the guest's network-save load.

### Missing critical tests

- Guest load refusals (tests/game/guest_start_test.cpp:173-179 covers only rules, map hash, state hash and a
  truncated world): a snapshot naming another map key, another world version, another mode, another input
  delay, a seated hand outside or repeated in the snapshot's hands, and a world whose tick differs from
  `snapshot.tick` each fail with the expected reason and no match.
- Guest resume of a save at tick 0 with input delay 1 runs its first tick (the clause at guest_start.cpp:63 is
  untested on the guest side; finding 7).
- LobbyRoom poll (lobby_room.cpp:247-256): a packet over 64 KiB from a joined peer is dropped before decoding,
  undecodable bytes are counted refused, and a message whose peer id is known but arrives on another transport
  is refused. None tested in lobby_room_test.cpp; the 64 KiB cap is the fix of protocol-snapshot #2 and has no
  test that pins it.
- LobbyRoom row bounds: `row` = 12 and 255 for TakeSlot (lobby_room.cpp:352), owner placement (:371),
  SetSlotKind (:465) and Kick/Ban/Promote (:553) are refused without a state change. These checks guard
  `m_state.slots[request.row]`; no test sends a row >= kMaxLobbySlots.
- LobbyRoom chat (`deliver`, :791-797): empty text, a whisper to the sender's own row, to a non-human slot and to
  target >= 12, and a post from a connected peer without a row, are refused and relay nothing. Only accepted
  posts are tested (lobby_room_test.cpp:568-588).
- `enterSaveMode` field checks (:97-110): only too few hands is tested (lobby_room_test.cpp:353-358); a repeated
  hand, hand or location >= 12, a name over 255 bytes, team/colour over their maxima, speed or input delay out
  of range and an empty map key each leave the room unchanged. This is the only bound on these container fields.
- Request values: SetColor above kMaxLobbyColor, SetOptions with bits outside the option mask (:529) and a
  password over 255 bytes (:573) are refused (only the team bound and the speed step are tested).
