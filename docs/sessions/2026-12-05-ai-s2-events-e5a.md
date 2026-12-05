# Session 156: AI fill scenarios and S2, mission events E5a

**AI fill rule.** The S1b-3 split-link was dropped: Remake's `CanAccept` (`KM_AIDefensePos.pas:177-189`) lets a held
position accept only a 1-man group, and the idle-link branch that would split larger groups is off
(`AI_LINK_IDLE = False`, `KM_AIGeneral.pas:79,343`). S1b-2's whole 1-man link is the complete rule; the design note,
ADR-0030's S1b row and `ai-mission-settings.md` were corrected. Six `ai_defence_*`/`ai_cycle_tick_per_hand` scenarios
now pin the fill rule ([s1b3-map.md](../design/enemy-ai-recon/s1b3-map.md)).

**AI S2** ([s2-map.md](../design/enemy-ai-recon/s2-map.md)). S2a: `UnitAttacked` world event beside `HandAttacked`
(melee hit, with a reciprocal event for a warrior victim, and shot fired); not saved or hashed. `PlayerView` gained
`forEachAttackOnOwn` (attacker id empty unless known through fog) and `groupInFight`. S2b: the `attacking` group
expectation and `ClassicController::respondToAttacks`, run before the cycle early-return: the victim's group, then
idle position holders whose radius contains the attack, answer warrior attackers with `OrderGroupAttackUnit`; a group
already attacking that attacker is not re-ordered. The warrior-only filter has no test because the sim has no towers
yet. S2c: `assets_src/ai/tactics.json` (`leashBeyondRadius` = 8 tiles beyond each position's own radius, deviation #10)
is a rules file, so older saves are refused; controller state v3 holds the responding groups' reservations; leash and
far-fight release return the group to its position. The S2c implementer was stopped near the end: its code and state
test are in and the quick suite was green (1257), but the scenario for a reserved position is not written.

**Mission events E5a** ([e5a-map.md](../design/mission-events-recon/e5a-map.md)). `when` is a flat pre-order node
vector with `count`/`all`/`any`/`outcome`; the importer reads P10 (only TSK01 uses it) into the armies-dead message;
unit keys resolve through the shared `data::expandUnitEntry` (`any_warrior`), an unresolved key is a load error.
Conditions are checked every tick, so the message can come a few ticks before Remake's on-death hook (internal).

**Next steps.** The reserved-position scenario for S2c (one scenario, measured ticks); then S3f and S3 (mapping
first), S4; E5b in parallel, reusing `UnitAttacked` (filter the reciprocal events by its `reciprocal` flag if
`on attacked` must fire only for the struck side).
