Commit 980a6a5

# G5 slice 10 mapping: ware distribution sim (data table, hand state, SetWareDistribution, demand cap and lowering)

## Verdict

Small and clean. Demand creation is not in `logistics.cpp`: it is `World::updateInputDemand` (`world.cpp:794`), which
already has the cap shape (`min(queuedCap - queued, totalCap - (wareIn + queued))`), so R3 is one replaced term:
`totalCap` becomes `distr(hand, ware, house type)` for a non-town-hall house. R4 lowering is already what a negative
`change` does (cuts only `openDemand`, never `inTransitDemand`). `logistics.cpp` only reads `openDemand` and needs no
edit for R1-R4 (it is slice 12's file). Save version is 64 today (slice 23's store flags, `tests/sim/world_save_test.cpp:314`
is the last `kSaveVersions` row); this slice makes it 65 and needs a row 65. Line numbers in `command.hpp`,
`command_codec.cpp`, `world.cpp`, `house.hpp` may shift by a few lines (parallel slice 23 work).

## 1. Spec extract

`docs/design/economy-g5-market-panel.md:92-95` (§3):

- R1 Table: "Per hand 16 bytes: 4 wares (iron ore, coal, timber, corn) × up to 4 houses, range 0..5, as DS §1. The slots, the order and the defaults (iron 5, 5; coal 3, 5, 3, 3; timber 2, 5; corn 4, 5, 3) come from a data file beside `houses.json` and load into the hand's table at game start. Any other (ware, house type) pair reads 5 and cannot be set"
- R2 Command: "`SetWareDistribution{ware, house, value}` by indices into the data table. Gate: own hand, indices in the table, value 0..5 (an out-of-range value is dropped, as the script actions do, DS §1). It applies after the houses of its tick and then re-runs the demand update of every house of the hand in the same call (DS §2.1)"
- R3 Demand cap: "For a finished house, per input ware `distr`: stock plus en route is at most `distr`, and at most 5 are en route (the input cap); `distr` 0 asks for none (DS §2.1 formula: `change = min(5 − needed, distr − resDelivering)`; the Town Hall uses its own gold max, not a ratio). Houses without a setting use 5, so the rule changes nothing for them. After a ware is consumed one new demand per unit is raised while below `distr`"
- R4 Lowering: "Closes every demand of that house and ware not yet assigned to a serf, at once; demands with a serf on the way are marked and excluded from the count but the delivery completes and the ware enters the house (stock may exceed the new ratio, nothing is thrown out). Raising adds the missing demands in the same call (DS §2.2)"
- X1 (`:171`) adds the command to the variant and codec; X2 (`:172`) hand state "the 16-byte distribution table" int, no hashed order; X5 (`:175`) "`kWorldSaveVersion` bumps per slice without migration. In `visit` and `hashState`: everything in X2". §8 `:249`: row 10, files `data`, `world.cpp`, `logistics.cpp`, `command.hpp`, `command_codec.cpp`, 280 lines.

Research `docs/research/kam-remake/economy-g5-distribution.md` (DS), and the Remake source it cites
(`kam_remake_ref/src/hands/KM_WareDistribution.pas:12-17,52-85`):

| Ware (Remake `wt`) | Slot order | Default |
|---|---|---|
| Iron, `wtIron` (see Conflict C1: this is iron bars) | weapon smithy, armor smithy | 5, 5 |
| Coal | iron smithy, metallurgist, weapon smithy, armor smithy | 3, 5, 3, 3 |
| Timber | armor workshop, weapon workshop | 2, 5 |
| Corn | mill, swine farm, stables | 4, 5, 3 |

DS `:9-17` for the table, `:16` "Every other (ware, house) pair is not settable; the getter returns 5 ... range 0..5.
Script actions reject values outside 0..5 and non-listed wares ... no change" (`:17`).

DS `:32` cap formula: "`resDelivering = WareDeliveryCnt - WareDemandsClosing`; `toMax = distr - resDelivering`; `needed = resDelivering - stock`; `toLimit = 5 - needed` (30 for Town Hall); `change = min(toLimit, toMax)`". Here `WareDeliveryCnt` = stock + open + walking orders (`:31`), so `needed` = pieces en route (not closing) and `toLimit` = 5 - en route.
DS `:35`: "After a ware is consumed: `WareDeliveryCnt -= n`, then one new demand per unit while `WareDeliveryCnt < distr`". DS `:36`: "player change (command or script) calls `UpdateDemands` for every house of the hand at once".
DS `:43-45` lowering: "`TryRemoveDemand(n)` ... scans this house's demands newest first and closes every one **not yet assigned to a serf** immediately. Still short of `n` after that: demands whose serf already carries or walks the ware are marked deleted but not cancelled; `WareDemandsClosing` counts them so they are excluded from `resDelivering`. The delivery that is in progress completes and the ware enters the house (stock can exceed the new ratio; nothing is thrown out)." Takes effect at once, on the same call as the change; raising adds the missing demands on the same call. DS `:18`: script docs say a set in the 1st tick does not apply in `OnMissionStart` (not relevant to us; our table loads at game start).

## 2. Code

### Demand count today

`src/sim/src/world.cpp:174-177`:
```
// L5: Z, the pieces of an input a house wants in stock, queued and on their way together.
constexpr std::int32_t kInputDemandCap = 5;
// D8: the town hall's limit of gold asked for and not yet in stock; its total is its maxGold.
constexpr std::int32_t kTownHallQueuedCap = 30;
```
`world.cpp:794-814` `World::updateInputDemand(House&)`:
```
if (house.type >= m_houseEconomy.size() || house.buildState != BuildState::Done) { return; }
const std::size_t inputs = std::min(m_houseEconomy[house.type].inputs.size(), data::kHouseWareSlots);
const std::optional<std::uint16_t> maxGold = m_houseTypes.types[house.type].maxGold;
const std::int32_t queuedCap = maxGold ? kTownHallQueuedCap : kInputDemandCap;
const std::int32_t totalCap = maxGold ? std::int32_t{*maxGold} : kInputDemandCap;
for (std::size_t slot = 0; slot < inputs; ++slot) {
    const std::int32_t queued = house.openDemand[slot] + house.inTransitDemand[slot];
    const std::int32_t change = std::min(queuedCap - queued, totalCap - (house.wareIn[slot] + queued));
    // A negative change ... cancels only demand no delivery has taken yet.
    const std::int32_t open = house.openDemand[slot];
    house.openDemand[slot] = static_cast<std::uint8_t>(change > 0 ? open + change : open - std::min(open, -change));
    m_logisticsDirty = m_logisticsDirty || change > 0;
}
```
Slot index = position in `m_houseEconomy[type].inputs` (a ware id list; `wareSlot`/`inputSlot` map ware to slot). The ware of a slot is `m_houseEconomy[house.type].inputs[slot]` (check field type in `kr/data` house economy header before use; I did not open it).

Callers of `updateInputDemand`: `world.cpp:655` (house activation), `:671` (site completion), `:760`, `releaseDemand` `:816-822` (called by `closeDelivery` `:907` and `retargetDelivery` `:930` when a delivery leaves a slot), `house_work.cpp:852` (after consumption: this is the "one new demand per unit" rule), `inn.cpp:144`, `school.cpp:176`.

Demand opens and closes: `openDelivery` `world.cpp:862-889` (`--openDemand[slot]; ++inTransitDemand[slot]`, serf assigned), `closeDelivery` `:891-920` (`--inTransitDemand`, then `releaseDemand`), `retargetDelivery` `:922-945`. `openDemand(id, ware)` `world.cpp:842-860` returns the slot's `openDemand` for an ordinary house.

### Data file pattern (market ratios, slice 1)

Header `src/data/include/kr/data/market_ratios.hpp:25-51`: `kMarketWareCount`, structs `MarketRatio`, `MarketRatios` (`wareKeys`, `ratios`, `nearTies`), `MarketRatiosResult{table, error; ok()}`, `parseMarketRatios(std::string_view)`, `readMarketRatios(path)`. Loader `src/data/src/market_ratios.cpp`: uses `json_fields` helpers (`expectObject`, `checkKeys(root, {...})`, `requireMember`, `readArray`, `readString`, `readInteger(value, what, out, error, min[, max])`; `src/data/src/json_fields.hpp:27-133`). Checks: counts (`:23,:46,:55,:65`), duplicate key (`:32`), range via `readInteger` minimum (`:70`), pair rules (`:74-79`), unknown key (`:105-108`); errors are `value.error("...")`. `parseMarketRatios` `:125-146`, `readMarketRatios` `:148-159` (reads file, sets `error.file`). Listed in `src/data/CMakeLists.txt:18`; the json is copied to the app data dir in `src/app/CMakeLists.txt:10` (`... wares/wares.json wares/market_ratios.json`). A new file `assets_src/wares/ware_distribution.json` (or beside `houses.json` per R1: `assets_src/houses/`) needs the same two registrations.

Cross-checks against other tables happen in `src/game/src/world_assembly.cpp:137-151` (market ratios ware keys vs `wares.json`, message `"cannot load '<path>': ware N is 'x', wares.json has 'y'"`), then `data.marketRatios = std::move(ratios.table)`. `SimData` member at `src/game/include/kr/game/world_assembly.hpp:44`. The table reaches `World` through the constructor (`world.cpp:335-338`, last param `data::MarketRatios marketRatios`; passed at `world_assembly.cpp:272-274`; stored `m_marketRatios`, getter `world.hpp:216`). A distribution table would be one more constructor parameter (default `{}`, like `marketRatios`), or cross-check house and ware keys in `world_assembly.cpp` and pass resolved ids. Resolve keys with `houseTypes.types[i].key` (`houses.json` keys) and `wares.json` keys.

### Hand state and save

Per-hand arrays sit in `World` beside `m_houseUnlocked`: `world.hpp:1238-1244` (`m_houseUnlocked`, `m_houseLocks`, `m_unitChoices`, `m_handStats`). Saved and hashed through one `World::visitFields` (`world.cpp:2007-2054`): `hashState` (`:2279`) is just `visit(archive, *this)`, so one edit covers X5. Pattern at `:2031-2036`:
```
for (auto& choices : self.m_unitChoices) {
    for (std::size_t chooser = 0; chooser < kUnitChooserCount; ++chooser) {
        ar.value(choices[chooser]);
        ar.check(self.isUnitChoice(static_cast<UnitChooser>(chooser), choices[chooser]));
```
Add the 16 bytes per hand here with `ar.check(value <= 5)`. Public accessor pattern `world.hpp:144,150` (`houseUnlocked(hand, type)`, `unitChoice(hand, chooser)`, with "False/start for a hand >= kMaxPlayers"). `kWorldSaveVersion = 64` at `src/sim/include/kr/sim/world_save.hpp:20`; save test fingerprint rows `tests/sim/world_save_test.cpp:237` (`kSaveVersions`), last row `:314`, assertions `:1147-1150`.

### Latest command (SetStoreAccept, slice 23 in tree) as the pattern

- `command.hpp:205-212` struct, `:216-222` the `Command` variant, "alternatives are only ever appended" (append `SetWareDistribution` after `SetStoreAccept`).
- `command_codec.cpp:127-136`: `EntityId<House>::visit`, `ar.value(...)`, `ar.check(range)`; the final `else static_assert` at `:137` forces an entry.
- `world.cpp:29-43` `kNeedsHand<T>` list (add `SetWareDistribution`); `world.hpp:624` `void apply(std::uint8_t hand, const SetDeliveryMode&)` declarations; apply bodies `world.cpp:1123-1146` (gate: `house == nullptr || house->owner != hand || ...` then `return`).
- Dispatch `world.cpp:1913-1923`: commands are applied in phase 8 after `updateHouses()` (`:1910`), so "applies after the houses of its tick" (R2) holds for free.
- Scenario vocabulary (not in the row's file list): `ScenarioOrderKind::SetDeliveryMode` in `src/data/include/kr/data/scenario_file.hpp:145,190`, parse `src/data/src/scenario_file.cpp:724`, build `src/game/src/scenario.cpp:863-870`. CLAUDE.md wants behaviour tests as scenarios, so an order kind is needed; precedent for demand cap scenarios: `tests/data/scenarios/market_demand_cap.json`, `market_demand_lowered.json`.

## 3. Mapping the 16-byte table

Maps cleanly to our keys (`assets_src/wares/wares.json:3-30`, `assets_src/houses/houses.json:3-31`):

| Ware key (id) | Houses in slot order (type id; its `inputs`) | Default |
|---|---|---|
| iron (6) | weapon_smithy (2; `["coal","iron"]`), armor_smithy (10; `["iron","coal"]`) | 5, 5 |
| coal (5) | iron_smithy (1), metallurgist (15), weapon_smithy (2), armor_smithy (10) | 3, 5, 3, 3 |
| timber (2) | armor_workshop (20), weapon_workshop (19) | 2, 5 |
| corn (9) | mill (22), swine_farm (16), stables (12) | 4, 5, 3 |

All 12 pairs are real inputs of those houses, so each ware has a slot in `inputs`. Unlisted pairs read 5, matching the existing generic cap. Siege workshop (23: timber, iron) and iron smithy iron ore are not settable and read 5. Rows 4 x 4 slots, 4 unused bytes (zeros in Remake) still make 16 bytes; our file may store the real 12 pairs and the hand table can be `std::array<std::array<uint8_t,4>,4>` to keep "16 bytes". Slice 11 reads through a hand accessor to add, for example `World::wareDistribution(hand, wareIndex, houseIndex)` (or `(hand, ware key id, house type)` returning 5 for an unlisted pair) plus the loaded table (`World::distributionTable()` like `marketRatios()` `world.hpp:216`) so the page knows rows, captions and the 2/4/2/3 layout (DS `:74`).

## 4. Gaps and conflicts

- C1 (conflict, label): R1 and DS `:9` say "iron ore (wtIron)". `wtIron` in Remake is iron bars (`KM_WareDistribution.pas:55,75`, houses weapon and armor smithy, which take coal and iron bars; our `houses.json:5,13` confirm `inputs` hold `iron`, not `iron_ore`). The file must use ware key `iron` (id 6), not `iron_ore` (id 3). Fix the R1 wording and DS.
- C2 (decision, R4 "marked"): our model counts `inTransitDemand` in `queued`, so after lowering the in-transit pieces still count toward the cap, and the house stops asking until they arrive. Remake excludes "closing" (marked) ones, so it may open replacement demands while they walk and the stock can end higher than ours. Matches R4 only when no demands are in transit; with 3 en route and ratio 5 to 2, Remake ends at 5, we end at 3. No code today to mark a delivery as closing (`Delivery` has no such flag). Recommend the simple model (in-transit counts; nothing is thrown out), record it as an invisible-in-practice deviation in the slice note or `deviations.md` (owner decides if it counts as visible). Faithful version costs a per-slot `closing` counter plus a delivery flag and save fields.
- C3 (file list): the demand logic lives in `world.cpp`, not `logistics.cpp`; `logistics.cpp` needs no change for R1-R4. Real additions: `world.hpp` (accessor, member, apply decl, constructor parameter), `world_assembly.cpp/.hpp` (load, cross-check, pass), `src/data/CMakeLists.txt`, `src/app/CMakeLists.txt`, scenario vocabulary, `world_save_test.cpp` row 65, plus new data header and cpp. The ~280-line estimate holds only if the scenario vocabulary is counted in.
- C4 (order of rerun): R2 says re-run demand for "every house of the hand"; `updateInputDemand` takes one `House&` and is cheap, so `m_houses.forEachAlive` filtered by owner is enough. `m_logisticsDirty` is set only for `change > 0` (`world.cpp:812`); lowering needs no dirty flag (open demand shrinks; stale pairings are re-validated by the existing logistics pass, `logistics.cpp:45`, `delivery_target.cpp:67,138,215` check `openDemand == 0`). Verify a scenario: lower while a serf is walking.
- C5 (town hall): the Town Hall (`maxGold` set) must skip the table (its inputs `gold` is not in it, so a table lookup returns 5 anyway; keep the `maxGold` branch as is).
- C6 (gate detail): R2 says "indices into the data table"; the codec check must bound the indices by the table size (`ar.check`), and `apply` must re-check since the table is data (`ar.check` cannot see `World`). Value `> 5` dropped in `apply` (as `SetMarketAmount` clamps in `apply`), the codec may check `<= 5` like other range checks (`command_codec.cpp:122,130,136`).
- C7 (mission scripts): DS `:18` notes Remake script actions `PlayerWareDistribution`; our scenario/mission path is not covered by R1-R4 (no mission-file command found). Not in this slice.
- Missing facts: field names of `data::HouseEconomy` (I did not open that header; `m_houseEconomy[type].inputs` is a ware id container, `world.cpp:118,799`); whether the Remake default table could be changed by a later changelog (DS `:21` says none after r16397).
- Parallel work note: `house.hpp` is not touched by this slice (hand state lives in `World`, not `House`), so no conflict there; `command.hpp`, `command_codec.cpp`, `world.cpp` edits are append-only places (variant tail, codec `else if` before `static_assert`, `kNeedsHand` tail, `visitFields` after `m_unitChoices`, apply after `SetStoreAccept`), where a merge conflict with slice 23 is likeliest, and the save version / `kSaveVersions` row 65 may collide if both slices bump.
