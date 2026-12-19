# Session 197 handover: selected LAN server details

**In flight.** Resume 8.6f1 in the occupied worktree `.claude/slots/slot1`, branch `feat/net-lan-details`
based on `b31c99fe`. Do not reset or release it. Work stopped at the owner's request. Inspect `git status`
there, including the untracked `lan_details.hpp` and `lan_details.cpp`. Socket and codec edits are partial,
uncommitted, unbuilt and untested. Finish the endpoint tracking, bounded responder, selected-row client,
clock and nonce matching, tests and checks. Read [ADR-0046](decisions/0046-lan-details.md),
[design](design/lan-details.md) and [review](design/reviews/lan-details-review.md) on main, newer than the slot.
The design supersedes the mapping's tentative 512-byte limit. Use 1200-byte requests.

**Traps.** Real ping is required. Only query the selected row. The dedicated beacon still hardcodes unlocked.
For 8.6f2 read the live lock in both hosts before sending any roster, including between broadcasts.
The owner deferred the two-PC test. Both manual probes ran on the same PC. The portable probes are in
`build/lan-test.zip`. The Release server archive under `build/verify-85e-release` predates server announcements.
Avoid the locked `build/debug`. Use `tools/check.ps1 -BuildDir build/slot1` in the slot with
`CCACHE_DISABLE=1` if ccache hangs and `KR_TEST_LAN_IPV4` set to the current LAN address (was 192.168.0.67).
The untracked root `AGENTS.md` is pre-existing. Leave it alone.

**Start with.** Continue 8.6f1, then 8.6f2 and 8.6f3. Stop after 8.6. No work on 8.7.

Resume phrase: `dokończ 8.6 od 8.6f1 w slocie 1`
