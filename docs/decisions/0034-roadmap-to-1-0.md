# ADR-0034: Roadmap to 1.0

- **Status:** Accepted (2026-12-07)
- **Changed by:** ADR-0041
- **Date:** 2026-12-07
- **Decided by:** user (owner, session 166)

## Context
- Version 1.0 means a complete release: multiplayer, autonomous AI, campaigns
  ([ADR-0033](0033-releases-and-asset-provenance.md)). The work needs an order, because the pillars depend on each
  other: lockstep multiplayer turns any hidden determinism bug into a desync, the AI needs set-up situations to be
  tested in, and the map generator shares its map format with the editor.
- The pillars and their dependencies were proposed at the end of session 165.
- The phase table and slice progress live in [status.md](../status.md), not here.

## Decision
Priority is competitive play. Phases, in order:

| Phase | Scope |
|---|---|
| 6 Foundation | Zip package, maturity switch, risk audit, knowledge documentation D3-D9, asset importer stage 1: every runtime read of the Remake install moves into the importer, with provenance |
| 7 Match loop | Lobby: players, teams, AI slots, start presets (from zero, developed economy, armies only); match, victory, results, rematch. The same loop for solo and multiplayer |
| 8 Lockstep multiplayer | LAN/IP: commands over the network, input delay, state-hash desync detection, replays from seed plus commands. Relay server later |
| 9 Own map format and editor v1 | Terrain and deposit painting, objects, houses, units, players and teams, save/load, start a match from the editor. The editor is the AI's playground |
| 10 Autonomous AI v1 | Works through `PlayerView` and the player's commands; strategic, operational and tactical levels; headless AI-vs-AI tournaments |
| 11 Map generator v1 | Graph of regions and relations with layers; seed plus parameters reproduce the map; output opens in the editor. Interleaved with phase 10 |
| 12 Editor extensions, mission events, TSK/TPR campaigns | Campaigns are paused until this phase |

Later, outside the 1.0 path: import from the original game and replacements (only on a decision to publish,
[ADR-0033](0033-releases-and-asset-provenance.md)), relay server, voice chat.

Reasons for the order:
- Risk audit before multiplayer: a hidden determinism bug becomes a desync under lockstep.
- Knowledge documentation before the AI and generator designs, so they rest on facts about the mechanics, not guesses.
- Match loop first: every other pillar plugs into it.
- Multiplayer early: lockstep disciplines the command path and determinism; retrofitting it into a finished AI and UI
  costs more, and its replays become an AI test tool.
- Editor before AI: the editor needs no AI, while the AI needs a playground of set-up situations. The own map format is
  shared with the generator, so it is built once.
- Generator interleaved with AI: each feeds the other (varied maps, balance tests).

Rough cost to 1.0: 30-45 sessions (estimate).

The order is flexible. A change of order or scope is a new ADR or an amendment line in this one, not a breach of it.

## Alternatives considered
- AI before multiplayer: rejected, multiplayer would be retrofitted later into a finished AI and UI.
- Generator before editor: rejected, the editor is cheaper and serves both the AI and the generator.

## Consequences
- Phase 6 comes first; multiplayer (phase 8) does not start before the risk audit is done.
- [status.md](../status.md) keeps the phases and slices; this ADR is changed only for order or scope.
- Open, not decided:
  - Networking library: recommendation ENet (MIT). A new dependency needs the owner's explicit consent when phase 8
    starts.
  - Multiplayer player cap: recommendation 12, as in Remake.
  - AI: fair by default, cheats only as an optional handicap (recommendation).
  - Map generator: on the existing tileset first (recommendation).
  - Import from the original game as a 1.0 criterion: recommendation, only on a decision to publish.
