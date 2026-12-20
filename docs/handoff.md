# Session 201 handover: host saves

**Traps.** Container v9 has the network block in `SaveSession::netMatch`. The bound on `sealedAhead` is exclusive
(64), while `kMaxSavedTurnDelay` is still 32. The guest reports its latest `TickDone` after replaying outstanding
intents, as it may have consumed buffered turns while reconnecting. The first human back after everyone went Away
fills the vacant ownership. A returning former owner cannot displace a connected one.

Use `Host::slotState` for participation, keep `LobbyState.offeredSaves` and route notices through
`MatchScreen::postPlayerNotice(hand, text)`. Two questions remain in `design/mp-save-lobby.md` §5. Keep colours
and speed locked until verified, and check the text id for an unreadable save.

On this Windows setup the sandboxed build stalled in the compiler cache. Running `tools/check.ps1` outside the
sandbox worked. The optional LAN test passed with `KR_TEST_LAN_IPV4` set for the check process to this machine's
own active LAN address.

**Start with.** 8.9b in `design/mp-save-lobby.md` §9. For the external work review follow `status.md` §Audyt.

Resume phrase: `8.9b zapis meczu przez hosta`
