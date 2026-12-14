# Session 189 handover: starting stage 8.1

**Open decisions (owner).** Asked at the end of session 189, unanswered:

1. Accept [ADR-0043](decisions/0043-network-session-stage-8-1.md) (stage 8.1 network session; status Proposed,
   "Decided by" TODO). On a yes: set Accepted (2026-12-14 or the answer's date, owner) in its header and in
   `decisions/README.md`, and drop row N1 from `status.md`.
2. A remote player's commands lag about one RTT more than the host player's (Remake: equal delay for all). The
   recommendation, which both design reviews support: accept for 8.1, add a deviation to `design/deviations.md` (Polish),
   equalise in 8.4. On a yes: write the deviation and change ADR-0043's open item 9 to decided.

**Next.** 8.1a (ENet dependency, map `recon/net8-recon/8.1a-map.md`) does not depend on ADR-0043 and can start at
once. It is a new dependency: the brief must restate the owner's consent (ADR-0041 decision 4) and the pin
(zpl-c/enet v2.7.3, commit `0f2cd89ece8d2c626d5aaef3a748ea888de388d8`; tarball SHA-256 not yet computed). Link enet in
`kr_net`'s CMakeLists, since `kr_add_module` DEPS take only `kr::` modules. 8.1c1/8.1c2 wait for ADR-0043. The
implementer decides the reason enums of `JoinRefused`/`StartFailed`/`StartAborted` and the `MatchSnapshot` fields and
reports them under Deviations. New alternatives are appended only. 8.1c map traps: the first invalid
`LobbyRequestKind` moves 15 -> 16 and the first unknown wire kind 8 -> 16 in existing tests. `MatchStart` needs
defaults `inputDelay` 2 and `speedTenths` 10. The other 8.1 slices still need mapping.

**Traps.** File operations in the main checkout (git merge, `asset_import`) fail with "Invalid argument" or "cannot
copy" under the sandbox. Run them with the sandbox off. A running `kam_reimagined.exe` from `build/debug` also blocks
the asset import. Agents' shell runs are sandboxed the same way, so run `tools/check.ps1 -Full` yourself with
`KR_KAM_REMAKE_DIR` set. `main` is 10 commits ahead of `origin` and nothing was pushed, including the tag `v0.3.0`.

Resume phrase: `ruszaj z 8.1`
