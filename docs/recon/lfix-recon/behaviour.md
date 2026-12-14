# L-fix recon: lobby behaviour defects 3, 5, 6, 7 (owner's report 13.12)

Reference: Remake r16397 at `D:\Projekty\kam_remake_ref` (checkout c24539f), read only. Tags: **Obs** = Observable,
**Int** = Internal (context, not spec). "ref:" paths are relative to `D:\Projekty\kam_remake_ref\src`. Our paths are
relative to the repo root. Defects 1, 2, 4 and the rest of the report are not in this note.

Size for the status row (read/write, lines; fixed ~40k for build and test is on top):

| Defect | Read beyond excerpts | Write |
|---|---|---|
| 3 | ~60 | 0 to ~10 (see 3, reproduce first) |
| 5 | ~40 | ~15 |
| 6 | ~250 | ~90 incl. 2 tests |
| 7 (hide) | ~60 | ~25 |
| Total | ~410 | ~140 |

Fits one agent. Defect 7's "one AI item" variant does not (see 7).

## 3. Slot drop-down lists close on a click outside

**Remake (Obs).** The slot-type list (Open / Closed / Classic / Advanced, column "Players") is built with
`aAutoClose = False`, so it has no click-away shape and stays open on a click anywhere else; it closes on its own
button, on an "All" click, and when the list rearranges. Location, Team and Colour lists use the default
`aAutoClose = True`: a full-screen shape sits behind the open list and any press outside closes it and is swallowed.

```
ref:gui/pages_menu/KM_GUIMenuLobby.pas:488  DropBox_PlayerSlot[I] := TKMDropColumns.Create(Panel_Players, C1, offY, C1W, 20, fntGrey, '', bsMenu, False);
ref:gui/pages_menu/KM_GUIMenuLobby.pas:511  DropBox_Loc[I] := TKMDropList.Create(Panel_Players, C2, offY, C2W, 20, fntGrey, '', bsMenu);
ref:gui/pages_menu/KM_GUIMenuLobby.pas:521  DropBox_Team[I] := TKMDropList.Create(...)      (default autoClose)
ref:gui/pages_menu/KM_GUIMenuLobby.pas:526  DropBox_Colors[I] := TKMDropColumns.Create(...)  (default autoClose)
ref:controls/KM_ControlsDrop.pas:180-182    fShape := TKMShape.Create(P, 0, 0, P.Width, P.Height); fShape.AnchorsStretch; fShape.OnClick := ListHide;
ref:controls/KM_ControlsDrop.pas:217        if fAutoClose and (Count > 0) then fShape.Show;
ref:controls/KM_ControlsDrop.pas:260        if fAutoClose then ListHide(nil);   (ListClick)
```

Other closers of the slot list in Remake (Int): `CloseList` at `ref:gui/pages_menu/KM_GUIMenuLobby.pas:334` (row
moved), `:1398` ("All" cell click), `:1594` (after a change that rearranges the list).

**Ours.** The same split is already built. Slot list: `autoClose = false`; Location and Team are `Dropdown` and Colour
a default `DropColumns` (autoClose true), which close on an outside press like Remake's shape.

```
src/menu/src/players_panel.cpp:194   slotBox.autoClose = false;
src/ui/src/drop_columns.cpp:84-95    if (!press) return;  if (!inList) { const bool onBox = ...; if (onBox || state.autoClose) { m_pressed = id; ...; m_openDrop = kNoControl; } return; }
src/ui/src/widgets.cpp:396-400       if (press && isKind(m_openDrop, DropColumns) && isKind(m_hovered, Dropdown) && !m_dropCols.at(m_openDrop).autoClose) { m_openDrop = kNoControl; }
src/ui/src/widgets.cpp:327-336       closeStaleDropdown(): closes when the open box is !enabled, !shown, or a DropColumns with no rows
src/menu/src/players_panel.cpp:343   tree.closeDropColumns(row.slot);   (after a pick)   :334 (after "All")
```

**Cause.** Not found by reading: nothing in the slot list's path closes it on a press on empty ground. Two readings of
the report, to settle with the owner or by a 2-minute run (open a slot list, click on the chat, the map panel, empty
panel):
- (a) The owner means Location / Team / Colour lists. Closing there is Remake's behaviour (shape): **no change**.
- (b) The slot list really closes. The only candidates are `widgets.cpp:396-400` (a press on a Location / Team
  `Dropdown` closes an open slot list; Remake has no such rule, its slot list stays open, **Int/unverified**: the later
  created shapes may sit over the earlier list) and `closeStaleDropdown` when `PlayersPanel::show` flips the box to
  `!enabled` (`players_panel.cpp:424-425`; `show` runs on every room state, `lobby_page.cpp:189-196`).
**Fix proposal.** Do (a) nothing. For (b): drop the block `widgets.cpp:396-400` only if the run shows it is the closer
(it exists so a pressed dropdown is not hidden behind the open list, check overlap on rows 0-3), otherwise the stale
rule. Write 0 to ~10; no test (visual).

## 5. Speed slider flashes the Start button

**Remake (Obs).** Moving a game-option slider keeps the host's Start button as it is when nobody else is in the room.
`UpdateGameOptions` resets every other player's ready state (so with a guest present Remake's Start would go grey too,
until the guest re-readies; the owner tested alone). `Lobby_OnGameOptions` does not touch Start.
```
ref:net/KM_Networking.pas:1084-1085  fNetRoom.ResetReady;  MyRoomSlot.ReadyToStart := True;   (UpdateGameOptions)
ref:gui/pages_menu/KM_GUIMenuLobby.pas:1986  Button_Start.Enabled := IsGameStartAllowed(gNetworking.CanStart);   (Lobby_OnPlayersSetup)
```

**Ours, cause.** Not a page rebuild. In developer mode a `DevGuest` (fake second player, `!playerMode()`) sits in the
room. The slider sends `SetOptions`; the room unreadies every guest, broadcasts, the page gets that state and
`canStartMatch` is false (guest not ready); the dev guest re-readies one frame later (it asks once per state version),
so Start is drawn grey for one frame, then enabled.
```
src/menu/src/lobby_page.cpp:245-250   else if (setupEvent == SetupEvent::OptionsChanged) { m_requests.push_back({.kind = LobbyRequest::Kind::SetOptions, ... .value = m_setupPanel->setup().speedAfterPt ...
src/host/src/lobby_room.cpp:264-277   case SetOptions: ... m_state.speedStep = speed; unreadyGuests(); return true;
src/host/src/lobby_room.cpp:413-419   unreadyGuests(): every Human slot whose peer != m_owner gets ready = false
src/menu/src/lobby_setup.cpp:55       if (slot.kind == LobbySlotKind::Human && !(slot.ready && slot.hasMap)) { return false; }
src/game/src/dev_guest.cpp:103-109    // A new map or option takes the ready back ...  if (m_phase == Phase::Holds && ... !m_state.slots[*m_row].ready && m_readyAskedAt != m_state.version) { ... send(SetReady 1) }
src/game/src/shell.cpp:567-588        bool Shell::lobbyFrame() {
                                          if (!m_lobby) return false;
                                          if (m_devGuest) { m_devGuest->step(m_lobby->room().state()); }
                                          for (LobbyEvent& event : m_lobby->poll()) {
                                              if (auto* players = std::get_if<menu::LobbyPlayers>(&event)) { m_menu->setLobbyPlayers(std::move(*players)); }
                                              else if (const auto* line = ...LobbyChat) { m_menu->addLobbyChatLine(...); }
                                              else if (auto* start = ...content::MatchRequest) { ...return true; }
                                          }
                                          return false;
                                      }
src/game/src/lobby_session.cpp:311-340  LobbySession::poll(): m_room.poll(); then decodes the client link; every LobbyStateMsg of a newer version becomes a LobbyPlayers event
```
**Fix proposal.** Keep the room's unready rule (it is Remake's). Remove the one-frame gap in the shell, which is
only the dev guest's artefact: in `lobbyFrame`, after `m_lobby->poll()`, step the dev guest and poll again, then pass
the events with all but the last `LobbyPlayers` dropped (state versions only grow, the last is the newest; chat lines
and the match start keep their order). Cost: ~15 lines in `shell.cpp`; `LobbySession::poll` unchanged. Not a
critical-test case; check by hand: move the slider with the dev guest present, Start must not blink. Real guests in
phase 8 will still see Start grey until they re-ready, as in Remake.

## 6. Checkboxes "Host configures player", "Random locations in teams", "Allow spectating"

**Remake (Obs / Int).** All three are Room fields, set by the host, broadcast with the player list, host only
(enabled for the host, disabled for a joiner), defaults False, False, `LOBBY_SET_SPECS_DEFAULT`.
```
ref:net/KM_NetRoom.pas:88-90   HostDoesSetup  //Gives host absolute control over locations/teams (not colors)
                               RandomizeTeamLocations //When the game starts locations are shuffled within each team
                               SpectatorsAllowed
ref:gui/pages_menu/KM_GUIMenuLobby.pas:1480-1508  SetupChange: HostControl -> Room.HostDoesSetup := Checked; Send...; Randomize -> Room.RandomizeTeamLocations; Spectators: if unchecked while GetSpectatorCount > 0 -> system line TX_LOBBY_CANNOT_DISABLE_SPECTATORS and re-check; else Room.SpectatorsAllowed
ref:gui/pages_menu/KM_GUIMenuLobby.pas:1127-1129,1144-1146  host enables, joiner disables the three;  :2611,2691 Randomize is also disabled when a save is chosen
```
- **Host configures player** (Obs): the host may set location and team of every non-closed slot (not colours);
  guests cannot edit their own location/team. A location another player holds is swapped with the host's pick
  (that player is set not ready); guests' own requests are ignored on the host.
```
ref:gui/pages_menu/KM_GUIMenuLobby.pas:1866-1871  canEdit := (myNik and (IsHost or not HostDoesSetup) and (IsHost or not curSlot.ReadyToStart)) or (IsHost and curSlot.IsComputer);  hostCanEdit := IsHost and HostDoesSetup and not curSlot.IsClosed;  DropBox_Loc[I].Enabled := canEdit or hostCanEdit;
ref:net/KM_Networking.pas:717,725-741   CanTakeLocation(.., IsHost and HostDoesSetup) allows swapping; the displaced slot gets the old location, ReadyToStart := False
ref:net/KM_Networking.pas:2086,2105     mkRequestHand / mkRequestTeam are honoured only if not HostDoesSetup
```
- **Random locations in teams** (Obs): at Start, after Random locations are resolved, the locations of the players of
  each team (not spectators) are shuffled among them; teams 1..6.
```
ref:net/KM_NetRoom.pas:1656-1674   if RandomizeTeamLocations then for I := 1 to MAX_TEAMS do ... shuffle fSlots[K].StartLocation among the slots of team I (Random(), not synced RNG)
```
- **Allow spectating** (Obs): shows the two spectator seats and the divider, allows the "Spectate" location, lets
  joiners take a seat when the 12 player rows are full, spectators chat to spectators and watch the match.
```
ref:net/KM_Networking.pas:1500-1506   Spectate refused when not SpectatorsAllowed or no open spectator slot
ref:net/KM_NetRoom.pas:765-767        join refused (room full) when fCount-GetSpectatorCount >= MAX_LOBBY_PLAYERS and (no open spectator slot or not SpectatorsAllowed)
ref:gui/pages_menu/KM_GUIMenuLobby.pas:1705-1707  spectator rows visible only with SpectatorsAllowed
```

**Ours, what exists.** The menu model and the panel already have the three booleans and the events; the host/room and
the wire have none.
```
src/menu/include/kr/menu/lobby_players.hpp:43-45   bool spectatorsAllowed = false;  bool hostDoesSetup = false;  bool randomizeTeamLocations = false;
src/menu/src/lobby_players.cpp:25-35   canEdit / canEditLocation already use players.hostDoesSetup (host edits any non-closed slot's location)
src/menu/src/lobby_players.cpp:354-361 applyPlayersEvent: HostDoesSetup / Randomize -> setFlag(host only); Spectators refused while a spectator exists (offline model only)
src/menu/src/players_panel.cpp:249-257 show(): for each of the 3 checkboxes  check.value = checked ? 1 : 0;  check.enabled = host;   (value comes from the model)
src/net/include/kr/net/message.hpp:72-81  struct LobbyState { version, owner, mapKey, mapHash, fightMode, fog, speedStep, slots }   // no flags
src/net/include/kr/net/message.hpp:89-105 LobbyRequestKind: TakeSlot, SetLocation, SetTeam, SetColor, SetReady, SetSlotKind, SetMap, SetOptions, Kick, Ban, Promote, Start, MapMissing, MapProgress
src/game/src/lobby_session.cpp:86-91   case PlayersEventKind::HostDoesSetup: case Randomize: case Spectators: case Mute: break;   // dropped
src/game/src/lobby_session.cpp:143-192 lobbyPlayers(state, ...): never sets players.hostDoesSetup / randomizeTeamLocations / spectatorsAllowed
src/host/src/lobby_room.cpp:161        SetLocation/SetTeam/SetColor: request.row == *row && (owner || !slot.ready)   // own row only
src/net/include/kr/net/message.hpp:40  kMaxLobbySlots = 12 ; lobby_room.hpp:40-41 "the room has no spectator seats"
src/menu/src/lobby_page.cpp:252-261    external mode: any unhandled PlayersEvent -> LobbyRequest::Players + m_playersView->show(model)
```
**Cause.** Click -> `PlayersEvent` -> request -> `playersRequest` emits nothing (`lobby_session.cpp:86-91`) -> the room
changes nothing and sends nothing -> the page calls `show(model)` at once (`lobby_page.cpp:260`), and the model's flag
is still false, so the box un-ticks itself. "Does nothing" is exactly this.

**Minimal honest fix now (the flags as room state, no effect yet):**
1. `message.hpp`: `LobbyState` gains `bool hostDoesSetup`, `bool randomizeTeamLocations`, `bool spectatorsAllowed`;
   `LobbyRequestKind::SetFlags` (owner only, `value` bit 0 host-does-setup, bit 1 randomize, bit 2 spectators);
   `message.cpp` encode/decode (`:176-190`, `:253-265`) and `kProtocolVersion` bump (`:227`, `:288`).
2. `lobby_room.cpp` `applyOwnerOnly`: a `SetFlags` case like `SetOptions` (`:264-277`): reject unknown bits and a
   no-op, set the three fields, return true (broadcast follows). No unready (Remake `SetupChange` does not).
3. `lobby_session.cpp`: `playersRequest` maps the three events to `SetFlags` built from `state` plus the changed bit;
   `lobbyPlayers` copies the three flags into the model.
4. Tests (critical only): codec round trip with the flags; room: owner sets, guest refused, state broadcast.
Write ~90 lines incl. tests. After this the boxes tick, persist and show for a guest.

**What belongs to 7.6 (teams, colours, random locations, readiness in lobby state) instead:**
- Effect of **Random locations in teams**: the shuffle inside `LobbyRoom::start()` (`lobby_room.cpp:307+`, Remake
  `KM_NetRoom.pas:1656-1674`), seeded from the room's entropy (not `Random()`), plus a determinism test.
- Effect of **Host configures player**: room accepting `SetLocation`/`SetTeam` for another row from the owner with the
  swap and the displaced guest's unready (`lobby_room.cpp:161` today refuses all but the own row), and guests'
  location/team requests refused while on; the menu side already follows (`lobby_players.cpp:32-36`).
- **Allow spectating** is phase 8 (`docs/design/multiplayer.md:209-211`; `lobby_state` has 12 rows, no seats, the model's
  `spectatorSlotsOpen` is never fed by `lobbyPlayers`). Until then storing the flag is wrong: ticking it would show two
  seat rows and a divider with dead boxes (`players_panel.cpp:258-260`, `lobby_players.cpp:86-87`). Proposal: in the
  fix above leave `spectatorsAllowed` out of `SetFlags` and show the checkbox disabled (`check.enabled = host && ...`
  for that one box, `players_panel.cpp:253-257`), ~6 lines; or hide it (owner decides, visible change). The Players
  panel stays at 12 rows, which is what the room has.

## 7. Classic / Advanced AI cannot be set on a slot

**Remake (Obs).** Slots 1..12 offer four types: Open, Closed, Classic AI, Advanced AI; column "All" fills every free
row with the picked type (AI as far as the map has AI-capable free locations). Spectator seats offer Open / Closed
only. The host edits an AI row's location/team/colour.
```
ref:gui/pages_menu/KM_GUIMenuLobby.pas:494-505  rows Open, Closed, TX_AI_PLAYER_CLASSIC, TX_AI_PLAYER_ADVANCED for I <= MAX_LOBBY_PLAYERS; Open, Closed for spectators
ref:gui/pages_menu/KM_GUIMenuLobby.pas:1376-1442 DropBoxPlayers_CellClick ("All" column): AISlotsAvailable limits the AI count
```

**Ours, why requests are dropped.** Three layers all stop it:
```
src/game/src/lobby_session.cpp:11-13,38-44   // The menu's slot-type values ...; the computer kinds have no wire kind.
        constexpr int kMenuSlotOpen = 0;  constexpr int kMenuSlotClosed = 1;
        case SlotType: if (event.value == kMenuSlotOpen || event.value == kMenuSlotClosed) { ... SetSlotKind } break;   // value 2, 3 (AI): nothing sent
src/game/src/lobby_session.cpp:45-58         AllSlots: the same two values only
src/net/include/kr/net/message.hpp:51        enum class LobbySlotKind : std::uint8_t { Open, Closed, Human };
src/host/src/lobby_room.cpp:229-237          SetSlotKind: "Open and Closed only: ... the room has no computer slots."  value > Closed -> refused
src/game/src/lobby_session.cpp:251-254       lobbyMatchRequest: non-Human slots skipped; content/match_request.hpp:18 SlotKind { Human, Open, Closed }
```
Then `lobby_page.cpp:252-261` re-shows the model, so the box snaps back. This is by decision, not an accident:
deviations #84 (owner, 10.12): "no AI slots until phase 10; then one `AI` kind, no Classic/Advanced"
(`docs/design/deviations.md:40`, `docs/design/multiplayer.md:237-239`); `handoff.md` still lists keep-both as open.
The panel was built to Remake's layout before that decision, so it offers items the host refuses.

**Recommendation: hide both items now** (consistent with #84, no dead choices). What hiding takes, all in
`src/menu/src/players_panel.cpp`; the model, `applyPlayersEvent`, the AI sprites and tests stay (they are the
phase-10 hook and `tests/menu/lobby_players_test.cpp` uses them):
```
players_panel.cpp:174-180   const std::vector<std::string> slotTexts = {Open, Closed, Classic AI, Advanced AI};  allTexts = {OpenAll, ClosedAll, AiAll};  const std::array<std::string,4> allOf = {allTexts[0], allTexts[1], allTexts[2], allTexts[2]};
players_panel.cpp:201-206   const int slotRows = i < kLobbyPlayerSlots ? 4 : 2;  for (k < slotRows) slotBox.list.addRow(k, {slotTexts[k], allOf[k]}, ...)
players_panel.cpp:114-131   slotTypeRow(): ClassicAi -> 2, AdvancedAi -> 3 (stays harmless)
```
Change: `slotRows = 2` for every row (or a `constexpr kSlotTypeRows`), drop the two AI texts from `slotTexts`/`allOf`
and the `kAiAllText` entry from `allTexts`. Open question for the implementer: the list width
(`slotTextWidth`, `allTextWidth`, `:178-179, :195`) is computed from the longest of these texts; Remake's width
includes the AI strings, so keep the four-text width (Observable layout) or recompute (narrower list). Recommend keep
the width (zero visual change besides the two rows). ~25 lines written, no new test (UI layout); update the comment
in `lobby_players.hpp:94` ("2 classic AI, 3 advanced AI") is not needed since the model keeps them.

**What one "AI" item would take (not now).** A wire kind (`message.hpp:51` + codec), `SetSlotKind` accepting it
(`lobby_room.cpp:229-237`, `lobby_room.hpp:37` text), AI rows in `LobbyState` without a peer, an AI count limit from the
map's `canBeClassicAI/canBeAdvancedAI` flags (`lobby_setup.cpp:65-67`), `MatchStart` slots with an AI kind
(`message.hpp:148+`, `lobby_session.cpp:251`), `content::SlotKind::Ai` and `match_assembly.cpp:60,94` making the hand
`HandController::Ai`, and the controller itself. The skirmish opponent does not exist before phase 10
(`multiplayer.md:41-55`: the existing `ClassicController` is the mission AI). Estimate > 250 write across 5 modules
plus sim/ai work: its own slice after phase 10, not L-fix.

## Verified / not verified

Verified by reading: every path:line above. Not verified (no run): the visual symptom of defect 3 and whether
`widgets.cpp:396-400` or `closeStaleDropdown` is its closer; whether the owner's defect 5 run had the dev guest
(`playerMode()` false, `shell.cpp:606-612`); that Remake's own Start would stay enabled alone (read from code only).
