# Remake: a saved human hand with nobody in the lobby (slice 8.9j)

Reference r16397 (`D:\Projekty\kam_remake_ref`, `c24539f`). Paths relative to it. Tags: **O** Observable, **I** Internal. Extends [match-save-lobby.md](match-save-lobby.md) section 2 "Start rules".

**Changelog check (2026-12-21).** The entries above r16397 in `Changelog.txt` (lines 17-21: terrain connectivity, replays without AI, animals blocking units) do not touch lobby start, goals, hand types or MP saves. Nothing below is changed by a later entry.

## 1. Short answer

At the start of a loaded MP save, a saved human hand that no room slot (human or AI) occupies is left **as saved, type human, with no controller and no AI**: its units and houses stay in the world, nobody gives it orders, no AI runs for it. It is **not** defeated and not handed to an AI. Only one thing is done to it: every goal of every other hand that points at it is disabled. Nothing in the lobby warns about it.

## 2. Start rule and lobby (O)

- **O Start allowed** needs: everybody ready, the save valid, every non-spectator, non-closed slot has a location (not `LOC_RANDOM`), and at least one slot is neither spectator nor closed (`src/net/KM_Networking.pas:925-937`). **No check that every saved human hand is taken.** The lobby never refuses a start because a saved human is missing; it shows no message and no count of untaken hands.
- **O Slots on selecting the save.** All humans are reset to "Select"; slots are closed so that `MAX_LOBBY_PLAYERS - saved human count - closed` stay open (`:556-565`); then each present human is set to the hand saved under his nickname (`:568-579`). Unmatched humans stay on "Select" and must choose a hand before Start (`:929-930`). A hand saved to an absent nickname simply stays unchosen in every drop-down. The drop-down lists human-capable hands by saved owner name (`src/gui/pages_menu/KM_GUIMenuLobby.pas:1788-1795`, from match-save-lobby.md).
- **O Host options.** The host may turn a slot to AI (`KM_Networking.pas:983-989`); that hand then counts as used (see section 3) and an AI plays it (`KM_Game.pas:905-923`, `UpdateHandState` sets the hand type to computer and applies the AI setup, `src/hands/KM_HandsCollection.pas:205-222`). This is the only way to get an AI onto a saved human hand; absence alone never does it.

## 3. What start does to an untaken hand (I, with O consequences)

`TKMGame.MultiplayerRig` (`src/game/KM_Game.pas:831`) runs once per peer at start, in this order: `UpdateMySpectator`, `UpdateSpeeds`, `UpdateAAI`, `UpdatePlayersInfo`, `DisableUnusedHandsGoals` (`:955-959`).

- **I Used hand.** `UpdatePlayersInfo` visits every room slot that is not a spectator: sets flag colour and team from the lobby (`:897-903`); for a save the host sends one `CmdPlayerChanged` per slot (nickname, human or AI type), which executes `OwnerNickname := ...` and `UpdateHandState` (`:907-920`; `src/game/gip/KM_GameInputProcess.pas:1099-1104`). A human hand that had lost in the saved game is reset to "playing" and its goals re-enabled for the others (`KM_HandsCollection.pas:225-230`): a player may take a defeated hand.
- **I Untaken hand.** It is not visited, so keeps its saved colour, team, nickname and type. `DisableUnusedHandsGoals` then loops over all hands: `Enabled and IsHuman` and `Room.HandIndexToLocal(I) = -1` (no slot of any kind holds the hand index, `src/net/KM_NetRoom.pas:741-749`) calls `gHands.UpdateGoalsForHand(I, False)` (`KM_Game.pas:942-952`).
- **I Disabling.** For every other hand `J <> I`, each goal of `J` whose target hand is `I` gets `Disabled := True`, then `J` rechecks its goals at once (`KM_HandsCollection.pas:1168-1178`, `src/ai/KM_AIGoals.pas:159-166`). Only goals of the others that point at the absent hand are touched; the absent hand's own goals are not.
- **I Effect of a disabled goal** (`src/ai/KM_AI.pas:182-213, 219-269`): a disabled goal counts as satisfied (`:188-189`). A victory goal "destroy X" (X = absent hand) is therefore met at once, so the others do not have to defeat him; a survive goal about X can no longer defeat anyone through X. The other goals (their own, and ones aimed at present hands) work as before. The same disabling is used when a player drops from a running game: `gicGamePlayerDefeat` disables the goals and defeats the hand (`KM_GameInputProcess.pas:1105-1108`, `KM_Game.pas:1040-1043`); absence at start does the first half only, no `Defeat`.
- **I Not a human at the table.** `TKMHandAI.UpdateState` runs the goal check for every hand but runs AI management only for `hndComputer`; `hndHuman` does nothing (`KM_AI.pas:559-565`). So the absent hand never builds, trains or attacks. Its own goals are still checked on its turn in the 10-tick rotation (`:559`), so it can still end up won or lost by its stats (for example when the others destroy its army) and the game then calls `PlayerDefeat` or `PlayerVictory` for it (`:125-155`). Not run: the effect on the match-end screen is inferred from code, not observed.
- **O What the player sees** (inferred from the code above, not run). Absent hand's buildings and units stay on the map in its colour and its houses go on working with the wares they hold, because economy and unit behaviour belong to the world and not to the AI. Nothing attacks from it on its own, except that units attacked fight back by the usual auto-response. The others can destroy it or leave it alone. They can win without destroying it.
- **I No removal.** The source comment says it outright: "We cannot remove a player from a save (as they might be interacting with other players)" (`KM_Game.pas:966`).
- **I Speed.** `IsMPGameSpeedChangeAllowed` ignores human hands that are lost or have no connected slot (`KM_Game.pas:1656-1681`), so an absent hand does not block the speed controls.
- **I Fog.** Not synced for saves (`:968-971`), so the absent hand keeps the shared vision the save had.

## 4. Gaps

- What the end-of-match results page shows for an absent hand that never gets a result (the outcome of `PlayerVictory`/`PlayerDefeat` for a hand nobody sees); read only `KM_AI.pas:125-155`.
- Whether an ally of the absent hand can still gift or command anything of it: no mechanism found, none searched exhaustively.
- Lobby text for the empty state: no message was found in `KM_GUIMenuLobby.pas` or `KM_Networking.pas`; not searched in `text.eng.libx`.
