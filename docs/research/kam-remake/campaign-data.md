# Kampanie TSK i TPR: dane, postęp i start misji (EN)

Research slice A of the campaign system. Reference: release r16397 installation (`D:\Gry\KaM Remake Beta r16397`) and
the behaviour reference copy `D:\Projekty\kam_remake_ref` (checkout `c24539f`, read only). Paths below are relative to
`src\` of the reference copy unless marked otherwise. Existing notes are linked, not repeated:
[mission-end.md](mission-end.md) (results screen and menu return), [map-file.md](map-file.md) (`.map` bytes),
[data-formats.md](data-formats.md), [campaign-scripts-difficulty.md](campaign-scripts-difficulty.md) (campaign scripts,
difficulty), [ai-mission-settings.md](ai-mission-settings.md), [menu-single-map.md](menu-single-map.md),
[menu-shell.md](menu-shell.md), [../../design/mission-goals-end.md](../../design/mission-goals-end.md).

## 1. Campaign data on disk

**Folder layout (verified by Glob in the install).** `Campaigns\<Name>\` holds `info.cmp`, `images.rxx` (menu
background, sprites), `text.<locale>.libx` (campaign texts), and one folder per mission `<ID><nn>\` (`TSK01`..`TSK20`,
`TPR01`..`TPR14`). Mission folder: `<ID><nn>.dat`, `.map`, `.txt` (map info), `<ID><nn>.<locale>.libx` (mission texts,
name at ID 200), and `<ID><nn>.<locale>.mp3` (briefing audio). Campaign folders: `The Shattered Kingdom` (TSK),
`The Peasants Rebellion` (TPR), `An Empire Destroyed` (AED, not in scope).

**Scanner.** A campaign is any `Campaigns\<dir>\` with `info.cmp` (`KM_Campaigns.pas:1094-1113`). Sprites are loaded
later (`:1132-1134`).

**`info.cmp` format (little-endian, `TKMemoryStreamBinary`), `KM_Campaigns.pas:493-524` (writer `:585-612`).**
- `ReadBytes`: length-prefixed block, asserted to be 3 bytes, the campaign ID (`TSK`, `TPR`), `KM_CampaignClasses.pas:46-67`.
- `Byte` mission count (`fMapCount: Byte`, `:39`, `:511`).
- Per mission: `TKMPointW Flag` (X, Y as `Word`, `KM_Points.pas:57-58`); `Byte NodeCount`; `NodeCount` × `TKMPointW`
  (campaign-map path dots, max `MAX_CAMP_NODES = 64`); `TKMBriefingCorner` written with `SizeOf` (enum: `bcBottomRight`,
  `bcBottomLeft`, `:16`, `:520`, `:607`). Verified against the installed TSK and TPR files (our parser consumes them to
  the last byte): the enum is 1 byte (0 = bottom right, 1 = bottom left) and the `ReadBytes` length prefix is a 2-byte
  Word (`03 00 'T' 'S' 'K'`, then the count byte).
- `MAX_CAMP_MAPS = 64` (`:12`). The Flag is the node on the campaign map where the mission flag sits; the nodes are the
  dots drawn between flags (the menu animates them, `KM_GUIMenuCampaign.pas:352-359`).

**Text IDs in `text.<locale>.libx`** (`KM_Campaigns.pas:549-549`, `:617-663`, `:1024-1035`):
- 0 campaign title; 2 campaign description;
- 1 legacy mission title template (`%d`); 3 mission title template (must have one `%d`, may have `%s`);
- 10 + i briefing text of mission i (0-based);
- Mission name in the mission's own libx: ID 200 (`KM_ResTexts.pas:19`, `KM_Campaigns.pas:576-577`, `|` replaced by space).
  The shipped TSK and TPR mission libx files have no ID 200 (ID 0 is the mission's goal hint), so the name is the
  campaign template (ID 3, else 1) with `%d` = index + 1.

**Mission `.txt`.** Read by `TKMMapTxtInfo.LoadTXTInfo` (`KM_Maps.pas:1152-1230`): line-based keys `Author`, `Version`,
`BigDesc`/`BigDescLIBX`, `SmallDesc`/`SmallDescLIBX`, `SetCoop`, and others (difficulty levels via `HasDifficultyLevels`).
File read as UTF-8 with fallback to ANSI. Observable: the mission name and text in the menu.

**Mission file name.** `<ID><nn>` with `nn` = index + 1 in `%.2d`, folder and file (`KM_CampaignUtils.pas:18-28`).

**Briefing audio.** `<ID><nn>\<ID><nn>.<locale>.mp3`, falling back to the fallback locale, then the default locale
(`KM_Campaigns.pas:1040-1059`). Played when the flag is clicked (`KM_GUIMenuCampaign.pas:317-329`, music paused).

**Campaign background.** `images.rxx` loaded as `rxCustom` sprites; a blank if missing (`KM_Campaigns.pas:919-955`).

## 2. Unlocking and progress

- **Unlock rule.** Winning mission N sets `UnlockedMission = N + 1`, marks N `Completed` and raises
  `BestCompletedDifficulty` if the win was harder (`KM_Campaigns.pas:990-999`). Called only on `grWin`
  (`KM_GameApp.pas:598-599`). Mission 0 is always open (`:891-892`). `SetUnlockedMission` never lowers the value
  (`:859-862`).
- **Losing.** No unlock. Progress and script data are still saved on any outcome (`KM_GameApp.pas:594-605`).
- **Replay.** A flag is clickable when its index is <= `UnlockedMission` (`KM_GUIMenuCampaign.pas:313`). So all unlocked
  missions can be replayed; a replay does not lower progress.
- **Storage.** One XML file per campaign in `<ExeDir>SavesCMP\<ID>.xml` (`KM_Campaigns.pas:698-700`, `SAVES_CMP_FOLDER_NAME`
  at `KM_Defaults.pas:552`). It is per install, not per profile (no profile name in the path; verified from the code).
  Root `campaignData`, version `1.0` (`:225-227`). Written by `SaveProgress` (`:704-767`), read by `LoadProgress`
  (`:770-854`).
- **Fields saved.** `campaign` attributes `id`, `name`, `wasOpened`, `unlockedMission`; `missions/@count`; per
  `mission<i>`: `title`, `completed`, `bestCompletedDifficulty` (enum `TKMMissionDifficulty`, `KM_MapTypes.pas:45`);
  `scriptData` with `compressed` flag and base64 of the campaign script stream (`:745-752`, `:829-848`). No stats or
  best time are saved.
- **Debug.** `UNLOCK_CAMPAIGN_MAPS` unlocks all (`KM_Defaults.pas:279`, `KM_Campaigns.pas:979-980`).

## 3. Starting a mission and what follows

- **Start.** Campaign menu `StartClick` calls `OnNewCampaignMap(id, index, difficulty)` (`KM_GUIMenuCampaign.pas:331-340`),
  then `NewGameCampaignMap` (`KM_GameApp.pas:899-910`): it loads `GetMissionFile(aMap)` (the `.dat`, `KM_Campaigns.pas:1010-1013`)
  with `gmCampaign` and the chosen difficulty. The last difficulty is stored in settings (`:338-339`).
- **Player hand.** Campaign uses the same setup path as single player (`KM_Game.pas:607`): the map decides which hand
  is human and which is AI. Campaign-specific AI flags are inside the mission script, see
  [ai-mission-settings.md](ai-mission-settings.md). Campaign script: `campaigndata.script` in the campaign folder
  (`KM_Campaigns.pas:913-916`), with its own state stored in the progress XML.
- **Win or loss.** Script data saved, `UnlockNextMission` on win, progress saved (`KM_GameApp.pas:590-605`).
- **Results screen.** Campaign button is "Next" (`TX_MENU_MISSION_NEXT`) or "back to campaign map"
  (`TX_MENU_MISSION_TO_CAMPAIGN_MAP`), shown unless replay/continue (`KM_GUIGameResultsSP.pas:177-184`). Its click
  restarts through `NewGameRestartLast` with campaign ID and map (`:535-544`). Full flow in [mission-end.md](mission-end.md).

## 4. Other campaign-specific items

| Item | Where | Essential for a first playable version |
|---|---|---|
| Campaign menu page with flags, nodes, briefing box, difficulty drop-down | `KM_GUIMenuCampaign.pas`, `KM_GUIMenuCampaigns.pas` | Yes |
| Briefing text (ID 10+i) and audio mp3 | section 1 | Yes (text); audio optional |
| Mission name and title template | section 1 | Yes |
| Campaign background (`images.rxx`) | `KM_Campaigns.pas:919-955` | Nice to have |
| Campaign preview in the campaign list | `KM_GUIMenuCampaigns.pas:174-175` | Optional |
| Logo video at start (`Campaigns\The Peasants Rebellion\Logo`) | `KM_FormMain.pas:558` | No |
| Campaign sound overrides (`Campaigns\<name>\Sounds`) | `KM_Game.pas:1602-1605` | No |

## Minimum for a first playable version (TSK and TPR, missions 1 to 3)

- Read `info.cmp` (ID, count, flags, nodes, briefing corner), `text.<locale>.libx` IDs 0, 2, 3, 10+i, and the mission
  `.dat`, `.map`, `.txt`, `<mission>.<locale>.libx` (ID 200).
- Progress XML with `unlockedMission` and `completed`, unlock on win only, mission 1 open at start, replays of unlocked
  missions allowed. Script data can be left out for missions 1 to 3 if they use no campaign script state (to check).
- Start the mission with the same path as single player; "next" and "back to campaign map" on the result screen.
- Briefing audio and the campaign background are optional.

## Open questions

- Whether missions 1 to 3 of TSK and TPR use `campaigndata.script` state. Not checked; see
  [campaign-scripts-difficulty.md](campaign-scripts-difficulty.md).
- Which hand is the human in campaign maps (map-driven, `KM_Game.pas:607`); the rule for AI is in the mission script,
  not checked for missions 1 to 3.
- Unverified: exact result-screen button wiring for "next" after the last mission (not needed for 1 to 3).
- Remake changelog after r16397 was not checked for campaign changes.
