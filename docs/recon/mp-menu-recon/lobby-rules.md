# Lobby net rules (slice 7.1b-R follow-up, feeds 7.6)

Source: r16397 reference `D:\Projekty\kam_remake_ref\src`. Abbreviations: NW = `net/KM_Networking.pas`,
NR = `net/KM_NetRoom.pas`, L = `gui/pages_menu/KM_GUIMenuLobby.pas`, D = `common/KM_Defaults.pas`.
O = Observable, I = Internal (Remake mechanism, context only). No changelog entry after r16397 was checked.
Rules are phrased as testable statements about a lobby model (room + options + map/save selection).

## 1. Constants and model

| Item | Value | Src |
|---|---|---|
| Player slots / spectator slots / total | 12 / 2 / 14 | D:310-312 (O) |
| Teams | none ("-") plus 1..6 (`MAX_LOBBY_PLAYERS div 2`) | D:313, L:521-523 (O) |
| `LOC_RANDOM` = 0, `LOC_SPECTATE` = -1; hand index = start location - 1 | | D:414-415, NR:354-361 |
| Slot types | Human, Computer classic, Computer advanced, Closed | NR:32, NR:252-292 |
| Spectators allowed default | `DEBUG_CFG` (false in release) | D:269, NR:435 (O, default off) |
| Min colour distance | 0.15; palette of 26 colours; colour 0 = "random/unset" | D:418, D:871 |
| Room flags (host sets) | `HostDoesSetup`, `RandomizeTeamLocations`, `SpectatorsAllowed`, `SpectatorSlotsOpen` | NR:88-91 |
| Per-slot state | type, nick, start location, team, colour, `ReadyToStart`, `HasMapOrSave`, `Connected`, `Dropped` | NR:32-43 |

I: the host owns the authoritative room; guests send requests and the host answers with the whole player list
(`SendPlayerListAndRefreshPlayersSetup`, NW:1023-1074). A rejected request is answered by re-sending the real setup to
that guest only (NW:2100-2101, 2125-2126). An implementation without a network can model this as "a command is
validated against the room, the result is the room state".

## 2. Who may change what

| Action | Host | Guest | Src |
|---|---|---|---|
| Map type, map or save choice | yes | no (radio disabled) | L:1111-1148, NW:619 (assert host) (O) |
| Peacetime, speeds, difficulty | yes, if a valid map/save is selected | no | L:2602-2613 (O) |
| Room flags: host-does-setup, randomize team locations, allow spectators | yes | no (disabled) | L:1127-1129, 1144-1146 (O) |
| Description, password, reset bans | yes (settings popup) | button hidden | L:1130, 1147, 2951-2985 (O) |
| Kick, ban, give host, mute | yes, on other connected humans | only mute | L:1218-1251, 1254-1268 (O) |
| Own location, team | yes | yes while not ready and host-does-setup is off | L:1866-1874 |
| Any other slot's location/team | yes, only when host-does-setup is on, not for closed slots; AI slots always | no | L:1866-1871 |
| Own colour | yes | yes while not ready (even with host-does-setup on) | L:1877 |
| AI slot's location, team, colour | host | no | L:1868, 1877 |
| Slot type of a free slot (open/closed/AI/advanced AI) | host | no | L:1713, 1556-1596 (O) |
| Ready toggle | host is always ready (no button toggle, button is Start) | toggles | L:1882-1887, NW:1747 (O) |

Rules:
- R1. Only the host may call select-map, select-save, set options, set room flags, kick, ban, promote, set slot type;
  a guest cannot (NW asserts, GUI disables). Test: guest command is rejected.
- R2. The drop-down for slot type exists only for unused (no human) slots, only the first unused player slot is
  enabled so the player list has no gaps (L:1712-1714); AI and closed slots are all editable by the host (L:1757).
- R3. Spectator-only slots 13 and 14 hold only "spectator" (open) or "closed", and only the boundary slot can be toggled,
  so open spectator slots form a prefix (`SpectatorSlotsOpen`, L:1692-1700, 1578-1583). With spectators disallowed
  the three controls of those rows are hidden (L:1705-1707).
- R4. Turning spectators off is refused while any spectator exists; a system message is posted and the box stays
  checked (L:1495-1500).
- R5. A human cannot be removed by a slot drop-down; only kick or ban remove a human (L:1563-1565: Open only removes
  computer or closed).
- R6. Kick: host posts "player kicked" and the server disconnects the client; ban is the same plus a per-room IP ban list,
  cleared by reset-bans (cooldown `RESET_BANS_COOLDOWN`, button disabled after use) or when the room empties
  (NW:806-839, L:1222-1227, 2961-2969). Joining is refused outside the lobby (NW:1260-1261, 1889-1890) (O).
- R7. A joiner whose nickname equals an existing one, or with the room full (14 slots; or 12 non-spectators and no
  open spectator slot), is refused (NR:753-770) (O).
- R8. A new joiner starts: team 0, colour unset (0), not ready, no map, location random; becomes a spectator if the
  12 player slots are full (NR:567-591). With a save selected, the joiner is auto-matched to a location by nickname
  (NW:1273-1274, 546-580).
- R9. A human leaving in the lobby is removed from the list (not marked dropped); in loading or game they are
  dropped (NW:1446-1449, 1936-1945) (I).
- R10. Host promotion in the lobby: old host becomes not ready, new host ready, all AI set ready, game options re-sent,
  map is cleared when the new host lacks it (NW:1334-1362). Promotion is refused when the server runs inside the host's
  own client (NW:828-829) (I/O).

## 3. Locations

`CanTakeLocation(slot, loc, allowSwapping)` (NW:1485-1512), true when all hold:
- C1. For a real location (not random, not spectate): a valid map (or save) is selected and `loc <= LocCount`
  (`PlayerCount` for a save). No map selected: only random or spectate.
- C2. A spectator becoming a player needs a free player slot: `count - spectators < 12`.
- C3. Spectate needs spectators allowed, and an open spectator slot (`SpectatorSlotsOpen` = 2 means unlimited-up-to-2;
  otherwise `open - spectators > 0`).
- C4. Unless the host swaps, the location is not held by anyone else (or is the slot's current one).
  Random and spectate are never "taken".

Behaviours:
- B1. Guest request (host-does-setup off): accepted if C1-C4; a spectator choice resets that slot's team to 0
  (NW:2085-2102). Rejected: the guest receives the real list (a no-op for them).
- B2. Host picks a location for any slot: with host-does-setup on, taking an occupied location swaps (the other slot
  gets the picker's old location; the displaced human is set not ready; if the old location was spectate the displaced
  slot's team becomes 0). Without host-does-setup the host is bound by C4 like anyone (NW:712-763).
- B3. A human whose location is changed by someone else (host push) becomes not ready; AIs are never un-readied
  (NW:738-750, 775-776).
- B4. Becoming a spectator clears the team (NW:752-753). Spectators have no team drop-down (L:1737).
- B5. UI: locations the slot cannot take are listed greyed (`[$707070]`, L:1626-1628). The list per slot: map
  locations where the slot type may play: a human any `CanBeHuman`, classic AI needs `CanBeHuman` and `CanBeClassicAI`,
  advanced AI likewise (L:1801-1811); a save lists enabled and human-capable hands by owner nickname (L:1792-1795);
  "spectate" only for humans and only if allowed (L:1814-1815). Random label is "Select" for saves, so a save has no
  random choice in effect (see start rules).
- B6. Minimap click equals own location choice, allowed on the same condition as the drop-down for self (L:2110-2126).

## 4. Teams

- T1. Team is 0..6, any value allowed for any non-spectator slot, no uniqueness; the request handler does no
  validation beyond slot lookup (NW:2104-2111, 768-782).
- T2. Host changing another human's team un-readies them; AI unaffected (NW:775-776).
- T3. Team drop-down enabled only for maps (never saves), not for spectators, and not if the map has
  `BlockTeamSelection`; for such a map the display shows "-" (the map's own alliances apply) (L:1823-1826, 1874-1876).
- T4. A save forces each slot's team (and colour) from the save on every list refresh (NW:1031-1046); spectators get 0.
- T5. `RandomizeTeamLocations` (host flag, maps only, forced off for saves, NW:697, L:2611): at start, for each team
  1..6 the locations held by its non-spectator members are shuffled among those members (NR:1656-1678). Team 0 is not
  shuffled.

## 5. Colours

- K1. `SelectColor` is ignored when the colour is already used by any slot (`ColorAvailable`, NR:801-810), or, for a
  save, when the save uses it (NW:786-791). Colour 0 (random) is always allowed. Guest request is re-validated by the
  host and answered with the real list if it lost a race (NW:2113-2127).
- K2. A colour is "used" only by exact equality; the UI additionally greys swatches closer than 0.15 to a fixed
  AI-only location colour, and used or save-used ones (L:1839-1856). If no free colour remains the distance is
  reduced by 0.7x repeatedly until one exists (L:1840-1856).
- K3. Change of map re-validates: any slot colour too close to an AI-only location's fixed colour is reset to unset
  (NW:1048-1059; L:1828-1831 does this in the view too).
- K4. A map with `BlockColorSelection` fixes each slot's colour to its location's colour once a location is chosen, and
  the drop-down is locked; spectators may still choose (L:1445-1477, 1877-1881). A save locks colour for players, not
  spectators; spectators may not take a save-used colour (NW:1043-1045).
- K5. Colour drop-down enabled: (own slot, or host for an AI) and not ready, and not a save-player, and not
  colour-blocked (L:1877-1881). Note host-does-setup does not give the host colour control over humans.
- K6. At start (`ValidateColors`, NR:450-554): fixed location colours are applied to non-spectators; colours with
  alpha <> $FF are reset; duplicates reset; unset colours receive a random free palette colour, relaxing distance by 0.7x
  until enough exist; as a last resort a random colour. Everyone ends with a colour. Random uses non-sim RNG (I: result
  is sent in the player list, so a model must be told the outcome, not derive it).

## 6. Ready and start

- S1. Ready is a toggle for guests only. Allowed if a valid map/save is selected, or the guest is a spectator; for a
  save also needs a chosen location (not random) (NW:873-894). Otherwise a local system message ("no map" or "select
  player"), no change.
- S2. A guest cannot change location or team while ready (L:1866-1867) but can change colour when not ready only.
  A guest who is ready can un-ready.
- S3. Reset of ready (humans that are not spectators only; AI, closed and spectators keep it): any map or save
  selection, any peacetime/speed/difficulty change (`ResetLocAndReady`, `ResetReady`, NR:1005-1032, NW:1084).
  Host stays ready. Host's own `HasMapOrSave` set true; guests' reset to false until they confirm having the map
  (NR:1011-1012, NW:2137-2143).
- S4. Image shown: not ready 32, ready 33 (needs ready and has map), spectator ready without map 88 (L:1631-1647).
- S5. `AllReady` = every connected human has `ReadyToStart` and `HasMapOrSave`; spectators count; disconnected humans
  and AI/closed are ignored (NR:813-821).
- S6. `CanStart` (NW:897-945), result one of no-start, no-start-with-warn, start, start-with-warn:
  - map: `AllReady` and map valid; save: `AllReady`, save valid and every non-closed slot has a chosen location (not
    random); no selection: never.
  - at least one slot is neither spectator nor closed; otherwise (all spectators) a map needs `AIOnlyLocCount > 0`
    and a save can still start.
  - "with warn" only for a save that is valid but not strictly valid (other game version); the button reads "try to
    start" then.
  - Start button enabled iff result is start or start-with-warn; host only (L:1984-1991).
- S7. `StartClick` (NW:949-1020), on top of S6: map CRC re-checked, else abort with a message. `ValidateSetup`
  (NR:1505-1682) then: re-checks `AllReady`; resets locations a slot may not hold to random; drops duplicates to random;
  fills random-location slots (humans, AIs) into free locations by the type constraints (a location allowing human
  plus AI types is a candidate; AI-only locations are not filled by humans; tries 24 fill orders; failure message
  "unable to randomise locations"); shuffles within types; removes closed slots; shuffles team locations (T5); fixes
  colours (K6); sets a random game seed; everyone's ready-to-play is cleared. Order is observable only through the
  failure messages and results.
- S8. WakeUpNotReady: host button posts a system message per connected not-ready player and to the host the count;
  enabled only when a map/save is valid and not everyone is ready (L:2901-2905, NW:2699-2713).

## 7. Game options

- G1. Peacetime 0..120 minutes, step 5, default 0 (see `lobby.md` and `match-lobby.md`; the 300 at L:1165 is an
  unreachable clamp). Narrowed by room filter for new games; unbounded for saves (L:1663-1666).
- G2. Selecting a save copies its peacetime and both speeds into the options (NW:682-686). Selecting a map keeps the
  current values, then the GUI calls the options update, which also re-sends difficulty (L:2493).
- G3. A map with `BlockPeacetime` (fight maps, coop) disables the peacetime track bar; on selecting such a map the
  host's peacetime is forced to 0 and sent (L:2661-2665).
- G4. Speed-in-peacetime bar enabled only when peacetime > 0 (L:2605); speed-after-peacetime enabled with any valid
  selection; ranges come from the room filter (L:1669-1670). Difficulty enabled only for maps (L:2613).
- G5. Defaults after leaving or resetting: peacetime 0, speeds x1 (L:1102-1106); difficulty unset.

## 8. What resets on a map change (select map)

- M1. `SelectMap` (NW:617-657), host only: new map info is read strictly. Invalid map: selection cleared with an
  error line (`SelectNoMap`), system message. All humans: start location back to random (spectators stay spectators),
  `HasMapOrSave` false, ready false (except spectators); host re-set ready and has-map; pending file transfers aborted;
  clients get the map name and CRC and answer "has map" or open a download (NW:1996-2031, 2137-2143).
- M2. Team, colour, slot types (AI, closed), room flags, spectator slots, password, description: NOT reset by a map
  change. Colours that are too close to the new map's AI-only colours are reset (K3). Teams the new map blocks are
  only masked in the view (L:1823-1824).
- M3. `SelectSave`: as M1, plus options taken from the save, host's slot index re-resolved, team randomisation off,
  guests matched to hands by nickname, colours and teams forced from the save, closed slots added to hide unused
  player slots (NW:546-565, 662-707, 1031-1046). Free slots are closed by `MatchPlayersToSave` so human count matches.
- M4. Radio change of map type (not RMG) clears the selection (`SelectNoMap`): all humans' location random, has-map
  false, ready false except spectators; host ready (NW:592-612, L:2097-2106).
- M5. Number of AI slots is bounded: `AISlotsAvailable` = map's human-and-AI-capable locations minus connected humans
  minus AIs of that type (saves: human count minus humans minus AIs); "set all to AI" adds only that many
  (L:1346-1366, 1376-1442).
- M6. Disconnecting the whole lobby clears room, mute list, options and map (NW:404-440) (I).

## 9. Not covered

- Server-side room list, ban list, host reassignment election (`KM_NetServer.pas`); chat modes (`KM_Console.pas`).
- File transfer details (`KM_NetFileTransfer.pas`) and `ReturnToLobby` flow after a game.
- Dedicated message-order assumptions; reconnection (`CheckCanReconnect`, NR:774-786) is a game, not lobby, rule.
- `BlockTeamSelection` at game start (hand alliances) is in `docs/recon/match-loop-recon/7.1a-alliances-goals.md`.
