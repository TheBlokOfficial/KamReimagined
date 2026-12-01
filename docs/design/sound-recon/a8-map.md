# A8m: economy events and sounds

Pinned to commit `ab16662` (main, read from `.git/refs/heads/main`). The working tree already holds A7 pieces
(`ProjectileFired`, `ProjectileNear`, `frameEventTicks()`, `onFrame(events, ticks, ...)`); they are not mapped here, only
used as present. Line numbers are of the working tree on that commit. Sources: ADR-0028
(`docs/decisions/0028-sound.md`), design `docs/design/sound.md` (D), research `docs/research/kam-remake/sound.md` (R),
Remake r16397 behaviour (`D:\Projekty\kam_remake_ref`, read only, untrusted).

## 1. Spec for A8

**ADR-0028 slice row (:72).** "A8m, A8 | Economy events and sounds | `sim` events, `SoundDirector` | mapping, 300 | A5".
D:155: "A8 | Economy: house work and worker steps | `sim` events, `SoundDirector`, `house_work.json` | 300 | mapping, A5".
ADR:34: "New sim events carry the tile and are added by the slice that plays them." D:87-88: "New events (house work steps,
worker steps, ...) carry the tile and are appended to the variant in the slice that plays them, after a mapping slice
that fixes the list." D:12-16: catalogue includes "house work, worker steps, tree fall, ... market trade, school ding";
"the house work table and worker step sounds are game data in `assets_src/sound/*.json`, not in code." D:114: "the house
work table, worker steps, citizen table and backups are `assets_src/sound/*.json`." D:84-86: present events "tree felled,
market trade, school training"; "Ranged aim, unit trained and market trade carry ids, not positions; the director looks up
the position and skips a dead handle." D:139-140 (A1..A10 order): A8 depends on A5 (limits). D:20: only battle sounds need
a fully revealed tile; Remake's economy sounds also check fog (below), see open question 1.

**R catalogue rows (R:69-72, 78-79).**

| Event | Sound | Rule | Source |
|---|---|---|---|
| House work | per house type, on one animation step of a work phase, e.g. mill `haWork2` step 0 `sfxMill`; sawmill `haWork2` step 1 `sfxSaw`; mines step 5-7 `sfxMine`; smithies `sfxBlacksmithBang/Fire` on 2 steps per phase | attenuated at house position, gain 0.8-1.5 for a few | `KM_Houses.pas:2077-2115` |
| Swine/stable | random of Horse1-4 / Pig1-4 | random | `KM_HouseSwineStable.pas:79` |
| Builders, farmers, wood and stone | `sfxHouseBuild` (step 3), `sfxDig`, `sfxPave`, `sfxCornCut`, `sfxCornSow` (gain 0.6), `sfxMinestone` (1.4), `sfxChopTree`, `sfxWoodcutterDig` | on a work-animation step | `KM_UnitActionStay.pas:78-91` |
| Tree falls | `sfxTreeDown` | attenuated | `KM_Terrain.pas:3245` |
| Market trade | `sfxnTrade` | attenuated | `KM_HouseMarket.pas:272` |
| School ding | `sfxSchoolDing` at step 28 | attenuated | `KM_Houses.pas:2077` |

Tree fall, market trade and school ding are named in A4's row (D:151) but the director plays only tree fall today (see
section 3); market and school need the work below or a separate decision (question 5).

## 2. Triggers (Remake behaviour) and the sim point

**House work (`KM_Houses.pas:2051-2115`, called once per house tick at :2389, before `IncAnimStep` at :2391).**
`MakeSound` exits if no house action; picks `work` = first of haWork1..5 in `CurrentAction.SubAction`; `step :=
Anim[work].Count`, exits if 0; `step := WorkAnimStep mod count`; exits when the house tile is not fully revealed
(`CheckTileRevelation < 255`, :2074); then a per-type table (:2077-2115, verbatim below). Sound is at `fPosition`,
attenuated, default gain 1. Each listed step fires once per animation loop per tick the step is held (WorkAnimStep rises by
1 per tick), and a work step longer than the loop repeats the sound each loop.

Verbatim table (type: work phase, steps, sound, gain), from `KM_Houses.pas:2077-2115`:

| House | Work | Steps | Sound (ordinal) | Gain |
|---|---|---|---|---|
| School | Work5 | 28 | SchoolDing (72) | 1 |
| Mill | Work2 | 0 | Mill (10) | 1 |
| Coal mine | Work1 | 5 / 24 / ; Work2 7; Work5 1 | CoalDown (15) / CoalMineThud (24) / Mine (20) / CoalDown | 1, 0.8, 1, 1 |
| Iron mine | Work2 | 7 | Mine (20) | 1 |
| Gold mine | Work2 | 5 | Mine (20) | 1 |
| Sawmill | Work2 | 1 | Saw (11) | 1 |
| Vineyard | Work2 {1,7,13,19}; Work5 14; Work1 10 | | WineStep (12); WineDrain (13); WineDrain | 1, 1.5, 1.5 |
| Bakery | Work3 | {6,25} | BakerSlap (23) | 1 |
| Quarry | Work2 {4,13}; Work5 {4,13,22} | | QuarryClink (27) | 1 |
| Weapon smithy | W1 {17,22} Fire(64); W2 {10,25} Bang(63); W3 {10,25} Bang; W4 {8,22} Fire; W5 12 Bang | | | 1 |
| Armor smithy | W2 {13,28} Bang; W3 {13,28} Bang; W4 {8,22} Fire; W5 {8,22} Fire | | | 1 |
| Metallurgists | W3 6 Metallurgists (14); W4 {16,20} WineDrain (13) | | | 1 |
| Iron smithy | W2 {1,16} Metallurgists; W3 1 Metallurgists; W3 13 WineDrain | | | 1 |
| Weapon workshop | W2 {1,10,19} Saw; W3 {10,21} CarpenterHammer (65); W4 {2,13} Hammer | | | 1 |
| Armor workshop | W2 {3,13,23} Saw; W3 {17,28} Hammer; W4 {10,20} Hammer | | | 1 |
| Tannery | W2 5 Leather (22) | | | 0.8 |
| Butchers | W2 {8,16,24} ButcherCut (25); W3 {9,21} SausageString (26) | | | 1 |
| Swine | W2 {10,20} or W3 1 | | ButcherCut (25) | 1 |

(Note: Remake's swine entry is `htSwine` in this case, reusing ButcherCut; the swine and stable beast noises are a separate
mechanism below.) The rows for Coal mine, Smithies etc. above are condensed; the implementer must copy the exact
case into `assets_src/sound/house_work.json` from `KM_Houses.pas:2077-2115`, it is the authority, not this table.

**Swine / stable noises (`KM_HouseSwineStable.pas:66-83`).** Per slot `I` in 0..4 with `fBeastAge[I+1] > 0`: when
`(FlagAnimStep + 20*I) mod 100 = 0`, play `sfxHorse1 + Random(4)` (stables) or `sfxPig1 + Random(4)` (swine) at the house,
fogged out as above (:72). `FlagAnimStep` is a per-house counter incremented every tick (`IncAnimStep`, :2188); its start
value was not found by grep in `KM_Houses.pas` (not verified).

**Worker steps (`KM_UnitActionStay.pas:68-94`; called from `Execute` at :108 only `if fTimeToStay >= 1`, before
`Inc(fUnit.AnimStep)` at :110).** `cycle` = frame count of the unit's `UnitAnim[ActionType, Direction]`, `step =
AnimStep mod cycle`; fog gate on the unit tile (:73); position `fUnit.PositionF`.

- Builder: `uaWork` step 3 HouseBuild (7); `uaWork1` step 0 Dig (2); `uaWork2` step 8 Pave (3).
- Farmer: `uaWork` step 8 CornCut (1); `uaWork1` step 0 CornSow (5), gain 0.6.
- Stonemason: `uaWork` step 3 MineStone (4), gain 1.4 (R writes "sfxMinestone").
- Woodcutter, `uaWork` only: `AnimStep mod Cycle = 3` and direction not N: ChopTree (6); else `AnimStep mod Cycle = 0` and
  direction N: WoodcutterDig (29) (the dig is the sapling planting).

**Tree falls (`KM_Terrain.pas:3239-3245`).** At the felling, if the tile is fully revealed: `sfxTreeDown` at the tile,
attenuated. Same as `TreeFelled` below.

**Market trade (`KM_HouseMarket.pas:272`) and school ding.** Trade plays `sfxnTrade` (Remake file
`Sounds\Buildings\MarketPlace\Trade.wav`, R:12 row, not in `sounds.dat`). Ding is the house table entry above (School,
Work5, step 28).

## 3. Present sim and game points (excerpts)

**`src/sim/include/kr/sim/world_event.hpp:91-98, 164-169, 208-212`** (economy-relevant events already present):

```cpp
    struct TreeFelled {
        TilePos tile;
        std::uint8_t fall = 0;
    };
    ...
    struct UnitTrained {
        EntityId<Unit> unit;
        EntityId<House> house;
    };
    // economy-g5-market-panel.md M9: market `house` ran at least one trade (the game plays its sound).
    struct MarketTraded {
        EntityId<House> house;
    };
    ...
    using WorldEvent =
        std::variant<UnitDied, UnitRemoved, GroupDied, MeleeStrike, RangedAim, HouseDamaged, HouseDestroyed,
                     HouseStruck, TreeFelled, HouseUnstaffed, HouseExhausted, PlanPlaced, PlanRejected,
                     PlanRemoved, WareOrderCompleted, UnitTrained, MarketTraded, GroupSplit, HandWon,
                     HandLost, ProjectileFired, ProjectileNear>;
```

Raised at `src/sim/src/tree_growth.cpp:191` (`TreeFelled{.tile = tile, .fall = felling.fall}`), `src/sim/src/market.cpp:87`
(`MarketTraded{.house = id}`), `src/sim/src/school.cpp:181` (`UnitTrained`, the trainee leaves, not the ding).

**`src/game/src/sound_director.cpp`** (present; only the pieces A8 touches).

```cpp
        constexpr std::size_t kTreeDown = 28;                      // :14
        constexpr std::size_t kHouseDestroy = 71;                  // :15
        enum EventKind : std::uint32_t { KindStrike = 1, KindHouseStruck = 2, KindBattleCry = 3,
                                         KindDeath = 4, KindCryVoice = 5 };   // :34-40
        std::pair<float, float> centreOf(sim::TilePos tile) noexcept {        // :42-44
            return {static_cast<float>(tile.x) + 0.5F, static_cast<float>(tile.y) + 0.5F};
        }
    ...
    SoundDirector::SoundDirector(audio::Audio& audio, const data::SoundBank& bank) : m_audio(audio) {
        const auto load = [&](std::size_t ordinal) {               // :57-62
            if (const data::SoundClip* clip = bank.clip(ordinal)) {
                m_effects[ordinal] = m_audio.addSound(clip->samples, clip->sampleRate);
            }
        };
        load(kTreeDown); load(kHouseDestroy); ...                  // :63-78
    }
    void SoundDirector::play(std::size_t ordinal, Spot at) {       // :215-219
        if (ordinal != 0 && ordinal < m_effects.size() && m_effects[ordinal]) {
            (void)m_audio.playSoundAt(*m_effects[ordinal], at.first, at.second);   // no gain parameter
        }
    }
    void SoundDirector::onFrame(std::span<const sim::WorldEvent> events, std::span<const std::uint32_t> ticks,
                                const sim::World& world, std::uint8_t localHand, float listenerX,
                                float listenerY) {                 // :264-308
        m_audio.setListener(listenerX, listenerY);
        for (std::size_t i = 0; i < events.size() && i < ticks.size(); ++i) {
            const std::uint32_t tick = ticks[i];
            std::visit([&](const auto& e) { using Event = std::decay_t<decltype(e)>;
                ... else if constexpr (std::is_same_v<Event, sim::HouseDestroyed>) {
                        play(kHouseDestroy, {static_cast<float>(e.tiles.x0 + e.tiles.x1) * 0.5F,
                                             static_cast<float>(e.tiles.y0 + e.tiles.y1) * 0.5F});
                    } else if constexpr (std::is_same_v<Event, sim::TreeFelled>) {
                        play(kTreeDown, centreOf(e.tile));          // :302-303, no fog check
                    }
            }, events[i]);
        }
    }
```

`sound_director.hpp:94-95`: `std::array<std::optional<audio::SoundId>, 74> m_effects;` indexed by the `sounds.dat`
ordinal (`TKMSoundEffectOriginal`, R:12-68, `KM_ResSound.pas:12-68`): economy ordinals 1-29, 63-65, 66-69, 72 all fit in
74. Not played today: MarketTraded, UnitTrained (no market or school sound), house work, worker steps. `play()` has no
gain argument (A6 voices pass `kVoiceGain` through `m_audio.playSoundAt(clip, x, y, gain)`, `:129`), so the gains 0.6,
0.8, 1.4, 1.5 need `play(ordinal, at, gain = 1)`. `Audio` lives at `kr/audio/audio.hpp` (not read).

**House work state in `sim`.** Steps are not stored; they derive from the tick. `src/sim/include/kr/sim/house_animation.hpp:17-26`:

```cpp
    struct HouseAnimation {
        HouseWorkState state = HouseWorkState::Empty;
        // Work1..Work5 of the worker's current house step, kept through the 1-tick wait after the last one;
        std::optional<data::HouseAction> work;
        // KaM Remake WorkAnimStep: tickCount() - House::workAnimStart, 1 after the tick a house step starts.
        std::uint32_t step = 0;
    };
```

`src/sim/src/house_work.cpp:1141-1153` computes it (`.step = world.tickCount() - house.workAnimStart`, `work` from the
worker's `WorkTask::step` into `houseEconomy()[type].houseSteps[...].action`); a school gets `work` and `step` from
`trainingPhase` (`:1127-1140`, Work1.. per phase, `step` = ticks into the phase). `workAnimStart = m_tick - 1` is set at
`house_work.cpp:871, 878, 1085`. The house loop is `World::updateHouses()` (`src/sim/src/citizen_home.cpp:103-125`,
called from `world.cpp:953` after the units): it is the natural place for a per-tick `MakeSound` equivalent (Remake does
it in the house `UpdateState`).
`houseAnimation()` is used today only by the renderer (`src/game/src/unit_sprites.cpp:500`), so the director cannot poll
it: a frame carries up to `5 x speed` ticks and a sampled step would miss triggers.

`HouseEconomy` (`src/data/include/kr/data/work_plans.hpp:179-200`) holds `workFrames` (Work1..5 frame counts, the
`Anim[work].Count` of `MakeSound`) and `houseSteps`, so sim has the modulus.

**Worker animation in `sim`.** All worker work animations (builder, farmer, mason, woodcutter) run through the same
animated stay. `src/sim/src/unit_walk.cpp:334-344`:

```cpp
        const auto* stay = std::get_if<StayAction>(&unit.action);
        const bool animated = stay != nullptr && stay->animate;
        ...
        if (animated) {
            ++unit.animStep;
        }
```

with `StayAction{ticksLeft, locked, anim (data::UnitAction Work/Work1/Work2/...), animate}` (`unit.hpp:89-107`).
Starters: builders `build_dig.cpp:70-73` (Work1 dig), `build_hit.cpp:179-184` (Work, house hits),
`build_field.cpp:35-41, 103, 184-255` (Work1/Work2 road and field plans; `fieldStay`); field workers
`house_work.cpp:188-192` (`playWorkPhase`, `anim = phase.animation`, `animStep = 0`). The animation's frame count per
direction is `data::UnitCombatTraits::{workCount, work1Count, work2Count}` (`unit_types.hpp:184-189`), already used by
`house_work.cpp` (`workFrames`, `phaseTicks`). So the single point `unit_walk.cpp:342` can raise a worker-step event:
`unit type, anim, direction, (animStep mod frames)` against a data trigger list. The unit needs `stay->ticksLeft`
semantics checked (Remake's `fTimeToStay >= 1`, :108; here open-ended stays have `ticksLeft = 0`): question 4.

## 4. Design findings

**New events (each carries the tile; `sim` raises, `game::SoundDirector` plays).** Appended to the variant after
`ProjectileNear` (the append is a conflict point with A7: land A7 first, or A8 appends after whatever A7 adds).

- `HouseWorkSound { TilePos tile; std::uint8_t houseType; HouseAction work; std::uint8_t step; }` raised in the house
  per-tick pass (`updateHouses`, `citizen_home.cpp:103`) when `(type, work, animStep mod workFrames[work])` is in the
  data trigger list. Position = the house's entrance tile or plan centre: Remake `fPosition` is the entrance tile, so use
  the house entrance tile (not the plan centre `HouseDestroyed` uses).
- `WorkerStepSound { TilePos tile; std::uint8_t unitType; data::UnitAction anim; std::uint8_t step; Direction dir; }` raised
  at `unit_walk.cpp:342` for animated stays of the four unit types when the step matches (builder 3 / 0 / 8, farmer 8 / 0,
  mason 3, woodcutter 3 and 0 by direction). Tile = `unit.tile`; the unit's `PositionF` is its interpolated position, but
  `tile` is enough (the director uses `centreOf` in all cases already).
- `SchoolDing` is not a separate event: `HouseWorkSound` of the School (Work5, step 28) covers it, as in Remake.
- `BeastNoise { TilePos tile; bool horse; uint8_t slot }` for swine and stables, raised in the same house pass
  (`(flagStep + 20*slot) mod 100 == 0`); needs a per-house flag step (open question 3). The Horse1-4 / Pig1-4 pick uses
  `SoundDirector::pick(tick, house slot, kind, 4)` (stateless hash, A6 convention), a new `EventKind`.
- `MarketTraded` (exists, carries only `house`): the director looks up the house position (D:85-86). Needs the Remake
  file `Sounds\Buildings\MarketPlace\Trade.wav`, which is not in `sounds.dat`, so a loader like the click's
  `readWavFile` path (`shell.cpp:217`). Tile lookup is a world read, no sim change.

**Frequency.** House work: one step per house per tick in the worst case, but the trigger list picks 1-3 of 15-30 steps
per loop, so about one event per house per 1-3 seconds; with 60 working houses expect ~20-60 events per second, bursts at
the same tick for houses started together. Worker steps: ~1 per 1-3 s per working builder or field worker, up to ~50
builders or 100 workers. Per-tick raising at 10 ticks per second is not an issue for sim cost; it is the slot budget that
matters. The 3/4 and 1/2 rules and the 32-tile cut (A4, A5) already bound these: all economy sounds are attenuated and
admitted through `audio::admit`; no new rule is needed. A per-effect cap (for example, at most 2 sounds of one effect
per frame, so ten sawmills starting at the same tick do not crowd out the rest) is optional and not in Remake: omit it
and keep behaviour (recommendation). Fast-forward (up to 5 ticks per frame) delivers sounds of several ticks at once,
already accepted in ADR:30.

**Events that are not new.** `TreeFelled` (present) only needs the fog check Remake has (`KM_Terrain.pas:3244`); today
`SoundDirector` plays it without `fullyRevealed` (`sound_director.cpp:302-303`). It is a small fix, same slice.

**Data (D:114, D:16).** One file `assets_src/sound/house_work.json`: per house type key, a list of
`{work, steps[], effect, gain}`; and `worker_steps.json` or a section of it with `{unit, anim, step, effect, gain}`
including the woodcutter's direction rule. Effect names map to the 78 semantic ids (`effects.json`, D:114; not in the
tree yet, only `voices.json` exists in `assets_src/sound/`). The data parser is a critical test (parse, unknown house or
effect name rejected). `sim` must know only (house, work, steps) and (unit, anim, step, direction rule), not effect
names or gains (the sim knows nothing of listeners, ADR:28): so the trigger columns come from the same JSON through a
`data` reader, the effect and gain columns are read by `game`. Alternative that avoids sim reading sound data: raise the
event for every (house, work, step) and let the director filter (about 500 events per second at 50 working houses, trivial
to produce, wasteful in the frame vectors). Recommendation: filter in sim with the `data` table.

**Split recommendation.** A8 as one slice is over the 300-line budget: data tables and parser (~120), sim events and the
two raising points (~100), director dispatch, gain parameter and fog (~120), market and school loader plus tests (~100),
plus a scenario test. Split: **A8a house work (~280)**: `house_work.json`, `HouseWorkSound`, `updateHouses` trigger, director
dispatch with gain, TreeFelled fog fix, school ding. **A8b worker steps (~250)**: `worker_steps.json`, `WorkerStepSound`
at `unit_walk.cpp:342`, mason and woodcutter gains. **A8c (~150, optional)**: swine and stable noises, market trade
(`Trade.wav` loader). A8c depends on questions 3 and 5.

## 5. Open questions

1. **Fog check for economy sounds.** Remake gates house work, worker steps, tree fall and beast noises on a fully
   revealed tile (`KM_Houses.pas:2074`, `KM_UnitActionStay.pas:73`, `KM_Terrain.pas:3244`, `KM_HouseSwineStable.pas:72`),
   not only battle sounds as D:20 words it. Recommendation: apply `sim::fullyRevealed(world, localHand, tile)` to all A8
   sounds in the director, and correct D:20 to "world sounds" in the same slice.
2. **Where the step is evaluated.** Remake's `MakeSound` runs before `IncAnimStep`; our `HouseAnimation::step` is "1 after
   the tick a house step starts" (`house_animation.hpp:22`), so a naive `step mod count` is off by one against Remake.
   Recommendation: evaluate with `step - 1` (or at the point where Remake's WorkAnimStep value is read) and pin it with
   a scenario test on a mill (`Work2` step 0 fires once per loop).
3. **Beast noise phase.** Remake's `FlagAnimStep` (house-local, from creation; start value not verified) decides the
   phase of the 100-tick cycle. Recommendation: use `(tickCount() - houseCreationTick + 20*slot) mod 100 == 0` (creation
   tick already tracked: `world_houses.cpp:54` sets `workAnimStart = m_tick`), a deviation only in phase, not rate; note in
   deviations.md only if the owner asks.
4. **Open-ended stays.** Remake plays worker sounds only while `fTimeToStay >= 1`; sim's work stays are `ticksLeft = 0`
   (open ended, ended by the task). Recommendation: raise the event from the animated stay regardless, and check one
   scenario (builder dig, farmer sow) that the count matches Remake's per-loop count; the last loop's final tick differs at
   most by one sound.
5. **Market trade and school.** `sfxnTrade` is a Remake file, not `sounds.dat`; A4's row names it but the code does not
   play it. Recommendation: leave market trade to A8c with the file loader, play school ding in A8a (it is `sounds.dat`
   72). Gains 0.6, 0.8, 1.4, 1.5 need a `play(ordinal, at, gain)` overload (small).
6. **Gain 1.5 above `kMaxGain` 1** (D:30-31): the clamp mirrors OpenAL defaults; whether gains of 1.4-1.5 are audible
   depends on the owner's listening check. Recommendation: pass the gains through unchanged; the owner tunes `kMaxGain`.
