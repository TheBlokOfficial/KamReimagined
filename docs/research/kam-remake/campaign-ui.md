# Campaign UI in Remake (r16397)

Research slice B of the campaign system. Behaviour reference: Remake r16397 (`D:\Projekty\kam_remake_ref`, read only). Remake's menus are laid out on a 1024×768 design grid. Positions below are design pixels before anchoring. Already covered and not repeated: [menu-single-map.md](menu-single-map.md), [gui-texts.md](gui-texts.md), [gui-widgets.md](gui-widgets.md), [gui-fonts.md](gui-fonts.md), [campaign-house-locks.md](campaign-house-locks.md), [mission-end.md](mission-end.md), and [main-menu-recon](../../design/main-menu-recon/).

## 1. Campaigns list screen (`gpCampSelect`)

**Layout.** The page is `TKMMenuCampaigns` (`src/gui/pages_menu/KM_GUIMenuCampaigns.pas`). The content panel is at (80, 60), 864 wide (`:86-89`, constants `:57-71`). Positions are relative to that panel.

| Element | Position and size | Widget and text | Source |
|---|---|---|---|
| Header | (0, 0), 864×20, centred | `TKMLabel`, `fntOutline`, TX 228 "Campaigns" | `:91` |
| Campaign list | (0, 30), 505×540 | `TKMColumnBox`, `fntGrey`, `bsMenu`; columns at x 0 / 305 / 405, headers TX 325 "Title", 326 "Maps", 327 "Unlocked" | `:92-99` |
| Preview frame | (519, 30), 345×260 | `TKMBevel` | `:102` |
| Preview image | (523, 34), 337×252, stretched | `TKMImage`, default texture 0 (blank) | `:103-105`, `:132` |
| Description | (519, 294), 345×276 | `TKMMemo`, `fntGame`, word wrap, item height 16 | `:107-110` |
| Hint | (0, 585), 864×40 | `TKMLabel`, `fntGrey`, TX 795 | `:112-116` |
| Back | (40, 620), 300×30 | `TKMButton`, `bsMenu`, TX 232 "Back to Menu" | `:118-120` |
| Start | (524, 620), 300×30 | `TKMButton`, `bsMenu`, TX 229 "Start Campaign!" | `:122-124` |

**List contents.** One row per campaign found by the scan: title (`Spec.GetCampaignTitle`, libx 0), `MissionsCount`, and `UnlockedMission + 1` (`:128-147`). The scan runs on screen creation and refreshes the list while it runs (`:80-81`, `:202-224`).

**Selection.** Selecting a row shows its preview (`camp.BackGroundPic`, `:171-175`) and description (libx 2, `:177`). It also saves the choice to `MenuCampaignName` (`:178`), and that choice is restored next time (`:141-145`). With no selection, Start is disabled (`:149-152`). Double-click on a row starts the campaign (`:100`, `:183-193`).

**Buttons.** Start opens the campaign map with the campaign id (`:191-192`). Back returns to Single Player (`:196-199`). Esc also means Back (`:84`).

## 2. Campaign map screen (`gpCampaign`)

**Background.** `TKMMenuCampaign` (`src/gui/pages_menu/KM_GUIMenuCampaign.pas`). The background is the campaign's own image: `images.rxx` is loaded into `rxCustom`, and the first sprite of that file is the background (`src/mission/KM_Campaigns.pas:919-955`). If the file is missing it is blank (`:952-953`). On resize the map is 1024·s wide and min(768, height) tall, where s = min(768, height)/768, centred (`:377-388`).

**Flags.** Flag pivot is the bottom middle, at `Spec.Maps[i].Flag` (`:188-191`, `:393-397`). Flags are 23×29 (`:103`) from `rxGuiMain`:

| State | Sprite | Number label | Hover | Click | Source |
|---|---|---|---|---|---|
| Locked (index > unlocked) | rxGuiMain 10 | hidden | none | ignored (`:313`) | `:160`, `:181-183` |
| Unlocked, not yet the selected one | rxGuiMain 11 | `fntMini`, number 1-based, offset (10, 7) | highlight on hover | selects it and plays briefing | `:107`, `:110`, `:182`, `:313-318` |
| Selected | rxGuiMain 11 with highlight | as above | as above | | `:267` |
| Completed | same sprite as unlocked | label colour = `DIFFICULTY_LEVELS_COLOR[BestCompletedDifficulty]` | as unlocked | | `:268-271`, colours `src/mission/KM_MapTypes.pas:85` |

Completion is shown only by the label colour. Unlocked and completed flags use the same sprite. The newest unlocked flag is selected on open (`:197-198`).

**Path dots.** Dots are `rxGuiMain 16`, size 0×0, pivot at the centre (`:113-114`). They come from the selected mission's `Nodes` (`:280-281`). After a selection they appear one at a time, one every 5 ticks, in node order (`CAMP_NODE_ANIMATION_PERIOD = 5`, `:77`, `:352-359`, `:372-373`). Changing the selection hides them and restarts the animation (`:275-279`). The node coordinates are children of the scaled flags panel (`:117`, `:384`).

**Briefing panel.** `Panel_CampScroll` is 360×430 with a bottom anchor (`:117-118`). It sits at bottom left, or bottom right if `TextPos = bcBottomRight` (`:287`, `KM_Campaigns.pas:16`). Its image is `rxGui 410`, stretched (`:120-123`). Title: `TKMLabel` at (20, 46), 325 wide, `fntOutline`, centred (`:130`). Body: `TKMLabel` at (20, 70), 323×290, word wrap, `fntAntiqua` (`:132-133`). There is no scroll bar. The panel height is `70 + text height + 70`, plus 25 for the dropdown when bottom right (`:289-301`). If that exceeds 430, only the image stretches (`:295-298`). Text: title by `GetCampaignMissionTitle` (template in libx 3 with `%d` and an optional `%s` name, else `TX_GAME_MISSION` "Mission %d" plus the map's libx 200 name), body by `GetMissionBriefing` = libx `10 + index` (`KM_Campaigns.pas:644-661`, `:1033-1036`, `KM_TextIDs.inc:406`).

**Close and restore.** Close is `rxGui 52`, 32×32, at (300, 10) in the scroll panel (`:125-128`). It hides the panel and shows the restore tab, `rxGuiMain 491`, 30×48, at the bottom right (`:135-138`, `:303`, `:443-451`). Toggling plays `sfxMessageOpen` / `sfxMessageClose` (`:448-450`).

**Difficulty.** Shown only when the map's `.txt` lists difficulty levels (`:210-249`). The label is TX 1233 "Difficulty" (`:140`). The dropdown is 220×20 at (W-240, H-80), `fntMetal`, TX 1173 as its hint (`:143`). Default: best completed difficulty, else last used, else Normal (`:220-226`). It drops up when there are more than 3 items (`:238`). Start stores the last used difficulty (`:338-339`).

**Briefing audio.** `PlayBriefingAudioTrack` stops the previous file, then plays the mission's briefing mp3 with music ducked (`:321-329`). The file is `Campaigns/<ID><NN>/<ID><NN>.<locale>.mp3`, with fallbacks to the fallback and default locale (`KM_Campaigns.pas:1040-1059`). It plays when a flag is clicked (`:317-318`), and on screen open unless the intro videos are playing (`:419-432`). On first open per campaign, the `Logo` and `Intro` videos play first, then the briefing (`:419-427`).

**Buttons.**

| Button | Position and size | Caption | Action | Source |
|---|---|---|---|---|
| Start Mission | (W-240, H-50), 220×30 | TX 286 | stops music, starts the mission, saves difficulty | `:148-150`, `:331-340` |
| Back to Menu | (20, H-50), 220×30 | TX 232 | stops briefing, returns to campaign list | `:152-154`, `:435-440` |

Both are anchored to the bottom. Esc means Back (`:92`).

## 3. Navigation flow

| Step | Action | Source |
|---|---|---|
| Single Player → Campaigns | Button `Campaigns` (TX 227) at (0, 100) in the SP panel | `KM_GUIMenuSinglePlayer.pas:60`, `:91-92` |
| Campaigns → Single Player | Back, Esc | `KM_GUIMenuCampaigns.pas:196-199` |
| Campaigns → campaign map | Start, double-click | `:183-193` |
| Campaign map → campaign list | Back, Esc | `KM_GUIMenuCampaign.pas:435-440` |
| Campaign map → mission | Start Mission; game starts with campaign id, map index and difficulty | `KM_GUIMenuCampaign.pas:331-336`, `KM_GameApp.pas:899-910` |
| Mission end | grWin, grDefeat, grCancel: set active campaign, save script data, unlock next map on win, save progress | `KM_GameApp.pas:586-606` |
| Results → campaign map | Continue (win caption TX 238 "Continue"; otherwise TX 1535 "To Campaign Map") passes the campaign id to StopGame, which opens `gpCampaign` | `KM_GUIGameResultsSP.pas:181-184`, `:535-538`, `KM_GameApp.pas:658-661` |
| Results → Main Menu | Back to Menu (TX 232), with no id, opens `gpMainMenu`, not the campaign list or Single Player | `KM_GUIGameResultsSP.pas:519-531`, `KM_GameApp.pas:658-659` |
| Results → restart | Restart Mission (TX 239), defeat and cancel only, replays the same map | `KM_GUIGameResultsSP.pas:175`, `:541-546` |

Notes on the table. Results "Back to Menu" (campaign) lands in the main menu, and "Continue" lands on the campaign map with the newest unlocked flag selected. The in-game menu's "exit mission" path was not traced. It presumably calls `StopGame` with an empty text, which goes to the main menu (`KM_InterfaceGamePlay.pas:4628-4630`, inference).

## 4. Assets

**Sprites.** Remake sprite packs are `rxGuiMain` and `rxGui`, `rxCustom` for campaign images.

| Use | Pack and id | Source |
|---|---|---|
| Flag locked / unlocked | rxGuiMain 10 / 11 | `KM_GUIMenuCampaign.pas:160`, `:181` |
| Path dot | rxGuiMain 16 | `:113` |
| Briefing scroll | rxGui 410 | `:120` |
| Scroll close | rxGui 52 | `:125` |
| Scroll restore tab | rxGuiMain 491 | `:135` |
| Campaign background | rxCustom, `images.rxx` first sprite | `KM_Campaigns.pas:926-953` |

**Fonts.** `fntOutline` (headers, title), `fntAntiqua` (briefing body), `fntGrey` (hint, list), `fntGame` (description), `fntMini` (flag numbers), `fntMetal` (difficulty).

**Texts.** libx IDs are the TX numbers in `KM_TextIDs.inc`. Campaign data: libx 0 title, 2 description, 3 mission title template, 10+i briefing, 200 map name (`KM_Campaigns.pas:546`, `:576`, `KM_ResTexts.pas:19`).

**Campaign files.** `info.cmp` (binary: id, map count, per map flag, nodes, text corner; `KM_Campaigns.pas:496-524`), `text.<locale>.libx`, per-mission `.txt` and `.<locale>.libx`, briefing mp3, `images.rxx`, and optional Logo and Intro videos.

**Our pipeline.** [ADR-0003](../../decisions/0003-asset-pipeline.md) says the importer alone reads Remake formats. In our code:

- `src/data/CMakeLists.txt:7,14,20` has `fntx_file`, `libx_file` and `sound_bank` parsers, so fonts, libx and sounds are covered.
- `src/game/src/startup_assets.cpp:155` reads `Tileset.rxx` straight from the install, which the code calls a temporary shortcut that ADR-0003 allows. Lines 22-63 read `Trees_a.rxx`, `Houses_a.rxx`, `Units_a.rxx` and `GUI_a.rxx` the same way.
- Campaign folders are read at build time only for house locks (`src/app/CMakeLists.txt:23-33`). Nothing in `assets_src/` covers campaigns, `images.rxx`, or the briefing mp3s (grep found none).
- `src/menu/src/single_player_page.cpp:16` and `src/menu/include/kr/menu/single_player_page.hpp:13` show Campaigns disabled until its milestone.

## Open questions

- Whether our asset pipeline should import `GuiMain` and `GUI` sprites at build time, per ADR-0003, instead of the direct `.rxx` reads above. This is an architecture decision for the orchestrator.
- Campaign data (`info.cmp`, libx, mp3, `images.rxx`) is not in `assets_src/` and not yet imported. Owner decision: whether the campaign folders are imported at build time like other assets, or read from the install.
- Briefing mp3 format (mp3 per locale) needs a check against our audio module (miniaudio) before it is designed.
- Video playback (Logo, Intro) is not covered by our menu yet. Owner decision whether to keep it.
- Remake's `UNLOCK_CAMPAIGN_MAPS` debug flag (`KM_Campaigns.pas:979`) must not ship.
