# Multiplayer networking libraries for KaM Reimagined

- **Date of research:** 2026-12-10. **Decision level:** D2 (new external dependency; the owner decides, this note only compares).
- **Status:** research for the owner. Nothing is chosen, nothing is added to `cmake/Dependencies.cmake`.
- **Verification limit:** version and date facts come from the GitHub API or GitHub pages fetched on 2026-12-10. Items marked `unverified` were not confirmed in a source.

## 1. Needs (from the brief and the project documents)

| # | Need | Weight | Source |
|---|---|---|---|
| N1 | Reliable, ordered channel over UDP for commands (lockstep: a lost or reordered command is a desync) | critical | brief; `docs/architecture/overview.md` (module `net`: lobby, transport, lockstep) |
| N2 | Builds from source with the project through FetchContent, pinned by tag and hash, with MinGW-w64 GCC, C++20, warnings as errors; no install for the player | critical | `CLAUDE.md` (Build, Never); `cmake/Dependencies.cmake:8-22` (pattern: `kr_zlib`, `SOURCE_SUBDIR kr-sources-only`) |
| N3 | Small dependency tree (no protobuf, no OpenSSL unless the owner accepts it) | high | brief (dependencies they pull) |
| N4 | Licence permissive for a shipped game (MIT, BSD, Apache, BSL) | high | `CLAUDE.md` (Build: every library ships with the game) |
| N5 | Works in a headless dedicated server (no window, no GL) | high | brief (headless build, maybe Linux later) |
| N6 | Encryption: optional for LAN, wanted for internet play (cheat and spoof resistance) | medium, owner decision | brief does not decide it |
| N7 | NAT traversal: not needed while the dedicated server has a reachable address; needed later for peer-to-peer or a relay | low now, later | brief ("NAT traversal optional") |
| N8 | Maintenance: active or at least stable | high | `CLAUDE.md` (Reference, licence and dependency rules) |

Existing code that the choice touches:

- Binary wire format: `core::BinaryWriter` / `BinaryReader`, little-endian, fixed width, u32 length strings, magic and version headers (`src/core/include/kr/core/binary_stream.hpp:15-23`). Implementation `src/core/src/binary_stream.cpp` (37 matches of its helpers across the tree).
- Command codec for replays and lockstep already exists: `sim::encodeCommands` / `decodeCommands` in BinaryWriter format, malformed input rejected (`src/sim/include/kr/sim/command_codec.hpp:12-22`).
- Save container uses the same writer (`src/content/src/save_file.cpp`, 17 uses; `kSaveContainerVersion = 7`, `src/content/include/kr/content/save_file.hpp:25`).
- State hash: 64-bit FNV-1a, canonical byte sequence (`src/core/include/kr/core/state_hasher.hpp:22`).
- Logging: no `log` header was found under `src/core/include/kr/core/` (files there: binary_stream, random, state_hasher, archive, fixed, isqrt, version). `crash.log` is written from `src/app/src/main.cpp:40`. Neither spdlog nor fmt is used anywhere in `src/` or in `cmake/Dependencies.cmake`.
- `docs/decisions/0001-tech-stack.md:31` lists logging as "spdlog (to be confirmed at first use)"; it lists "network library" as postponed to the moment a module needs it (line 36).

## 2. Transport

### 2.1 Candidates and facts

| Library | Latest version (date) | Licence | What it provides | Pulls in | Encryption | NAT traversal | Notes for us |
|---|---|---|---|---|---|---|---|
| **ENet** (upstream, `lsalzman/enet`) | 1.3.18 (tags list, no dates on the page). 1.3.17 dated 2020-11-15 per a DragonFly mirror of its ChangeLog | MIT (`github.com/lsalzman/enet`, sidebar) | Optional reliable, in-order packets, fragmentation, channels; connection handshake; one C library | Nothing | None: README says it omits "authentication, lobbying, server discovery, encryption" | None | Small C library (one target, like `kr_zlib`). Upstream activity is sparse (no release since 2020 visible in our sources, `unverified` after 1.3.17) |
| **ENet fork** `zpl-c/enet` | v2.7.3 (2026-12-01) | MIT | Same model as ENet; adds IPv6 and monotonic time (per README); single-header `enet.h` option | Nothing | None | None | Actively released in 2026, CMake build (`-DENET_STATIC=1`). The 2.x API may differ from upstream 1.3.x (`unverified`). Using a fork needs the owner's consent |
| **GameNetworkingSockets** (GNS, Valve) | v1.6.1 (2026-10-03) | `unverified` (I believe MIT; not read in a source) | Reliable and unreliable messages, connection-oriented, encryption built in, ICE-based P2P optional, Steam relay (Valve network only) | Protobuf 2.6.1+ (22+ also Abseil), one crypto backend: OpenSSL 1.1.1+, libsodium or bcrypt (Windows) | Yes, built in | ICE/P2P only with the Google WebRTC submodule; the default vcpkg package disables P2P | Build docs: deps via apt, pacman, Homebrew, vcpkg; no FetchContent path documented; MinGW not mentioned in docs (`BUILDING.md`, fetched 2026-12-10). Protobuf and Abseil make it the heaviest option. CMake minimum 3.15 |
| **Yojimbo** (`mas-bandwidth/yojimbo`) | v1.16.1 (2026-11-20); it bundles `netcode` 1.5.0 and `reliable` 1.4.6 | BSD-3-Clause | Client/server library: reliable-ordered and unreliable channels, message serialization, connection on top of netcode | Bundles libsodium and TLSF (`sodium/`, `tlsf/`); its own serialize library. CMake | Yes (netcode, via libsodium) | None | README says "stable and production ready". Its own message and transport model overlaps with our `net` module design (we own the lockstep); it is C++ |
| **netcode** (`mas-bandwidth/netcode`) | v1.5.0 (2026-11-19); protocol standard "netcode 1.03" | BSD-3-Clause | Secure connection protocol over UDP: connect tokens, handshake, replay protection, timeouts. No reliability and no ordering (STANDARD.md) | libsodium (bundled in the repo) | Yes (AEAD, libsodium) | None | C library. Reliability would have to be added by us or by `reliable` (Yojimbo) |
| **KCP** (`skywind3000/kcp`) | 2.1.1 (2026-05-15) | `unverified` (believed MIT) | Reliable, ordered ARQ over any unreliable transport (UDP), tunable latency | Nothing | None | None | One C source file pair, no dependencies. Widely used in games; no channels, no connection handshake (we build those) |
| **Asio** (`chriskohlhoff/asio`) | 1.38.2 stable; 1.39.0 "development release" (2026-11-07) | BSL-1.0 | Asynchronous TCP and UDP sockets, timers; header-only C++ (`include/`). Reliability is not provided | Nothing without SSL; OpenSSL only for the SSL part | Only with OpenSSL (not used by default) | None | Standalone Asio is not CMake-based (Autotools in the repo, `unverified` for CMake files); integrate as a header-only `SYSTEM` target. Gives TCP for a lobby channel, UDP sockets for everything else. We would write reliability and ordering ourselves |
| **Raw sockets** (Winsock2 / POSIX) | OS API | n/a | UDP and TCP sockets | Nothing; `ws2_32` on Windows | None | None | Smallest dependency; everything (ARQ, channels, handshake, timeouts) is ours. Several hundred to over a thousand lines of code to get right and test |
| libjuice (ICE/STUN/TURN, for later NAT traversal) | v1.7.6 (2026-11-29) | `unverified` (believed MPL-2.0) | ICE agent, STUN and TURN client | Nothing | No | Yes (ICE) | Only if P2P is wanted later. Not a transport: pairs with a UDP socket |

### 2.2 Comparison against the needs

| Need | ENet | ENet fork (zpl-c) | GNS | Yojimbo | netcode | KCP | Asio | Raw |
|---|---|---|---|---|---|---|---|---|
| N1 reliable ordered | yes (channels) | yes | yes | yes | no | yes (ARQ) | no | no |
| N2 MinGW FetchContent | likely (C, CMake) `unverified` | likely `unverified` | no documented path; vcpkg | likely; bundles deps | likely (C, libsodium) | yes (C) | yes (header-only) | yes |
| N3 small tree | yes | yes | no (protobuf, Abseil, crypto) | medium (libsodium, TLSF) | medium (libsodium) | yes | yes | yes |
| N4 licence | MIT | MIT | `unverified` | BSD-3 | BSD-3 | `unverified` | BSL-1.0 | n/a |
| N6 encryption | no (own layer) | no (own layer) | yes | yes | yes | no (own layer) | only with OpenSSL | no |
| N7 NAT (later) | no | no | ICE optional | no | no | no | no | no |
| N8 maintenance | upstream sparse; fork active | active (2.7.3, 2026-12-01) | active (1.6.1, 2026-10-03) | active (1.16.1, 2026-11-20) | active (1.5.0, 2026-11-19) | active (2.1.1, 2026-05-15) | active (1.38.2 / 1.39.0) | n/a |

### 2.3 Recommendation and runner-up

**Recommendation: ENet** (upstream `lsalzman/enet` 1.3.18, or the `zpl-c/enet` 2.7.3 fork if the owner accepts a fork and wants IPv6 and recent fixes). Deciding reason: it gives the reliable ordered channel the lockstep needs (N1), with MIT licence and no dependencies (N3, N4), in a C library the project can build as a small static target like `kr_zlib` (N2). It adds no encryption and no discovery, which matches the planned scope: LAN and IP play now, with encryption and discovery added on top in our own `net` module. The cost is that ENet's upstream is quiet, so the choice between upstream and fork is one for the owner. Cost: one new FetchContent dependency with a tag and SHA-256 hash, and linking Windows socket and multimedia libraries (`ws2_32`, `winmm`; from ENet's build documentation, not checked in the source this session, `unverified`).

**Runner-up: KCP** (2.1.1). Deciding reason against it: same reliable-ordered core in a smaller single-purpose library, but we would write channels, the connection handshake and timeouts ourselves, which is the work ENet already does. It is the choice if the owner wants the smallest possible C code and accepts writing a handshake.

Not recommended now:
- **GNS**: the strongest built-in feature set (encryption, ICE), but the protobuf and Abseil tree and crypto backend are a heavy new dependency, and the build docs describe vcpkg, not FetchContent (N2, N3). Revisit only if the owner wants Valve-style relay or P2P.
- **Yojimbo / netcode**: good, production-oriented code, but it brings its own serialization and message model next to our lockstep, and bundles libsodium. Netcode is the reference if encryption with connect tokens is wanted later; it can be added as a second dependency without changing the transport.
- **Asio and raw sockets**: no reliability. Asio is a good choice for a TCP lobby channel, but it does not replace ENet for commands.

## 3. Serialization of commands and messages

### 3.1 Existing and candidate

| Option | Version (date) | Licence | Header-only | Notes |
|---|---|---|---|---|
| **Hand-written, existing `core::BinaryWriter` / `BinaryReader`** | in tree | project | n/a | Already fixed-width, little-endian, versioned header, string and span length prefixes; already used by saves (`save_file.cpp`), AI state and the command codec (`command_codec.hpp`). Malformed input is rejected by the codec |
| **bitsery** (`fraillt/bitsery`) | 5.2.5 (tag; date not visible) | MIT | yes, C++11, CMake present | Generic serialization of structs with a `serialize` function; floats and fixed-width ints; no schema. Adds a second wire format next to saves |
| **cereal** (`USCiLab/cereal`) | 1.3.2 (latest tag in the tags list; date not visible) | BSD-3 | yes, C++11 | Reflection-like archives (binary, JSON, XML); larger templates, slower compile; the binary archive is not in our wire format |
| **FlatBuffers** (`google/flatbuffers`) | v25.12.19-2026-02-06 | `unverified` (believed Apache-2.0) | no: needs `flatc` code generation step | Schema compiler, zero-copy reads. Overkill for a few command types and needs a build-time tool and schema files |

### 3.2 Recommendation and runner-up

**Recommendation: keep the hand-written `BinaryWriter`/`BinaryReader`** (existing, `src/core/include/kr/core/binary_stream.hpp`) for commands, state hash inputs and handshake messages. Deciding reason: the wire format is already defined, tested by the codec, shared with saves and designed for replays and lockstep (`command_codec.hpp:12-13` names it "for replays and lockstep"). It has no dependency, and its fixed width and rejection of malformed input match the determinism rules (no `float`, no platform-dependent sizes). Cost: zero dependency; the work is a message enum, a version field and a test for malformed input per message type (the critical tests in `CLAUDE.md`).

**Runner-up: bitsery 5.2.5** (MIT, header-only). Deciding reason against it: it would only pay off if the message set grows large; today it duplicates an existing format. Cost if chosen: one header-only dependency, and two wire formats to keep in step.

## 4. Logging for a headless server

### 4.1 Facts

- No logging library is in use: `grep` for `spdlog`, `fmt::` and `std::format` in `src/` and in the repo outside `docs/` found nothing; `cmake/Dependencies.cmake` has no logging library.
- `docs/decisions/0001-tech-stack.md:31`: spdlog "to be confirmed at first use", "Accepted (2026-10-18)". Its own Consequences section does not list spdlog as added, so it is still unconfirmed.
- The language decision: `std::format` in C++20 (ADR-0001 line 19). It needs GCC 13+ in libstdc++. The MinGW GCC version shipped with CLion is an open question (`docs/research/tech-stack/json.md`, section 6, which states it as unknown). `unverified` for this project.
- spdlog: v1.17.0 (2026-01-04), "Bump bundled {fmt} library to 12.1.0" (its release notes). It needs fmt, bundled by default. fmt: 12.2.1 (2026-11-07).

### 4.2 Options

| Option | Dependencies | Fits the headless server | Cost |
|---|---|---|---|
| **`std::format` + own thin logger in `core`** (level, sink to stdout or file, a `kr::core` function) | none (GCC 13+ `std::format`, `unverified` for our MinGW) | yes: stdout for Linux later, file for both | a small module of ~150 lines plus a test; no new dependency; no global singleton (CLAUDE.md: dependencies passed explicitly) |
| **spdlog 1.17.0 + bundled fmt 12.1.0** | spdlog and fmt, two FetchContent entries (or spdlog with fmt bundled) | yes: sinks for console, rotating files | a new dependency with two libraries; spdlog's global logger registry conflicts with the no-singleton rule unless we wrap it |
| **fmt 12.2.1 alone + own logger** | fmt | yes | one dependency; `std::format` gives the same API in C++20 if GCC supports it |

### 4.3 Recommendation and runner-up

**Recommendation: `std::format` with a small own logger in `core`** (no dependency). Deciding reason: C++20 already gives the formatting, the project forbids global singletons, and a headless server needs only levels, a sink and file output. This leaves ADR-0001's "spdlog, to be confirmed at first use" to the owner to close. Cost: about one small module and a test; if the MinGW GCC is older than 13, `std::format` is not available and the choice moves to fmt (`unverified`).

**Runner-up: spdlog 1.17.0** (with bundled fmt). Deciding reason against it: two new dependencies for features the server does not need yet (rotating files, async sinks), plus a global logger registry. It is the choice if the owner wants the ADR-0001 default as written.

## 5. LAN discovery

| Option | Dependency | Works on Windows and Linux | Limits | Cost |
|---|---|---|---|---|
| **UDP broadcast beacon** (server sends a small datagram to the subnet broadcast address on a fixed port; clients listen and list servers) | none (our socket layer, from transport choice) | yes | same subnet only (no routers); Windows firewall asks at the first server start | ~200 lines in `net` plus a test of the beacon codec |
| **UDP multicast** (group address, TTL 1) | none | yes | needs IGMP-capable network; some Wi-Fi and virtual networks drop it | similar to broadcast |
| **mDNS / DNS-SD** via `mjansson/mdns` 1.4.3 (2023-06-11, C) | one small C dependency (`unverified` licence) | yes | last release 2023-06-11; more protocol surface; advertises names other devices see | a new dependency plus an adapter |
| **Manual IP entry** | none | yes | no discovery | the baseline, already required for internet play |

**Recommendation: own UDP broadcast beacon** on a fixed port, with a versioned payload (game version, player count, name, and the server's TCP or ENet port). Deciding reason: no dependency, matches the IP-based LAN plan in the brief, and the payload is the same binary format as the rest of the protocol. Cost: a small module of code, a beacon test, and a note for the owner about the Windows firewall prompt.

**Runner-up: `mjansson/mdns`** if the owner wants discovery that works across more network setups or other clients. Deciding reason against it now: its last release is from 2023, and it adds a dependency for a feature the owner has not asked for.

## 6. Summary of costs

| Item | Recommendation | New dependency | Build cost | Runner-up |
|---|---|---|---|---|
| Transport | ENet (upstream 1.3.18, or zpl-c fork 2.7.3) | 1 (C, MIT) | small static target; `ws2_32` and `winmm` | KCP 2.1.1 (own handshake and channels) |
| Command serialization | existing `BinaryWriter` / `BinaryReader` | none | none | bitsery 5.2.5 (header-only, MIT) |
| Logging | `std::format` + own logger in `core` | none (GCC 13+ `unverified` for MinGW) | a small module | spdlog 1.17.0 (+ fmt) |
| LAN discovery | own UDP broadcast beacon | none | a small module | `mjansson/mdns` 1.4.3 |
| Encryption (later, owner decision) | own layer or netcode-style tokens with libsodium | 0 now | none until decided | GNS (heavy) or Yojimbo/netcode |
| NAT traversal (later, optional) | none now | 0 now | none until decided | libjuice 1.7.6 (ICE) |

## 7. Open questions for the owner

1. Upstream `lsalzman/enet` 1.3.18 (quiet upstream) or `zpl-c/enet` 2.7.3 (active fork, API may differ)? Recommendation: the fork, pinned by tag and hash, if the owner accepts a fork; otherwise upstream.
2. Encryption for internet play: needed from the first internet release, or later? It decides between adding a netcode-style token layer, GNS, or nothing for LAN.
3. Logging: close ADR-0001's spdlog item in favour of `std::format` plus an own logger?
4. What GCC version is in the MinGW-w64 toolchain shipped with CLion? (decides `std::format` availability; also open in `json.md`.)
5. Is a second TCP channel (Asio or a raw socket) for the lobby wanted, or is ENet alone enough?

## 8. Not verified

- ENet build on MinGW and the Windows libraries it needs (`ws2_32`, `winmm`): from ENet's documentation, not read in a source this session.
- Licences of GNS, KCP, libjuice, spdlog, fmt, FlatBuffers (believed permissive, not read in a source); MIT for GNS is a belief.
- Dates of bitsery 5.2.5 and cereal 1.3.2 (tags seen, dates not visible in the pages fetched).
- ENet upstream 1.3.18 release date (the tags page shows no dates; the 2020 date belongs to 1.3.17).
- Asio's CMake support (`unverified`).

## Sources

- Project: `cmake/Dependencies.cmake`, `docs/decisions/0001-tech-stack.md`, `docs/architecture/overview.md`, `src/core/include/kr/core/binary_stream.hpp`, `src/sim/include/kr/sim/command_codec.hpp`, `src/core/include/kr/core/state_hasher.hpp`, `src/content/include/kr/content/save_file.hpp`, `docs/research/tech-stack/json.md`.
- ENet: https://github.com/lsalzman/enet (MIT, README); https://api.github.com/repos/lsalzman/enet/tags (v1.3.18 top tag); https://github.com/zpl-c/enet (features, MIT, CMake); https://api.github.com/repos/zpl-c/enet/releases/latest (v2.7.3, 2026-12-01).
- GameNetworkingSockets: https://api.github.com/repos/ValveSoftware/GameNetworkingSockets/releases/latest (v1.6.1, 2026-10-03); https://raw.githubusercontent.com/ValveSoftware/GameNetworkingSockets/master/BUILDING.md; https://raw.githubusercontent.com/ValveSoftware/GameNetworkingSockets/master/CMakeLists.txt (minimum CMake 3.15, OpenSSL default).
- Yojimbo: https://github.com/mas-bandwidth/yojimbo/releases/tag/v1.16.1 (2026-11-20); https://github.com/mas-bandwidth/yojimbo (BSD-3, "stable and production ready").
- netcode: https://api.github.com/repos/mas-bandwidth/netcode/releases/latest (v1.5.0, 2026-11-19); https://github.com/mas-bandwidth/netcode/blob/main/STANDARD.md (no reliability or ordering; libsodium).
- KCP: https://github.com/skywind3000/kcp/releases/tag/2.1.1 (2026-05-15).
- Asio: https://github.com/chriskohlhoff/asio (1.38.2 stable, 1.39.0 development 2026-11-07, BSL-1.0).
- libjuice: https://github.com/paullouisageneau/libjuice/releases/tag/v1.7.6 (2026-11-29).
- bitsery: https://github.com/fraillt/bitsery (MIT, header-only, C++11); tags v5.2.5 via https://api.github.com/repos/fraillt/bitsery/tags.
- cereal: https://github.com/USCiLab/cereal (BSD-3, header-only); tags via https://api.github.com/repos/USCiLab/cereal/tags (v1.3.2).
- FlatBuffers: https://api.github.com/repos/google/flatbuffers/releases/latest (v25.12.19-2026-02-06-03fffb2, 2026-02-06).
- spdlog: https://api.github.com/repos/gabime/spdlog/releases/latest (v1.17.0, 2026-01-04; bundled fmt 12.1.0). fmt: https://api.github.com/repos/fmtlib/fmt/releases/latest (12.2.1, 2026-11-07).
- mdns: https://api.github.com/repos/mjansson/mdns/releases/latest (1.4.3, 2023-06-11).
- ENet 1.3.17 date (2020-11-15) from a DragonFly BSD mirror of the ENet ChangeLog, found by search (not the upstream page).
