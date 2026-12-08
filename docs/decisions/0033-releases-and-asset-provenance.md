# ADR-0033: Releases, asset provenance and the maturity switch

- **Status:** Accepted (2026-12-07)
- **Date:** 2026-12-07
- **Decided by:** user (owner, session 166)

## Context
- The first versioned build exists ([CHANGELOG.md](../../CHANGELOG.md)), and the owner wants builds to hand to
  testers. The game is not published, but publication may come later.
- [ADR-0003](0003-asset-pipeline.md) reads the frozen Remake r16397 install and says the original install "may return
  if the project is published". Research since then: [asset-distribution.md](../research/tech-stack/asset-distribution.md)
  (how Remake and comparable projects ship assets) and [asset-provenance.md](../research/kam-remake/asset-provenance.md)
  (what Remake-made content our inputs contain).
- Remake ships processed original assets with no known permission from TopWare. Content made by Remake authors (added
  sprites, tiles 257+, masks, translations, fonts, campaigns, maps) has no licence stated in its code repository, and
  Remake's own terms forbid commercial use.
- Most comparable reimplementations ship the engine only and read or import the player's own original install.
- Unfinished areas (campaigns, multiplayer, skirmish) are reachable from the menus, so a tester cannot tell what is
  finished.

## Decision

1. **Versioning.** [SemVer](https://semver.org/) `0.x`, starting with v0.1.0 (2026-12-07, tag on `main`). `1.0` only
   with a complete release: multiplayer, autonomous AI, campaigns. The single source is `project(VERSION)` in the
   top-level `CMakeLists.txt` ([overview.md](../architecture/overview.md), "Wersja gry"). `CHANGELOG.md` holds the
   player-visible changes and is tagged per release.

2. **Assets and provenance.**
   - The game stays unpublished for now. The importer keeps reading the frozen Remake r16397 install; ADR-0003 stands
     on that point.
   - Runtime packs stay our own format and are always a build product, never a hand-kept source.
   - New: every pack entry records its provenance: original game, Remake-made, or ours. The publication blockers are
     then always known.
   - Publication, later, means switching the importer input to the player's own original install (Steam, GOG or CD,
     imported on first run) and replacing Remake-made content. The runtime format does not change.
   - Remake's route, shipping processed original assets, is rejected.

3. **Packaged builds.** A portable zip built by `tools/package.ps1` (CMake install plus CPack ZIP): Release
   configuration, no console window, `crash.log` kept. It is built from Remake-derived packs, so it is for the owner's
   private use only.

4. **Maturity switch.** Two modes: player mode and developer mode.
   - Selected by the launch flags `--dev` and `--player` and by an option in settings. The release package defaults to
     player mode, the developer build to developer mode. `--player` forces player mode in a developer build, to check
     the greying without packaging. The package is marked by the CMake option `KR_PLAYER_BUILD`, set by
     `tools/package.ps1`, because the Release preset (RelWithDebInfo) is also used by developers.
   - Each area carries a maturity level, kept in a data file (`assets_src/ui/maturity.json`), not in code. In player
     mode an unfinished area's menu entry is only greyed out (disabled look), with no "in progress" hint.
   - Purpose: a clear boundary during testing between what is finished and what is not. Opening an area to player mode
     is a deliberate step and is recorded in the changelog.
   - It serves internal testing until 1.0, not outside players.
   - It touches UI and menus only, never `sim` (determinism, saves, multiplayer).
   - Initially player mode offers no game entry: single missions, load game, campaigns, multiplayer and skirmish are
     greyed out; only Settings (needed to switch the mode) and Exit stay active.

5. **Deviations register.** [deviations.md](../design/deviations.md) is slimmed to one table with one row per
   player-visible deviation from Remake: number, what, decision, link. Product directions move to ADRs and
   [status.md](../status.md). The slimming is a separate slice.

## Alternatives considered
- **Ship processed original assets as Remake does** → highest rights exposure, no permission known; rejected.
- **Read original formats at runtime** (Julius, OpenRCT2 style) → ties the runtime to original formats; our own pack
  format stays independent of the source instead.
- **Own replacement assets** → lowest exposure, but new graphics need the owner's approval; a long-term option only.
- **Ask TopWare or the Remake authors for a licence** → not sought; the cost and the uncertain answer are not justified
  while the game is unpublished.
- **Hand-kept or committed runtime packs** → ties the pipeline to one source and puts third-party content in the
  repository; packs stay a build product.
- **No maturity switch, hide unfinished areas in code** → loses the deliberate, changelog-recorded step of opening an
  area, and the developer would lose access to unfinished work.

## Consequences
- Publication blockers are visible from the provenance records; no licence work is needed now.
- A later move to the original install needs importers for the original formats, replacements for Remake-made content
  (tiles 257+, masks, fonts, texts, maps, campaigns) and our own translations; costs are listed in
  asset-provenance.md section 5.
- The portable zip must not leave the owner's hands while it contains Remake-derived packs.
- Menus and settings gain a mode and per-area maturity levels; `sim` is untouched.
- ADR-0003 gets the line "Changed by ADR-0033".
