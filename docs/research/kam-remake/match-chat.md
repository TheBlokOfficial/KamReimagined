# In-match chat (stage 8.10)

Remake r16397 behaviour, read from `D:\Projekty\kam_remake_ref` (checkout `c24539f`, read only). **O** Observable,
**I** Internal. Paths: GC = `src/gui/pages_game/KM_GUIGameChat.pas`, IGP = `src/gui/KM_InterfaceGamePlay.pas`,
NW = `src/net/KM_Networking.pas`, CON = `src/KM_Console.pas`. Lobby chat and system lines are in
the recon note `chat-lobby-vs-match.md` (removed at the close of phase 8, kept in git history) and [match-network.md](match-network.md)
section 1. No changelog entry after r16397 touches chat (the chat fixes at `Changelog.txt:1450-1453,1501` are older).

## 1. History and its lifetime

- **I** One `TKMChat` object for the whole application (`src/KM_GameApp.pas:204`, `CON:318-325`); lobby and game
  panels both render its `Messages` (GC:411; `KM_GUIMenuLobby.pas:890`). The unsent edit text and the recipient mode
  are shared too (GC:194, :406-409, :423).
- **O** Cleared when the player hosts or joins a room from the multiplayer page (`KM_GUIMenuMultiplayer.pas:807-809`)
  and when a single-player game starts (`KM_GameApp.pas:800-802`). The return to the lobby after a match
  (`KM_InterfaceMainMenu.pas:370-378`) does not clear it, so lobby lines, match lines and the lobby again form one log.
- **O** No limit on the number of lines: `AddLine` appends to one string forever (`CON:159-170`). The sent-text history
  (Up/Down) is also unbounded (`CON:303-314`). Cooldown 500 ms between posts, empty or blank text refused (`CON:73`,
  `:173-176`).
- **O** If the edit holds unsent text when the match starts, the chat panel opens at once (IGP:3259-3263).

## 2. Input and recipients

- **O** Enter (`kfChat`, default Return, `src/res/KM_ResKeys.pas:67`) opens the chat in MP and focuses the edit; a
  second Enter in the edit posts (IGP:3172-3184; GC:239-242). Esc closes it in the order of IGP:3340-3355. A mouse click
  outside the panel removes focus from the edit, inside gives it back (IGP:3881-3886).
- **O** Recipients as in the lobby: All, Team (only with a team), Spectators (only for a spectator), or one connected,
  undropped human (whisper) (GC:349-381). Whisper to a player who left meanwhile posts the system line
  `TX_MULTIPLAYER_CHAT_PLAYER_NOT_CONNECTED_ANYMORE` and resets to All (GC:208-221).
- **O** Prefixes and colours of a received line: `<name> (All): `, ` [$66FF66](Team)[]: `, ` [$66FF66](Spectators)[]: `,
  ` [$00B9FF](Whisper to <name>)[]: ` with the sender's name in his flag colour (NW:2276-2317). Same as the lobby.
- **O** Sending is blocked while the client reconnects (GC:143-146; NW:1135-1137).
- **O** A text starting with `/` runs a script console command, `//` escapes it (CON:179-198); only with a running game.
- **O** Muted senders' lines are dropped; a whispering muted sender gets `TX_NET_MUTED` back (NW:2311-2322). Mute is
  toggled from the lobby and from the in-game allies panel (`KM_GUIGameAllies.pas:127`).
- **I** All chat goes through the server as `mkTextChat` (mode, recipient, text); team, spectator and whisper posts are
  sent by the sender to each recipient and to himself (NW:1128-1168). System lines are `mkTextTranslated` (text id, sound,
  two arguments) or local only (`PostLocalMessage`, NW:1171-1212).

## 3. Sounds and attention

- **O** Sound per line class: `ChatSystem` for system lines (join, leave, system, game start, save), `ChatArrive` for an
  All post, `ChatTeam` for team, spectator and whisper posts (NW:1188-1199, :1209-1210). Opening and closing the panel
  play `ChatOpen` and `ChatClose` (GC:428-446); the allies panel also plays `ChatOpen` (IGP:1559-1566).
- **O** With the setting `FlashOnMessage`, every line flashes the window in the task bar (NW:1203-1205).
- **O** While the panel is closed each line raises a red unread count over the chat icon, blinking (shown 5 of every 10
  UI ticks, IGP:3042-3048, :4296-4299); opening the panel clears it (IGP:1494, :3180). The global tick counts the app's
  update timer (`KM_GameApp.pas:1404-1412`); a 100 ms timer, hence a 1 s blink, is an inference.

## 4. Layout and widgets

**O** Created on top of the wait overlay "to allow players to chat while waiting" (IGP:883-887). Opening chat closes
allies, the open message and the message log, and vice versa (IGP:1485-1497, :1559-1566). The icon stack at the map's
bottom-left: chat icon lowest, allies above it, then the message log and message icons, each 48 px (IGP:2419-2432).
`TOOLBAR_WIDTH` 224 (`src/common/KM_Defaults.pas:15`), `MESSAGE_AREA_HEIGHT` 190, resize up to 200 more
(`KM_InterfaceGame.pas:199-200`). Positions relative to the parent; P = `Panel_Main`, C = `Panel_Chat`.

| Widget | Type, style | Sprite / font | Colour | Position, size | Anchors | Notes |
|---|---|---|---|---|---|---|
| Image_Chat (IGP:1125-1129) | image, highlight on hover | GUI 494 | | (224, P.h-48), 30x48 | left, bottom | hint `TX_GAMEPLAY_CHAT_HINT`; highlighted while open or unread |
| Label_ChatUnread (IGP:1130-1134) | label, centred, word wrap, not hittable | fntOutline | $FF0000FF (red) | (224, P.h-30), 30x36 | left, bottom | unread count, blinking |
| Panel_Chat (GC:77-79) | panel | | | (224, P.h-190), 600x190 | left, bottom | height 190..390 via dragger |
| Image_Chat bg (GC:81-82) | image | GUI 409 (message panel) | | (0,0), 600x500 | left, top, bottom | clipped by the panel |
| Dragger_Chat (GC:85-88) | dragger | | | (45,36), 470x10 | top | moves -200..0 in Y, resizes the panel |
| Memo_ChatText (GC:90-95) | memo, bsGame | fntArial | | (45,50), 515x101 | stretch | word wrap, indent after line break, scrolls to bottom |
| Button_ChatRecipient (GC:97-102) | flat button, no tex | fntGrey, caption offset Y -11 | All: none; Team/Spectators $FF66FF66; whisper: flag colour | (45,154), width max(80, text+10) x 20 | right, bottom | MP and spectate only; opens Menu_Chat |
| Edit_ChatMsg (GC:104-111) | edit, show colours | fntArial | outline: none for All, $FF66FF66 team, $FF00B9FF whisper | x = button right + 4, y 154, width 515 - (button+4), h 20 | left, right, bottom | GC:291-294 |
| Button_ChatActionsAllowed (GC:113-116) | flat toggle button | GUI 663 | | (563,153), 24x22 | bottom | lets the memo be selected/copied and Up/Down browse history |
| Image_ChatClose (GC:118-122) | image, highlight on hover | GUI 52 | | (520,18), 32x32 | top, right | hint `TX_MSG_CLOSE_HINT` |
| Menu_Chat (GC:125-129) | pop-up menu, act on mouse down and move | | team rows $66FF66, names coloured | width 120, shown above the button | left, bottom | rows All, Team, Spectators, each connected human |
