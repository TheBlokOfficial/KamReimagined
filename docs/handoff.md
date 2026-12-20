# Session 202 handover: return vote

**Traps.** Count connected players via `Host::slotState(hand)`. Recount when membership changes without
extending the deadline. Route vote notices through `MatchScreen::postPlayerNotice`. Keep the waiting overlay
unchanged. The host can have D = 1 when resuming a save made alone.

On Windows the sandboxed compiler cache can stall. Run `tools/check.ps1` with escalation if affected.
Set `KR_TEST_LAN_IPV4` for the check process to the active local LAN address for the optional test.

**Start with.** 8.9e1 in `design/mp-save-lobby.md` §9. Run one agent at a time.
Follow `status.md` §Audyt before 8.9j.

Resume phrase: `8.9e1 głosowanie o powrót do lobby`
