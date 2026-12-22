# ADR-0054: Scope of 1.0 follows the skirmish

- **Status:** Accepted (2026-12-22)
- **Changed by:** ADR-0057
- **Date:** 2026-12-22
- **Decided by:** user (owner, 2026-12-22)

## Context
- [ADR-0034](0034-roadmap-to-1-0.md) puts competitive play first, yet defines 1.0 as multiplayer, autonomous AI and
  campaigns. The second half pulls effort towards content that the first half does not need.
- Phases 6-8 used as many sessions as ADR-0034 estimated for the whole way to 1.0, so the remaining scope has to be
  chosen, not only ordered.
- Phase 9 mixes work the editor depends on with cleanups that nothing in 1.0 waits for.

## Decision
- **1.0 is a complete skirmish:** network matches between people who know each other, computer players worth playing
  against, and maps that keep the matches fair and varied. The project goal is in [CLAUDE.md](../../CLAUDE.md).
- **Order to 1.0:** core (9), editor (10), generator (11), autonomous AI (12), release candidate, 1.0.
- **Editor v1** contains only what the generator and the AI need: terrain, deposits, player setup, saving and a test
  match. Anything else needs a use in one of those phases first.
- **Campaigns** (TSK and TPR, the rest of the classic campaign AI, the rest of the mission events) come after 1.0. What
  already works stays in the game and keeps its tests.
- **Phase 9** keeps the screens, the match launcher and the terrain owner. The multiplayer plumbing stays in `Shell`: it
  is stable, and neither the editor nor a player gains from moving it. The header diet starts with a measurement and
  continues only if that shows a clear drop in rebuild time.
- **Relay server** stays after 1.0, because matches are played over a local network or a known address.

## Alternatives considered
- **Campaigns next**, because most of their systems exist: cheap to finish, but they serve a different game than the one
  1.0 is about.
- **AI on imported maps, editor and generator after 1.0:** the shortest way, but the AI would be tuned and the matches
  played on a fixed set of maps that was not made for balanced play.
- **Phase 9 in full:** about a third of its planned code is the multiplayer move and the header diet, with no gain for the
  phases that follow.

## Consequences
- The versions stay as in [ADR-0036](0036-version-numbering-to-1-0.md): editor 0.5, generator 0.6, AI 0.7, then 0.9 for
  the candidate; 0.8 is not used.
- `MatchLauncher` takes the network side of a match from `Shell`, not from the `MultiplayerSession` of
  [ADR-0051](0051-screen-contract-and-match-launcher.md).
- `Shell` stays larger than ADR-0051 planned; the move can be taken up when a multiplayer feature needs it.
