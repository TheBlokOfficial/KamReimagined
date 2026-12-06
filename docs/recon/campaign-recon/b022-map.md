# B-022 mapping: campaign leftovers

**Source of the item.** The session 152 handover (`f57995f`, backlog entry folded into `status.md` row B-022 in
session 158): "campaign id in the save header (a mid-mission save loaded later loses the campaign context, so a win
does not unlock); campaign description as a scrollable memo (a wrapped label inside the bevel today); the column
list's unfocused selection style ($66666666); results header `RESULTS_X_PADDING` unchecked; briefing mp3 plays on
the music channel and menu music resumes on the next track." No other note covers it; research is
[campaign-ui-widgets.md](../../research/kam-remake/campaign-ui-widgets.md) and
[campaign-ui.md](../../research/kam-remake/campaign-ui.md). All five sub-items are still current (checked on
`c794410`).

## Spec rows

| # | Sub-item | Remake r16397 | Ours now | Change |
|---|---|---|---|---|
| 1 | Campaign of a loaded save | `KM_Game.pas:2142-2148` saves campaign id + mission in the body; `:2548-2554` loads them; `KM_GameApp.pas:586-605` unlocks on win from `gGame.CampaignName/Map` | `shell.cpp:728` resets `m_matchCampaign` on load; `shell.hpp:132-135` says the save does not carry it | save id (string) + mission (u8, 0-based) per save; `loadMatch` restores `m_matchCampaign` |
| 2 | Description memo | `TKMMemo` (`KM_ControlsMemo.pas:112-124`, `:209-247`, `:626-635`, `:722-779`): bevel 1/0.5 over width minus the bar when shown; wrap width = W - 20 - 8; row height 16 on this page; text at (x+4, y+row*16+3); 20 px bsMenu scroll bar only when rows > H div 16; wheel scrolls 1 row per step; selectable text with caret | `campaigns_page.cpp:55-64`: bevel + wrapped label, no scroll | new `ui` memo widget, used by the campaigns page (B-019 reuses it for the map description) |
| 3 | Unfocused list selection | `KM_ControlsList.pas:2074-2091`: focused $88888888 + white outline, else $66666666 + `icLightGray` $FFA0A0A0 (`KM_Defaults.pas:991`, `:1052-1055`); outline 1 px (+1 with lines). Focus: a panel shown focuses its first focusable control (`KM_Controls.pas:1813-1852`, the list); a memo takes focus on mouse down when selectable and non-empty (`KM_ControlsMemo.pas:644-646`) | `widgets.cpp:1065-1077` always the focused style | unfocused style when the list is not the focused control; "focused" = `m_keyList` (`widgets.hpp:393-395`), which a memo press moves off the list |
| 4 | Results title x | `KM_InterfaceTypes.pas:46` `RESULTS_X_PADDING = 50`; `KM_GUIGameResultsSP.pas:407-408` label (50,70) 900x20, anchors left | `panel_ui.hpp:128` `kResultsHeaderX = 62` (no source) | 62 -> 50 |
| 5 | Briefing audio | `KM_GUIMenuCampaign.pas:321-329` stop other file, then `TKMAudio.PauseMusicToPlayFile` (`KM_Audio.pas:18-24`, file must exist, SFX volume); `KM_Music.pas:641-657` fade music 2 s (`FADE_TIME`, `:110`), the other file starts half way (`:604-611`), music paused when faded (`:596-602`); other file ended -> unfade 2 s and resume the same track (`:615-619`, `:582`); `StopPlayingOtherFile` `:660-668` | `shell.cpp:275-290`: `playMusic(clip)` replaces the playlist track; stop -> `nextTrack()` | second "other" stream in `audio`: fade/pause/resume the music around it |

## Excerpts (current code)

`src/game/src/shell.cpp:400-424`
```cpp
            case Transition::Kind::EndMatch: {
                const std::optional<menu::CampaignRef> campaign =
                    std::exchange(m_matchCampaign, std::nullopt);
                if (!campaign) {
                    endMatch();
                    break;
                }
                // Only a win changes the progress; Quit and Lost leave it as it was.
                closeMatch();
                if (transition.result == MatchResult::Won && !m_menu->recordCampaignWin(*campaign)) {
                    std::fprintf(stderr, "warning: cannot write the progress of campaign %s\n",
                                 campaign->id.c_str());
                }
                if (transition.toCampaign) {
                    m_menu->showCampaignMap(campaign->id); // reopens it, so the newly opened flag shows
                } else {
                    m_menu->showMain();
                }
                break;
            }
            case Transition::Kind::Restart:
                // Only menu matches carry a Restart, so the menu exists; it draws the loading page, then the
                // next frame builds the match as StartMission does.
                m_menuCampaign = m_matchCampaign; // a restart is the same mission
```

`src/game/src/shell.cpp:653-666` (save template of a new match) and `:705-731` (load)
```cpp
        m_saveTemplate.reset();
        if (setup && fromMenu && m_rulesFingerprint) {
            content::SaveFile& save = m_saveTemplate.emplace();
            save.header.rulesFingerprint = *m_rulesFingerprint;
            save.header.mapName = setup->mapName;
            save.header.mapPath = relativeToRoots(setup->mapPath, m_options);
            save.header.mode = setup->mode;
            save.header.localHand = setup->localHand;
            save.session.playerColors = setup->playerColors;
            save.session.look = setup->look; // before the session takes it
            save.session.seed = matchSeed;
            save.session.localHand = setup->localHand;
            save.session.mode = setup->mode;
        }
...
        const std::string missionPath = resolveRoots(save.header.mapPath, m_options);
        m_saveTemplate = std::move(save); // header and session as saved; the next autosave refreshes the rest
        enterMatch(std::move(*loaded.world), std::move(look), playerColors, localHand, nullptr, {},
                   std::move(restored), missionPath);
        m_matchCampaign.reset();
        m_match->setRestart(Transition::restart(path)); // the save as it is on disk when Restart is clicked
        return true;
```
`m_matchCampaign` is set at `shell.cpp:617` before the template is built; `m_match->setCampaign(m_matchCampaign.has_value())`
follows `enterMatch` at `:698`. `menu::CampaignRef` is `{std::string id; int mission;}` (`menu.hpp:28-32`); `content`
cannot see it, so the save keeps plain fields.

`src/content/include/kr/content/save_file.hpp:23-24`, `:46-55`
```cpp
    inline constexpr std::uint32_t kSaveContainerVersion =
        4; // 2: AI controller parts (ADR-0030), 3: map path in the header, 4: deleted messages
...
    struct SaveSession {
        std::array<data::Rgb8, kMaxPlayers> playerColors{};
        data::SavedTerrainLook look;
        std::uint64_t seed = 0;
        std::uint8_t localHand = 0;
        MissionMode mode = MissionMode::Build;
        std::string lastSaveName;
        SaveCamera camera;
        std::vector<std::uint32_t> deletedMessages; // ids of the mission messages the player deleted
    };
```
`save_file.cpp:85-115` encodes/decodes the header field by field (`writeString`, `readBounded`), with
`reader.remaining() != 0` rejecting trailing bytes; the session codec is `:117-195` in the same style;
`readPreamble` (`:264-281`) rejects any other container version as `Incompatible`. Round-trip test:
`tests/content/save_file_test.cpp:68-130`; the version byte is pinned at `:216`.

`src/menu/src/campaigns_page.cpp:55-64` (memo stand-in) and `:102-106` (text set on select)
```cpp
        // Stands in for Remake's memo (bevel edge 1, back 0.5): a wrapped label inside the bevel, which does
        // not scroll, as no scrollable text widget exists yet.
        const ui::ControlId memo =
            tree.addBevel({kOriginX + kPreviewX, kOriginY + 294, kPreviewWidth, 276}, page);
        tree.control(memo).edgeAlpha = 1.0F;
        tree.control(memo).backAlpha = 0.5F;
        m_description = tree.addLabel({kOriginX + kPreviewX + kMemoPadX, kOriginY + 294 + kMemoPadY,
                                       kPreviewWidth - 2 * kMemoPadX, 276 - kMemoPadY},
                                      "", ui::FontId::Game, page);
        tree.control(m_description).wrap = true;
...
    void CampaignsPage::select(ui::UiTree& tree, int key) {
        m_selected = key;
        tree.control(m_start).enabled = key != ui::kNoListKey;
        const content::CampaignEntry* entry = selected();
        tree.control(m_description).text = entry != nullptr ? entry->description : std::string{};
```

`src/ui/src/widgets.cpp:1065-1077` (selection drawing)
```cpp
        const int selected = state.selectedRow();
        for (int i = 0; i < shown; ++i) {
            const int row = state.topRow + i;
            const int rowY = bodyTop + i * state.rowHeight;
            if (row == selected) {
                const UiColor white = colorOf(kWhite);
                list.fillRect({abs.x, rowY, listW, state.rowHeight, colorOf(0x88888888U)});
                const int t = state.showLines ? 2 : 1;
                list.fillRect({abs.x, rowY, listW, t, white});
                list.fillRect({abs.x, rowY + state.rowHeight - t, listW, t, white});
                list.fillRect({abs.x, rowY + t, t, state.rowHeight - 2 * t, white});
                list.fillRect({abs.x + listW - t, rowY + t, t, state.rowHeight - 2 * t, white});
            }
```
Keyboard target: `widgets.hpp:393-395` `setKeyList(ControlId)` / `m_keyList` (`:472`), consumed at
`widgets.cpp:596-597`. `drawColumnList` is `const` and reads `m_keyList` directly. The list's scroll bar logic
(`ColumnListState::hasScrollBar/thumbSize/thumbTop/scrollTo/rowAtThumbTop`, `column_list.cpp:103-130`) is what the
memo's bar should reuse rather than copy.

`src/game/include/kr/game/panel_ui.hpp:128-131`
```cpp
    inline constexpr std::int32_t kResultsHeaderX = 62;
    inline constexpr std::int32_t kResultsHeaderY = 70;
    inline constexpr std::int32_t kResultsHeaderWidth = 900;
    inline constexpr std::int32_t kResultsHeaderHeight = 20;
```
Used once, `panel_ui.cpp:167-169`, in `m_resultsLayout` (our 1024x768 layout centred in the window).

`src/game/src/shell.cpp:275-290`
```cpp
    // The briefing is a music file and the audio module has only the music channel, so it replaces the
    // playlist's track; once it is stopped the playlist goes on with its next track.
    void Shell::playBriefing() {
        const std::optional<std::filesystem::path> clip = m_menu->takeBriefingAudio();
        if (!clip || m_audio == nullptr) {
            return;
        }
        if (!clip->empty()) {
            if (const std::string error = m_audio->playMusic(*clip); !error.empty()) {
                std::fprintf(stderr, "warning: %s\n", error.c_str());
            }
            m_briefingPlaying = true;
        } else if (std::exchange(m_briefingPlaying, false)) {
            m_audio->nextTrack();
        }
    }
```
`src/audio/include/kr/audio/audio.hpp:45-69`: `playMusic`, `stopMusic`, `musicPlaying`, `startPlaylist`, `nextTrack`
("ignored while the music fades"), `updateMusic(float seconds)` (per frame, ends fades, polls the track end once a
second), `fadeMusic(float)` / `unfadeMusic(float)` ("the track keeps running while faded"). Implementation
`src/audio/src/audio.cpp` (373 lines, not read here).

## Remake excerpts

`KM_Music.pas:641-657` and `:596-619` (`{$IFDEF}` wrappers and the LIBZPLAY lines omitted)
```pascal
procedure TKMMusicLib.PauseToPlayFile(const aFileName: UnicodeString; aVolume: single);
begin
  fOtherVolume := aVolume;
  if fFadeState in [fsNone, fsFadeIn] then
  begin
    Fade;
    fToPlayAfterFade := aFilename
  end
  else
    if (fFadeState = fsFaded) or ((fFadeState = fsFadeOut) and fFadedToPlayOther) then
    begin
      fFadedToPlayOther := True;
      PlayOtherFile(aFilename) //Switch playback immediately
    end
    else
      fToPlayAfterFade := aFilename; //We're still in the process of fading out, the file hasn't started yet
end;
...
    fsFadeOut:  begin
                  if TimeSince(fFadeStarted) > fFadeTime then
                  begin
                    fFadeState := fsFaded;
                    BASS_ChannelPause(fBassStream);
                  end
                  else
                  //Start playback of other file half way through the fade
                  if (TimeSince(fFadeStarted) > fFadeTime div 2)
                    and (fToPlayAfterFade <> '') then
                  begin
                    fFadedToPlayOther := True;
                    PlayOtherFile(fToPlayAfterFade);
                    fToPlayAfterFade := '';
                  end;
                end;
  end;

  if fFadedToPlayOther and (fFadeState = fsFaded) and IsOtherEnded then
  begin
    fFadedToPlayOther := False;
    Unfade;
  end;
```
`Unfade` resumes the paused stream (`BASS_ChannelPlay(fBassStream, False)`, `:582`) and slides it back over 2 s.

## Save version

The campaign fields are container data, not world state: bump `kSaveContainerVersion` 4 -> 5 (`save_file.hpp:23-24`)
and update the pin at `save_file_test.cpp:216`. `sim::kWorldSaveVersion` (87, `world_save.hpp:20`) and the rules
fingerprint do not change, so this slice does not collide with D2 (documents the world version) or S3f (bumps it).
Old saves become `Incompatible`, as with every earlier container bump.

## Proposed slices and sizes

| Slice | Files | Read beyond excerpts | Write |
|---|---|---|---|
| B-022a save campaign | `save_file.hpp/.cpp`, `shell.cpp/.hpp`, `save_file_test.cpp` | ~120 (session codec `save_file.cpp:117-195`, test `:68-130`) | ~30 prod + ~15 test |
| B-022b memo widget | `ui/widgets.hpp`, new `ui/src/memo.cpp`, `widgets.cpp` (update/draw dispatch), `campaigns_page.cpp` | ~400 (`widgets.hpp` control kinds and list API, `column_list.cpp` scroll bar, `widgets.cpp` label wrap + list draw/hit paths) | ~140 prod, no critical test |
| B-022c focus style + results x | `widgets.cpp:1065-1077`, `column_list.cpp` or `widgets.cpp` press path, `panel_ui.hpp:128` | ~60 | ~20 prod |
| B-022d briefing stream | `audio.hpp/.cpp`, `shell.cpp/.hpp` | ~373 (`audio.cpp`) | ~100 prod |

Order: a (unlocks checking the campaign loop from a save), then d, then b, then c (c needs b's memo press to show
the unfocused style on this page). b and d are UI/audio, opus per the contract table for UI.

## Open decisions

- Placement of the campaign fields: Remake keeps them in the body; recommended `SaveSession` (the Load list does
  not need them) rather than `SaveHeader` as the backlog wording says. Internal, either is fine.
- Memo text selection and caret (`KM_ControlsMemo.pas:739-775`, Ctrl+C) are part of Remake's memo; b proposes
  scroll only. Leaving selection out is player-visible: the owner decides, or it goes to `deviations.md`.
- Results title: Remake anchors it left at x 50 of the full-window results page; ours sits in a centred 1024x768
  layout, so 50 matches only at 1024 wide. c changes the number only.
- Briefing volume: Remake plays it at the SFX volume (`KM_Audio.pas:23`); d should take the effects volume.
