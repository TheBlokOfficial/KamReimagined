# ADR-0035: Runtime packs and the provenance manifest

- **Status:** Accepted (2026-12-08)
- **Changed by:** ADR-0041
- **Date:** 2026-12-08
- **Decided by:** user (owner; Q1–Q6 and review finding 10 of the A1 design)

## Context
- [ADR-0003](0003-asset-pipeline.md) plans an importer into our own formats, but the runtime still reads Remake files
  (its point 7) and parses KaM formats. [ADR-0033](0033-releases-and-asset-provenance.md) Decision 2 requires every
  shipped asset to carry a provenance record so publication blockers are always known; nothing implements it yet.
- ADR-0003 is accepted and frozen, so the change is a new ADR. ADR-0033 stays as it is: this ADR implements its
  provenance point.
- Details (container layout, encoding rules, slices, tests) are in
  [runtime-packs.md](../design/runtime-packs.md); this ADR keeps only the decisions.

## Decision
1. **One container `KRPK`** for every binary runtime pack: header (magic, `u16` format version, entry count), entry
   table (name, kind, offset, sizes), each entry zlib-compressed on its own, payload = the `core` archive stream of a
   `visit()` type. One format version covers all kinds, enforced by pinned per-kind layout fingerprints. No runtime
   migration: packs are rebuilt. The reader rejects bad files with an error value (raw size capped at 1 GiB).
2. **Standard formats stay as they are:** WAV and MP2/MP3 are copied byte for byte. Texts become our own JSON, one file
   per language (`texts/game_texts.<code>.json`, all 30 languages, UTF-8, numeric id order) plus `texts/locales.json`.
3. **Defines and palette become pack entries** (`mapelem`, `houses`, `unit`, `tiles.json`, palette); the runtime no
   longer parses KaM formats. The rules fingerprint keeps its 15 JSON rule files, replaces the three `.dat` files with
   the raw define payloads and adds `tiles`. Saves made before this change are incompatible (accepted).
4. **Provenance classes** `original` / `remake` / `ours`, by who made the content. Unverified is `remake`; `original`
   needs a cited verification. So Tileset 1–256, `speech/eng/` and trees start as `remake`. A hand-kept classification
   table `assets_src/import/provenance.json` (per source and id range) must be complete; the importer generates one
   `packs/manifest.json` (input name from an importer constant, `format: 1`). Packs hold no provenance bytes and the
   runtime does not read the manifest.
5. **Sprite ids stay numeric and 1-based.** ADR-0003 point 4 (semantic names) is deferred, not dropped.
6. **Maps and campaigns stay outside this stage** (ADR-0003 point 8 unchanged): they move to our own map format with
   the editor (phase 9). Only the provenance records are completed now: the manifest gets folder rows `Maps/` and
   `Campaigns/` with provenance `remake` (rows only, no content change), so the blocker list is complete.
7. **ADR-0003 point 7** (the runtime reads Remake files until the importer exists) ends when slice S6 lands; the "Format
   map i misji" bullet in overview.md "Ustalenia przekrojowe" gets the same update then.
8. **Import output is reproducible:** the same inputs give byte-identical packs, copied trees and manifest.
9. **Packs are build products:** built only when `KR_KAM_REMAKE_DIR` is set (a warning otherwise); tests on packs skip
   when they are absent; a missing defines, palette, tileset, houses or trees pack is fatal at runtime.

## Alternatives considered
- **Per-category formats** → many readers and versions for no gain over one container.
- **PNG + JSON** → slow start and large output.
- **Byte copies of Remake files** (fingerprint unchanged) → the runtime keeps parsing KaM formats, against ADR-0003 and
  ADR-0033.
- **Provenance bytes inside packs** → the runtime does not need them; the manifest keeps them in one place.
- **One texts file with all languages** → parsed whole on every language switch.

## Consequences
- The build still needs the r16397 install; the shipped package holds no Remake-format file except copied WAV/MP3 and
  maps/campaigns.
- Existing saves become incompatible once (the fingerprint changes in S2).
- The publication-blocker list grows, because the classes are conservative.
- Packs grow `data/`; size is unmeasured (TODO in the design note).
- ADR-0003 gets the line "Changed by ADR-0035".
