# Session 179 handover: MV1, FX1, FX2 merged; MV2a in flight

**Owner's plan.** Finish group movement (MV2a, MV2b, M1b4), then the actor model A1–A4 (owner 2026-12-10: before
phase 7), then phase 7 per [ADR-0034](decisions/0034-roadmap-to-1-0.md). The storm fix ST1 waits for A2.

**In flight: MV2a** on branch `feat/sim-mv2a-lanes` (not merged; state in `docs/recon/group-movement-recon/mv2a-handover.md`
on that branch; metrics at perMark 0/3/5/10/20 in `.claude/heliotrop/returns/implementer-mv2a-repin.md`, untracked).
Lanes are built; scenario pins are not re-pinned, so the quick suite fails on that branch. The new `squad_advance`
scenario showed a squad advancing straight spreads at every perMark (5x5 NE: 100 steps without lanes, 105–115 with).
Owner decision: a unit ignores the lane marks of members of its own group. Next: amend ADR-0040 point 2 and
deviation #80 (brief to doc-writer), implement the rule, re-measure perMark (3 was best under the old rule), re-pin the
squad_* and the shifted economy scenarios (market_demand_cap, stats_plan_build, result_counters_production,
unlock_rule_on_completion, ai_leash). Plan B if that is not enough: cost only for standing units, measured on the same
scenarios. The scenario vocabulary has no step-count key yet.

**Traps.**
- Two agents in the main checkout switch its branch; run a second building agent with `isolation: worktree` and merge
  it from its worktree (main is free there while the checkout sits on a feature branch).
- MV2b must be re-mapped before its brief: ADR-0040 now has a rank-ordered start (front row first, one tick per rank,
  not random), which may need a saved field.
- squad_corner ceilings were loosened after MV1 (noted in `m1b-baseline.md`); tighten them after MV2.

**Open decisions.** Carried from session 178: P7 (b) terrain types from tiles at import; the start-camera centre check;
the builder tower-range rule in `GetOutOfTheWay`; the M1a doorway gap; the package build log.

**Not checked in game yet** (owner): everything listed in session 178's handover (session 176 list, F3, C4a/C4b, zoom-out
fix, C5, F2, F4, M1a), plus this session: MV1 (a squad turned 90° and 180° in place reforms without sliding sideways; a
front-row death is filled by a nearby member), FX1 (archers with a building behind obey a retreat or halt and do not
resume shooting), FX2 (a lone knight or a pikemen group attacks a house when ordered within ~5 s of stopping facing
away). Unaudited scope: everything from `35e12fc3` to `main`.

Resume phrase: `pasy oddziałów`
