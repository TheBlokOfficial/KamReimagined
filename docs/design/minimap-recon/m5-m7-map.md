# Minimap M5, M6 and M7 code map

Pinned to HEAD of `main` (branch ref `refs/heads/main`; the commit hash could not be read, no shell: last known
`1ee5a66` from the session's git status). Excerpts are verbatim, trimmed. Paths relative to the repo root. Orientation
for the minimap API (fit, `pixelToTile`, `minimapAimTile`, view edges): [m3-m4-map.md](m3-m4-map.md).

## M5 topics

### Current builder and fill geometry

`src/game/src/minimap.cpp:320-350` (the only place an object layer can be added; world is at hand)

```cpp
void Minimap::rebuild(const sim::World& world, const sim::TerrainView& seen, const MinimapRebuildKey& key) {
    ...
    const bool whole = key.wholeMap || key.hand >= sim::kMaxPlayers;
    const ExploredBox box = whole ? ExploredBox{} : exploredBox(world.fog().exploredBits(key.hand), seen.width, seen.height);
    m_frame = nextFrame(m_frame, box, seen.width, seen.height, m_settings, whole);
    m_fit = fitFrame(*m_frame, key.imageSize);
    ...
    m_image = renderMinimap(seen, m_kindColors, {m_kindWater, fogLevels}, m_fit);
```

Tile to pixel: `tileToPixel(fit, MinimapPoint{x << 16, y << 16})` (`minimap.cpp:134-143`, fixed 1/65536, image pixels,
not clamped). A tile `(tx,ty)` fills pixels `[floor(tileToPixel(tx)), max(first+1, ceil(tileToPixel(tx+1))))`, clipped to
the drawn area (`fit.offsetX/offsetY/drawWidth/drawHeight`); "at least one pixel" is the max(). `Minimap` holds
`m_settings` (`data::MinimapSettings`), `m_kindColors`, `m_kindWater`; `rebuild` has `world` (units, houses, fog) and
`key.hand`. Image is RGBA, `m_image[(py*size+px)*4]`. Object passes can be separate member functions run after
`renderMinimap` on `m_image` (inputs: world, seen terrain, hand, fit, colours).

### Units and houses on `World`

- Pools: `world.units()`, `world.houses()`; `forEachAlive(f)` const at `src/sim/include/kr/sim/pool.hpp:104`, called as
  `f(EntityId<T>, const T&)` (see `unit_sprites.cpp:578`: `world.houses().forEachAlive([&](sim::EntityId<sim::House>, const sim::House& house)`).
  Slot order.
- Unit fields (`src/sim/include/kr/sim/unit.hpp:827-860`): `UnitType type`, `std::uint8_t owner`, `TilePos tile`,
  `TilePos next`, `bool insideHouse`, `EntityId<House> insideOf`, `logicalTile()` (:897, the tile the unit counts as on:
  nearer of tile/next).
- Animal and dying (`unit.hpp:943-951`):

```cpp
[[nodiscard]] inline bool isDeadOrDying(const Unit& unit) noexcept { ... DieTask / VanishTask }
[[nodiscard]] inline bool isAnimal(const Unit& unit) noexcept { return unit.owner == kNatureOwner; }
```

- No per-animal-species "minimap colour" exists yet; the animal's type is `unit.type` (`UnitType`, from the unit table).
- House (`src/sim/include/kr/sim/fog.hpp:56-74`, the record the main view also draws from): `SeenHouse{slot, generation?, x, y,
  owner, type, buildState, progress, damage, woodSupply, stoneSupply}` and `sim::seenHouseOf(EntityId<House>, const House&)`
  (:74). A live `House` has `owner`, `type`, `x`, `y`, `buildState` (`unit_sprites.cpp:538-543`).
- Footprint: `data::forEachFootprintTile(const HouseTypeDefinition& type, int x, int y, Visitor&& visit)`
  (`src/data/include/kr/data/house_footprint.hpp:29`), visitor `(FootprintTile tile, HousePlanTile)`; type from
  `world.houseTypes().types[house.type]` (`world.hpp:302`, used `game_input.cpp:1008`).

### Visibility for the local hand

`src/sim/include/kr/sim/fog.hpp:139-164`:

```cpp
[[nodiscard]] FogMode mode() const noexcept
// Both true for a hand >= kMaxPlayers; false off the map. Classic: visible means explored.
[[nodiscard]] bool isExplored(std::uint8_t hand, TilePos tile) const noexcept;
[[nodiscard]] bool isVisible(std::uint8_t hand, TilePos tile) const noexcept;
// Whether `hand` gets `other`'s reveals (itself included): `other`'s houses are drawn live for it and never remembered.
[[nodiscard]] bool receivesFrom(std::uint8_t hand, std::uint8_t other) const noexcept
// `hand`'s last-seen records of houses of hands it does not receive from ... dynamic mode only, empty in classic.
[[nodiscard]] std::span<const SeenHouse> seenHouses(std::uint8_t hand) const noexcept
```

Per tile: `world.fog().isVisible(hand, tile)` / `isExplored`. Per vertex the minimap already builds `FogBuffers` through
`buildFogVertices` (`minimap.cpp:340-348`; levels 0 / grey / 255), but object rules are per tile, so use `isVisible`.

### How the main view picks a house

`src/game/src/unit_sprites.cpp:519-566` (per owner; `viewVisible(filter, world, type, {x,y})` = a vertex of the view extent
(`data::forEachViewVertex`) is lit for the hand, `filter.ownHand`, `filter.seenHouses`):

```cpp
// Another hand's house is drawn live while a vertex of its view extent is lit, else as last seen
// (frozen, no live state); own and allied houses are always live (fog-of-war.md). Ghosts merge by slot.
const auto addGhosts = [&](std::uint32_t untilSlot) {
    for (; ghost < filter.seenHouses.size() && filter.seenHouses[ghost].slot < untilSlot; ++ghost) {
        const sim::SeenHouse& look = filter.seenHouses[ghost];
        if (look.owner == owner && !viewVisible(filter, world, look.type, {look.x, look.y})) {
            out.houses.push_back(houseItem(world, look));
...
const bool live = filter.ownHand && world.fog().receivesFrom(*filter.ownHand, house.owner);
if (!live && !viewVisible(filter, world, house.type, {house.x, house.y})) { return; }
```

The filter is built at `game_session.cpp:233-237` (`.ownHand = hand, .seenHouses = m_world.fog().seenHouses(hand)`). In classic
fog `seenHouses` is empty, and `visibleTiles` means explored (`WorldDrawFilter::visibleTiles`, `unit_sprites.hpp:33-36`).
Note: the main view's "own" test is `receivesFrom(hand, owner)` (own and allies that share reveals), not `alliance()`.

### Alliance

`src/sim/include/kr/sim/world.hpp:135-141`: `world.alliance(hand, other)` returns `Alliance` (Ally when either is not below
`kMaxPlayers`; a hand is Ally to itself). Design row 3 "own and allied always": use `world.alliance(hand, owner) == Alliance::Ally`
(or `fog().receivesFrom`, equal in practice in dynamic mode; classic reveals also follow alliances).

### Roads

`TerrainView::overlays` per tile (`terrain.hpp:129`, `TileOverlay::Road`, `terrain.hpp:23`), and the minimap already receives
the hand's `seen` view (`SeenTerrainView::view`, `seen_view.hpp:46`, patched by remembered `SeenTile::overlay`, `fog.hpp:78-91`):

```cpp
view.overlays[view.tileIndex(x, y)] == static_cast<std::uint8_t>(sim::TileOverlay::Road);   // render/src/tile_overlays.cpp:11
```

"Tile explored" = `world.fog().isExplored(hand, tile)`; in the seen view unexplored tiles are not guaranteed to hide the live
overlay (`World::playerTile` empties them, `world.hpp:278-281`, but `SeenTerrainView` patches only entries), so the explored check
is needed. A field or a house plot is not a Road overlay, so fields are skipped naturally.

### Player colours

`GameSession::playerColor(hand)` returns `std::optional<data::Rgb8>` (`game_session.hpp:82-85`, set by `setPlayerColors`
`game_session.cpp:105`, filled by `Shell::enterMatch`, `shell.cpp:640`; colours from the mission setup or
`content::defaultPlayerColors`). `Minimap::rebuild` does not receive it today; `MatchScreen` has `m_session` and calls rebuild
(`match_screen.cpp:469-471`), so pass a colour span to `rebuild`. The main view tints flags through `render::withSelectionColors`
only for sprites; the minimap needs the raw `Rgb8`.

### Data file and parser

`assets_src/ui/minimap.json` (whole file): `{ "margin": 4, "minimumSize": 32 }`.
`src/data/include/kr/data/minimap_settings.hpp:15-18`: `struct MinimapSettings { std::int32_t margin = 4; std::int32_t minimumSize = 32; };`.
Parser `src/data/src/minimap_settings.cpp:28-31`:

```cpp
if (!expectObject(root, "the file", error) || !checkKeys(root, {"margin", "minimumSize"}, error) ||
    !readIntegerMember(root, "margin", result.settings.margin, error, 0, 64) ||
    !readIntegerMember(root, "minimumSize", result.settings.minimumSize, error, 1, 1024)) {
```

Adding `roadColor` and 8 animal colours means a new key set in `checkKeys`, new struct members, and a colour reader; check
`kr/data/json_fields.hpp` for an existing colour/array reader (not verified). Loaded at `startup_assets.cpp:105-113` into
`assets.minimapSettings`, passed to `Minimap` by `MatchHost` (`match_screen.cpp:85`). Remake's animal table (`docs/research/kam-remake/minimap.md:64-66`):
Wolf `B0B0B0`, Fish and Watersnake `B08000`, Seastar and Duck `80B0B0`, Crab `00B0B0`, Waterflower `B080B0`, Waterleaf `00B000`
(Delphi `$BBGGRR`: R and B are swapped relative to RGB; e.g. Fish `B08000` is RGB 00 80 B0). It maps 8 unit types, not 8 species
names; the `UnitType` ids for the nine names (Wolf, Fish, Watersnake, Seastar, Crab, Waterflower, Waterleaf, Duck: that is
8 colours over 8 types, Fish/Watersnake share one value) are not verified here.

## M6 topics

### Right click in the main view today

`src/game/src/game_input.cpp:1011-1053` (`GameInput::updateMarch`): a right press in the map, not captured by the UI:

```cpp
if (at && !mouseCaptured && input.wasPressed(platform::MouseButton::Right)) {
    const sim::TilePos tile = marchTargetTile(m_hover, *at, terrain.width, terrain.height);
    if (selectedOwnBarracks(session.world())) {
        if (session.world().canSetRallyPoint(m_house, tile)) {
            session.enqueue(m_options.localHand, sim::SetRallyPoint{m_house, tile});
        } else { raiseSound(kSoundCantPlace, kSoundCantPlaceGain); }
    } else { press = MarchPress{tile, m_hover, session.unitAt(*at)}; m_rightDownInMap = true; }
}
if (const auto order = m_march.update(input, session.world(), m_options.localHand, m_selection, press)) {
    session.enqueue(m_options.localHand, *order);        // sim::OrderGroupWalk
}
```

- Selection: `m_selection` (`std::optional<GroupSelection>`, field `.group`), selected house `m_house` (`EntityId<House>`),
  `selectedOwnBarracks` (`game_input.cpp:1004-1009`, done own house with `accepts == data::HouseAccepts::Arms`).
- Commands: `sim::OrderGroupWalk{EntityId<Group> group; TilePos tile; std::optional<Direction> direction;}`
  (`command.hpp:46-50`, direction none keeps the group's), `sim::SetRallyPoint{EntityId<House> house; TilePos tile;}`
  (`command.hpp:171-174`; "the tile below the entrance unsets the point; refused unless a walk from the door reaches the tile").
  `canSetRallyPoint` at `world.hpp:311`.
- Replay/spectate gating: there is no explicit check in the input; `GameInput` comments say "replay and spectate enqueue
  nothing, as for every other command" (`game_input.cpp:355`), meaning a spectator/replay session has no local hand that can
  order (hand >= `kMaxPlayers` makes the sim drop the command). No `isReplay` or `spectator` flag exists in `src/game` headers
  (grep of `spectat|isReplay` finds only comments).

### Panel routing of a press over the minimap (M3)

`src/game/src/panel_ui.cpp:665-691`:

```cpp
result.captured = update.captured || (input.pointerInside() && input.pointer().x < kPanelWidth * m_scale / 100);
...
result.overMinimap = input.pointerInside() && pointer.x >= kMinimapX*factor && ... (same for y);
const bool pressed = input.wasPressed(platform::MouseButton::Left);
if (input.focusLost() || (!pressed && !input.isDown(platform::MouseButton::Left))) { m_minimapDrag = false; }
else if (pressed && result.overMinimap) { m_minimapDrag = true; }
if (m_minimapDrag) {
    result.minimapAim = platform::PointerPosition{pointer.x / factor - kMinimapX, pointer.y / factor - kMinimapY};
    m_minimapDrag = input.isDown(platform::MouseButton::Left);
}
```

`PanelUpdate::minimapAim` is `std::optional<platform::PointerPosition>` (`panel_ui.hpp:66`), `m_minimapDrag` at `panel_ui.hpp:511`.
`GameInput::updateUi` consumes it, `game_input.cpp:335-350`: converts logical px of the 176 box to image px (`imageSize/kMinimapSize`),
`minimapAimTile(*m_minimapFit, {fixed(x), fixed(y)}, m_cameraMap.width, m_cameraMap.height)` (tile in 1/65536), then `centreCamera`. For M6 the
same conversion gives the tile; the right press is not detected in the panel today (a right press over x < 224 is just `captured`).
`updateFrozen` (`game_input.cpp:136-141` per m3 map) drops the panel result, so no minimap action in a popup. `GameSession` is passed to `updateUi`
(`game_input.cpp:316`), so the enqueue can happen there. Note the walk order's `tile` is a vertex (`OrderGroupWalk::tile`), the rally `tile` is a tile.

## M7 topics

### Gameplay settings and the in-match form

`src/data/include/kr/data/settings.hpp:54-58`:

```cpp
struct GameplaySettings {
    bool autosave = true; // Remake's default; interval and count are kr::game constants for now
    bool operator==(const GameplaySettings&) const = default;
};
```

Read `src/data/src/settings.cpp:81`: `readBool(root.find("gameplay"), "autosave", settings.gameplay.autosave);` written
`settings.cpp:129-131`: `writer.beginObject("gameplay"); writer.addBool("autosave", settings.gameplay.autosave); writer.endObject();`.

The form is `menu::OptionsPage` (`src/menu/src/options_page.cpp`), shared by the main menu and the match
(`PanelUi::attachSettings(data::Settings&)`, `panel_ui.cpp:331-338`, called `shell.cpp:662`). Adding a bool: a section row at
`options_page.cpp:94-99`:

```cpp
Section gameplaySection(tree, page, kColumn2X, rowTop, texts.text(302));
m_autosave = gameplaySection.checkbox(texts.text(123), true, gameplay.autosave);
gameplaySection.checkbox(texts.text(1221), false);   // three disabled placeholders from Remake's page
```

and the handler `options_page.cpp:161-162`: `} else if (change.control == m_autosave) { settings.gameplay.autosave = change.checked;`. Needs a
member `m_minimapClassic` in `options_page.hpp`, the label as an own text (`src/data/include/kr/data/own_texts.hpp:20-26`, next free
`kOwnTextBase + 8`, strings in `assets_src/texts/ui_texts.json`). Saved: the form edits `m_settings` in place; `Shell::currentFrame` calls
`saveSettings()` when it closes (`shell.cpp:195-203`). The setting is therefore global, in the settings file, never in a match save.

### How a setting reaches the match

`Shell::currentFrame` pushes live settings every frame: `m_match->setScrollSpeed(scrollSpeedOfPosition(m_settings.input.scrollSpeed))`
(`shell.cpp:195-199`): the model for `m_match->setMinimapClassic(m_settings.gameplay.minimapClassic)`.

### `wholeMap` and band colour

`src/game/src/match_screen.cpp:461-468` builds the key with `.wholeMap = false` hard-coded:

```cpp
const MinimapRebuildKey key{.tickBucket = ..., .hand = m_input.localHand(), .fogMode = world.fog().mode(),
                            .uiScale = m_uiScale, ..., .imageSize = m_ui->minimapImageSize(), .wholeMap = false};
```

`rebuild` forces whole when `key.wholeMap || key.hand >= sim::kMaxPlayers` (`minimap.cpp:334`), so spectator whole map already works
through the hand. `renderMinimap` clears the image to opaque black everywhere (`minimap.cpp:266-269`: alpha 255); transparent bands need
alpha 0 outside the drawn area (and the UI draw of the image must blend, `GameUi::draw` `m_list.image({kMinimapX,...})`, blend mode not verified).
`wholeMap` in the key already triggers a rebuild and a frame reset (`minimap.cpp:331`).

### Spectator detection

No flag exists. The sim convention is "hand >= `kMaxPlayers`" (`FogState::isExplored` doc `fog.hpp:140`; `minimap.cpp:334`; `World::alliance`
returns Ally). `localHand` is `GameInput::Options::localHand` (`game_input.hpp:50,126`; set by `Shell::enterMatch(localHand)`).

## Design findings

- **Fix: Remake's animal colours are BGR literals.** `$BBGGRR`; in the file store RGB (swap) or store the Remake literal and say so.
  The research table lists 8 colours for 9 names (Fish and Watersnake share, Seastar and Duck share); the mapping from our `UnitType`
  to these is not verified (check the unit table for the animal types before the data file is written).
- **Object visibility rules are per tile, the image is per vertex.** Use `isVisible(hand, tile)` for animals/enemy units (unit tile:
  `logicalTile()` or `tile`; pick one, `logicalTile` matches sight) and `isExplored` for roads; the existing fog vertex levels are not
  the right input.
- **House "own": `receivesFrom`, not `alliance`.** The main view treats `receivesFrom(hand, owner)` as live-always. Design row 4 ("own
  always") and row 3 ("own and allied always") should use one rule each; recommended: houses by `receivesFrom` (as main view), units
  by `alliance == Ally`. Dynamic fog: seen houses ghost where the view extent is not lit; classic: live on explored tiles. The main
  view's lit test (`viewVisible`, a vertex of the view extent) is in `unit_sprites.cpp` (anonymous namespace?) and is not callable from
  `minimap.cpp`; reuse needs it exposed or the minimap uses footprint `isVisible`. Complication: a tile-footprint rule differs slightly
  from the view-extent rule (a house can be drawn live while its footprint is dark).
- **Road overlay on unexplored tiles.** `SeenTerrainView` is live where the hand has no memory entry, so unexplored roads would leak;
  explicit `isExplored` check required (design says so).
- **M5 needs player colours in `Minimap::rebuild`.** New parameter from `MatchScreen` (`m_session.playerColor(hand)`); no colour for a
  hand without one (hand >= kMaxPlayers: spectator sees all).
- **M6 has no cutting-point command.** Only `SetRallyPoint` exists (`command.hpp:171`). `Woodcutters` has `SetWoodcutterMode`
  (`command.hpp:245`) but no cutting point (`House` has no such field per grep of `house.hpp`; not exhaustively verified). So "Woodcutters
  selected -> sets cutting point" needs a sim command and house state (saved and hashed): a sim slice, not ~80 lines in `game`. Also the
  rally check `canSetRallyPoint` applies for Barracks and Town Hall; `selectedOwnBarracks` tests `HouseAccepts::Arms` and probably does
  not cover the Town Hall (verify). This contradicts the design table (M6: `panel_ui.cpp`, `match_screen.cpp`). Needs the orchestrator's
  decision: drop woodcutters from M6, or add the sim command first.
- **M6 walk order has no direction picker on the minimap**: `OrderGroupWalk{direction = nullopt}`; no `GroupMarch` involvement. Mind the
  map-click path also reads `session.unitAt` for attack; the minimap right click does only walk (Remake).
- **M6 gating.** No replay or spectator flag; `localHand >= kMaxPlayers` is the only signal and the sim drops the command anyway. The
  UI-level "no right click" is cheap: skip when `localHand >= kMaxPlayers`. Replay mode does not exist yet (no `isReplay`).
- **M6 panel**: the panel has the captured column; a right press must be detected in `PanelUi::update` the same way as `minimapAim`
  (new `minimapOrder` optional, `wasPressed(Right)` over the image), consumed in `GameInput::updateUi` next to the aim. Right press over the
  panel today does nothing.
- **M7 classic**: setting in `data::GameplaySettings` + `settings.cpp` read/write + `options_page.{hpp,cpp}` (module `menu`, so the form
  also shows in the main menu Options; acceptable) + own text id + `ui_texts.json`; `Shell` pushes it to `MatchScreen` each frame; `MatchScreen`
  sets `key.wholeMap = classic`; builder: alpha 0 on bands. But "spectator whole map" is already done via hand >= kMaxPlayers.
  Classic "frame = whole map" equals the existing `wholeMap` path, which also drops fog shading in `rebuild` (`if (!whole) buildFogVertices`):
  contradicts the design ("independent of the fog mode"). Classic should only change the frame and bands, not fog: `rebuild` ties fog levels
  to `whole`; separate the two (`whole` for frame, `hand >= kMaxPlayers` for no fog).
- **Overlap**: M5 and M7 both change `minimap.{hpp,cpp}` (`rebuild` signature, `renderMinimap` band alpha); M6 and M7 both change `panel_ui`/`GameInput`
  neighbours only if M7 touches `match_screen.cpp` (key). M5 and M6 are disjoint (M5 minimap/data/match_screen rebuild call; M6 panel_ui/game_input).
  M7's `match_screen.cpp:468` line sits beside M5's rebuild-call change.

## Files per slice

- **M5**: `src/game/src/minimap.{hpp,cpp}`, `src/data/include/kr/data/minimap_settings.hpp`, `src/data/src/minimap_settings.cpp`,
  `assets_src/ui/minimap.json`, `src/game/src/match_screen.cpp` (colours into rebuild), maybe `unit_sprites` (exposing the lit rule),
  `tests/data` and `tests/game` for the parser and the layers.
- **M6**: `src/game/include/kr/game/panel_ui.hpp`, `src/game/src/panel_ui.cpp`, `src/game/src/game_input.{hpp,cpp}`; if woodcutters stay in:
  `src/sim/include/kr/sim/command.hpp`, `house.hpp`, `world.{hpp,cpp}`, `command_visit.hpp`, save/hash, a scenario test.
- **M7**: `src/data/include/kr/data/settings.hpp`, `src/data/src/settings.cpp`, `src/data/include/kr/data/own_texts.hpp`,
  `assets_src/texts/ui_texts.json`, `src/menu/include/kr/menu/options_page.hpp`, `src/menu/src/options_page.cpp`, `src/game/src/shell.cpp`,
  `src/game/src/match_screen.{hpp,cpp}`, `src/game/src/minimap.cpp`.

## Not verified (budget)

Not read: `data/json_fields.hpp` colour readers, the `UnitType` ids of the animals, `viewVisible` visibility/linkage, Town Hall detection for
rally, whether the UI blends the minimap image (transparent bands), `House` for a cutting-point field, the exact `Alliance` enum names.
