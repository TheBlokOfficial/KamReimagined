# Session 173 handover: stabilisation fixes

Goal set by the owner: a stable game with no known bugs before phases 7-12; phase 7 waits. The owner keeps adding
reports; each gets research first, then a fix slice.

**Start with.** (1) Run the real-mission tests with `KR_KAM_REMAKE_DIR` set to the game install (TSK01 case near
`tests/**/original_map_test.cpp:920`, campaign hashes): B-037 (merged) changes mission start state by design and those
tests were skipped. Then a full quick suite on `main` (B-075 merged after the last full run). (2) Small doc
updates: `docs/backlog.md` gets "script messages missing from the message log" (phase 12) and the remaining B-031
parts (town hall page with max gold, market trade lock: sim features needing a design) and order-row wheel/hold;
`docs/design/deviations.md` gets the live voice-language switch (owner-approved, Remake needs a restart) and the
owner's direction for own maps: multi-layer terrain (a base layer such as grass under a stone layer that shrinks).
(3) Queue P0-P8 (P0 first: the settings scroll is still oversized against Remake; small, research the sprite size first) in `docs/status.md` (P8, window fullscreen transitions, still needs research), then K1.

**Owner decisions taken.** In-game settings: Key-bindings button left out, unsupported rows stay greyed (they mark
missing features). UI scale: sharp bilinear plus Auto and presets 1-2 in 0.25 steps (owner plays at 1x on 4K).
Speech: voice follows text language, all 9 locales in the ZIP, live switch if clean.

**Open decisions.** P7 stone mining: (a) Remake falls back to grass under random sand/dirt/snow variants; recommend not
copying the quirk; (b) whether to fix the map's imported editor terrain types at import (ADR-0004) — measure on the
owner's map first. Ask before the P7 slice.

**Not checked in game yet** (owner): camera at map edges and minimap rectangle (B-064), no minimap over Options and
results (B-063), the in-game settings popup look against Remake (guiMain 18; fallback rxGui 409), wolves avoiding
fields (B-075). Unaudited scope: everything from `35e12fc3` to `main`.

Resume phrase: `stabilizacja`
