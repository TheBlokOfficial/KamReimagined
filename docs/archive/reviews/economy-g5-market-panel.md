# Design review: economy G5, market, distribution, statistics and the full house panel

Subject: [economy-g5-market-panel.md](../../design/economy-g5-market-panel.md) (uncommitted draft, 2026-11-15), input to the G5
ADR. Criteria: contract, Notes "Design review", slice order and size rules. Sources: research MK, DS, ST, HP, LC
(rows 1 to 3) and `economy-wares.md` §2 (prices). Remake code not read. Our code checked by grep and short reads:
`world.cpp:1794-1826`, `command.hpp:95-188`, `logistics_cost.hpp:1-165`, `house.hpp` fields, the file list.

Result: **approve with fixes.** 61 rows: 56 keep (14 of them "keep + fix"), 3 replace (M1, M5, the slice list), 2 open (R6, ST8).
Findings 1 to 3 change rules or the price data and must be fixed before the ADR; finding 4 reshapes the slice list.
"keep + fix" means the element stays and the note needs the stated correction.

## 1. Findings, by severity

**1. Major: the distribution noise does not replace `Rnd(10)`, it adds to it** (R5, R6; Observable; keep + fix). R5 says
the new noise "replaces the existing `Rnd(10)` for finished houses with a setting (cases A, B, D)". LC §2 lists the
extras as additions in order (`L:1528-1646`): row 1 (`+ Rnd(16 − 3 × distr)`, every house demand) and row 3 (`+ Rnd(10)`,
a finished house or a unit) both apply to a finished house; only a site (row 2) skips `Rnd(10)`. DS §2.3 cases B and D are
the same two rows. As written, a finished house with a setting loses `Rnd(10)`, so smiths at equal distance would be
served in a different order than in Remake. The same holds for case A: 1a only replaces the distance part
(`OfferToDemand`), and rows 3 to 5 (`Rnd(10)`, `+20` per piece already inside) are still added. Fix: R5 reads "every house
demand, finished or not, adds `Rnd(16 − 3 × distr)`; a finished house keeps its `Rnd(10)` as well; a site keeps
`siteExtra` instead of `Rnd(10)`"; R6 states that the other extras still apply after the distance-free base. Pin in the
§7 C++ test: finished smithy at distr 2 draws from 0..9 plus 0..9, site at distr 2 from 0..9 plus `siteExtra`, any house
at distr 5 draws only the `Rnd(10)` it has today.

**2. Major: prices in thousandths give exact ratios of the wrong prices** (M1, M2, M4; Observable; replace the data form).
`economy-wares.md` §2 shows the prices are computed, not given: `1/rate` with `rate = n/120` plus fixed additions (trunk
`120/88 + 0.15` = 1.51364..., shown 1.514). Storing thousandths perturbs each quotient by up to about 1e-3 relative,
roughly a thousand times the 1e-6 near-tie window of M4, so a pair that Remake rounds one way can round the other way in
our exact arithmetic, and the near-tie scan over the rounded prices will not find it. The claim "ties are rounded half
to even, as Delphi's `Round` does" is also moot: an exact rational tie is not a tie in `Single`, where it lands slightly
above or below .5. Alternative with the same observable result: keep the price definition in data in its exact form
(the production count per 120 min, the multiplier, the additions and the derived-ware terms of `W:287-314`) and compute
prices and ratios at load in exact rationals (all inputs are integers over 120 and decimal constants, so a common
denominator fits in 64 bits), or have the data tool write the 28 × 28 ratio table itself. Run the near-tie scan on those
exact quotients with a relative window of about 1e-5. M4's in-game check and §9 question 1 stay. Pin: the hand-computed
pairs of §7 plus every listed near-tie pair, read from the installed game.

**3. Major: in-flight serfs miss the store and barracks source check on the icon mode** (D6; Observable; keep + fix).
HP G2: "inside the source: only source-side checks (store and barracks use the icon mode, so from c+1)". D6 says "real mode
used" for every step. A serf about to take a ware from a store whose mode was just set to Closed or TakeOut therefore
reacts from c+1 in Remake but from c+11 in ours. Fix: add to D6 "a store or barracks as the source checks
`pendingMode`, so from c+1"; add a §7 scenario row; list it in the slice 7 goal.

**4. Major: slices 2, 6 and 14 exceed the size and subsystem rules** (§8; Internal; replace). Slice 2 lists 4 files,
but M5 to M10 also need `house.hpp` (state and archive), `logistics.cpp` (demand, offers, the 10 cap), the delivery
accept rule (`deliver.cpp` or `delivery_target.cpp`, M10) and the save version: about 7 files and more than 300 lines.
Slice 6 names 5 files in two subsystems (sim and `game/house_panel.cpp`) and omits `command_codec.cpp`. Slice 14 must
touch every event site of ST2 and ST3: plan placed and cancelled (`plan.cpp`), site creation (`build_assign.cpp` or
`build_task.cpp`), completion (`build_hit.cpp`), destruction (`world.cpp`, `house_attack.cpp`), death (`unit.cpp` or the
sweep), `school.cpp`, `barracks.cpp`: about 8 files. Fix: split 2 into 2a (state, both commands with codec and gate,
exchange on the amount command, save) and 2b (demand with the cap, offers, accept rule, exchange on arrival); split 6
into 6a (sim: command, codec, pending mode, flip, pairing rejection) and 6b (button and icon, same session); split 14
into 14a (house counters) and 14b (unit counters), the stats page after 14a. Add `command_codec.cpp` to slices 18 and 21.

**5. Minor: the order rule is restated more loosely than the contract** (§8 preamble). "A sim slice that cannot be seen
shares its session with the UI" is not the contract's rule ("goes after the UI and render that make it visible, or it
brings a minimal way to see it"). The list itself is acceptable (2 then 3, 10 then 11, 14 then 15, each checked with the
next), but the preamble should quote the contract rule and say that each such pair runs in one session.

**6. Minor: §7 and §8 disagree on vocabulary placement.** §7: vocabulary "each with the slice that adds the command or
read"; §8: vocabulary and scenarios as one slice at the end of each block (5, 9, 13, 17, 22). Keep §8's form (the
contract wants measured scenarios as their own slice) but make §7 say the same, or split vocabulary from scenarios.

**7. Minor: wrong cross-reference** (ST2). "Closed toggle `open` ∓1 (§5 D6)": the closed-for-worker toggle is D9; D6 is
in-flight serfs.

**8. Minor: M9 keeps ware statistics that ST4 drops.** M9: "Stats: consumed From, produced To (ST Q2)"; ST4: produced and
consumed counters are not kept. Fix: M9 drops the stats clause (ST4 already says the market does not need them).

**9. Minor: M8's demand formula is garbled.** "`− (in + out used)`" should read "`− stock(From)`, where stock is In plus
Out of From" (MK §1.3). With the Out to In move of M11, that is the count the exchange uses.

**10. Minor: R3 prose does not match its formula.** "never more than the input cap of 5 minus what is needed" should read
"stock plus en route at most `distr`, and at most 5 en route" (DS §2.1: `needed` is the count en route, `toLimit = 5 −
needed`). The formula in brackets is right.

**11. Minor: D4 states as fact what §10 lists as unknown.** D4: "Our pairing runs every tick, so a returned house is
served from c+11"; §10: "the pairing pass cadence in the tick (D4, slice 6)" is a mapping lookup. Make D4 conditional
("from c+11 if the pass runs every tick; mapping confirms") or settle it before the ADR.

**12. Minor: ST2 and ST8 gaps.** A mission-placed completed house must also do `open` +1, not only `quantity` +1. ST8's
"next house or plan of that type in id order" is undefined across two pools (`Pool<House>`, `Pool<HousePlan>`, `world.hpp:
1179-1185`) and Remake used one UID space: state the order (for example houses by id, then plans by id) and whether a plan
can be selected in our UI at all; if not, the click skips plans (a visible departure for §9).

**13. Minor: a Remake lookup listed as a mapping lookup** (P9, §10). "The exact Remake test `RH:1454-1457`" cannot be done
by a mapping slice, which reads our code. Either use G4 C3 (hungry below 360) as the rule and move the Remake check to the
research leftovers, or brief a short research question.

**14. Minor: R6 omits "fast pass only"** (DS §2.3 case A). Our pass computes a fast cost for all bids and then the exact
route cost for the 5 best (`logistics_cost.hpp:142-164`, `chooseBest`), which overwrites the cost. Whether a case A bid
keeps its distance-free cost in that phase is not stated. Open: does Remake's exact phase recompute case A bids (research
question), and how does our exact phase keep it (mapping, slice 12).

**15. Minor: small spec omissions.** Ratios page: disabled in tactic missions and for a lost multiplayer game (DS §3); no
tactic missions exist yet, so note it as deferred. D8 omits the town hall rule (gold only, refuses above max gold counting
en route, HP G1). Market panel omits hints 364, 365, 603, 604 (MK §3). `world.cpp:1057-1099` in §1 ends inside
`apply(DemolishHouse)` (starts at 1098); trivial.

## 2. Claims about our code

Verified: tick order in `World::tick` (`world.cpp:1794-1826`: regeneration, trees and fields, groups, units, houses,
schools, projectiles, commands, sweep); `SetRepair` and `DemolishHouse` (`command.hpp:101-112`, applies at
`world.cpp:1066` and `1098`); finished-house noise `Rnd(10)` and the site comment (`logistics_cost.hpp:65-67, 84-90`); a
per-ware `stock` array on every `House` (`house.hpp:98`) and per-slot `openDemand` and `inTransitDemand` (`:95-96`); four
side panel tabs (`panel_ui.hpp:55-57, 132`); no G5 command in the `Command` variant (`command.hpp:183-188`). Every
existing file named in §8 exists (`game/` and `ui/` both have a `house_panel.cpp`). Not verified: absence of a pairing
cadence other than per tick (finding 11), the repair and demolish page names beyond file-level grep.

## 3. Verdicts

| Element | Type | Verdict | Reason, pin from research |
|---|---|---|---|
| M1 prices | Obs. | **replace** | Finding 2: exact price definition, not thousandths |
| M2 ratios | Obs. | keep + fix | Finding 2. Pin the §7 pairs (Stone→Timber 6:1, Sword→Bread 1:2, Timber→Gold ore 3:1 …) |
| M3 Trunk override | Obs. | keep | Data, not code. Pin Trunk→Gold ore `RatioFrom` 3 |
| M4 float risk | Int. | keep + fix | Finding 2: relative window on exact quotients |
| M5 state | Int. | **replace** | Reuse `House::stock` (`house.hpp:98`) as In and add only `out`; derive in-flight from the market's open and assigned demands instead of a second counter that can drift (Remake's `fMarketDeliveryCount` is such a duplicate). Same visible counts; mapping (slice 2a) confirms the demand records can give it |
| M6 select | Obs. | keep | Pin: ignored while amount > 0; other side cleared |
| M7 amount | Obs. | keep | Pin clamp 0..999, ignored without two different wares |
| M8 demand | Obs. | keep + fix | Finding 9. Pin at most 10 in flight |
| M9 exchange | Obs. | keep + fix | Finding 8. Pin `n × RatioTo` offered on T |
| M10 accept | Obs. | keep | Pin: wrong ware or amount 0 abandoned; arrival without trade goes to Out |
| M11 cancel | Obs. | keep | Pin: In to Out and offered; Out to In after a change |
| M12 closed, TakeOut | Obs. | keep | Pin TakeOut offers the In stock |
| M13 demolish | Obs. | keep | |
| M14 world view | Obs. | keep | Largest in + out; sprites by mapping |
| Market tick sequences | Obs. | keep | Same-tick exchange on T and at c; pick-up on T stays §9 question 4 |
| Market panel | Obs. | keep + fix | Finding 15 (hints); positions from MK §3, pixels in the page slice |
| R1 table | Obs. | keep | Pin defaults 5,5 / 3,5,3,3 / 2,5 / 4,5,3 and 5 elsewhere |
| R2 command | Obs. | keep | Pin: out-of-range value dropped; update of all houses in the call |
| R3 cap | Obs. | keep + fix | Finding 10. Pin distr 0 asks for none |
| R4 lowering | Obs. | keep | Pin: unassigned demands closed at c, walking serf delivers |
| R5 noise | Obs. | keep + fix | Finding 1 |
| R6 shared share | Obs. | **open** | Findings 1 and 14: other extras after the base; behaviour in the exact phase |
| R7 sites | Obs. | keep | Pin armor workshop site timber noisy (0..9), weapon workshop site not |
| R8 RNG | Int. | keep | Our key, no draw at 5: fine for replays; two draws per finished-house pair after finding 1 |
| R9 save | Int. | keep | §9 question 7 for the global option |
| Ratios page | Obs. | keep + fix | Finding 15; §9 question 8 stays |
| ST1 counters | Int. | keep | Event-driven, no scan; the brute-force recount test guards drift |
| ST2 house updates | Obs. | keep + fix | Findings 7, 12. Pin no dip at plan to site |
| ST3 unit updates | Obs. | keep | Matches G4 B2 and B5 (recruits stay units, so Remake's barracks "Initial" is not needed); `UnitTrained` of a warrior must not count |
| ST4 wares | Int. | keep | |
| ST5 page | Obs. | keep | Pin 9 rows in 332; packing rules of ST Q1 |
| ST6 quantity | Obs. | keep | Pin training not in quantity |
| ST7 shortage | Obs. | keep | Pin orange FF8000 and `0` instead of `-`, rows 11, 12 never |
| ST8 click | Obs. | **open** | Finding 12: order across houses and plans, plan selection |
| ST9 refresh | Obs. | keep | Per frame equals Remake's 100 ms timer, counters change only on ticks |
| ST10 left out | Int. | keep | §9 question 2 |
| D1 button | Obs. | keep | Pin icon follows pending mode at c |
| D2 command | Obs. | keep | Pin flip at c+10, restart on a second click |
| D3 flip | Int. | keep | Our tick order gives it without code |
| D4 closed | Obs. | keep + fix | Finding 11 |
| D5 TakeOut | Obs. | keep | Pin offers at the flip, removed on leaving |
| D6 in flight | Obs. | keep + fix | Finding 3. Pin redirect, 5-tick `?` wait, delivery at c..c+10 unaffected |
| D7 skipped houses | Obs. | keep | |
| D8 per-type | Obs. | keep + fix | Finding 15 (town hall); flags stay §9 question 6 |
| D9 closed for worker | Obs. | keep | Pin triangle and grey states |
| D10 worker reaction | Obs. | keep | Pin walk-out on c+1, eating finishes; §9 question 5 |
| D11 messages | Obs. | keep | |
| D12 world | Obs. | keep | |
| P7 repair | Obs. | keep | |
| P8 demolish and site pages | Obs. | keep | |
| P9 worker states | Obs. | keep + fix | Finding 13 |
| P10 woodcutter | Obs. | keep | Pin Fell only never plants, Plant only never cuts |
| P11 damaged | Obs. | keep | |
| X1 commands | Int. | keep | Appended alternatives only; no RNG in commands |
| X2 state | Int. | keep | Per M5 verdict |
| X3 data | Int. | keep + fix | Per finding 2: the exact price inputs, not thousandths |
| X4 events and reads | Int. | keep | |
| X5 save | Int. | keep | |
| X6 RNG | Int. | keep | |
| Hand-over and tick order | Int. | keep | Verified against `world.cpp:1794-1826` |
| Slice list | Int. | **replace** | Findings 4 to 6 |

**Leaks of internal choices into visible behaviour:** the thousandths price form (finding 2) and the replace wording of
R5 (finding 1) both change visible ratios or service order; the real-mode-only check of D6 (finding 3) shifts a store
serf's reaction by 10 ticks. No other internal choice is visible.
