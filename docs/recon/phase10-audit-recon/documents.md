# Phase 10 close: document audit

Pinned to `2672b98a`, read on 2026-12-23. Nothing was built or run. "Checked" means read in code or documents;
"not checked" means the item's own text is taken as is.

## 1. Backlog review

55 items; the limit is about 40 ([documents.md](../../documents.md):36). How many reviews an item has survived cannot be
told from the files. Known: `docs/recon/backlog-triage-recon/triage.md` in git at `2672b98a` (2026-12-08) already covered B-002, 003, 027,
040, 043, 044, 052, 053, 058, 062, 068, 069; whether the phase 7-9 closes reviewed the list is not recorded. Under the
two-review rule these are the first deletion candidates.

Phase names: "10 close" = fix in Z1/Z2 or before 0.5.0; 11 generator; 12 AI; "cand." release candidate.
**G** marks editor, terrain or map format items cheap or sensible to settle before the generator.

Totals: **plan 18, keep 22, delete 15.** Deleting leaves 40, and planning leaves 22 in the backlog.

| Item | Verdict | G | Reason; code check |
|---|---|:---:|---|
| 001 woodcutter cutting point | delete | | owner says it may never come |
| 002 march stalls | keep | | open: `march_column_pass.json:34`, `march_mountain_detour.json:39` still `knownBug` |
| 119 order sound for ignored order | keep | | open: `sound_director.cpp:330-337` plays without asking whether the order is taken |
| 003 archers shoot on retreat | plan cand. | | visible in every skirmish; not reproduced, not checked |
| 084 group movement slices | keep | | owner deferred; `stormDelay` not renamed (`sim/unit.hpp:351`) |
| 085 actor model A1-A4 | delete | | large, nothing in 1.0 waits; comparison stays in git |
| 088 peacetime barrier | keep | | format idea recorded in `editor-generator.md:49-51`; lobby bar disabled |
| 007 minimap extras | delete | | cosmetic |
| 008 fog transition | keep | | owner's late choice; code not checked |
| 009 field fences | keep | | only link to `design/fences.md` |
| 086 HD movements | keep | | owner deferred |
| 087 smooth result graphs | delete | | cosmetic |
| 011 UI scale | keep | | deviation #16 |
| 012 brightness | delete | | nothing waits for it |
| 081 script messages in log | delete | | arrives with the mission scripts, already in B-065 |
| 080 wheel and repeat on order rows | keep | | comfort |
| 020 goal icons on Single Map | keep | | not checked |
| 023 minimap road owner colour | delete | | **done**: `minimap.cpp:395-397`, `sim/build_dig.cpp:100`, `build_field.cpp:258`; CHANGELOG line 27. Also fix deviation #66 (see section 3) |
| 099 black frame at start | plan cand. | | open: `application.cpp:353` shows the window before the loading screen runs |
| 106 sand/water against rock, tiling rock | plan 11 | G | generator will paint large rock; visual, not re-run |
| 107 closed location leaves roads, fields, levelled ground | plan 10 close | **G** | **partly obsolete**: the format stores road owners (`kr_map.cpp:67`), yet `dropDisabledHands` only clears the owner (`match_assembly.cpp:98-110`). Removing those roads needs no format change; fields have no owner (`original_map.hpp:184-190`), so fields still do. Correct the item's text |
| 109 closing window asks nothing | plan 10 close | | editor loses work; `editor.md:524` confirms |
| 110 terrain kinds offered | plan 10 close (owner talk) | **G** | the generator's kind set and transition graph depend on it |
| 111 side-panel flag ignores speed/pause | keep | | cosmetic |
| 112 24 players vs 12 lobby places, no AI settings | plan 12 | G | generator writes locations; limit is in `editor.md:369-370` |
| 113 `--map` gives human a computer place | plan 12 | | open: `match_assembly.cpp:343-351` |
| 114 `Custom` vertices on imported maps | keep | G | measure first; does not touch generated maps |
| 120 bucket fill | keep | G | not done: `mapdoc::Shape` is circle and square only (`editor.md:272`) |
| 121 lobby opens with map teams/colours | plan 10 close | **G** | a check only; `editor.md:359-361` claims it works |
| 108 stone nobody can reach | keep | G | recheck with generated mountains |
| 115 town hall hiring respects locks | plan cand. | | hiring does not exist; locks are stored and editable |
| 027 relabel cost of tree growth | plan 11 | **G** | measure before generated forests and large maps |
| 118 `kr.ps1 format -All` too long | plan 10 close | | open: `kr.ps1:84-86` passes all files at once |
| 040 phase 4 leftovers | delete | | display and sound nits since session 139; not re-checked |
| 043 three scenario cases | delete | | test wish since session 115 |
| 044 scenarios #11, #13-#20 | delete | | partly covered (`group_split`, `group_link`, `squad_head_on`, `march_obstacle`) |
| 051 unit state name | plan 12 | | with gizmo G5, which `status.md:53` already puts in phase 12 |
| 052 hard-coded keys in `world.cpp` | plan 12 | | open: `sim/src/world.cpp:100,102,137,139` |
| 069 rule constants to data (slope limits) | plan 11 | **G** | generator must keep slope limits; `kMaxWareOut` still at `house_work.cpp:35` |
| 053 `scenario_palette` in `data` | keep | | open: `data/src/scenario_palette.cpp` |
| 058 fog plan test gap | delete | | survived triage; `saveAt` exists but no height setter found |
| 068 fog test gaps | delete | | all partly covered; `saveAt` now exists (`scenario_parse.cpp:217`) |
| 093 save version rule for a changed meaning | plan 10 close | **G** | one sentence in `saves.md`; phase 10 changed the save several times |
| 083 generated HD animations | delete | | speculative |
| 062 chunked GPU upload | keep | | not measured again |
| 096 Linux server and hash gate | keep | | owner: low priority |
| 097 compatibility version | plan cand. | | the item itself says release candidate |
| 095 equal command lag | keep | | until internet play |
| 092 phase 8 network gaps | keep | | second bullet looks **done** (`match_screen.cpp:826` uses the nickname, `handOwnerName` only when empty); SetMap notice not checked |
| 101 MP save speed and delay | keep | | pacing only |
| 102 phase 8 nits | delete | | "left as they are" by its own title |
| 103 multiplayer plumbing in `Shell` | delete | | a record, not work; ADR-0054 decides it |
| 105 `check.ps1` skip message | plan 10 close | | open: `check.ps1:150` |
| 104 asset ids and sound clean-up | keep | | owner deferred |
| 065 paused AI and event slices | keep | | campaigns after 1.0 |

**Missing from the backlog.** `editor.md:44` puts copy, paste and flip of a region "later in phase 10, if missed": phase
10 closes, so it needs a backlog line or a phase. `gizmo.md:254-255` "Open in the box" (unnamed purple marks, tight
legend row) has no item. Both are for the owner to drop or add.

**Cheapest to settle before the generator:** 110 (owner talk), 107 (road half, and the text), 121 (check), 093 (one
rule), then 069 slope limits and 027 measurement at the start of phase 11.

## 2. Documents whose removal rule is met

Searched: `docs/` outside `recon/`, `src/`, `tests/`, `tools/`, `.claude/` (slots and build directories excluded).

### Recon directories

**Safe to delete, no live link:** `b037-recon`, `b039-hungry-recon`, `b075-recon`, `backlog-triage-recon`,
`capability-map-recon`, `comment-cleanup-recon`, `f164-occupancy-recon`, `f164b-crash-recon`, `fog-memory-recon`,
`fog-orders-recon`, `fullscreen-recon`, `house-panel-recon`, `ingame-settings-recon`, `menu-preview-recon`,
`minimap-camera-recon`, `mp-save-lobby-recon`, `net-recon`, `order-drop-recon`, `p1-package-recon`,
`results-memo-recon`, `s3f-fog-recon`, `speech-locales-recon`.

References among recon notes only (pinned, not maintained): `smooth-anim-recon/research.md:10,27` to triage and
ingame-settings; `ui-pack-recon/map.md:16,88` to `house-panel-recon/common.md` and `menu-preview-recon/research.md`
(keep those two files only if B-020/080/099 are to read them); `mission-events-recon/e5b-map.md:174` to s3f-fog.

**editor-recon: safe to delete whole** (topic closes). Repoint in the same commit:

- `design/map-format.md:3-4` two Markdown links;
- `design/editor.md:7` and `design/gizmo.md:4` backticked paths. Both say "at commit `d03b9000`", which is the commit of
  the analysed code; the notes are likely newer (inference), so cite `2672b98a` instead.
- `capability-map-recon/map.md:165` and `s3-map.md:4` go with their directories.

**Delete after trimming or repointing:**

| Directory | Live links | Action |
|---|---|---|
| `ai-recon` | `backlog.md:123` | keep `S4c-handover.md` only |
| `net8-recon` | `design/network-session.md:466` | repoint to a commit, then delete |
| `mp-menu-recon` | `design/menu-navigation.md:47`, `research/tech-stack/map-generation.md:41` (`lobby-rmg.md`, input to phase 11) | keep `lobby-rmg.md`, repoint the other |
| `match-loop-recon` | `design/multiplayer.md:5-7` (4 files); `server-build.md` also `server-recon/8.5-map.md:50` | repoint to a commit, then delete |
| `world-split-recon` | `design/core-split.md:9` | repoint, then delete (phase 9 closed) |

**Stay:**

| Directory | Live links |
|---|---|
| `gameplay-gaps-recon` | B-001, B-023 (`backlog.md:7,51`): both proposed delete, then the directory can go |
| `group-movement-recon` | B-002, B-084; ADR-0040:7,9,64; `tests/content/scenario_metrics.hpp:17` |
| `archer-retreat-recon` | B-003 |
| `unit-actor-recon` | B-085 (goes if B-085 is deleted; `group-movement-recon/research.md:32` also cites it) |
| `smooth-anim-recon` | B-086, B-083 |
| `ui-pack-recon` | B-080, B-020, B-099 |
| `data-rules-recon` | B-052, B-069 |
| `b057-loading-recon` | B-062 |
| `server-recon` | B-096 (`8.5-map.md`) |
| `mission-events-recon` | B-065 (`e6-map`, `e7-map`), ADR-0031:14, `mission-events.md:6`, its review (`code-map.md`) |
| `enemy-ai-recon` | ADR-0030:18,19, `enemy-ai.md:7`, two reviews (`code-map.md`, `commands-map.md`) |
| `replays-recon` | `design/replays.md:6,17`, `research/tech-stack/replays.md:112` (phase 12) |

`phase10-audit-recon` ignored.

### Design reviews (`design/reviews/`)

| Review | Live links | Verdict |
|---|---|---|
| `lan-beacon-review`, `lan-details-review`, `match-reconnect-review` | none | delete |
| `multiplayer-review` | ADR-0041:10, `multiplayer.md:10` | topic closed; delete and repoint |
| `network-session-review` | ADR-0043:8, `network-session.md:7` | same |
| `mp-save-lobby-review` | ADR-0048:7 | same |
| `match-chat-review` | ADR-0049:7, `match-chat.md:7` | same |
| `menu-navigation-review` | ADR-0042:7 | same |
| `screen-contract-review` | `screen-contract.md:3` | same |
| `terrain-state-review` | `terrain-state.md:3` | same |
| `0030-ai-as-player-review` | ADR-0030:7, `skirmish-ai.md:5` | keep (phase 12) |
| `enemy-ai-review`, `mission-events-review` | ADR-0030/0031, their notes | keep (paused, not closed) |
| `replays-review` | `replays.md:10` | keep (phase 12) |

Note: `documents.md:40` freezes accepted ADRs, `documents.md:16` asks to repoint live links. The owner or orchestrator
has to say whether a link line in an ADR may be changed to "in git at `<commit>`"; if not, only the three unlinked
reviews are deletable.

### Design notes

- `alt-movement-mode.md`, `alt-movement-v2.md`: mechanisms withdrawn (ADR-0012, 0013 superseded); linked only by
  `0012:15` and `0013:17`. Deletion candidates under the same ADR-link question.
- `mechanics-notes.md`, `terrain-grid-notes.md`: no link found by name. Contents not read, so not judged.
- `editor.md`, `editor-panel.md`, `gizmo.md`, `map-format.md`: linked by ADRs and by each other, and the generator
  builds on them; keep.

## 3. Stale or wrong statements

### Wrong (fix at the close)

| Where | Statement | Fact |
|---|---|---|
| `architecture/saves.md:16` | container version "currently 9" | 11 (`content/save_file.hpp:23-26`: 10 no terrain-edit commands, 11 tile styles in the session); also `saves.md:21` session list omits tile styles |
| `architecture/overview.md:91-97` | the game reads `.map`/`.dat` as a prototype shortcut; own format is a goal, "same serialisation as saves", ADR to come; `game/original_map*`, `game/mission_terrain*` to move | own format exists (`.krmap` JSON + `.krlayers`, ADR-0055, `content/kr_map.hpp`); the game plays both; those files are already in `content` |
| `architecture/overview.md:3` | status "faza 3", layout as of 2026-12-06 | phase 10; `mapdoc`, `gizmo`, `host`, `server` added since |
| `architecture/overview.md:54` | `content` row lists no own format | `content` owns `MapDocument`, `readKrMap`, `writeKrMap`, `validateMap`, mine sites, map preview |
| `architecture/overview.md:55` | `mapdoc` is a document, brushes and display world | also placement of houses and units, players, locks, resize, map checks, new map, map files, deposit veins (`mapdoc/include`) |
| `README.md:5-6` | menu, campaigns, single maps, generated maps | also a map editor, own map format, LAN multiplayer |
| `README.md:74` | `--map` takes an original or Remake map; a directory gives `<name>.map` | `.krmap` accepted and preferred (`command_line.cpp:304-312`) |
| `README.md:91-92` | `--gizmo` layers are five `passability.*` | also `passability.diagonals`, `tiles.locks/overlays/base/deposits`, `terrain.grid/height/kind` (`gizmo/src/*_layers.cpp`) |
| `README.md:66-94` | option list | missing `--dev`/`--player`, `--screenshot`, `--camera`, `--window-size`, `--editor-show` (last four are in `tools/README.md:56-58`) |
| `design/deviations.md:32` (#66) | minimap roads are neutral | roads take the owner's colour (`minimap.cpp:395-397`) |
| `design/gizmo.md:181-183` | parsed next to `--terrain-editor`; unknown id is a warning | `--terrain-editor` is gone; unknown id is an error (`command_line.cpp:116-122`) |
| `design/map-format.md:6-7` | sim layers and the game's use of the format "are design" | built (world save version 98, `match_assembly.cpp`) |
| `documents.md:5-6` | English except `status.md` and `deviations.md` | `CLAUDE.md:30-31` adds `design/strategy.md` |
| `status.md:45-46` | every slice is described in the design tables | once Z1/Z2 are left there are no F/G/S/A/B/C rows; drop the sentence |
| `status.md:31-38` | stages table of phase 10 | goes when the phase closes (`documents.md:58-59`); queue rows then start with phase 11 |

### CHANGELOG `[Unreleased]`

- **Missing:** saves made by 0.4.0 no longer load (container 9 to 11, world version changed). 0.4.0 recorded the same
  kind of change (line 105).
- **Wrong for players:** lines 53 and 61 speak of map layers "in a match"; there they exist only behind `--gizmo` in a
  developer build (`gizmo.md:27-31`).
- **Duplicates or superseded within the release:** lines 29 and 31 (minimap start circles), 30 and 32 (start marker),
  53 (layers removed that no release had), 69 (tree brush, superseded by line 14). Condense into one editor block
  before tagging 0.5.0.

### Minor or left as history

- `tools/README.md`: matches the code for `map_stats` (line 44), editor options (54-58) and `[all-maps]` (19). No gap
  found.
- `overview.md:61` script list omits `slot.ps1`, `map_stats`, `window_spike`.
- `decisions/README.md`: index is complete (0055-0059, area row line 22). "fazy 6-13" (line 20) is the old title.
- `editor.md` slice table (C6 "?", C7 "unmapped") and `gizmo.md:37-38` ("editor screen is a placeholder") are history
  inside decided notes. `editor.md:557`, `684-686` TODO and "Not verified" remain open.
- `runtime-packs.md:11`, `screen-contract.md:304`: future-tense phase 10 wording; whether the list filters and move
  popups exist was not checked.
- `sim/src/unit_walk.cpp:414`: a code comment names `handoff-timing-recon`, a directory that no longer exists, against
  the comment rules.
- `CLAUDE.md`, `architecture/sim.md`, `architecture/README.md`, `design/game.md`: nothing wrong found about the editor
  (`sim.md` searched, not read in full). There is no `design/README`.
- Module dependencies: every `kr_add_module(... DEPS ...)` in `src/*` and `tools/map_stats` matches the table in
  `overview.md:42-61`.

### Broken relative links

No broken file target found in `design/`, `decisions/`, `architecture/`, root documents, `tools/README.md`,
`tests/**.md`, the contract (`docs/handoff.md` is absent by design). Only inside recon:
`backlog-triage-recon/triage.md:31` (`../f164-occupancy-recon/fix-handover.md` is gone) and
`ai-recon/s4-mapping.md:132` (path written from `docs/`); both go with the deletions. Heading anchors were spot-checked
only; links inside `research/` were checked only where they leave their folder, and by eye.
