# Lobby chat vs in-match chat (Remake r16397 and our project)

Pinned to `0d891ec9`. Paths: Remake = D:\Projekty\kam_remake_ref, ours = D:\Projekty\KamReimagined.

## 1. Observable (Remake)
- One shared history. Lobby shows `gChat.Messages` (src/gui/pages_menu/KM_GUIMenuLobby.pas:890); game shows `gGameApp.Chat.Messages` (src/gui/pages_game/KM_GUIGameChat.pas:411). `gChat` IS `gGameApp.Chat`, set in the TKMChat constructor (src/KM_Console.pas:324; src/KM_GameApp.pas:204). Unsent edit text and mode carry over too (KM_GUIGameChat.pas:423; KM_GUIMenuLobby.pas:939).
- Only an SP game clears it (src/KM_GameApp.pas:800-802). Return to lobby after MP: not traced; app-lifetime object, so history almost certainly survives (inference).
- Changelog.txt:1501 "game chat sometimes did not copy from lobby into the game"; :1450-1453 "lobby/game chat" fixes.
- In-match chat is a separate panel TKMGUIGameChat (memo + edit + recipient menu, KM_GUIGameChat.pas:70-107), same history.
- Recipients identical: All, Team (only with team), Spectators (only spectators), one player = whisper (KM_GUIGameChat.pas:355-375; KM_GUIMenuLobby.pas:821-839).
- System notices are chat lines in BOTH: game started (src/net/KM_Networking.pas:2477), player left/quit (:1424), reconnecting (:1238), host rights, welcome text, errors, csSaveGame sound class.
- `/` in in-match chat runs a script console command (docs/research/kam-remake/match-network.md:13-14). Chat blocked while reconnecting (KM_Networking.pas:1135).

## 2. Internal (Remake)
- One wire message `mkTextChat` via `PostChat` (KM_Networking.pas:1130-1168); system text `mkTextTranslated` (:2257); local-only `PostLocalMessage` (:1187).
- All end in one `gNetworking.OnTextMessage` event (:1201-1207); handler is `Lobby_OnMessage` (KM_GUIMenuLobby.pas:913) or `fGamePlayInterface.ChatMessage` (src/game/KM_Game.pas:981), both append to the single TKMChat buffer (KM_GUIGameChat.pas:386).
- Only the widget is duplicated. No post-r16397 change found relevant.

## 3. Our project
- Reusable: wire types `LobbyChatPost`, `LobbyChatLine`, `LobbyChatMode` (src/net/include/kr/net/message.hpp:139-156); host relay (src/host/src/lobby_room.cpp); `ChatLog`/`ChatLabels` (src/menu/include/kr/menu/lobby_chat.hpp: history, mode, cooldown, sent-text browsing); 500 ms cooldown planned (docs/design/multiplayer.md:316).
- Not reusable as is: `ChatPanel` (src/menu/include/kr/menu/chat_panel.hpp:22) is tied to the lobby page and `LobbyPlayers`; its `ChatLog` lives as long as the panel (chat_panel.hpp:19-20), not shared with the match; chat events flow only on the lobby path (src/game/src/shell.cpp:809, 1073 -> `m_menu->addLobbyChatLine`); match_screen.cpp has no chat handling (only a comment at :671); MatchSession has no chat sink.
- Notice sink exists but is not chat: `m_notices.addOutcome` (src/game/src/match_screen.cpp:672-675) shows win/defeat rows instead of Remake chat lines.
- Scope: multiplayer.md:327 lists "chat" in phase 8 summary; :242 chat is a lobby request. No stage 8.10 exists.
- Deviation P1 lives in docs/design/match-reconnect.md:244, 296-297, 374 ("We have no in-match chat"; Remake lines 739/741 become notice rows; 754 per attempt and blocked input do not exist; recommended "until an in-match chat exists"). NOT in docs/design/deviations.md (only #71, #97 about message log/icons). 8.10 would retire P1.

## 4. Conclusion
In Remake lobby and match chat are one channel with one shared history; only the panel differs and system notices are chat lines in both. For us 8.10 is mostly reuse (wire message, host relay, ChatLog) plus three new pieces: a match panel, a chat event path through MatchSession, and a ChatLog that outlives the lobby page; P1 would need updating.
