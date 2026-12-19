# Review of 58e7a6c8..main (8.5e + 8.6a-e): external tool (ChatGPT/Codex)

Verdict: LGTM. No must-fix. Two should-fix, a few nits.

## check.ps1

`CCACHE_DISABLE=1 KR_TEST_LAN_IPV4=192.168.0.67 tools/check.ps1 -BuildDir build/audit` on main (cc79c7df): build ok,
100% passed, 1604 tests, 0 skipped, ctest 17 s. The LAN loopback test ran (not skipped).

## Scope check against ADR-0045 / lan-beacon.md

- Codec (`src/net/src/beacon_codec.cpp`): all rejections of section 6 are present (magic, version, truncation, oversize,
  length byte, trailing bytes, players>max, max 0 or >kMaxLobbySlots, state, port 0, UTF-8 incl. overlong/surrogate and
  control characters). Payload layout matches the table.
- Socket (`beacon_socket.cpp`): V6ONLY=0 before bind and send, REUSEADDR on the listener, broadcast via `enet_v4_noaddr`,
  mapped prefix stripped; ENet only, no platform code, no new dependency.
- Announcer/listener (`beacon.cpp`): 2 s interval, expiry at exactly 6000 ms, key (address, instance id), caps 256/8
  with drop-new, 64 datagrams per poll, -2 skipped, -1 closes, foreign protocol hidden, own id skipped, instance id from
  `std::random_device` (not the sim RNG). Matches spec.
- Tests exist for every item of section 9 (codec, listener incl. 5999/6000 and caps, announcer, real dual-stack socket,
  server `beacon=false` and two instances, hash unchanged with announcer). No existing test was weakened; the only
  edited old lines add the `beacon` key to the config test and make the map temp dir unique per case.
- Module deps: `net` stays on `core sim`, `game` and `server` deps unchanged. No comment in new code carries history or
  ADR numbers. No singletons. ENET added to the dependency-source list in `check.ps1`/`package.ps1` only (already a
  dependency, not a new one).
- Shell lifecycle: every reset of `m_lobby`/`m_router`/`m_listener` is in `dropLobby()`, which first resets
  `m_hostBeacon`, so `serviceHostBeacon()` cannot dereference a dead router/room. Declaration order (`m_enet` before
  beacon objects) is right.
- Nothing in the merged code contradicts ADR-0046 (details are unicast on a separate exchange); the dedicated beacon
  hardcodes `locked=false`, which the handoff already lists for 8.6f2.

## Findings

### should-fix

1. `docs/design/deviations.md:107` (#102) states as current fact things that do not exist yet: the details panel, real
   ping, "only the selected server is queried", "`beacon=false` also disables responses". Status says 8.6 is 6/9 and
   8.6f1 is in progress. Fix: add "(od 8.6f)" / reword to future tense for the details/ping/response sentences until 8.6f3
   lands, or accept it as the target text and note it in status.
2. `src/server/src/lobby_server.cpp:~379-381` (runServe) vs `src/game/src/shell.cpp:~899-905`: a server name over 64
   bytes (or with control characters / invalid UTF-8) silently disables the beacon on the dedicated server (one warning
   log `beacon_failed what=name`), whereas the Shell truncates at a UTF-8 boundary. The spec says the name is "capped at 64
   bytes". Fix: truncate the same way in `beaconSnapshot()` (shared helper in `net`, e.g. `truncateBeaconName`), or reject
   the name in `parseServeOptions` with a clear error.

### nit

3. `src/server/src/main.cpp` (`exeDir = path(argv[0]).parent_path()`): empty when started via PATH, so `data`/`MapsMP`
   then resolve against cwd. Use `platform`-free `std::filesystem::absolute(argv[0]).parent_path()` (or
   `canonical` when it exists).
4. `src/server/src/main.cpp:~78`: relative `data-dir`/`maps-dir` from `server.properties` are resolved against the exe
   dir, but the same flags on the command line against cwd. The comment states it; consider documenting it in the
   `--help` text too.
5. `src/net/src/beacon.cpp:42`: `tick` returns false for an invalid snapshot (e.g. `maxPlayers` 0 before a lobby exists),
   which the Shell/server report as "cannot send". Fine today (one warning), but a send failure and an invalid snapshot
   are indistinguishable in the log.
6. `docs/design/lan-beacon.md` section 4 point 5 says `beacon` default on; `README.md`/CHANGELOG repeat it correctly.
   No action, noted only: the no-argument start of the server exe now runs `serve` (soak needs `soak`), as decided by the
   owner on 18.12 (handoff); the old soak invocation in scripts would break (none found in the repo).

## Honesty of reports

Commit/status claims match reality: tests named in section 9 exist and pass; the backlog entry B-098 (max-players not
enforced on admission) is an honest note, not a hidden defect of this range. The one gap is finding 1.
