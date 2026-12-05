# Session 155: E3 close, mission events E4, AI S1a and S1b-1/2

**Mission events.** E3 steps 4-6 merged: deleted message ids are saved (save container v4, older saves are rejected
as Incompatible) and the save header's `mapPath` is `maps:`/`campaigns:`-relative. E4 merged in three parts
([e4-map.md](../design/mission-events-recon/e4-map.md)): `walk` and `attackHouse` event actions call `orderGroup*`
directly with `OrderSource::Mission` (world save v87; a dead group, an empty house or an unreachable target skips the
action), groups are referenced by a member tile resolved after `populateWorld` (an unresolved tile is a load error),
and the importer reads `GroupOrderWalk`/`GroupOrderAttackHouse` including array-named groups. TPR06/07/08/10, TSK02,
TSK08 and TSK19 now carry group actions. TSK03's spawn-then-walk is Deferred.

**AI.** S1a merged ([s1a-map.md](../design/enemy-ai-recon/s1a-map.md)): `data::AiSetup` from `SET_AI_PLAYER`,
`SET_AI_START_POSITION`, `TROUP_PARAM` and `SET_AI_DEFENSE`; only the local hand is human, `SET_AI_PLAYER` hands get
`ai::ClassicController`, others none; the controller runs every 27 ticks (`(tick + hand) % 27`) and walks idle groups
to defence positions with their facing; `PlayerView` gained `groupType`, `leaderTile`, `canGroupWalkTo`;
`diagLength100` moved to `sim/direction.hpp`. S1b-1 (scenario `players[].ai`, controllers in the harness, the
`unitsPerRow` expectation, `ai_defence_walks_to_position.json`) and S1b-2 (radius, re-sort, size-aware positions with
the CanAccept/restock link of a 1-man group, formation with the walk, walk repeat for idle holders) are merged
([s1b-map.md](../design/enemy-ai-recon/s1b-map.md)).

**Open for S1b-3.** The 1-man split-link: split and link apply a tick after the command and the command returns no
group id, so a naive split-link takes two cycles (54 ticks) where Remake takes one. Recommendation: keep Remake's
timing with a combined sim command (move one member from group A to group B) rather than a deviation; a two-cycle
version would be a player-visible deviation for the owner to accept. S1b-2 already does the whole-group link of a 1-man
group; S1b-3 adds splitting larger groups. `isWithinDefenceRadius` is used only by its test until S2/T2. Scenario
files pinning the fill rule (numbers from the research) are still to write.

**Process.** The measurement of this session's context is in
[session-155-context-cost.md](../research/agent-workflow/session-155-context-cost.md). One implementer (S1b-1) returned
partial; its continuation finished from the handover file.

**Next steps.** S1b-3 (mapping exists in s1b-map.md), then the fill-rule scenarios, S2, S3f, S3, S4; E5a can run in
parallel. About 30 stale agent worktrees from earlier sessions sit in `.claude/worktrees/`.
