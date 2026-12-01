# Session 139: phase 4 closed (IG5, IG6, UI scale, sound fixes, risk audit)

**Done.** Everything below is merged to `main` and pushed. The quick suite passes on `main` (1183 of 1183), and the
full check passed on the last slice's worktree (1220 of 1220). The owner closed phase 4 without an in-game sign-off.

| Branch | What |
|---|---|
| `feat/ui-scale` | UI scale x1/x2/x3 (#16): `effectiveUiScale` clamps to keep a 1024x768 logical size, logical-size layout, scaled renderer pass and scissor, pointer divided by S, cursor upscaled, Options dropdown |
| `fix/audio-gain` | Per-sound gain above 1 as in Remake, only the final level clamped to 1; notice at gain 2; ×2 compensation for miniaudio's −6 dB mono centre |
| `fix/audio-plan-sounds` | `GameInput` UI sound queue drained by `MatchScreen`: placeMarker, click, cantPlace (gain 4) on plans and erase |
| `feat/menu-settings-owner` | IG6: shell `Settings` is the only copy, in-match Settings form (TX 1531, no language row), live apply, scroll speed pass-through, autosave read at call time |
| `feat/menu-save-rules` | IG5: `isValidSaveName`, Save page title, overwrite label and checkbox, Enter saves, preset from `lastSaveName`, `Menu::setLastSave` on in-match save and load |
| `fix/audit-parsers-p4`, `fix/audit-save-load`, `test/audit-p4-determinism` | Risk audit fixes: bounded `localHand`, WAV rate, duplicate own texts, one goal-condition list, `setChartPeriod` frozen after samples, byte compare after load, long determinism run with split, link, house commands and a queue at the save tick |

Also: 47 old agent worktrees and about 200 merged `worktree-agent-*` branches deleted; `tools/check.ps1` no longer
fails on a stale configure exit code in an existing build dir. Audit reports in `docs/design/reviews/phase4-audit-*.md`,
leftovers in the backlog. Audit marker moved to `627dc3c`.

**Decisions (orchestrator).** Effective scale clamped silently when the window is too small; the cursor scales with the
UI; UI scale is a dropdown in the Graphics column. The in-match form keeps all Options rows except language (#52). The
Save button caption is TX 343 "Save" (TX 112 is now the page title); Overwrite resets on every name change.

**UI scale revised after the owner's 4K check.** x2 was far too big and x3 never applied (2160/768 = 2), so
`fix/ui-scale-150` replaced the choices with Auto (default; Windows content scale ≥ 1.5 gives x1.5), x1 and x1.5.
x1.5 draws the UI at 2x nearest into an offscreen texture and composites it with linear filtering. The hardware cursor
stays 1x at x1.5, and the old 2x cursor path is dead code. A bevel blend over bare world may lose its effect at x1.5.

**Open.** Session notes older than 7 days were not archived. `shell.cpp` still copies `settings.menu` from
`Menu::memory()` (the route by which `lastSave` persists). Carried over: statistics tile overflow, goals page strings
in code, results sprite size, school ding phase, `kLockedSprite` twice, A10b notice gain.

**Next.** Owner fixes from the in-game check first, then the phase 5 design (AI ADR, declarative mission events,
difficulty, fog of war), following the contract's mechanic pipeline: research, design note, review, ADR, slice list.
