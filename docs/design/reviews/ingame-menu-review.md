# Review: in-game menu and pause

Design review of [ingame-menu.md](../ingame-menu.md) (uncommitted draft) against
[gui-ingame-menu.md](../../research/kam-remake/gui-ingame-menu.md), [main-menu.md](../main-menu.md),
[ADR-0024](../../decisions/0024-main-menu.md), the parallel [mission-goals-end.md](../mission-goals-end.md) and the code
on `feat/menu-own-texts` (working tree of 2026-11-30).

**Verdict: approve with fixes.** The Observable part follows the research row by row (menu page layout, Quit page,
Save/Load sidebar pages, no pause behind the menu, overlay, blocked keys, speed kept apart from pause, Esc order,
hotkey block in text fields as Remake's changelog fix). The Internal choices are sound in direction: pause outside
`sim`, pages in `menu`, `Transition` reuse, synchronous save. Four claims about the existing code are wrong or
incomplete and would produce visible bugs (findings 1-4), and the note disagrees with mission-goals-end.md on Quit
and on how the two pauses combine (5, 6). The rest are smaller corrections.

## Classification

"What the player sees" holds only Observable rows, each traceable to the research; "Technical design" holds only
Internal choices. Two internal choices leak into visible behaviour and are not named as such: the loading page shown
for one frame on an in-match load (finding 12) and the full-window Settings panel instead of Remake's 600x510 form
(finding 11). Synchronous save is a frame hitch at most; autosave already does the same, so it is not a visible change.

## Findings (ranked)

1. **[major] Pause re-delivers the last frame's events every paused frame.** `GameSession::advance` is the only place
   that clears `m_frameEvents` (`src/game/src/game_session.cpp:45`), and `phaseEvents` reads them every frame
   (`src/game/src/match_screen.cpp:181-185`). If `phaseSimulation` skips `advance` while paused (note lines 54-55),
   the events of the last ticked frame are handed to `GameInput::onEvents` on every paused frame: `followSplit` re-runs
   (`game_input.cpp:156-158`), and the audio slice and the hold popup of mission-goals-end (which reacts to
   `HandWon`/`HandLost`) would replay the jingle or re-open the popup each frame. Fix: while paused call
   `m_session.advance(0, m_speed, ...)` (zero elapsed gives zero ticks, clears the events and keeps the accumulator
   and alpha, `fixed_step_loop.cpp:23-41`), or add `GameSession::idleFrame()` that only clears the events; state it in
   the note's pause paragraph.

2. **[major] In-match Settings: the shell does not "already read its values back".** The settings live in the menu's
   `OptionsPage` copies; `Shell::saveSettings` overwrites `m_settings` from `m_menu` (`shell.cpp:134-143`) and
   `menuFrame` re-applies `m_menu->display()` every menu frame (`shell.cpp:245`). A second `OptionsPage` in the match
   that writes into a `data::Settings&` loses its changes at the next `saveSettings` (also called by `startMatch` and
   `loadMatch`, `shell.cpp:330,415`) and its window mode/VSync is reverted on return to the menu. Two rows also cannot
   "apply at once" today: scroll speed is copied into `GameInput::Options` at `enterMatch` (`shell.cpp:451-455`) and
   the autosave callback is chosen once at `enterMatch` (`shell.cpp:467-471`). Fix: name one owner of the settings
   values (recommended: the shell's `m_settings`, with `Menu` reading it on show and `OptionsPage` constructed from it
   and writing back through the shell; or the in-match page writes back into the menu via a `Menu::setSettings`), add
   `GameInput::setScrollSpeed`, and make the autosave decision a per-tick read of the gameplay setting rather than a
   callback chosen at construction. Re-estimate G6 (likely ~250).

3. **[major] Load from a running match: the existing `LoadSave` path does not cover it.** In `runLoop` the `LoadSave`
   case calls `m_menu->showLoading()` and sets `m_pendingLoad` (`shell.cpp:224-228`), but while `m_match` exists
   `currentFrame` runs the match, not the menu (`shell.cpp:157-158`), so the loading page is never drawn; `m_menu` is
   null for a match started from the command line (dereference); and `enterMatch` then replaces `m_match` without
   `m_ui->resetPanel()`, cursor release or title reset, which only `endMatch` does (`shell.cpp:317-327`). Fix: the note
   should say the `LoadSave` case, when `m_match` is set, first does `endMatch` minus `onMatchEnded` (a
   `endMatch(bool notifyMenu)` or a `closeMatch()` helper shared by both), opens the menu if absent, then
   `showLoading` and `m_pendingLoad` as today; the failure then goes to `showError` as written.

4. **[major] Cross-note conflict on Quit.** This note: Quit Mission yes ends with `EndMatch(Quit)` and shows the Single
   Player page (lines 21-22). mission-goals-end.md: Quit opens the results screen "Mission canceled" (line 15), with
   Restart, and its slice G3 says "Quit from Esc opens Mission canceled" (line 59), while this note makes Esc do
   nothing. Remake: Quit sets `grCancel` and shows the results page first (research section 1). Fix: here, say that
   Yes enters the match screen's results flow when mission-goals G3 exists (an internal `MatchScreen` state, not a
   `Transition`), and `EndMatch(Quit)` only until then; in mission-goals-end.md G3 replace "Quit from Esc" with "Quit
   page Yes". Whichever slice lands second does the wiring; name it.

5. **[major] Two pause sources share one gate without a rule.** mission-goals-end.md pauses the match for the hold
   popup and the results screen "as the pause design already does" (line 31). With a single `m_paused` bool, P during
   the hold popup would unpause behind it, and Continue would clear a pause the player set. Fix: make the gate a set
   of reasons (`Player`, `Hold`/results), step only when empty; P toggles only `Player` and is ignored while a hold
   popup or results screen is open (both are modal and own the input); the overlay shows only for `Player`. One
   sentence in each note.

6. **[minor] Hotkey block in the wrong place.** The note puts the text-focus check in `GameInput` (line 88), but Esc,
   F5-F8 and the new P are read in `MatchScreen::phaseInput` (`match_screen.cpp:130-145`). Fix: the focus check (and
   the paused check for speed keys) goes in `phaseInput` before those reads too; G2 and G3 file lists include
   `match_screen*`.

7. **[minor] Pause omits an Observable row.** Remake releases held scroll keys and any troop-direction drag on pause
   (research section 2, `IG:2571-2572`). Fix: add to the pause paragraph and to G2: on pausing, cancel the march drag
   (`m_input.march()`) and clear held scroll state.

8. **[minor] Pause and multiplayer/replays: right choice, sharpen the wording.** Pause changes no state, so keeping it
   out of the command log and the hash is correct, and replays need nothing (the log is keyed by tick; a replay
   viewer has its own pause). In lockstep MP, pause must not be a `sim::Command` either: it is a session/lockstep
   control message "stop after tick T" agreed by all peers, gated at the same point where lockstep already waits for
   peers' input. Speed is the same case (Remake makes it an MP command, research `G:1930-1933`). Fix: replace "a
   multiplayer pause would need a command" with that, and put the gate as one "may step" predicate (finding 5) that the
   lockstep layer can later feed; nothing else needs to change now.

9. **[minor] Tests.** "A scenario that pauses for N frames" cannot be written: scenario files are tick-keyed sim
   commands (ADR-0017) and pause is a frame concept; it would also be true by construction. "Save then load, same hash,
   with a pending command" is already the M13/M12 test. Fix: drop both; test instead the `SaveAs` file name and that
   `session.lastSaveName` round-trips (`save_file.cpp:133,169`), name validation, `SaveCatalog` status, edit control.

10. **[minor] Save availability and reserved names.** `m_saveTemplate` is empty for `--map`/`--scenario` matches and
    without a fingerprint (`shell.hpp:102-105`); the note does not say what Save does then. A player save named
    `autosave` or `autosave03` is renamed or deleted by the next rotation (`autosave.cpp:34-43`). Fix: Save button
    disabled without a template; either reject the `autosave` stems in name validation or accept and state it
    (Remake behaviour unverified). Also say whether an in-match save updates `settings.menu.lastSave` (the main Load
    page selects "the last loaded or saved file", main-menu.md).

11. **[minor] Settings form shape is a visible choice.** Remake shows a 600x510 yellow form titled "Game Settings"
    (TX 1531, research section 1); the note puts `OptionsPage` (laid out for the 1024 page) in a full-window panel.
    Fix: state the form size and title; if it differs from Remake, list it under #52 or a new deviation.

12. **[minor] Loading page on in-match load.** Remake shows no loading page in this path (research section 3, item 4,
    unverified). Fix: say the menu's loading page appears for one frame and that it is a deliberate, unverified
    difference.

13. **[minor] Wrong sort claim.** "newest-first order move out of `LoadPage`" (line 65): `LoadPage` sorts by name until a
    header is clicked (`load_page.hpp:18-19`, `load_page.cpp:118-133`). Fix: name the sidebar list's order (Remake's
    in-match list has no sort; by name is the natural match) and move only the scan and status check.

14. **[minor] Accepted deviation #57 not reflected.** Goals visible in game "in the pause menu or on the panel" is
    accepted (deviations.md #57). Fix: one sentence on where it will slot (the free area under Map, where the music
    row goes, or a separate tab), so the page layout of G1 leaves room.

15. **[minor] Autosave at game end is assigned to this note but absent.** mission-goals-end.md Q3 puts it "with the
    autosave option in the pause slice". Fix: either a line in G5/G6 here or move it back to mission-goals G6.

16. **[minor] Slice G3 is invisible on its own.** The edit control has no user until G5, against the contract's
    "each later slice stays visible". Fix: G3 = edit control plus the Save page with list, edit and Save via `SaveAs`
    (no overwrite check); G5 = overwrite check, validation, last save name. Order G4 (load) before it is fine. The
    shared-atlas check in G1 can go: the menu is built from the match panel tree's `UiAssets` and drawn with the same
    renderer (`shell.cpp:174,276`, `game_ui.hpp:78-81`); only sprite 556's atlas stays to verify.

## Open questions

1. Esc with nothing to close: agree, nothing. Requires the mission-goals-end fix in finding 4.
2. Quit and load confirmation: agree, keep Remake's (one quit question, no load confirmation).
3. Pause while the menu is open: agree, no pause.
4. Pause on focus loss: agree, none in phase 4; a deviation with a setting only on request.
5. Save feedback: agree, none.
6. Restart: agree, not in the menu; it is reachable after Quit through the results screen (mission-goals-end), as in
   Remake.
7. Pause key rebinding: agree, P fixed until the controls row.
