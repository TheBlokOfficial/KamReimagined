# Halt overlay map: one shared view for every state that halts or blocks the game view

Pinned: `main` at `76c83ff0` (clean tree). Read-only recon. Tags: **O** observable, **I** internal. 8.2c plan:
[8.2c-map.md](8.2c-map.md). W x H = window size in UI pixels; `kPanelWidth` = 224 (`src/game/include/kr/game/panel_layout.hpp:15`).

## 1. Inventory (what exists)

| # | State | Where | Dimmed area | Alpha / colour | Banner / text | Font | Blocks input |
|---|---|---|---|---|---|---|---|
| A | P pause (Key source) | `src/ui/src/pause_overlay.cpp:36-43`, `panel_ui.cpp:487-490` | game view only, x >= 224 | 0.27, black, no edge | sprite 556 centred, lifted 40 px; title at H/2, hint at H/2+20 | Antiqua title (TX 181), Grey hint (TX 338) | no: `blocksInput(Key)` is false, so no modal, the game stays usable under it |
| B | Victory/defeat "hold" popup (Hold source) | `panel_ui.cpp:176-188`, `:430-445` | nothing (no bevel in `m_holdRoot`) | none | 200x200 panel centred; banner 556 in it; title at y+50 (TX 328/331), two game buttons at y+100 and y+140 | Outline | yes: `setModal(m_holdRoot)` |
| C | Results screen (Won/Lost/Canceled/Playing) | `panel_ui.cpp:189-241`, `:261-377` | whole window, but opaque: stone wall tiles fill it; a 0.625 dim only over the picture box | `kResultsDimAlpha = 0.625` (`panel_ui.hpp:178`) | headline in the layout, chart, buttons | Metal | yes: `setModal(m_resultsRoot)` |
| D | Settings form (opened from the Esc menu) | `panel_ui.cpp:447-485` | whole window (bevel +-5000 px) | default Control alpha 0.4 (`widgets.hpp:164-165`), edge 0.75 default (not zeroed) | parchment form centred | Outline | yes: `setModal(m_settingsRoot)` |
| E | Esc / Menu tab (Menu, Quit, Goals, Load, Save pages) | `panel_ui.cpp:53-119`, `:492-542`; Esc `match_screen.cpp:374-380` | none: pages live inside the 224 px side panel | - | quit question TX 113, buttons TX 114/115 in the panel | Outline | no, the game keeps running; only the page is in the panel |
| F | Waiting for players (planned 8.2c) | `8.2c-map.md` table, rows 2-13 | Remake: whole window; plan: as A | Remake 0.4; plan 0.27 | banner 160 px above centre, TX 577, Quit + confirm | Outline | Remake: all but sidestack and messages; plan: modal |

No other dim or modal exists in the match UI (grep of `addBevel`/`setModal` in `src/game/src/panel_ui.cpp`: lines 89, 196, 376, 444, 451, 484 and the pause overlay).

## 2. Excerpts

P pause, the only existing dim helper (`src/ui/src/pause_overlay.cpp:10-52`):

```cpp
constexpr int kBannerSprite = 556;
constexpr int kBannerLift = 40;
constexpr int kLineHeight = 20;
constexpr float kDimAlpha = 0.27F;
...
overlay.dim = tree.addBevel({}, overlay.root);
dim.backAlpha = kDimAlpha;
dim.edgeAlpha = 0.0F; // no frame: the dim is a tint, not a widget
overlay.banner = tree.addImage({}, tree.gui(kBannerSprite), overlay.root);
overlay.title = tree.addLabel({}, std::move(title), FontId::Antiqua, overlay.root, TextAlign::Center);
overlay.hint = tree.addLabel({}, std::move(hint), FontId::Grey, overlay.root, TextAlign::Center);
...
tree.control(overlay.dim).box = {dimLeft, 0, std::max(width - dimLeft, 0), height};
tree.control(overlay.banner).box = {0, -kBannerLift, width, height};
tree.control(overlay.title).box = {0, height / 2, width, kLineHeight};
if (shown && blocking) { tree.setModal(overlay.root); } else if (tree.modal() == overlay.root) { tree.clearModal(); }
```

Note the banner box is the whole window (centred on W/2, so the banner is centred over the whole window, not over the
dimmed game view); it is centred at H/2 - 40.

Header comment of the type (`src/ui/include/kr/ui/pause_overlay.hpp:9-12`): "Shown alone it takes no input ... Shown
blocking it adds the dim over the whole window and becomes the tree's modal ... The dim tints only the game view, from
`dimLeft` rightwards, and shows with the overlay either way." (The comment says "dim over the whole window" for blocking, but the code
dims from `dimLeft` in both cases; the comment is stale.)

The pause is driven by (`match_screen.cpp:434-441`):

```cpp
m_ui->panel().showPause(paused(PauseSource::Key), blocksInput(), size.width, size.height);
// After showPause: the popup takes the modal from the pause overlay.
std::optional<bool> won;
if (paused(PauseSource::Hold)) { won = m_session.matchOutcome() == sim::HandOutcome::Won; }
m_ui->panel().showHold(won, size.width, size.height);
```

So `showPauseOverlay(shown = paused(Key))`: the banner exists only for the Key source. Hold and Results never show the
pause overlay. `PauseSource { Key, Hold, Results, Count }` (`src/host/include/kr/host/host.hpp:19`);
`blocksInput(source)` is `source != Key` (`match_screen.hpp:120-121`).

Hold popup (victory/defeat): `panel_ui.cpp:178-188`: panel with banner 556 (200x200, anchors off), `m_holdTitle`
(Outline, centre, y 50, h 20), two `addGameButton` at y 100 and 140 (`panel_ui.hpp:119-126`, texts 328/331 + 1, + 2).
`showHold` places the panel at `((W-200)/2, (H-200)/2)` (`:439-440`) and `setModal(m_holdRoot)` (`:444`). **Victory/defeat does
not dim anything**: the game view stays at full brightness behind the popup. It also uses a different geometry from A:
banner centred in a 200x200 box at the window centre (centre at H/2, not H/2 - 40), title at H/2 - 50, buttons below.

Results (C): `m_resultsDim` only covers `layout` (`:282`), the `kResultsWidth x kResultsHeight` picture box, over an
opaque wall that tiles the entire window (`:283-288`). It is a full-screen replacement of the game view, not a halt
overlay; keep it out of the shared overlay (it is the "leave the match" page, same family as the main-menu screens).

Settings (D): `m_tree.addBevel({-5000, -5000, 10000, 10000}, m_settingsRoot)` (`panel_ui.cpp:451-453`), alpha not set, so the
control default 0.4 / edge 0.75 (`widgets.hpp:164-165`) applies. Whole window including the sidebar. It is Remake's modal
form look (menu-originated), also a dim of its own (0.4, not 0.27).

Modal semantics (`src/ui/include/kr/ui/widgets.hpp:615-619`): "While it is set and shown, only its subtree is hit-tested,
the pointer is captured over the whole window". The message icons are created before the pause (`panel_ui.cpp:160-175` then
`:176`), so they draw below it, and a modal captures them too. Today icons are blocked by B, C, D and by a blocking A
(never reached: Key is non-blocking, so icons stay usable under the P pause).

Esc handling: `match_screen.cpp:374-380` Esc calls `backMenuPage()`, nothing halts. `p` toggles Key unless Hold or Results
is set (`:382-385`). The match is paused by the simulation clock (`PauseSource`), independent of the view.

## 3. Differences the owner would see (A vs the others)

| Property | A pause | B victory/defeat | D settings | F plan |
|---|---|---|---|---|
| Dim | 0.27, game view | none | 0.4, whole window | 0.27 (A) |
| Banner centre | H/2 - 40 | H/2 | none | H/2 - 160 |
| Banner centred over | whole window width | 200 px box at window centre | - | whole window |
| Text | Antiqua title + grey hint | Outline title + buttons | - | Outline label + buttons |
| Blocks pointer | no | yes (modal) | yes | yes |
| Pauses game | yes (Key) | yes (Hold) | no pause source (not read) | no (sim waits) |

Unverified: whether Settings pauses the simulation (not read); the owner's remark that the pause "does not block" matches
`blocksInput(Key) == false`.

## 4. Proposal

### (a) The shared component

One type in `src/ui` (it already holds `PauseOverlay`; `ui` may depend on core, platform, data, render only, and
this component needs only `UiTree`, so it fits; `game` owns the game-specific texts and the Quit/Hold logic):

```
struct HaltOverlay { root, dim, banner, title, hint, ControlId buttons[kMaxButtons]; }
struct HaltStyle  { bool dim = true; bool blockPointer; float bannerLift = 40; FontId titleFont = Outline; }
addHaltOverlay(tree, HaltStyle) ; placeHaltOverlay(tree, overlay, w, h, dimLeft) ;
showHaltOverlay(tree, overlay, shown, titleText, hintText, buttonTexts[])
```

Fixed by the component, not by the caller (the consistency the owner wants): dim 0.27, black, no edge, from `dimLeft`
(the side panel stays bright); banner 556 at one lift; title/hint placement; buttons under the text at one step. The
caller supplies: title text, optional hint, 0-3 button captions, whether the pointer is blocked (modal). Recommendation
for blocking: **yes by default for every halt state that has buttons** (Hold, Waiting); the P pause stays non-blocking
because its owner design says the game stays usable under it, so `blockPointer` remains a parameter, with the message
icons rule below. The icons: put the overlay root before the icon panels in tree order and set the modal only on a
sub-root that excludes them is not possible today (modal captures the whole window), so either accept blocking them in all
halt states (8.2c Q3 already accepted this) or add a `modalPassThrough` list to `UiTree` (~30 lines, ui tests). Recommendation: block them
in the halt states with buttons, leave them open in the P pause (it never takes the modal); do the pass-through only if the
owner asks after the in-game check.

Banner placement decision for the owner (one value for all): the 40 px lift of the pause, or the 160 px of the 8.2c plan
(Remake's NetWait). Hold has no lift today. Suggest 40 for the pause-like states (title and hint under the banner) and
let a button column start below the title, and make the 160 px only the waiting overlay if the owner wants it; the
component takes `bannerLift` as one style value so that stays one number to change.

Migration set:
1. P pause: becomes `HaltStyle{pointer not blocked}` with title 181 and hint 338: same pixels as today.
2. Victory/defeat Hold popup (B): moves onto it with two buttons; gets the 0.27 dim over the game view (the
   owner's open question) as one flag (`HaltStyle::dim`) so it can be switched off in one place; no new graphics.
3. Waiting overlay (F, 8.2c): built on it, with the Quit/confirm sub-page inside the component's button area.
4. Not migrated: the Results screen (full-window replacement), the Settings form (menu modal, own parchment; its bevel could
   take the same dim constant but it covers the sidebar, a separate decision), the Esc menu pages (inside the side panel, no halt).

### (b) Slice cut (each keeps `main` green)

| Slice | Content | Read | Write |
|---|---|---|---|
| 8.2c0 | Extract `HaltOverlay` from `pause_overlay.*` (rename/generalise, keep `PauseOverlay` callers via the new API), move the P pause onto it, move the Hold popup onto it (dim flag on, banner and buttons by the component), fix the stale header comment; `panel_ui.cpp` Hold block removed | ~450: `pause_overlay.*` 85, `panel_ui.cpp:40-200, 425-445, 880-935`, `panel_ui.hpp` constants ~60, `match_screen.cpp:425-460`, `widgets.hpp` modal ~30, `panel_ui_test.cpp` ~100 | ~160 (ui ~90, game ~50 net after deletions, 1 small test that Hold's two buttons still raise their choices once) |
| 8.2c | As in `8.2c-map.md` but the panel part shrinks: waiting = one more user of the component (texts 577/612/336/614, Quit + confirm page), counter and gating as planned | 8.2c-map section 5 minus ~120 | ~210 instead of ~250 |
| later, owner-driven | Settings form dim constant; pass-through of the message icons; results screen untouched | - | - |

Parallel slice 8.2b touches only sim and `GameSession::enqueue`, and 8.2c0 touches `ui` and `panel_ui`/`match_screen` (draw
and input only, no `game_session`), so 8.2c0 can run alongside 8.2b without conflict; 8.2c needs both (it edits
`game_session.hpp/.cpp`), so it follows 8.2b. Deviation entry #59 (Polish, orchestrator writes) should be updated to
say the 0.27 dim now applies to the victory/defeat popup and the waiting overlay too (if the owner keeps it).

## 4b. Remake's numbers (r16397 reference, `src/gui/KM_InterfaceGamePlay.pas`, read only)

`Panel_Main` is the whole window; every `TKMBevel` has the default back alpha 0.4 and edge 0.75 (`KM_ControlsBase.pas:17-18`,
per 8.2c-map; the only `BackAlpha`/`EdgeAlpha` override in this file is the message log, `:1317-1318`, so none of the three below is changed).

| State | Lines | Dimmed | Alpha | Banner / text | Fonts | Tag |
|---|---|---|---|---|---|---|
| P pause | `:1015-1026` | whole window incl. sidebar (bevel -1,-1, W+2 x H+2) | 0.4 | sprite 556 at (W/2, H/2-40); title H/2, hint H/2+20 | Antiqua, Grey | Observable |
| Victory/defeat, single player (`Panel_PlayMore`) | `:1048-1066`, `:2605` | whole window (bevel W+2 x H+2) | 0.4 | 200x200 panel centred; sprite 556 at panel (100,40) = (W/2, H/2-60); label at (100,80) = H/2-20; buttons at y 100 and 140 = H/2, H/2+40 | Outline, bsGame | Observable |
| Victory/defeat, multiplayer (`Panel_MPPlayMore`) | `:1072-1085`, `:2631` | only a 400x200 box in the centre (bevel on that panel, with its 0.75 edge), game stays bright around it | 0.4 | sprite at box (200,40); label (200,80); buttons (100,100), (100,140) | Outline, bsGame | Observable |
| Waiting for players | 8.2c-map rows 1-13 (`:1090-1117`) | whole window | 0.4 | sprite at H/2-160, label H/2-123 | Outline | Observable |

"Must be created last, so that all controls behind are blocked" (`:899`): the single-player victory/defeat panel blocks the
pointer over the whole window including the sidebar (Internal). The owner's memory is partly right: our port keeps the single-player
popup geometry (200x200, same sprite, buttons) but drops the whole-window 0.4 dim, and in Remake the multiplayer popup dims only
its own box. So "no dim" in our port is a port difference for the single-player case; which of the two Remake variants applies to
a given match is chosen by the mode (not traced here; `ShowPlayMore` vs `ShowMPPlayMore` callers not read).

Side by side with ours: pause 0.27 game view only (ours) vs 0.4 whole window (Remake; deviation #59 is deliberate); victory/defeat none (ours) vs 0.4
whole window (Remake SP); banner centre H/2-40 (pause, both), H/2-60 (Remake SP popup) vs H/2 (ours), H/2-160 (waiting). Remake's
own four states are thus not mutually consistent either; the shared component chooses one set.

## 5. Open questions

- Q1: does victory/defeat dim? Ours: no. Remake single player: yes, 0.4 whole window (section 4b), so our port omitted it. Recommendation: yes, with the pause's 0.27 for consistency; one flag turns it off.
- Q2: banner lift 40 (pause) vs 160 (8.2c, Remake). Recommendation: one shared lift of 40 for pause-like states; ask the owner after the in-game check.
- Q3: message icons under halt states with buttons: blocked (default) vs passed through. Recommendation: blocked; pass-through only on request.
- Not verified: whether the Settings modal pauses the sim; which mode shows the SP vs the MP victory popup in Remake.
