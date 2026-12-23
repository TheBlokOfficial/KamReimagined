# In-match chat (phase 8, stage 8.10)

Design note for chatting during a network match with one history shared by the lobby and the match, and for the
player notices of 8.8 and 8.9 becoming chat lines. Inputs: [match-chat.md](../research/kam-remake/match-chat.md)
(Remake, "R" below), the recon note `chat-lobby-vs-match.md` ("recon"; removed at the close of phase 8, kept in git history),
[match-reconnect.md](match-reconnect.md) (P1 and the notice sink), [mp-save-lobby.md](mp-save-lobby.md) (P1-P7) and
[deviations.md](deviations.md) #98. Review: `docs/design/reviews/match-chat-review.md` in git at `2672b98a`, every finding applied
below. Decision: [ADR-0049](../decisions/0049-match-chat.md). Code cited on `feat/host-return-vote` over main
`a10b9b2c`; search by name.

## 1. Goal and scope

A player in a network match opens a chat with Enter, writes to everyone, his team or one player, and reads one log that
starts in the lobby, runs through the match and is there again when the room returns to the lobby. Every system notice
of 8.8 and 8.9 (lost connection, reconnected, quit, won, defeated, the return vote) is a line of that log, which retires
proposal P1, and so are Remake's "Game started" (568) and "host dropped X" (752). Out of scope: spectators (no spectator seat exists yet), script console commands (`/`), single-player
chat, saving the log in a save, voice chat (#68).

## 2. What Remake does (r16397) and what we keep

| Fact | Value | R section |
|---|---|---|
| History | one application-wide log; cleared on hosting or joining a room and on a single-player start; kept through the match and the return to the lobby; unsent text and recipient shared | 1 |
| Limits | no line limit; 500 ms cooldown; blank text refused | 1 |
| Open and post | Enter opens and focuses, Enter in the edit posts, Esc closes; panel opens by itself at match start when the edit holds unsent text | 1, 2 |
| Recipients | All, Team (with a team), Spectators, whisper to a connected undropped human; whisper to a departed player shows line 1025, resets to All and discards the text (nothing sent, edit cleared, not in the sent history); the whisper line names the target on both copies | 2 |
| Line format | as the lobby (sender name in flag colour, mode prefix and colour) | 2 |
| Blocked | posting while reconnecting | 2 |
| Mute | from the lobby and the in-game allies panel; a muted whisperer is told (1019) | 2 |
| Sounds | ChatSystem, ChatArrive, ChatTeam per line class; ChatOpen and ChatClose for the panel; task-bar flash on a new line (`FlashOnMessage`, on by default) | 3 |
| System lines | "Game started" (568) posted locally at every start; "host dropped X" (752) sent to all | 2 |
| Unread | blinking red count over the chat icon while the panel is closed | 3 |
| Layout | icon 494 at the bottom of the left icon stack; panel 600x190 on sprite 409 beside the sidebar, resizable to 390; usable over the wait overlay | 4 |

Kept unchanged: the shared log and when it is cleared, recipients and their rules, line format and colours, 500 ms
cooldown, Enter/Esc, the blocked post while reconnecting, sounds, the unread count, the icon and panel layout of R
section 4, and chat over the wait overlay. Changed only by the deviations in section 7.

**Engines.** Not verified in this slice, from general knowledge: Spring keeps the battle-room chat in the lobby client
and an in-game console log in the engine, so the two are separate; 0 A.D. shows the game-setup chat and the in-game chat
in separate panels, the latter with a history dialog. Remake's single log is simpler for the player and costs us less
(one model, two views), so nothing from the engines changes the choice.

## 3. What our code gives and lacks

**Gives.** The wire already carries chat: `LobbyChatPost` and `LobbyChatLine` with `LobbyChatMode {All, Team,
Spectators, Whisper}` (`src/net/include/kr/net/message.hpp:160-179`, codec `src/net/src/message.cpp:185-260`, text up
to `kMaxLobbyText` 255). `LobbyRoom::relay` picks the recipients by row, team and whisper target
(`src/host/src/lobby_room.cpp:765-795`). `menu::ChatLog` holds lines (500), sent-text history (500), cooldown and mode
(`src/menu/include/kr/menu/lobby_chat.hpp:47-82`), `formatPost` the Remake prefixes (`:41-45`). `ChatPanel` draws memo,
recipient button, menu and edit (`src/menu/include/kr/menu/chat_panel.hpp:22-81`). The lobby page owns mutes by player
id (`src/menu/src/lobby_page.cpp:90-108`). All 8.8 and 8.9 notices already pass `MatchScreen::postPlayerNotice(hand,
text)` (`src/game/src/match_screen.cpp:674-676`; callers `:690-700` for won/lost/quit and `src/game/src/shell.cpp:80-94`
for lost connection/reconnected), whose body adds a `NoticeLog` outcome row (`src/game/src/notice_log.hpp:39-42`).

**Lacks.** (1) `ChatLog` lives inside `ChatPanel` inside `LobbyPage` (`lobby_page.cpp:86`); the `Menu` stays alive
through a match (`shell.cpp:1276-1289` is its only `emplace`), so the history already survives, but it is never cleared
on a new room (`LobbyPage::open`, `lobby_page.cpp:147-171`, clears mutes only) and the match cannot reach it.
(2) In `RouterPhase::Match` the router drops `LobbyChatPost` (`src/host/src/peer_router.cpp:449-491`), and
`LobbyRoom::receive` relays only before the start (`lobby_room.cpp:261-275`). (3) `LobbySession::reopen` drops the chat
lines that queued during the match (`src/game/src/lobby_session.hpp:94-96`); a guest's `RemoteLobby` turns
`LobbyChatLine` into a lobby event only on the lobby path (`src/game/src/remote_lobby.cpp:198-200`, shell `:835`,
`:1173`). (4) `MatchScreen` has no chat panel, icon or Enter handling, and the wait overlay blocks all input
(`match_screen.hpp:172-189`). (5) Outcome rows are saved in the session's notice block (`notice_log.hpp:67-69`). (6) `LobbyChatLine` carries no
whisper target, so `ChatPanel::addReceived` names the viewer as the recipient and the sender's own relayed copy reads
"Me (Whisper to Me)"; Remake names the target on both copies. (7) `PeerStatus` Left has no reason, so a guest cannot tell
a drop from a quit (752). (8) `LobbySession::poll()` stops at `MatchStart` and drops anything queued behind it, and
`syncState` drops unread answers, so a chat line in the same batch as the start is lost. (9) The five chat WAVs are not
imported (`tools/asset_import/src/input_files.cpp`, `assets_src/import/input_files.json`, `provenance.json`, the WAV
copy list in `src/app/CMakeLists.txt`; the loose-WAV pattern is `shell.cpp:454-467`).

## 4. Variants for the open choices

No variant changes `sim`, the save format, a dependency or graphics.

**Who owns the history.**

| Variant | How | For | Against |
|---|---|---|---|
| **H1. Shell-owned log** | `menu::ChatLog` moves out of `ChatPanel`; the shell owns one for its whole life and passes it by reference to the lobby's `ChatPanel` and the match's chat view | One model, two views, as R; clearing is one call at host or join | Both views must rebuild from `text()` when shown |
| H2. Log stays in the menu | The match reaches it through `Menu` | No move | Couples `MatchScreen` to the menu page; the log's owner stays hidden in a page |
| H3. Copy at transitions | Each screen its own log; copy at start and return | Screens stay independent | Two copies to keep in step; lines arriving between screens are lost |

**Recommended: H1.**

**How a match post travels.**

| Variant | How | For | Against |
|---|---|---|---|
| **W1. Reuse the lobby messages** | In Match the router passes `LobbyChatPost` from a handed-over peer (or the host's loopback) to `LobbyRoom::relay`, now allowed after the start; recipients are the room's humans whose peer is still handed over and Connected | No new message; one relay rule for lobby and match, as R's one `mkTextChat` | The room's rows must stay valid through the match (they do: a Left peer is removed and his lines stop) |
| W2. New match messages keyed by hand | `MatchChatPost/Line` with a hand instead of a row | Names follow hands | Second codec and relay doing the same; lobby and match lines formatted twice |
| W3. Chat as a sim command | Sent through the turns | Ordered with the game | Waits D ticks, enters replays and hashes, stalls with the match; R does not |

**Recommended: W1**, with a protocol bump so a peer of the old version is refused rather than silently deaf.

**Where system lines come from.**

| Variant | How | For | Against |
|---|---|---|---|
| **S1. Local, from facts each peer has** | `postPlayerNotice` formats the text id with the hand's name and appends a system line; every peer already gets the sim events, `PeerStatus` and `VoteState` | No wire; the 8.8/8.9 callers stay; deterministic text | A line that only the host knows needs a fact on the wire first (none today) |
| S2. Host sends translated lines | R's `mkTextTranslated` | R's internal shape | A new message for facts peers already hold |

**Recommended: S1.**

**What the match shows.**

| Variant | How | For | Against |
|---|---|---|---|
| **U1. Remake's panel** | Icon 494 with unread count; panel on 409 with memo, recipient button and menu, edit, close 52, history toggle 663, dragger | R; existing sprites only | Lines are read only with the panel open (as R) |
| U2. Lines fading over the map | Recent lines drawn over the map, panel for history | Common in modern RTS | New look; a deviation needing owner approval |

**Recommended: U1.**

## 5. Chosen design (recommended)

**History.** One `menu::ChatLog`, owned by the shell for its whole life: the `Menu` is re-emplaced in `openMenu`
(`shell.cpp:1280`), so the log outlives it and passes through `Menu`'s constructor to `LobbyPage` and `ChatPanel` by
reference; the match chat view takes the same reference. `ChatLog` gains `std::string unsent` (the edit's unsent text,
as R's `Chat.Text`), the mute set by player id, and `clear()`, which resets lines, sent history, cooldown, mode, whisper
target, unsent text and mutes. The shell calls `clear()` when the player hosts or joins a room (R) and when a solo
match starts. Mode, target and unsent text carry over lobby to match (R); a lobby mute holds in the match.

**Wire and relay.** No new message. `LobbyChatLine` gains `std::uint8_t target` (the whispered row, ignored for other
modes; set in `LobbyRoom::relay` from the post), encoded in the codec and carried through `LobbyChat` and
`addLobbyChatLine`, so a whisper line names the target on the sender's and the recipient's copy, as R. `PeerStatus`
Left gains a `dropped` reason bit (the host dropped the peer, as opposed to a quit or a lost link), so every peer can
show 752. `PeerRouter::routeData` in Match passes `LobbyChatPost` from a handed-over peer or the host's local peer to
`LobbyRoom::relay`, which accepts it after the start; a recipient must be a human row whose peer the router still holds
as Connected (an Away or Left peer gets nothing). A whisper to a row that is no longer a handed-over, Connected human is
refused by the room. The sender's client sees the same presence through `PeerStatus` and handles it as R does: it shows
line 1025 with the target's coloured name, switches the recipient to All, sends nothing, clears the edit and does not add
the text to the sent history. The room also refuses a post less than 250 ms after the same peer's last one (the 500 ms
cooldown is the client's; this bounds a modified client's flood into the turn stream and is invisible to a normal one).
A dedicated server relays the same way (its room owner is a guest). `kProtocolVersion` +1 over main at branch time
(main is 16 now, so 17 if nothing else changes the wire).

**Delivery.** Host: `LobbySession` keeps reading the owner's loopback end in Match and hands `LobbyChat` events to the
shell, which formats them with the room's players into the shared log (the lobby page's `addChatLine` logic moves to a
shell or menu function both screens use, naming the target of a whisper). `poll()` keeps returning `LobbyChat` events
after the `MatchStart` (the players and start events still end there), and `syncState` and `reopen` keep queued chat
lines. Guest: `RemoteLobby` delivers `LobbyChatLine` in Match the same way (`shell.cpp:1126` path). Muted senders are
dropped at this point; a muted whisperer is not told (C5).

**System lines.** `postPlayerNotice(hand, text)` appends `texts.text(text, coloured name)` as a system line, plays
ChatSystem and counts as unread; `kNoHand` shows the text without a name. Both overloads become system lines: the
two-argument sink and `postPlayerNotice(hand, text, needed)` (796 formatted with the name and the count; 799 and 800,
the latter posted with `kNoHand`, as they are). `NoticeLog::addOutcome` and its `needed` overload go away; outcome and
vote rows in a loaded save are dropped on load (the session block keeps its layout; rows without group or house are
skipped, which already covers the vote rows). The reconnecting guest gets R's line 754 per attempt and posting is
blocked in `WaitMode::Reconnecting` (R). "Game started" (568) is posted locally when the match opens, on host and guest.
"Host dropped X" (752) is posted on every peer from the `dropped` reason of `PeerStatus` Left. Start-failure and
host-rights lines of the lobby stay as they are.

**UI.** A `MatchChat` view in `game` (beside `panel_ui`) builds R section 4's widgets with the existing `ChatPanel`
pieces where they fit: icon 494 at (224, h-48) under the allies place (no allies panel exists yet, so the message log and
message icons shift up by 48 only for the chat icon), unread label, panel 600x190 on 409, dragger, memo, recipient
button and menu, edit, toggle 663, close 52. Enter opens and focuses (only in a network match), Enter posts, Esc closes
in R's order, a click outside drops focus; while the edit has focus, keys do not reach the map. Opening chat closes the
message log and the open message, and vice versa. The panel opens at match start when the edit holds text. Sounds through
`SoundDirector`: ChatOpen, ChatClose, ChatArrive, ChatTeam, ChatSystem. The five WAVs are Remake's own files among its 12
additions (`sound.md`, ADR-0003 allows them) and are not imported yet: they are imported like `Victory.wav`, as
`Sounds/Chat/<Name>.wav`, through the import list, provenance and copy list named in section 3, loaded in `shell.cpp`
next to `Trade.wav` and registered in `SoundDirector` (slice 8.10c0). The chat stays usable over the wait overlay (R);
the overlay keeps blocking map input. Every new chat line while the window is unfocused flashes the task bar through a
new `platform::Window::requestAttention()` (GLFW `glfwRequestWindowAttention`), always on, as R's default; the Options
setting is a later addition.

## 6. Widget table for 8.10c

R section 4's table is the brief's widget table, row for row; the implementer ticks each. Additions: the memo shows the
shared log's `text()` and rebuilds on a dropped line; the edit's text is the log's unsent text. Behaviour row: posting a
whisper to a departed target shows line 1025 with the target's coloured name, switches to All, sends nothing, clears the
edit and leaves the sent history unchanged.

## 7. Player-visible deviations (accepted by the owner 2026-12-20)

Registered in [deviations.md](deviations.md) as #104-#107.

- **C1 (#104).** Our log keeps at most 500 lines and 500 sent texts (`ChatLog`); R keeps everything. Invisible in
  practice.
- **C2 (#105).** Text starting with `/` is sent to the chat as plain text, so "/foo" reaches everyone; R never
  broadcasts a text starting with one `/` (it runs a console command or fails locally) and posts `//x` as `/x`. No
  script console exists here.
- **C4 (#106).** No allies panel yet, so a player cannot mute in a match; lobby mutes carry into the match.
- **C5 (#107).** A muted player who whispers is not told (1019); R tells him.

Not deviations, as R: the task-bar flash is always on (former C3), guests see 752 through the reason bit (former C6),
a whisper to a departed player is discarded, the log is cleared on a new room, and "Game started" (568) is posted.

**Effect on the existing picture.** 8.8's P1 (lines 739/741 as notice rows, no 754, input not blocked) is retired: all
become chat lines as R. mp-save-lobby P1 (796/799/800 as notice rows) is retired the same way. mp-save-lobby P2-P7 and
8.8's P2-P5 are untouched. #98's wording "w dzienniku" becomes "w czacie".

## 8. What to pin with a test

Numbers from R: 500 ms cooldown, the prefixes and colours (`$66FF66`, `$00B9FF`), recipients per mode. Critical tests
only (CLAUDE.md): **relay in Match** (host tests): All reaches every Connected handed-over human and the host's player;
Team only the sender's team; whisper only target and sender; an Away or Left peer gets nothing; a whisper to a Left row
is refused; a post from a non-handed-over peer is refused; a second post from one peer within 250 ms is refused (one
case); the sender's own copy of a whisper carries the target row (`tests/host/lobby_room_test.cpp`, next to the existing
relay case). **Codec**: a `message_test` round-trip of a whisper `LobbyChatLine` with its target, and of `PeerStatus`
Left with the `dropped` bit. **Delivery** (`tests/game/lobby_session_test.cpp`): a line queued behind the `MatchStart`
and one queued during the match both reach the owner, in order, and survive `reopen`; a `RemoteLobby` case: a
`LobbyChatLine` after `MatchBegin` reaches the shell's events. **Loaded save**: `tests/game/notice_log_test.cpp:29` (a
restore that accepts a forged outcome row) is rewritten to the new contract: outcome and vote rows dropped, the other
rows kept in order. The log's own `clear()` is trivial and not tested; its lifetime lives in the shell and is checked by
hand. Not tested: widget positions, sounds, the unread blink.

## 9. Slices

Thin path first: shared log, then chat in the match end to end, then the notices. A wire slice raises
`kProtocolVersion` by one over its value on `main` at branch time (16 now, so 17 in 8.10b1; if another wire slice
merges first, the second to merge rebases and takes the next number). Every slice: `git checkout -b <branch> main`,
`tools/kr.ps1 format`, `tools/check.ps1` warning-free with the quick suite green; no `sim`, save-format, dependency or
graphics change. Sizes `read/write` estimated from this note; none touches `sim` or the save format, so all are planned
for sonnet without doubling. Order: a, b1, b2, c0, c1, c, d; c0 and c1 are independent of a to b2.

**8.10a Shared chat log.** Goal: one `ChatLog` owned by the shell for its life, passed through `Menu` to the lobby page,
with `unsent`, mutes and `clear()`, cleared on host or join. Files: `src/menu/include/kr/menu/lobby_chat.hpp`,
`chat_panel.hpp/.cpp`, `lobby_page.hpp/.cpp`, `menu.hpp`, `src/menu/src/menu.cpp`, `src/game/src/shell.cpp/.hpp`, the
`ChatPanel`/`LobbyPage` construction sites in `tests/menu/lobby_page_test.cpp`. Tests: the existing ones stay green.
Branch `feat/menu-shared-chat-log`. Versions none. Size 450/180.

**8.10b1 Chat relay in the match (net, host).** Goal: the room relays posts after the start to humans that are handed
over and Connected, `LobbyChatLine` carries the whisper target, `PeerStatus` Left carries the `dropped` bit, the room
refuses posts closer than 250 ms. Files: `src/net/include/kr/net/message.hpp`, `src/net/src/message.cpp` (version),
`src/host/src/peer_router.cpp`, `lobby_room.hpp/.cpp`. Tests: relay in Match, the 250 ms refusal and the sender's
whisper copy (`tests/host/peer_router_test.cpp`, `tests/host/lobby_room_test.cpp`), the codec round-trips
(`tests/net/message_test.cpp`). Branch `feat/host-match-chat`. Versions protocol +1 (expected 17). Size 600/250.

**8.10b2 Chat delivery in the match (game, menu).** Goal: posts made during a match land in the shared log on host and
guest, named by target, with line 1025 on a whisper to a departed player; shown only in the lobby until 8.10c. Files:
`src/game/src/lobby_session.*` (`poll()` keeps chat after `MatchStart`, `syncState` and `reopen` keep lines),
`remote_lobby.*`, `shell.cpp`, the shared formatter in `src/menu` (`chat_panel.cpp`, `lobby_page.cpp`, `menu.*`).
Tests: `tests/game/lobby_session_test.cpp` and a `RemoteLobby` case. Branch `feat/game-match-chat-delivery`. Versions
none. Size 500/220. After 8.10a and 8.10b1.

**8.10c0 Chat sounds import.** Goal: the five WAVs imported like `Victory.wav`. Files:
`tools/asset_import/src/input_files.cpp`, `assets_src/import/input_files.json`, `assets_src/import/provenance.json`, the
WAV copy list in `src/app/CMakeLists.txt`. Tests: none beyond the import and build. Branch `feat/assets-chat-sounds`.
Versions none. Size 200/100.

**8.10c1 Task-bar flash.** Goal: `platform::Window::requestAttention()` on GLFW. Files: `src/platform/include/kr/platform`
window header and source. Tests: none (platform call). Branch `feat/platform-request-attention`. Versions none. Size
100/60.

**8.10c Match chat panel.** Goal: the visible in-match chat of section 5 UI with R's widget table and its behaviour row,
sounds (loaded in `shell.cpp`, registered in `SoundDirector`), unread count, Enter/Esc, use over the wait overlay,
posting blocked while reconnecting, the flash on a new line while unfocused. Files: new `src/game/src/match_chat.hpp/.cpp`,
`panel_ui.*` (icon stack offsets), `match_screen.*`, `sound_director.*`, `shell.cpp`. Tests: none beyond the build (UI);
check by hand. Branch `feat/game-match-chat`. Versions none. Size 800/450. After 8.10b2, 8.10c0 and 8.10c1.

**8.10d Notices as chat lines.** Goal: both `postPlayerNotice` overloads write system lines; outcome and vote rows leave
`NoticeLog` and are dropped from loaded saves; lines 754 (per reconnect attempt), 568 ("Game started", host and guest)
and 752 (from the `dropped` bit, every peer). Files: `match_screen.*`, `notice_log.*`, `shell.cpp`. Tests: the rewritten
`tests/game/notice_log_test.cpp` case. Branch `feat/game-notices-as-chat`. Versions none. Size 450/220. After 8.10c; the
vote UI of 8.9e2 is on main, so the second overload exists.

## 10. Owner decisions (2026-12-20)

1. One log lobby-match-lobby, cleared on a new room (H1): accepted, as R.
2. Remake's panel, not lines over the map (U1): accepted.
3. Task-bar flash: implemented, always on (R default).
4. 752 reaches every player through the reason bit; a whisper to a departed player is discarded; 568 is added.
5. Deviations C1, C2, C4, C5: accepted (#104-#107).
6. Outcome and vote rows in old saves dropped on load: accepted; R does not save its chat either.
