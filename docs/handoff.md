# Session 200 handover: 8.8 and 8.9 handed to the external tool

**In flight.** The external tool implements the queue from 8.8a1 to 8.9i and stops at 8.9j (size `?`). Its work is
unreviewed: review it first, as in `recon/phase8-audit-recon/ext-tool-review.md`.

**Traps.** The slice briefs in §9 of `design/match-reconnect.md` and `design/mp-save-lobby.md` fixed some names alone:
the notice sink `MatchScreen::postPlayerNotice(hand, text)`, `SlotState`/`Host::slotState`, `LobbyState.offeredSaves`,
and a separate 64 bound on `sealedAhead` while `kMaxSavedTurnDelay` stays 32. Check the external work against them.
Two TODOs stay in `mp-save-lobby.md` §5: whether Remake lets colours and speed change in a saved-game lobby (locked
until checked), and the text id for an unreadable save. The player-visible deviations P1–P7 of both notes and #98 are
not yet in `deviations.md`; row 8.10p adds them.

**Start with.** The review of the external work, then 8.9j (Remake research `KM_Game.pas:942-952` and mapping), then
8.10p.

Resume phrase: `przegląd 8.8 i 8.9 z innego narzędzia`
