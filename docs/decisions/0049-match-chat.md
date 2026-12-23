# ADR-0049: In-match chat with one shared log

- **Status:** Accepted
- **Date:** 2026-12-20
- **Decided by:** user (owner, 2026-12-20)
- **Design:** [match-chat.md](../design/match-chat.md) (variants, chosen design; review in
  `docs/design/reviews/match-chat-review.md` in git at `2672b98a`)

## Context

Stage 8.10 lets players chat during a network match. Remake r16397 keeps one application-wide chat log that the lobby
and the match both show, and its in-game chat panel, sounds and system lines are the reference for what players see.
Our wire already carries lobby chat, but the match drops it, the log lives inside the lobby page, and the 8.8 and 8.9
player notices are separate notice rows. The `sim` and the save format stay as they are.

## Decision

1. **One log, owned by the shell for its life.** `menu::ChatLog` moves out of the lobby panel and holds lines, sent
   history, cooldown, mode, whisper target, the unsent edit text and the mute set. It is cleared when the player hosts or
   joins a room and when a solo match starts (as Remake), and it is not saved.
2. **Match posts reuse the lobby chat messages.** In a match the room relays a post from a handed-over peer to the
   humans that are handed over and Connected; an Away or Left peer gets nothing, and a whisper to one is refused.
   `LobbyChatLine` carries the whisper target so both copies name it, `PeerStatus` Left carries a `dropped` reason, and
   the room refuses posts closer than 250 ms from one peer. The wire version rises by one.
3. **System lines are chat lines built locally.** Every peer formats the 8.8 and 8.9 notices (lost connection,
   reconnected, quit, won, defeated, the return vote), "Game started" and "host dropped X" from facts it already holds
   into the log. Outcome rows leave the notice log and are dropped from loaded saves.
4. **Remake's panel.** An icon with an unread count and a panel beside the sidebar, with Remake's recipients,
   Enter/Esc handling, sounds, task-bar flash (always on) and use over the wait overlay; a whisper to a departed player
   is discarded with a system line. The five chat sounds are imported from Remake's own files.
5. **Accepted deviations** (#104-#107 in [deviations.md](../design/deviations.md)): the log and the sent history keep
   500 entries; text starting with `/` is sent as plain text; no mute in a match until an allies panel exists (lobby
   mutes carry over); a muted whisperer is not told.

## Alternatives considered

- Log kept in the menu page, or copied at transitions → couples the match to a menu page, or lets lines arriving
  between screens get lost.
- New match chat messages keyed by hand → a second codec and relay doing the same, and lines formatted twice.
- Chat as a simulation command → waits for the turn delay, enters replays and hashes, and stalls with the match.
- Host-sent translated system lines → a new message for facts every peer already holds.
- Lines fading over the map → a new look and a deviation from Remake's panel, not wanted.

## Consequences

- One history reads through lobby, match and return to the lobby; old players' habits from Remake carry over.
- The protocol version rises by one, so a peer of the old version is refused rather than silently deaf.
- A modified client can no longer flood the turn stream through chat faster than one post per 250 ms.
- Loaded saves lose their won, defeated and vote rows; nothing else in the save changes.
- Muting in a match, the Options setting for the task-bar flash and the 1019 notice to a muted whisperer wait for the
  allies panel and the Options page.
- [deviations.md](../design/deviations.md) #98 says "w czacie" for the won and quit lines, and the P1 proposals of
  [match-reconnect.md](../design/match-reconnect.md) and [mp-save-lobby.md](../design/mp-save-lobby.md) are retired.
