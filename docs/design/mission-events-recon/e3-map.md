# E3 map: message stack and window (ADR-0031 slice E3)

Pinned to main `93ab8ab` (includes E2). Remake reference `D:\Projekty\kam_remake_ref` (c24539f; r16397 behaviour), read-only. Status: partial, see "Unresolved". R0 = `docs/research/kam-remake/mission-messages.md`, K = `src/gui/KM_InterfaceGamePlay.pas` of the reference.

## Part 1. Lossless UI table

All positions are logical pixels, Remake's frame: `Panel_Main` is the whole window; `TOOLBAR_WIDTH` = 224 (R0 :11). Our UI scale applies on top (`PanelUi::setScale`).

**Message stack icon** (one per message, created for i = 0..32, K:1149-1159)

| Property | Value | Source |
|---|---|---|
| Type | `TKMImage`, not a button | K:1151 |
| Sprite | `rxGui` 495 at creation, then `TexID := message icon` on every stack update: script text 491, house 492, group 493, quill 495 | K:1151,1696; R0 :15 |
| Box | x 224, size 30 x 48, `Top = H - 48 - 48*i` (i = 0 oldest, bottom) | K:1151-1152 |
| Offsets | `+ 48*2` up only in MP or spectate (chat, allies buttons); the log icon (30 x 48, sprite 495, at `H - 48`) occupies the bottom cell once shown, R0 :13 says the stack is shifted by it. Not verified in K for the stack cells: K:1152 has no log term | K:1142,1152 |
| Anchors | left + bottom | K:1153 |
| Visible and enabled | only while `i < CountStack`; max 33 drawn | K:1690-1697 |
| Hover | `HighlightOnMouseOver := True`; the open message's icon `Highlight := True` while open | K:1156,1622 |
| Hint | none set for stack icons | K:1149-1159 (absent) |
| Left click | closed: open it; the open one: close it | K:1598-1604 |
| Right click | delete that message without opening; if its index < shown index, shown index decrements | K:1605-1610 |
| Arrival | `MessageIssue`: add, update stack, play `sfxMessageNotice` at gain 4; skipped in a replay | K:2047-2055 |

**Message window** (`Panel_Message`, K:1260-1287)

| Widget | Type, style | Sprite or font | Box in panel | Anchors | Notes |
|---|---|---|---|---|---|
| Panel | `TKMPanel` at x 224, `Top = H - 190`, size 600 x 190 | none | | left + bottom | hidden by default; `MESSAGE_AREA_HEIGHT` 190 (R0 :45) |
| Background | `TKMImage` 600 x 500 at (0,0) | `rxGui` 409 | (0,0,600,500) | default (left, top) | box is taller than the panel; the sprite is the scroll with transparent edges. Sprite's own size not read (binary) |
| Text | `TKMLabel`, word wrap | `fntAntiqua`, `taLeft`, colour default of TKMLabel (not set in K:1268-1269, white `$FFFFFFFF` assumed) | (47, 58, 432, 112) | default | caption = stored final text; `\|` line break and `[$BBGGRR]` tags per gui-fonts.md |
| Go to | `TKMButton` style `bsGame`, font `fntAntiqua`, TX 170, hint 171 | | (490, 74, 100, 24) | default | visible only if Loc <> (0,0); never for script messages from our events (no location) |
| Delete | `TKMButton` style `bsGame`, font `fntAntiqua`, TX 168, hint 169, `MakesSound := False` | | (490, 104, 100, 24); `Top := 74` while Go to is hidden (always, for us) | default | click: close with `sfxMessageClose` (Sender non-nil), then remove the message |
| Close | `TKMImage`, highlight on mouse over | `rxGui` 52, hint TX 173 | (524, 24, 32, 32) (`600 - 76`) | top + left | click = `Message_Close(Sender)` |

**Behaviour** (K:1614-1676)

- Open: sets `fShownMessage`, highlights its icon, sets the label text, shows Go to by Loc, closes allies, chat and the log panel, shows the panel, moves Delete, plays `sfxMessageOpen`. Opening another message while one is open just switches.
- Close: clears the highlight, plays `sfxMessageClose` only when `Sender <> nil` (user close: close icon, same icon clicked, Delete button; not the internal close in `Message_Delete`), hides the panel.
- Delete: Delete button or `kfDeleteMsg` key; no-op when nothing open; right click needs no open message. Order of the stack: insertion order, items above shift down one cell.
- Esc closes an open message before anything else (R0 :21, K:3338-3345, not re-read).
- No pause, no modality, no auto-open, no timeout, no read state on the stack (R0 :23,51).
- Limit: list unbounded, 33 icons drawn (`MAX_VISIBLE_MSGS` = 32, K:1149); extras exist without an icon.

**Sounds** (`TKMSoundEffectOriginal` order, `src/res/KM_ResSound.pas:40-43`; ordinals counted by our director: `kCantPlace` = 30, so Open 31, Close 32, Notice 33; our code already uses 33 at `src/game/src/sound_director.cpp:19`)

| Event | Sound | Ordinal | Gain |
|---|---|---|---|
| New message | `sfxMessageNotice` | 33 | 4 (100 ms limiter, R0 :18) |
| Open | `sfxMessageOpen` | 31 | default 1 |
| User close, Delete | `sfxMessageClose` | 32 | default 1 |

**LIBX text id to string.** Mission libx is `<mapfolder>/<map>.<lang>.libx` (e.g. `D:\Gry\KaM Remake Beta r16397\Campaigns\The Shattered Kingdom\TSK04\TSK04.eng.libx`, line `0:Thou hast made good progress, ...`). Script `<$k>` = mission libx index k; chain: chosen language, its fallback, English (`data::languageChain`, kept in `UiLanguage::languageChain`, `src/game/src/game_ui.hpp:44`). R0 :53 for the markup. Our events store the index only (`MessageLogEntry::text`, `src/sim/include/kr/sim/event_state.hpp:56-61`).

## Part 2. Code map (verbatim)

**World events and log** (`src/sim/include/kr/sim/world_event.hpp:254-262`, `event_state.hpp:56-61`, `world.hpp:212`)

```cpp
    struct MissionMessage {
        std::uint8_t hand = 0;
        std::uint16_t text = 0;
    };
    struct MessageLogEntry { std::uint32_t tick = 0; std::uint16_t text = 0; };
    [[nodiscard]] std::span<const MessageLogEntry> messageLog(std::uint8_t hand) const noexcept;
```

**Template: how the match screen reads events each tick** (`src/game/src/match_screen.cpp:362-381`)

```cpp
    void MatchScreen::phaseEvents() {
        m_input.onEvents(m_session.world(), m_session.frameEvents());
        const std::vector<sim::Command> issued = m_session.takeIssued();
        if (m_sound != nullptr) { // a paused frame holds no events
            m_sound->onOrders(issued, m_session.world());
            m_sound->onFrame(m_session.frameEvents(), m_session.frameEventTicks(), m_session.world(),
                             m_input.localHand(), m_input.camera().centreX, m_input.camera().centreY);
            ...
                m_sound->playAlert(kind, m_session.world().tickCount());
        }
        m_input.afterTicks(m_session, m_ui ? &m_ui->panel() : nullptr);
```

Per-frame UI feed (the goal rows path; E3 stack and window feed goes beside it) (`match_screen.cpp:182-198`):

```cpp
        if (m_ui != nullptr) {
            const platform::FramebufferSize size{framebuffer.width * 100 / m_uiScale, framebuffer.height * 100 / m_uiScale};
            m_ui->panel().setMatchInfo(m_mapName, m_session.world().tickCount());
            m_ui->panel().setGoalRows(
                describeGoals(m_session.world(), m_input.localHand(), m_ui->panel().texts()),
                describeGoalsBanner(m_session.world(), m_input.localHand(), m_ui->panel().texts()));
            m_ui->panel().showPause(paused(PauseSource::Key), blocksInput(), size.width, size.height);
```

Esc handling today (`match_screen.cpp:170-176`): `Esc` goes to `backMenuPage()` only when `!m_input.buildOpen() && !m_input.joining()`; the open message must close first (new branch before it).

**Sound director today** (`sound_director.cpp:348-363`, `.hpp:83-91`)

```cpp
    void SoundDirector::playMessageNotice() {
        ...
        if (!m_effects[kMessageNotice] || (m_lastNoticeMs && !audio::admitNotice(*m_lastNoticeMs, nowMs))) { return; }
        m_lastNoticeMs = nowMs;
        m_audio.playSound(*m_effects[kMessageNotice], 2.0F);
    }
    void SoundDirector::playUi(std::size_t ordinal, float gain) {
        if (ordinal < m_effects.size() && m_effects[ordinal]) { m_audio.playSound(*m_effects[ordinal], gain); }
    }
```

Loaded ordinals are listed in the constructor (`sound_director.cpp:71-78`: `kTreeDown, kHouseDestroy, kMessageNotice, kPlaceMarker, kClick, kCantPlace`, melee, projectile tables): 31 and 32 are not loaded yet. The house-notice call site: `sound_director.cpp:505-511` (`HouseUnstaffed`, `HouseExhausted`, `WareOrderCompleted`, gated on `e.owner == localHand` and not Lost); `MissionMessage` has no branch.

**Audio API** (`src/audio/include/kr/audio/audio.hpp:79-82`): `void playSound(SoundId sound, float gain = 1.0F);` with "`gain` above 1 is allowed; the final level is clamped to 1". So no `audio` overload is needed: gain 4 already goes through `playSound`. The only missing piece is the director parameter (`playMessageNotice(float gain)` or a new `onMissionMessage`), which also keeps the 100 ms limiter. Per `a10-map.md` section 5 question 3, `kMaxGain` clamping is the open item (gain 2 and 4 both end at 1 until tuned).

**Widgets available** (`src/ui/include/kr/ui/widgets.hpp`)

- `FontId` includes `Antiqua` (`:43`): `enum class FontId : std::uint8_t { Outline, Grey, Metal, Game, Mini, Antiqua, Count };`
- `ControlKind`: `Panel, Image, Button, Bevel, Label, ...` (`:79-94`); `Control` fields `sprite`, `interactive` ("Image: clickable, and lit by +0.4 under the pointer", `:134`), `anchors` (`:129`), `wrap`, `align`, `font`, `textColor`, `hint`, `flat`, `background` (`:106-167`). Mouse events: `UiClick{control, button, modifiers}` (`:170-174`), so a right click is `button == platform::MouseButton::Right`.
- `Anchors{left, top, right, bottom}` (`:96-101`); `UiTree::setModal`, `absoluteBox` (`:376`), `hovered()`.
- Window panels use a hidden `Panel` root with `showX(width, height)` per frame: `PanelUi::showHold(std::optional<bool>, width, height)` (`panel_ui.hpp:301`) and `showPause` (`:297`) are the pattern; `PanelUi::update(input, armyKeys)` returns `PanelUpdate` with `captured` (`:57-60`, the world must not see clicks over a control); `takeClickSound()` (`:411`) is how button sounds reach the shell (`shell.cpp:306-308`).
- Button sprite style: `Control::background`, none means game panel stone GUI #402 (`widgets.hpp:121`); Remake `bsGame` mapping not read.

**LIBX loading today.** Mission libx is read only by the catalog (`src/content/src/campaign_catalog.cpp:22-31`):

```cpp
        data::LocalizedTexts loadChain(const std::filesystem::path& folder, const std::string& stem,
                                       std::span<const std::string> languageChain) {
            ...
            for (const std::string& code : languageChain) {
                data::LibxReadResult libx = data::readLibx(folder / (stem + "." + code + ".libx"));
                if (libx.ok()) { libraries.push_back(std::move(libx.library)); }
```

and the same loop in `map_catalog.cpp:64-71`. `LocalizedTexts::text(id)` (`localized_texts.hpp`, `.cpp:46`) walks the chain. Nothing loads a mission's libx for a running match: `MatchSetup` has `mapName` only (`match_assembly.hpp:21-29`), `MatchRequest::mapPath` (`match_request.hpp:17`) is not kept in the match. Events file lookup is `original_map.cpp:85-104` (`<eventsDir>/<campaign folder>/<map>.events.json`).

**Save and load.** `SaveHeader` has `mapName` only, no path (`save_file.hpp:32-42`); `Shell::loadMatch` (`shell.cpp:650-674`) restores world, camera and controllers and calls `enterMatch` with `m_saveTemplate->header.mapName`; the world's `EventState` (events, logs) is saved and hashed in full (`event_state.hpp:63-66`). View state (open index, deletions) is not in any save.

## Design findings

1. No `audio` change: `Audio::playSound(id, gain)` takes gain above 1 (`audio.hpp:81`); the slice only adds a gain parameter to `SoundDirector::playMessageNotice` and loads ordinals 31 and 32 (Open, Close) in the constructor. The roadmap row "audio gain overload" can shrink to `game`.
2. Feed the stack from `World::messageLog(localHand)`, not from events: the view keeps `shownCount` and an index list; each frame compare `log.size()` with the processed count, add icons and play the horn (gain 4, via the director) only for entries delivered this frame. After a load nothing plays (frame events empty), which matches Remake (stack saved with the UI, no horn on load).
3. Deletion and open state are view state: after a load every deleted message returns (the log is the full record). Remake saves its stack. Options: accept this (rare), or put a per-hand "deleted" count/bitmap in the save session (`SaveSession`, `save_file.hpp:44`). Needs the orchestrator's decision; recommendation: accept for E3 and log in `deviations.md`.
4. A Lost hand still gets script messages (E2 contract), Remake the same (`ShowMsg` has no Lost check); the director's house-notice gate on Lost must not be copied to the script branch.
5. The mission libx must be found for a running and a loaded match: carry the mission libx folder or stem in `MatchSetup` and in the save header (or resolve from `mapName` through the catalog). Without a path nothing resolves after load. Text resolved at display time via `LocalizedTexts::text(id)` over the chain from `UiLanguage::languageChain`; a second `data::LocalizedTexts` (mission) in `GameUi`/`PanelUi` is the shape.
6. Widgets: stack icons are `Image` controls with `interactive = true` (+0.4 lift, matches `HighlightOnMouseOver`), anchored left + bottom; window is a root `Panel` plus an `Image` (sprite 409), a wrapping `Label` (`FontId::Antiqua`), a `Button` (Delete, `bsGame` look) and an `Image` 52 with `interactive`. Both live outside the side-panel tree area (x >= 224), so `PanelUpdate::captured` must include their boxes.
7. Esc: closes the open message before `backMenuPage()` (`match_screen.cpp:170`); sounds for open, close, Delete go through the director, not `takeClickSound` (Delete has `MakesSound := False`).
8. Stack cell offsets: R0 says the log icon takes the bottom cell once shown; K:1152 shows none in the formula. E3 has no log icon, so cell 0 sits at `H - 48`.

## Unresolved widget properties

- Sprite sizes of GUI.rxx 409, 491, 52 (binary): the 409 image box is 600 x 500 over a 190-high panel; actual sprite height unknown.
- Label text colour (TKMLabel default) and exact text rect clipping not read; assumed white.
- `bsGame` button background and bevel mapping to our `Button` (stone #402?) not read.
- Esc and `kfDeleteMsg` code lines (K:3338-3345, 3169-3170) cited from R0, not re-read.
- Hint texts for stack icons: none found; whether the `Close` hint TX 173 shows in our hint bar.
- Whether the stack icon hover lift (+0.4) equals Remake's `HighlightOnMouseOver` value.
