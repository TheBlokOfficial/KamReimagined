# G6 mapping: chart sampling (sim), tabs and spoiler rule (game)

Pinned to commit `ab16662` (main HEAD; `.git/refs/heads/main` = `ab1666233ea1...`; no shell, so read from the ref file).
Tags: O = Observable, I = Internal. Remake paths are under `D:\Projekty\kam_remake_ref` (read-only).

## Spec rows (verbatim)

[mission-goals-end.md](../mission-goals-end.md) line 15 (results screen, chart part):
> a right panel of four chart tabs ... Charts: army, citizens, houses and resource production over time; the screen opens on Army; Citizens, Houses and Resources are disabled on fighting maps; AI lines are shown only after a win, also when the game continued after a win by the local hand.

Line 44 (save):
> Per hand: the goal list and an outcome `Playing | Won | Lost`, saved and hashed (a world save version bump, the next free version at merge). A loaded save stays decided. Result-row counters (slice G5) and chart history are saved too.

Line 56 (statistics, chart sentences):
> Charts are sampled series in `sim`, appended every 150 ticks (30 in fighting missions); the period is passed in the setup call and saved because `sim` does not know the mode. History is append-only, so the hash covers the sample count and the newest sample, not the whole history.

Line 78 (slice table): `| G6 | Charts: sampling, tabs, spoiler rule (split if over 300) | sim, game | ~300 | yes |`.

Review [mission-goals-end-review.md](../reviews/mission-goals-end-review.md):
- line 27: `Charts, sampling 150/30, spoiler rule | O | keep | Add: Citizens/Houses/Resources tabs disabled on fighting maps; spoiler also lifts when the game continues and the local hand has won; opens on Army.`
- line 37: `Chart series in sim, saved and hashed | I | keep, open | F7 (hash cost, sampling period source).`
- lines 71-74 (F7): "**[minor] Charts: period and hash.** The 150/30 period depends on build/fight mode, which `sim` does not know: pass the period in the setup call (state, saved). A 2-hour match is ~480 samples x ~31 series x hands; hashing the whole history every hashed tick is O(match length). Prefer hashing the sample count plus the newest sample (history is append-only and was hashed when written)."

Research [mission-end.md](../../research/kam-remake/mission-end.md):
- lines 42-46 (layout): right panel at (400,100), 630x420; four flat tab buttons 208x20 (Army sprite 53 at 40,0; Citizens 588 at 40,22; Houses 587 at 252,0; Resources 360 at 252,22), chart 610 wide below at y=46 with a 150 px legend, a "More statistics" button (not in scope); opens on Army.
- lines 63-69 (charts): "Army = instantaneous army size over time; Citizens; Houses; Resources = per-ware production lines (only wares with any non-zero value; ware title and GUI colour). Chart data are per-hand arrays sampled in `Stats` (`CHARTS_SAMPLING_FOR_ECONOMY = 150` ticks = 15 s, `..._TACTICS = 30` = 3 s, `KM_Defaults.pas:404-405`). X axis maximum = `Tick div 10` (seconds). Titles: TX 266-270, "No data" 271. Human lines coloured by flag colour; AI hands of the same colour are summed into one line. Citizens/Houses/Resources tabs are disabled for non-normal missions (tactic maps) (`:323-325`). **Spoiler rule:** AI lines are hidden unless the result is win, replay end, or the game continues and my AI-state is "won"; so a defeat or cancel shows only the player's lines (`:166-171, 273-321`)."

## Remake details read here (new, beyond the research doc)

| # | Fact | Tag | Source |
|---|---|---|---|
| R1 | Sampling runs per hand in the hand's update: `if (aTick mod period = 0) or (aTick = 1) then Stats.UpdateState`; period = 150 for `mmBuilding`, 30 for `mmFighting` (mission mode, not SET_TACTIC itself). The first sample is tick 1. | O | `KM_Hand.pas:2128, 2226-2229, 2309-2316` |
| R2 | One sample per hand holds: houses = sum over types of `Initial + Built - SelfDestruct - Lost` (= finished houses alive); citizens = citizens alive minus recruits (recruits excluded on purpose, they swing 50-100 at peacetime end); per ware (`WARE_MIN..WARE_MAX`) = cumulative `Produced`; army = alive warriors, per type and summed (`utAny`). Remake also keeps Total/Defeated/Lost army kinds, used only by the MP page. | O | `KM_HandStats.pas:1027-1071, 1014-1024, 352-364, 592-599` |
| R3 | SP page lines: Army, Citizens, Houses = one line per enabled hand (name, flag colour); AI hands of equal colour are summed into one line, shown only if `showAIResults`. Wares = the human hand's lines only, one per ware whose series has any non-zero value, ware title and GUI colour. Hidden spoiler states: defeat, cancel. | O | `KM_GUIGameResultsSP.pas:166-170, 256-326` |
| R4 | `MaxLength` = sample count of the human hand; `MaxTime` = `Tick div 10` seconds; the x axis therefore stretches the samples over the whole game time. | I | `KM_GUIGameResultsSP.pas:246-254` |
| R5 | Chart widget (not read in full): dashed horizontal grid lines, dashed vertical time ticks with a time string, a legend of `LegendWidth` (150), the leading flat stretch of the samples is trimmed (`firstVarSample`, `KM_ControlsChart.pas:234-244`), hover highlights one line (pink), a peacetime marker (MP). Colours `KM_Defaults.pas:1061-1067`. Layout and look are the implementer's to match from `KM_ControlsChart.pas:344-503`. | O | `KM_ControlsChart.pas` |
| R6 | Save format in Remake: count, then each array `count` long. Ours: see plan. | I | `KM_HandStats.pas:905-912` |

## Code: what the implementer touches

`src/sim/include/kr/sim/hand_stats.hpp:35-74` (struct after G5; chart storage goes here or beside it):
```cpp
struct HandStats {
    std::vector<HouseStats> houses; // by house type id, one per type of the world
    std::vector<UnitStats> units;   // by unit type id, one per type of the world
    std::uint32_t citizensLost = 0;
    ... warriorsLost, unitsKilled, citizensTrained, warriorsEquipped, housesBuilt, housesLost,
        housesDestroyed, housesSelfDemolished = 0;
    std::uint32_t warfareProduced = 0;
    friend bool operator==(const HandStats&, const HandStats&) = default;
    // The sizes are the world's type counts, written once by World::visit, not here.
    template <class Ar, class Self> static void visit(Ar& ar, Self& self) {
        for (auto& house : self.houses) { ar.value(house.quantity); ar.value(house.wip); ar.value(house.open);
            ar.check(house.open <= house.quantity); }
        for (auto& unit : self.units) { ar.value(unit.quantity); ar.value(unit.training); }
        ar.value(self.citizensLost); ... ar.value(self.warfareProduced);
    }
};
```
G5 pattern (session 135): fields appended at the end of `visit`; counters bumped inside `World` at the event
(`unit_death.cpp:39-44`, `school.cpp:176`, `barracks.cpp:72`, `world_houses.cpp:101,475`); the recount
`handStatsHold` (`src/sim/src/world_check.cpp:257-261`) was changed to compare only `houses` and `units`:
```cpp
// The result-row counters only grow at events, so nothing recounts them and they are not compared.
return valid && std::ranges::equal(counted, m_handStats, [](const HandStats& lhs, const HandStats& rhs) {
                   return lhs.houses == rhs.houses && lhs.units == rhs.units; });
```
Warfare counter, the model for a per-ware counter, `src/sim/src/house_work.cpp:312-317` (called at `:891` with
`economy.outputs[slot], economy.resProduction` and at `:1099` with `*work->product`):
```cpp
void countWarfare(HandStats& stats, const data::WareTable& wares, std::uint8_t ware, std::int8_t count) noexcept {
    if (isArmsWare(wares, ware) && count > 0) { stats.warfareProduced += static_cast<std::uint32_t>(count); }
}
```
Hand stats saved, `src/sim/src/world_save.cpp:198-201` (type counts written just before, `:190-194`):
```cpp
for (auto& stats : self.m_handStats) { HandStats::visit(ar, stats); }
ar.marker("goals");
```
Hash: `world_save.cpp:484-487` `World::hashState` = `HashArchive archive(hasher); visit(archive, *this);`, so the hash is
the whole saved layout; a history that is only partly hashed needs an archive-type branch (archives:
`src/core/include/kr/core/archive.hpp:75,119,174,206`, each has `kLoading`; there is no "hashing" flag, so use
`std::is_same_v<Ar, core::HashArchive>` or add a trait there).

Tick: `src/sim/src/world.cpp:935-990`; goals are judged last (`:989-990`):
```cpp
        // ADR-0025: after every change to the hand statistics, so a goal is decided in the tick it is met.
        updateGoals();
```
(`++m_tick` is the first statement at `:936`, so the sampler `if (m_tick % period == 0 || m_tick == 1)` goes after
`updateGoals()`, reading the final stats of that tick.) Storage today: `world.hpp:1400` `std::array<HandStats, kMaxPlayers> m_handStats;`
(`kMaxPlayers = 27`, `src/sim/include/kr/sim/house.hpp:18`); reader `world.hpp:199-201`; reset `world.cpp:115`.

Setup-call precedent, `world.hpp:184-187` `bool setGoals(std::uint8_t hand, std::vector<Goal> goals);` ("State: saved and hashed"),
called from `src/content/src/world_assembly.cpp:409-415`:
```cpp
sim::World buildWorld(OriginalMap& map, const SimData& data, std::uint64_t matchSeed, PopulatedIds* ids) {
    sim::World world = makeWorld(std::move(map.terrain), data, matchSeed);
    const PopulateFailures failures = populateWorld(world, map, ids);
    std::vector<MissionGoal> goals = map.goals;
    addDefaultGoals(world, map.defaultGoals, goals);
    setMissionGoals(world, goals, data.goalSets);
```
Fight mode is known in `assembleMatch`, `src/content/src/match_assembly.cpp:89-97,104-111`:
```cpp
if (info && info->playableAsSp && !info->special && !info->coop) {
    bool fight = request.fightMode;
    const data::MissionReadResult mission = data::readMission(sibling.replace_extension(".dat"));
    fight = fight || std::ranges::any_of(mission.script.commands, [](const data::MissionCommand& c) {
                return c.name == "SET_TACTIC"; });
    map->defaultGoals = fight ? DefaultGoals::Fight : DefaultGoals::Build;
}
...
sim::World world = buildWorld(*map, sim, request.seed);
... .mode = request.fightMode ? MissionMode::Fight : MissionMode::Build,   // :109
```
Trap: `fight` (with SET_TACTIC) is computed only inside the SP-playable branch, while `MatchSetup::mode` (`match_assembly.hpp:18,27`)
uses `request.fightMode` alone, so a SET_TACTIC map without the request flag is Fight for goals but Build for `mode`.
Scenario files set `defaultGoals` at `scenario_build.cpp:391` (`imported.map->defaultGoals = file.defaultGoals;`, values `none|build|fight`,
`scenario_parse.cpp:172-182`).

Version: `src/sim/include/kr/sim/world_save.hpp:20` `inline constexpr std::uint32_t kWorldSaveVersion = 79;` (G5 took 79; G6 is 80 or the
next free at merge). Also hashed into the rules fingerprint `src/content/src/save_file.cpp:232`. Version history test
`tests/sim/world_save_test.cpp:259-265` (`struct SaveVersion{version, fingerprint}`, "Append-only: one row per kWorldSaveVersion"),
last row `:360`, count check `:1301`:
```cpp
        SaveVersion{78, 0x3FA9'EAE1'194C'4BDAULL}, // World m_goals and m_outcomes (ADR-0025)
        SaveVersion{79, 0x072B'0CFC'DD1B'13F2ULL}, // HandStats result-row counters (ADR-0025 G5)
...
    const std::uint64_t fingerprint = kr::sim::worldSchemaFingerprint(schemaWorld());   // :1294
    CHECK(kSaveVersions.size() == kr::sim::kWorldSaveVersion);                          // :1301
```
`worldSchemaFingerprint` `src/sim/src/world_save.cpp:116-137` runs `World::visit` with a `SchemaArchive`; `schemaWorld()` (test, `:160`) is a
small world, so a chart history that is empty there shows only its count: the new row's fingerprint needs a sample in
`schemaWorld()` or a count-only layout, otherwise the row is computed from whatever the test world has (run once to get it).

Results screen, `src/game/src/panel_ui.cpp:92-166`, header `src/game/include/kr/game/panel_ui.hpp:105-137`:
```cpp
m_resultsRoot = m_tree.addPanel({}); ... m_resultsLayout = m_tree.addPanel({}, m_resultsRoot);   // 1024x768 layout, centred
... backplate (left rows) at kResultsRowsX-10, kResultsRowsY-10 ...                              // :103-118
m_resultsRestart = m_tree.addMenuButton({kResultsButtonX, kResultsRestartY, ...});               // :119
void PanelUi::showResults(std::optional<ResultsKind> kind, bool restartable, const sim::HandStats& stats,
                          std::int32_t width, std::int32_t height)                                // :128
```
`enum class ResultsKind : std::uint8_t { Won, Lost, Canceled };` (`panel_ui.hpp:105`). Called from
`src/game/src/match_screen.cpp:166-168` with `m_session.world().handStats(m_input.localHand())` and no mode or world, so the chart needs
`const sim::World&` (or a chart-data view) plus `MissionMode` and the player colours passed in. The results are opened by
`MatchScreen::openResults` (`match_screen.cpp:112-118`); mid-game open (Statistics button) passes no result kind today only via the hold popup
(`:160-166`, `m_results` set from `matchOutcome()`).

Drawing primitives: none for charts. `ui` has `widgets.cpp` (bevel, buttons, labels, images) and `column_list.hpp`; no chart/plot/legend widget
(grep `Chart|Polyline|plot` in `src/ui`, `src/render`: no hits). `render::UiDrawList` (`src/render/include/kr/render/ui_draw_list.hpp:158-171`)
has `fillRect`, `sprite`, `glyph`, `line`, `quad`, scissor. `UiLine` is 1 px and axis-aligned only (`:112-124`, "other lines draw nothing"), so
grid and axes are fine, but a series line needs `UiQuad` (a convex quad, `:126-141`) per segment (thick diagonal segment) or `fillRect` steps. A
chart control (draw hook in `ui`, or a `PanelUi` draw pass) is new work. Flat tab buttons with the sprites 53/588/587/360 (`m_tree.gui(n)`,
used at `panel_ui.cpp:84`) are sprite buttons: check that `tree` has a flat sprite button (`addGameButton` is the text kind).

Wares have no colour: `assets_src/wares/wares.json` entries are `{"id","key","nameText","icon","group"}` (e.g. `:19` wooden_shield, group
`arms`), with no GUI colour. The Resources tab needs a colour per ware: from Remake `gRes.Wares[..].GUIColor` (read the table in
`KM_ResWares.pas`; not read here) into wares.json (a data change, then not "new graphics").

## Design findings

1. **Where sampling runs.** One `World::sampleCharts()` after `updateGoals()` at `world.cpp:990`, guarded by
   `m_tick % m_chartPeriod == 0 || m_tick == 1` (Remake R1). A world-level `m_chartPeriod` (uint32, 0 = no sampling, for rules worlds) and one
   shared sample count make every hand's series equally long, so the x axis is shared. Reads only `m_handStats`, no event hooks.
2. **Series per hand (R2, R3).** Per sample and hand: `army` (alive warriors, `isWarrior`, from `units[type].quantity`), `citizens` (alive citizens
   minus recruits), `houses` (sum of `houses[].quantity`), and `produced[ware]` cumulative. All fit `uint32` (or `uint16` for army/citizens/houses).
   The only new counter is per-ware produced: a `std::vector<uint32_t> waresProduced` in `HandStats` (size = the world's ware count, written like
   `houses`/`units`), bumped at the two `house_work.cpp` sites where `countWarfare` already stands (generalise it: every ware, `count > 0`; keep
   `warfareProduced`). Open: Remake also counts market trades into Produced (W3, I); ours should not.
3. **Storage shape.** `struct ChartSample {uint32 army, citizens, houses; std::vector<uint32> wares}` is heavy; prefer column vectors per hand
   (`std::vector<uint32_t> army, citizens, houses; std::vector<uint32_t> wares` flat, `count * wareCount`), append-only, all integer, no float.
   Cost: 480 samples x (3 + ~28 wares) x 4 B = ~60 KB per hand; 27 hands = 1.6 MB in the worst case, so record only hands that are active
   (any house, site or unit at tick 1; the same "enabled hand" idea as `handPlaced` in `world_assembly.cpp:40`) and mark the rest by an empty
   history. Fight missions at 30 ticks make a 30-minute match 600 samples, same order.
4. **Save.** After the `HandStats` loop at `world_save.cpp:198-200` (before the `"goals"` marker) or inside `HandStats::visit`: `m_chartPeriod`, the sample
   count (`ar.count(n, cap)` with a sanity cap such as 1<<16, as `goals` use `kMaxGoalsPerHand`), then each series `n` long. Load check: all series
   equal length, `count <= m_tick / period + 1`. History does not enter `handStatsHold` (not recountable, like the G5 counters). Bump
   `kWorldSaveVersion` to the next free (80 at this commit) and append the test row.
5. **Hash.** `hashState` goes through the same `visit`, so the whole history would be hashed each time (F7). Plan: in the visit, write the full
   history only when `Ar` is a save/load archive; for `HashArchive` write `m_chartPeriod`, the count and the newest sample of each series. The
   schema fingerprint (`SchemaArchive`) must see the same field kinds (a sample's types), so give the history a fixed "newest sample" visit
   that every archive runs and a history-body visit that is skipped for `HashArchive` only. Decide the archive-type branch with the
   `core` owners (a trait next to `kLoading`).
6. **Period source.** `World::setChartPeriod(std::uint32_t)` next to `setGoals`, called from `buildWorld`. `OriginalMap` gets the fight flag
   next to `defaultGoals` (set where `fight` is computed, fixing the SET_TACTIC trap above, also the `.mode` at `match_assembly.cpp:109`).
   Scenario files: derive from `defaultGoals == Fight` (or an explicit key); `--map` without sibling info: from `request.fightMode`.
7. **Game side.** Tabs (Army, Citizens, Houses, Resources, opening on Army); the last three disabled when `MatchSetup::mode == Fight` (R3, review);
   a chart control that draws grid, one line per hand (colour = `playerColors[hand]`, equal-colour AI hands summed, Remake) and the legend;
   `x` axis max = `tick / 10` seconds with time-string ticks; empty case "No data" (TX 271); titles TX 266-270. Spoiler:
   `showAI = kind == Won || (mid-game and world.handOutcome(localHand) == Won)`; otherwise only the local hand (and human-controlled
   hands) are drawn. All lines from `World` getters, so the draw reads `const sim::World&` and `MissionMode`.

## Split recommendation

Yes, split (spec says "split if over 300"; the estimate is ~450 with tests).

| Slice | Content | Lines | Save bump |
|---|---|---|---|
| G6a (sim, content) | `waresProduced` counter + `setChartPeriod` + sampler + series storage + save/hash + period from `assembleMatch`/scenario + SET_TACTIC fix + scenario vocabulary for `chart*` expectations (count, newest sample) + version row + 2 scenarios (sampling every 150 / 30, save/replay) | ~180 | yes |
| G6b (game, ui, data) | wares.json ware colours (or a game-side table), chart control (axes, grid, series quads, legend), four tab buttons and disabling on Fight, spoiler rule, "No data", wiring of world/mode/colours into `showResults` | ~220 | no |

G6b depends on G6a's getters (`chartCount(hand)`, `chartSeries(hand, kind, ware)`).

## Open questions (recommendation each)

1. Which hands get series? Recommend: hands active at tick 1 (any placed house, site or unit), others empty; the game draws only hands with a non-empty history.
2. Army = all warriors including those in barracks queues? Recommend: alive warriors only (`isWarrior`, units' `quantity`), as Remake `GetUnitQty`.
3. Wares series for AI hands? Recommend: stored for all active hands (needed for nothing now, but the cost is small), drawn for the local hand only (R3).
4. Market-traded wares in Produced (Remake W3)? Recommend: no (ours counts house production only, like `warfareProduced`).
5. Ware colours: Remake `GUIColor` per ware into `wares.json`; recommend yes (data, not graphics), read from `KM_ResWares.pas` in G6b.
6. Trim the flat start of a series (R5)? Recommend: yes, an Observable detail of the look.
7. Sample at the results open (Remake commented it out, `GUIGameResultsSP.pas:159-164`)? Recommend: no, the charts end at the last sample.
8. Chart hash only count and newest sample is cheap but a divergent old sample is not caught: accept (history was hashed when written; F7).
