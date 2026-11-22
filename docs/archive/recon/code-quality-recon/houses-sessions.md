# Economy: where the sessions went (from session and planning documents)

Sources: `docs/sessions/*economy*` (59 files), `docs/sessions/2026-11-19/20-*`, `docs/roadmap.md`, `docs/backlog.md`,
`docs/design/economy-*.md`, `docs/research/kam-remake/economy-*`. No code read. Counts are from file names and headings;
slice counts are estimates (the roadmap queues were removed after closing, ADRs hold the lists).

## 1. Which stages, how many sessions

Phase 3 ran sessions 55 to 111, 2026-10-30 to 2026-11-19 (21 calendar days, 57 sessions). Audits 113-115 follow.

| Stage | Sessions | Dates | Content | Slices (est.) |
|---|---|---|---|---|
| open | 55 | 10-30 | inventory (12 subsystems, 25 research slices), 13 research reports | - |
| G1 | 56-63 (8) | 10-30..11-05 | wares, house in/out, worker, woodcutter+sawmill, trees, carriers, store, citizen roads, minimal panel | ~20 (G1-1..G1-10e) |
| G2 | 64-79 (16) | 11-05..11-10 | construction: plans, builders, site, roads, fields, build menu | G2-1..G2-19 plus 14 in-game fixes G2-20..33 |
| G3 | 82-90 (9) | 11-10..11-13 | all other production chains, orders, deposits, fields, beasts | 14 + splits |
| G4 | 91-102 (12) | 11-14..11-15 | school, barracks, hunger, inn, thoughts, unit panel | 30 + splits |
| G5 | 103-111 (9) | 11-15..11-19 | market, distribution, statistics, full house panel | ~16 + splits |

Sessions 80-81 were UI toolkit and engine-layer assessment (non-economy). Roughly 54 economy sessions, ~110 slices, plus 4
architecture/audit sessions (112-115) that mostly fix economy determinism. About 3 of 5 stage openers are a combined
"research, design note, review, ADR" session (e.g. `2026-11-10-economy-g3-design.md`, `...g4-design.md`, `...g5-design.md`).

## 2. Classification of effort (estimates by session count)

| Class | Sessions | Evidence |
|---|---|---|
| Research of Remake | ~6 sessions as such, but ~39 `economy-*` research reports and ~25 research slices inside other sessions | `docs/research/kam-remake/economy-*.md`; `sessions/2026-10-30-economy-phase-open.md` (13 reports in one session); `...g2-research.md` |
| Design notes, reviews, ADRs | 5 stage-opener sessions (56, 65, 82, 91, 103) plus 5 ADRs (0015, 0018-0021), 7 design notes, 6 reviews | `docs/design/economy-*.md`, `docs/design/reviews/economy-*` |
| New mechanics (implementation) | ~25 | logistics/delivery (G1 5-7), construction and roads (G2 2-9), orders/deposits/fields (G3 1-5), school/barracks/feeding (G4) |
| "Yet another house" as data form | ~3 | G3 #1: six processing houses in one slice (mill, bakery, butchers, tannery, iron smithy, metallurgist); G3 #3a: four order houses (`2026-11-10-economy-g3-impl-1.md`) |
| House-specific bespoke work | ~6 | quarry/mines (#6-#8), farmer (#9), vintner (#10), fisherman (#11), beasts (#12-#14): `g3-impl-4..8` |
| Bug-fix sessions after in-game checks | 4 explicit (`g2-fixes` 1-3, G2 impl 11 diagnosis) plus fix slices inside ~10 others | `2026-11-10-economy-g2-fixes*.md` (14 fixes G2-20..33); `g3-impl-6`; `g4-impl-9` |
| Rework of earlier slices | ~4-5 sessions' worth | hand-over timing audit (`g3-impl-6`), `m_logisticsDirty` save fix (`risk-audit-2`), 26 test files moved for `decayPeriod` (`g4-impl-9`), occupancy divergence (`g2-fixes-2`), timber/stone tie (`g4-impl-9`) |
| Process/agent overhead | pervasive, ~10 sessions end early | see below |

**Process overhead evidence.** "Slices returned partial 5 of 11 times this session" (`g1-impl-3.md:58`); "three of five
implementation slices hit the 100k budget before building; slices that touch logistics or several subsystems need a
finishing slice planned from the start" (`g2-impl-7.md:71`); G2-7a "ran out of budget twice" (`g2-impl-4.md:35`); "ended
early on budget; slice 20 is half done" (`g4-impl-7.md:6`); "the session stopped at the 150k context notice"
(`g4-impl-9.md`); agents "stopped for budget" on two owner bugs (`g3-impl-5.md:31`). Every `sim` slice got a mapping slice
first (contract rule from session 59), 15+ mapping files in `docs/design/economy-*-recon/`. Stale agent worktrees
recurring in 5+ handovers. Subagent-return analysis took part of a session (`g4-impl-9.md`, "Subagent returns").

## 3. Evidence for and against the thesis

**Against "each house built from scratch" (partly):** the shared machinery was reused. G3 #1 did six houses in one
slice via `work_plans.json` step plans, step-timing rule C2 as "one engine rule" (`g3-design.md:19`), `recipes` per output
and `canMake` as "the one input/output test" (`g3-impl-1.md:24-26`). G2 road phases are "a generic `FieldWork` phase for
corn and wine to reuse" (`g2-impl-7.md:41`); `planStoneWork` "is the model" for farm code (`g3-impl-5.md:28`,
`g3-impl-6.md:37` "farm code ... is the model"). Site as "a `House` in a build state" reusing demand (`g2-design.md:26`).

**For (per-mechanic cycles, field-work houses bespoke):**
- Per-house research notes for field/animal houses: fields E16b, fisher E16a, fisher-trip (`g3-impl-6.md:24`), beast
  loops, war houses E23 each separate reports (`g3-design.md:9-12`). Fisherman "needs a phase list per kind" because
  `workAnimation` was per-farmer: "the work is three animations in sequence ... so `workAnimation` per kind needs a phase
  list" (`g3-impl-6.md:38`). Earlier: "Work animation is hard-coded at `house_work.cpp:634,642`, so a per-kind work action is
  needed" (`g3-impl-5.md:29`).
- Stubs and per-kind switch points left for later houses: `canWorkAt`, `planFieldWork`, `fieldEffect` "stubs" (`g3-impl-5.md:27-29`);
  `FieldAction::CornCut/CornSow` existing before the farmer; `WorkTask::retarget` added for farm cut->sow (save v47).
- Field state was redone three times: tile looks as crop truth ("crop fields are not tracked", `g1-impl-3.md:59`), then a
  field registry with `age` and `stubble` replacing `stage` (`g3-design.md:21`), then mission import fixed to read the
  registry (8d, `g3-impl-6.md:42`). Deposits: placement-only `m_ores` replaced by a u8 byte per tile (`g3-design.md:21`).
- UI per mechanic: house panel was extended in G1 (minimal), G2 (site page), G3 (order rows, Costs block, 11 lines vs
  `kHouseLineSlots = 10`, `g3-impl-1.md:46`), G4 (barracks counter, unit panel), G5 (full panel, ratios page); an
  open panel-layout problem each time. `hintWithKey` "now duplicated" (`g2-impl-9.md:37`).
- Save format churn as a proxy for added ad-hoc state: save v35 (G2-3) -> v44 (G3 #2a) -> v47 -> v56/57 (G4) -> v67 (G5
  8b-1) -> v71/72 (audit). `House::order[4]`, `lastOrderProduced`, `orderCompletedShown`, `reservedIn`, `foodRequested`,
  `deliveryHold` are per-mechanic fields.
- Scenario/test vocabulary built per stage (`fieldAge`, `thought`, `conditionMin`, `setWareDistribution`,
  `houses[].wares` ...): `g4-close.md`, `g3-impl-6.md:23`, `g5-impl-5.md:26`. Many G1 tests waited on vocabulary
  (`roadmap.md:44-46`).

**Recurring bug classes:**
1. Hand-over / same-tick timing vs Remake: "stood one tick at a site's door holding the ware" -> fix; "the mismatch class
   was house entry: our task ran a tick after the unit hid" (`g3-impl-6.md:6-16`), seven scenarios and a delivery test
   moved by exact ticks; door step G1-4c (`g1-impl-3.md:47-49`); builder hold leftovers (`backlog.md:106,123`).
2. Logistics dirty flag / determinism: "the logistics pass runs only when something marks it dirty" suspected for slow
   stone delivery (`g2-fixes-2.md:45`); `m_logisticsDirty` not saved, hashes diverged after load (`risk-audit-1.md:14`,
   `risk-audit-2.md:7`); three events needed to mark it dirty; accept flags and market flip "set the logistics dirty
   flag" (`g5-impl-4.md:34`, `g5-design.md:29`).
3. Terrain/render dirty masks for each new tile kind: Overlay (G2-20), Field (G2-31), Deposit (G3 #4d); occupancy
   divergence from house door (G2-32).
4. Logistics priorities per consumer: stone before timber at sites (`g4-impl-9.md:33`, "High4 vs Remake's High2"), noise
   and distribution (`g5-impl-5.md:34`, callers using default `distr = 5` until 12b).
5. Rendering/UI flicker on plan placement (G2-27, repeated G2-27 "not enough", road drag flicker twice): `g2-fixes-2.md:55`,
   `g3-impl-6.md:9`. Cost: three sessions' worth in one visual class.
6. Contract rule born from this: "Remake research must give tick sequences for every hand-over visible on two things"
   (`g3-impl-6.md:25`).

Owner in-game checks recur at the end of nearly every session ("Owner checks in game: ..."), turning most visible
behaviour into a feedback loop of one session per round (G2 fixes rounds 1-3 = sessions 77-79).

## 4. Was there a holistic economy/house model design?

No. The design documents are per stage and per mechanic: `economy-g1-production.md` (house data D1-D6: ins/outs, worker,
recipes in `houses.json` and `work_plans.json`, `economy-g1-production.md:37-42`), `economy-g1-logistics.md`,
`economy-g2-construction.md`, `economy-g2-build-ui.md`, `economy-g3-production.md`, `economy-g4-people.md`,
`economy-g5-market-panel.md`. The earlier `reviews/houses.md` is a review of ADR-0007 (house data/looks), not an economy
model. The Remake-side inventory `economy-recon/remake-inventory.md` (S1-S12 subsystems) is a map of Remake, not a design
of ours. Each stage opener (G1, G3-G5) re-derives its scope from Remake research ("one question area per slice") and each
implementation begins with a mapping of our own code (the `*-recon/code-map.md` files), i.e. the model lives in the code
and is rediscovered each time. `ADR-0015` D1-D6 is the nearest thing: a data-driven house form, but its scope was "woodcutter
and sawmill" (`economy-g1-production.md:42`), so field-work, orders, people-houses were each added with their own
extension points. The `g1-design` session did produce "house data in `houses.json` with the numbers from dat" - the
consistency of that data-form decision is why six houses fitted in one slice.

**What a holistic design would have changed (inference, not verified in code):** (a) house roles (producer with recipe,
field-worker, order-house, store, people-house, site) as one data schema with explicit extension hooks (per-kind work phase
list, per-output recipes, per-house UI page) decided once, avoiding the farmer-then-fisher animation rework and per-stage
panel changes; (b) one state-ownership and save/hash model (dirty flags saved, state declared once) before four stages
piled fields onto `House` and `World`, avoiding the `m_logisticsDirty` and format-version churn; (c) one timing doctrine
for entry/hand-over/step offsets up front (the C2 rule and same-tick rule were found at G3, after G1/G2 timings were
built); (d) one research pass per role rather than per house; (e) scenario vocabulary planned with the mechanics, not
retrofitted. Counter-point: much of the complexity is Remake behaviour (fields, beasts, hunger, distribution) that is
not uniform, and every stage's ADR did record tick-exact rules; the cost is partly fidelity, not form.

## 5. Verdict

Economy cost ~54 sessions / ~110 slices in 3 weeks. By my estimate about a quarter went to explicit
research/design/ADR, about half to implementation (of which only ~3 sessions were the "data form" case and ~6 the
house-specific outliers), and a quarter to bug fixes, rework against Remake timing, and process overhead (budget
overruns, partial slices, mapping). The thesis is half right: simple processing and order houses were cheap once the
data form existed; the cost was in field-work houses, logistics priorities, timing, UI per mechanic, and in the absence
of a whole-economy model with a save/dirty/timing doctrine. Not verified: actual token cost per session, code-level
reuse (other slices).
