# Review: in-match chat (`docs/design/match-chat.md`, stage 8.10)

Reviewed against the contract's design-review rules, `main` at `87330e49` (kProtocolVersion 15), the uncommitted
working tree for the vote UI in progress, and `D:\Projekty\kam_remake_ref` (read only). Line numbers are on `main`
unless they say "working tree".

**Verdict: approve with fixes.** 0 blocker, 4 major, 9 minor. The variants H1, W1, S1 and U1 are right. The relay
reuse is sound: the room keeps its rows and `away` flags through the match (`lobby_room.cpp:197-213`), the dedicated
server goes through the same `PeerRouter` (`lobby_server.cpp:134-139`), and `sim` and the save format stay as they
are. Before the briefs are written, fix one wire gap the protocol bump should close, two Remake behaviours the note
gets wrong or leaves out, and the 8.10c file list.

## Remake claims spot-checked

| Claim | Check | Result |
|---|---|---|
| Log cleared on host/join | `KM_GUIMenuMultiplayer.pas:807-809` `gChat.Clear` in `StartLobby` | holds |
| Cleared on SP start | `KM_GameApp.pas:800-802` | holds |
| No line cap | `KM_Console.pas:159-170` appends to one string | holds |
| Panel opens at start with unsent text | `KM_InterfaceGamePlay.pas:3259-3263` | holds |
| Enter opens, closes allies/message/log | IGP:3172-3184 | holds |
| Chat on top of the wait overlay | IGP:883-887 | holds |
| Icon stack shifts | IGP:2419-2432 | holds |
| Post blocked while reconnecting | `KM_GUIGameChat.pas:143-146`, NW:1135-1137 | holds |
| Whisper to departed: system line, reset to All | GC:208-229 | holds, but the text is **discarded** (see M2) |
| Prefixes, colours, sounds per class | NW:2276-2317, :1187-1211 | holds; whisper line names the **target** for both sides (see M1) |
| Chat not saved (owner question 4) | no write or assign of `Chat.Messages` outside `KM_Console.pas`; no `Chat` in save code | Remake does not save chat |
| Won/defeated as chat lines | `KM_Game.pas:1196-1198`, :1255, :1271 `PostLocalMessage(..., csSystem)` | holds |

**Engines paragraph.** It does not matter that it is unverified. The single log can be seen in Remake (lobby lines
show in the match), so the contract fixes the choice whatever the engines do. The only engine claim that feeds a
choice is U2's "common in modern RTS", and U2 goes to the owner anyway. To my knowledge the descriptions are roughly
right: Spring/Recoil's lobby client is separate from the in-engine console, and 0 A.D. has a separate setup chat and
in-game chat. Keep the "not verified" tag; nothing else needs doing.

## Findings

**[major] M1 `src/net/include/kr/net/message.hpp:175-179`, `src/menu/src/chat_panel.cpp:167-174`, `src/host/src/lobby_room.cpp:789-790`.**
`LobbyChatLine` carries no whisper target. `addReceived` therefore always names the viewer as the recipient
(`formatPost(mode, name(senderRow), name(players.myRow), ...)`). Every lobby is external (`shell.cpp:1288`
`useExternalLobby`), so the sender's own copy, which the relay sends back (`lobby_room.cpp:782`, `i == *row`), reads
"Me (Whisper to Me): ...". Remake writes the target's name on both copies (NW:2289-2298, `tmpHandleIndex`). The note
says the line format is "kept unchanged", but it is already wrong in the lobby, and W1 would carry the bug into the
match. **Fix (8.10b, same protocol bump):** add `std::uint8_t target = 0;` to `LobbyChatLine` (the whispered row,
ignored for other modes) and encode/decode it in `src/net/src/message.cpp:185-260`. Set
`.target = post.mode == Whisper ? post.target : 0` in `lobby_room.cpp:789-790`. Carry it in `LobbyChat`
(`lobby_session.hpp:60-64`, `lobby_session.cpp:328-331`, and the equivalent in `remote_lobby.cpp:198-200`) and in
`Menu::addLobbyChatLine`/`LobbyPage::addChatLine`. In `ChatPanel::addReceived` (or the shared formatter of section 5),
use `name(target)` for a whisper instead of `name(players.myRow)`. Test: a `message_test` round-trip of a whisper
`LobbyChatLine` with its target, and one assertion in `tests/host/lobby_room_test.cpp:542` that the sender's copy
carries the target row.

**[major] M2 `docs/design/match-chat.md:114-116`.** "shows R's 'not connected anymore' system line and resets to All
before sending" can be read as: send the text to All. That would broadcast a private message to everyone. Remake does
not post at all: `DoPost` shows `TX_MULTIPLAYER_CHAT_PLAYER_NOT_CONNECTED_ANYMORE` (1025), switches the menu to All,
skips `Chat.Post` (so the text is not added to the sent history either) and clears the edit (GC:208-229). **Fix:**
reword to "shows line 1025 with the target's coloured name, switches the recipient to All, sends nothing, clears the
edit and does not add the text to the sent history". Add a row to the 8.10c widget/behaviour checklist.

**[major] M3 `docs/design/match-chat.md:137-138, 188-191`.** The chat sounds are not imported. `ChatOpen`,
`ChatClose`, `ChatArrive`, `ChatTeam` and `ChatSystem` are missing from `tools/asset_import/src/input_files.cpp:31-32`,
`assets_src/import/input_files.json:105-120`, `assets_src/import/provenance.json:127-142` and the WAV copy list in
`src/app/CMakeLists.txt:86`. The loose-WAV loading pattern is at `src/game/src/shell.cpp:454-467`. The note leaves
this "for 8.10c to check", and 8.10c's file list and size leave it out. **Fix:** state that the five WAVs are imported
like `Victory.wav`: `Sounds/Chat/<Name>.wav`, the import list, provenance and copy list above, loaded in `shell.cpp`
next to `Trade.wav`, and registered in `SoundDirector`. Add those files to 8.10c, or put them in a small 8.10c0 if
8.10c's 800/450 is tight. They are Remake's own files, as ADR-0003 already allows for the other 12 additions.

**[major] M4 `docs/design/match-chat.md:12-14, 124-129`.** The note leaves out two Remake chat lines that the shared
log makes visible:
- "Game started" (568) is posted locally at every start (NW:2475-2477). Without it, the line between lobby and match
  talk is missing from the one history.
- "The host dropped %s from the game" (752) is sent to all as a chat line (NW:463). We only write it to the host's
  file log (`shell.cpp:71`, :326-329).

**Fix:** add 568 to 8.10d as a local system line when the match opens (host and guest). For 752, either post it
locally on the host (S1, a fact the host has) and propose a deviation C5 that guests see only "X has quit", or add a
`dropped` reason to `PeerStatus` Left within 8.10b's bump so guests can show it too. Recommended: the reason bit in
8.10b, since the bump is already there.

**[minor] m1 `docs/design/match-chat.md:27, 122`.** A muted player who whispers is told `TX_NET_MUTED` (1019) in
Remake (NW:2319-2322). The note lists this in R's table but then drops it ("Muted senders are dropped at this point").
Our lobby does not do it either. **Fix:** list it as deviation C5 (it needs a message back to the sender over the
wire) or implement it in 8.10b as a recipient-to-host notice. Recommended: the deviation, because it is rare.

**[minor] m2 `docs/design/match-chat.md:139, 150`.** C3: Remake's `FlashOnMessage` is **on by default**
(`KM_GameSettings.pas:518`, `AsBoolean(True)`), so a default Remake player sees the flash. GLFW, which we already ship,
has `glfwRequestWindowAttention`. **Fix:** recommend adding `platform::Window::requestAttention()` and calling it for
every new chat line while the window is unfocused, always on until the Options setting exists. If the owner prefers
C3 as it stands, the note must say that it differs from Remake's default.

**[minor] m3 `docs/design/match-chat.md:149`.** C2 leaves out the visible part: Remake never broadcasts a text
starting with one `/` (it runs a command or fails locally, `KM_Console.pas:179-198`), and `//x` posts `/x`. With C2,
"/foo" reaches everyone. **Fix:** reword C2 to say this. Recommendation for the owner: keep plain text (no console
exists).

**[minor] m4 working tree `src/game/src/match_screen.cpp:698-714`, `src/game/src/notice_log.hpp:43-44`.** The vote UI
in progress adds `postPlayerNotice(hand, text, needed)` and an `addOutcome` overload that keeps `needed` in `tile.y`.
It also posts 800 with `kNoHand`. 8.10d describes only the two-argument sink. **Fix:** in 8.10d, state that both
overloads become system lines (796 formatted with name and count, 799/800 as-is), that `kNoHand` means no name, and
that 8.10d branches after the vote UI slice merges. The load-time skip of rows without group or house already covers
the vote rows.

**[minor] m5 `src/game/src/lobby_session.hpp:90-101`, `src/game/src/lobby_session.cpp:337-338`.** `poll()` stops at
the `MatchStart` and drops anything queued behind it, and `syncState` drops unread answers. The note says "keeps
reading in Match" but does not name this trap: a chat line that arrives in the same batch as the start is lost.
**Fix:** in 8.10b, `poll()` keeps returning `LobbyChat` events after the `MatchStart` (still ending the
players/start events), and `syncState` and `reopen` keep queued chat lines. Test in
`tests/game/lobby_session_test.cpp`: a line queued behind the `MatchStart` and one queued during the match both reach
the owner, in order, and survive `reopen`.

**[minor] m6 `docs/design/match-chat.md:107-110, 176-179`.** The ChatLog contract is inconsistent:
- "unchanged API" plus `clear()`, yet the unsent edit text (Remake `Chat.Text`, GC:194, :423) and the mute set must
  join the log. `ChatLog` has neither (`lobby_chat.hpp:47-82`).
- H1 says "one per network session"; section 5 says "created with the shell".

**Fix:**
- Name the additions: `std::string unsent`, the mute set by player id, and `clear()` resetting lines, history,
  cooldown, mode, target, unsent and mutes.
- Pick "one, owned by the shell for its life" (the `Menu` is re-emplaced in `openMenu`, `shell.cpp:1280`, so the log
  must outlive it and pass through `Menu`'s constructor).
- Add `src/menu/src/menu.cpp` and the `ChatPanel`/`LobbyPage` construction sites in `tests/menu/lobby_page_test.cpp`
  to 8.10a's files.

**[minor] m7 `docs/design/match-chat.md:160-166`.** Some tests are named against CLAUDE.md:
- "Codec: the protocol version" pins a constant. Replace it with the M1 round-trip.
- "History lifetime" in `lobby_chat_test.cpp` can only cover `clear()`, which is trivial. The lifetime lives in the
  shell. Keep the m5 `LobbySession` test and add a `RemoteLobby` case: a `LobbyChatLine` after `MatchBegin` reaches
  the shell's events.
- `tests/game/notice_log_test.cpp:29` ("restore ... accepts a forged outcome row") must be **rewritten** to the new
  contract (outcome and vote rows dropped, others kept in order), not deleted.

The original's numbers are already pinned: 500 ms cooldown (`lobby_chat_test.cpp:58`), prefixes and colours (:28),
relay by mode (`lobby_room_test.cpp:542`). Add the Match relay cases of section 8 to `tests/host/peer_router_test.cpp`.

**[minor] m8 `docs/design/match-chat.md:181-186`.** 8.10b spans `net`, `host` and `game`, against the contract's "a
slice stays in one subsystem", and its doubled size (1,200/400) sits near opus's budget once M1, M4 and m5 are added.
**Fix:** split it into 8.10b1 (net + host: the `LobbyChatLine` target, relay in Match, the `PeerStatus` reason if
chosen, protocol +1, host and net tests) and 8.10b2 (game: `LobbySession`/`RemoteLobby` delivery in Match, `reopen`
keeps lines). Both leave `main` green: after b1, lines sent during the match just stay unread until b2. Protocol:
take main's value + 1 **at branch time**. If 8.9f runs in a parallel slot, whichever merges second rebases and takes
the next number (expected 17).

**[minor] m9 `src/host/src/peer_router.cpp:472-489`, `src/host/src/lobby_room.cpp:765-795`.** In the match, a relayed
post shares the transport with the turn traffic, and the 500 ms cooldown is enforced only by the client, as in Remake.
A modified client could flood N×255 B per post into every peer's turn stream. Uncertain impact on LAN. **Fix
(optional):** `LobbyRoom::relay` refuses a post less than 250 ms after the same peer's last one. This is invisible to
a normal client. One test case.

## What to pin with tests (from the original's numbers)

Already pinned: 500 ms cooldown and blank refusal; the prefixes and the colours `$66FF66` and `$00B9FF`. New:
- recipients per mode in Match: All, Team (team 0 = self only, NW:1146-1147), whisper = target + sender.
- Away/Left peers get nothing; a whisper to an Away or Left row is refused.
- a post from a peer that is not handed over is refused.
- the whisper line carries its target (M1).
- `LobbySession` keeps chat across `MatchStart` and `reopen` (m5).
- loaded outcome/vote rows are dropped (m7).

Not tested: widget positions, sounds, the unread blink (5 of 10 UI ticks).

## Player-visible deviations for the owner

| Item | Matches Remake? | Recommendation |
|---|---|---|
| Q1 one log lobby→match→lobby, cleared on host/join | yes (`KM_GUIMenuMultiplayer.pas:809`) | accept; the default, no question needed |
| Q2 Remake panel, not lines over the map (U1) | yes | accept; the default |
| C1 500-line / 500-history cap | no (unbounded) | accept; invisible |
| C2 `/` as plain text | no (R never broadcasts `/x`; `//` escapes) | accept, with the wording of m3 |
| C3 no task-bar flash | no (R flashes **by default**) | prefer to implement it always-on (m2) |
| C4 lobby mutes carry over, no in-match mute | partly (R also mutes from the allies panel) | accept until the allies panel |
| C5 (new) muted whisperer not told (1019) | no | accept as deviation (m1) |
| C6 (new, if chosen) guests do not see 752 | no | avoid with the reason bit (M4) |
| Q4 old won/defeated (and vote) rows dropped on load | yes (R saves no chat) | accept; the default |

Also in this set: M1 (own whisper copy names the target) and M4's "Game started" line both bring us back to
Remake, and the owner needs no decision for them.
