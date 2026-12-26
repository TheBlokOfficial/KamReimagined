#include <kr/data/house_footprint.hpp>
#include <kr/game/projectile_sprites.hpp>
#include <kr/game/unit_sprites.hpp>
#include <kr/render/house_build_steps.hpp>
#include <kr/render/map_object_layer.hpp>
#include <kr/render/terrain_renderer.hpp>
#include <kr/sim/group.hpp>
#include <kr/sim/house.hpp>
#include <kr/sim/house_animation.hpp>
#include <kr/sim/snapshot.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <limits>
#include <optional>

namespace kr::game {

    namespace {

        constexpr std::int32_t kTile = render::kSpritePixelsPerTile;
        constexpr std::int32_t kScale = render::kSortKeyScale;
        constexpr std::int32_t kTileFifths = kTile * kScale;
        // KaM Remake's UNIT_OFF_X / UNIT_OFF_Y: the feet stand at tile x + 0.5, y + 0.6 (unit-render.md §2).
        constexpr std::int32_t kFootX5 = kTileFifths / 2;
        constexpr std::int32_t kFootY5 = kTileFifths * 3 / 5;
        // FLAG_X_OFFSET, 0.01 tile, and the flag's fixed shift of 0.5 and 2.25 tiles (unit-render.md §5).
        constexpr std::int32_t kFlagShift5 = kTileFifths / 100;
        constexpr std::int32_t kFlagLeft = kTile / 2;
        constexpr std::int32_t kFlagUp = kTile * 9 / 4;
        // A thought bubble's anchor (its sprite's own pivot applies) stands 1.5 tiles over the feet and sorts
        // 0.02 tile after its unit, past the flag's shift (economy-g4-people.md T6).
        constexpr std::int32_t kThoughtUp = kTile * 3 / 2;
        constexpr std::int32_t kThoughtShift5 = kTileFifths / 50;
        // Terrain lift of one height step in sprite pixels, kLiftNum / kLiftDen (as map_object_layer.cpp).
        constexpr std::int64_t kLiftNum = std::int64_t{render::kLiftTexelsPerHeightNum} * kTile;
        constexpr std::int64_t kLiftDen = std::int64_t{render::kLiftTexelsPerHeightDen} * render::kTileTexels;
        constexpr std::uint8_t kNoTeam = 0;

        std::int64_t floorDiv(std::int64_t num, std::int64_t den) noexcept {
            const std::int64_t quotient = num / den;
            return quotient * den > num ? quotient - 1 : quotient;
        }

        std::int32_t roundFifths(std::int32_t value5) noexcept {
            return static_cast<std::int32_t>(floorDiv(2 * std::int64_t{value5} + kScale, 2 * kScale));
        }

        // Fixed tiles to 1/5 sprite pixels, floored like the review's sort key of a moving unit.
        std::int32_t fifthsOf(std::int32_t raw) noexcept {
            return static_cast<std::int32_t>((std::int64_t{raw} * kTileFifths) >> core::Fixed::kFractionBits);
        }

        using Pose = UnitPose;

        Pose poseOf(const sim::UnitSnapshotView& snapshot, sim::EntityId<sim::Unit> id, const sim::Unit& unit,
                    core::Fixed alpha) {
            const sim::UnitSnapshot& current = snapshot.current;
            const std::size_t slot = id.slot;
            if (slot >= current.size() || current.generation[slot] != id.generation) {
                // Not captured yet: the unit's own state, standing on its tile.
                return {unit.tile.x * kTileFifths + kFootX5, unit.tile.y * kTileFifths + kFootY5,
                        static_cast<data::UnitDirection>(unit.direction), sim::animationOf(unit.action),
                        unit.animStep};
            }
            core::Fixed x = core::Fixed::fromRaw(current.posX[slot]);
            core::Fixed y = core::Fixed::fromRaw(current.posY[slot]);
            const sim::UnitSnapshot& previous = snapshot.previous;
            if ((current.flags[slot] & sim::kNoInterpolate) == 0 &&
                previous.generation[slot] == id.generation) {
                const core::Fixed fromX = core::Fixed::fromRaw(previous.posX[slot]);
                const core::Fixed fromY = core::Fixed::fromRaw(previous.posY[slot]);
                x = fromX + (x - fromX) * alpha;
                y = fromY + (y - fromY) * alpha;
            }
            return {fifthsOf(x.raw()) + kFootX5,
                    fifthsOf(y.raw()) + kFootY5,
                    static_cast<data::UnitDirection>(current.direction[slot]),
                    current.animId[slot],
                    current.animStep[slot],
                    (current.flags[slot] & sim::kExchanging) != 0};
        }

        const render::SpriteGeometry* geometryOf(std::span<const render::SpriteGeometry> sprites,
                                                 std::int16_t step) {
            if (step < 0 || static_cast<std::size_t>(step) >= sprites.size() ||
                !sprites[static_cast<std::size_t>(step)].present()) {
                return nullptr;
            }
            return &sprites[static_cast<std::size_t>(step)];
        }

        std::int16_t loopStep(const data::AnimLoop& loop, std::uint32_t step) noexcept {
            return loop.count == 0 ? std::int16_t{-1} : loop.steps[step % loop.count];
        }

        // A tile outside the map (or the visibility list) counts as hidden only when there is a list.
        bool isVisible(const WorldDrawFilter& filter, const sim::TerrainView& view, sim::TilePos tile) {
            if (filter.visibleTiles.empty()) {
                return true;
            }
            if (tile.x < 0 || tile.y < 0 || tile.x >= view.width || tile.y >= view.height) {
                return false;
            }
            const std::size_t index = view.tileIndex(tile.x, tile.y);
            return index < filter.visibleTiles.size() && filter.visibleTiles[index] != 0;
        }

        bool viewVisible(const WorldDrawFilter& filter, const sim::World& world, std::uint8_t type,
                         sim::TilePos position) {
            const data::HouseTypeTable& types = world.houseTypes();
            if (filter.visibleTiles.empty() || type >= types.types.size()) {
                return filter.visibleTiles.empty();
            }
            // The sim's rule (FogState::isVertexLit) over the same per-tile visibility: live while any vertex
            // of the view extent is lit.
            const sim::TerrainView& view = world.terrainView();
            bool lit = false;
            data::forEachViewVertex(
                types.types[type], position.x, position.y, [&](data::FootprintTile vertex) {
                    lit = lit || sim::allTilesAtVertex(
                                     {vertex.x, vertex.y}, view.width, view.height,
                                     [&](sim::TilePos tile) { return isVisible(filter, view, tile); });
                });
            return lit;
        }

        // What a house shows without its live state (work, wares, market): all a site shows, and a finished
        // house's body and fire. A live house and a last-seen record both start here.
        render::HouseDrawItem houseItem(const sim::World& world, const sim::SeenHouse& look) {
            render::HouseDrawItem item;
            item.type = look.type;
            item.owner = look.owner;
            item.x = look.x;
            item.y = look.y;
            item.build = look.buildState;
            if (look.buildState != sim::BuildState::Done) {
                // A site shows its build steps and delivered wares. The cost is the economy table's, which
                // is the type's own or its houses.dat record's.
                const auto& economy = world.houseEconomy();
                const data::HouseBuildCost cost =
                    look.type < economy.size() ? economy[look.type].cost : data::HouseBuildCost{};
                const render::HouseBuildSteps steps = render::houseBuildSteps(
                    static_cast<std::uint32_t>(std::max(look.progress, 0)), cost.wood, cost.stone);
                item.woodStep = static_cast<std::uint16_t>(steps.wood);
                item.stoneStep = static_cast<std::uint16_t>(steps.stone);
                item.woodSupply = look.woodSupply;
                item.stoneSupply = look.stoneSupply;
                return item;
            }
            const auto& maxHealth = world.unitDefinitions().houseMaxHealth;
            if (look.type < maxHealth.size()) {
                item.fire = render::houseFireLevel(look.damage, maxHealth[look.type]);
            }
            return item;
        }

        bool inClip(const render::TileRect& clip, sim::TilePos tile) {
            return tile.x >= clip.x0 && tile.x < clip.x1 && tile.y >= clip.y0 && tile.y < clip.y1;
        }

        struct Context {
            const sim::World& world;
            const data::UnitDatFile& unitDat;
            const UnitSpriteArchive& archive;
            core::Fixed alpha;
            std::uint32_t animTick; // chooses the frame of everything that loops
            sim::TerrainView view;
            WorldDrawList& out;
            const SelectedFlag& selected;
        };

        const data::UnitDatRecord* recordOf(const Context& context, sim::UnitType type) {
            const data::UnitTypeTable& types = context.world.unitDefinitions().types;
            const auto index = static_cast<std::size_t>(type);
            if (index >= types.types.size() ||
                types.types[index].datRecord >= context.unitDat.records.size()) {
                return nullptr;
            }
            return &context.unitDat.records[types.types[index].datRecord];
        }

        // A unit's sort key and anchor; the key comes from the still frame of its action, so it does not
        // change while the action animates (unit-render.md §3).
        struct Placement {
            Pose pose;
            std::int32_t sortKey = 0;
        };

        std::optional<Placement> placementOf(const Context& context, sim::EntityId<sim::Unit> id,
                                             const sim::Unit& unit) {
            const data::UnitDatRecord* record = recordOf(context, unit.type);
            // A unit inside a house is not drawn (economy-g1-production.md W6).
            if (record == nullptr || unit.insideHouse) {
                return std::nullopt;
            }
            Pose pose = poseOf(context.world.unitSnapshot(), id, unit, context.alpha);
            const data::UnitTypeTable& types = context.world.unitDefinitions().types;
            const SlideOffset slide = poseSlide(types.render.slide, unit.tile, unit.next, pose);
            pose.footX5 += slide.x5;
            pose.footY5 += slide.y5;
            pose.action = drawnAction(types, unit.type, pose.action, unit.fishCount);
            const data::AnimLoop& loop = record->anim(pose.action, pose.direction);
            const std::uint8_t stillFrame =
                types.render.stillFrames[static_cast<std::size_t>(pose.direction)];
            const render::SpriteGeometry* still =
                geometryOf(context.archive.sprites, data::stillStep(loop, stillFrame));
            const std::int32_t bottom = still != nullptr ? still->pivotY + still->height : 0;
            return Placement{pose, pose.footY5 + bottom * kScale};
        }

        // The terrain lift (sprite pixels) liftedPixelY takes off the feet at (x5, y5).
        std::int32_t liftAt(const sim::TerrainView& view, std::int32_t x5, std::int32_t y5) {
            return roundFifths(y5) - liftedPixelY(view, x5, y5);
        }

        // Every sprite here fades out per pixel by the visible coverage of the ground under it (a deliberate
        // difference from KaM Remake, which greys units): the part of a unit on a visible tile that reaches
        // over grey fog dissolves instead of standing out. `lift` is the terrain lift already taken off y.
        void push(const Context& context, std::int32_t x, std::int32_t y, std::int16_t step,
                  std::uint8_t team, std::int32_t sortKey, sim::EntityId<sim::Unit> unit, std::int32_t lift) {
            context.out.sprites.push_back(
                {x, y,
                 render::spriteWithTeam(context.archive.archiveBase + static_cast<std::uint32_t>(step), team),
                 sortKey, render::kRevealFull, render::fogFootCode(render::FogFoot::Fade, 0), 0,
                 static_cast<std::uint32_t>(lift)});
            context.out.spriteUnits.push_back(unit);
        }

        // All bubbles run on the animation clock, in phase. `first` is the 1-based id of the range's first
        // sprite; ids last down to last - 6 are drawn, which are the 0-based slots first + 6 down to first.
        // The range's first id (slot first - 1, an empty slot for the eat bubble) is never drawn.
        void addThought(const Context& context, const sim::Unit& unit, const Pose& pose,
                        std::int32_t sortKey) {
            const data::UnitTypeTable& types = context.world.unitDefinitions().types;
            const data::ThoughtSprites& sprites = types.render.thoughts;
            const sim::UnitThought thought = sim::shownThought(unit, types.rules);
            if (thought == sim::UnitThought::None || sprites.frames < 2) {
                return;
            }
            static_assert(static_cast<std::size_t>(sim::UnitThought::Death) == data::kUnitThoughtCount);
            const std::uint32_t frame = context.animTick % (sprites.frames - 1U) + 1U;
            const auto step =
                static_cast<std::int16_t>(sprites.first[static_cast<std::size_t>(thought) - 1] +
                                          static_cast<std::int32_t>(sprites.frames - 1U - frame));
            const render::SpriteGeometry* sprite = geometryOf(context.archive.sprites, step);
            if (sprite == nullptr) {
                return;
            }
            const std::int32_t anchor = liftedPixelY(context.view, pose.footX5, pose.footY5) - kThoughtUp;
            push(context, roundFifths(pose.footX5) + sprite->pivotX, anchor + sprite->pivotY, step, kNoTeam,
                 sortKey + kThoughtShift5, {}, liftAt(context.view, pose.footX5, pose.footY5));
        }

        // The units eating in an inn, drawn at its entrance tile: slot mod 3 picks
        // the offset (-0.5, 0, +0.5 tile across, -0.05, 0, +0.05 down), the meal's input the base facing and
        // slot div 3 the turn clockwise from it. Seated units are `insideHouse`, so addUnit skips them.
        // Eaters are not selectable. The key lies on the bottom edge of the position row, below the inn's own
        // key (half a tile above that edge: houseSortKey) and above everything on its row, so they draw over
        // the inn; the slot's y offset and number keep them in front-to-back order.
        void addEaters(const Context& context, const sim::House& house, const WorldDrawFilter& filter) {
            const data::HouseTypeDefinition& type = context.world.houseTypes().types[house.type];
            const auto& economy = context.world.houseEconomy();
            if (!type.inn || house.type >= economy.size()) {
                return;
            }
            const data::FootprintTile entrance = data::entranceTile(type, house.x, house.y);
            const sim::TilePos tile{entrance.x, entrance.y};
            if (!inClip(filter.unitClip, tile) || !isVisible(filter, context.view, tile)) {
                return;
            }
            const std::vector<std::uint8_t>& inputs = economy[house.type].inputs;
            for (std::size_t slot = 0; slot < type.inn->eaterSlots; ++slot) {
                const sim::InnEater& eater = house.eaters[slot];
                const sim::Unit* unit = context.world.units().get(eater.unit);
                const data::UnitDatRecord* record = unit != nullptr ? recordOf(context, unit->type) : nullptr;
                const auto input =
                    static_cast<std::size_t>(std::ranges::find(inputs, eater.ware) - inputs.begin());
                if (record == nullptr || input >= type.inn->eaterFacing.size()) {
                    continue;
                }
                const auto direction = static_cast<data::UnitDirection>(
                    (static_cast<std::size_t>(type.inn->eaterFacing[input]) + slot / 3) % 8);
                const std::int16_t step = loopStep(record->anim(data::UnitAction::Eat, direction),
                                                   context.animTick - eater.mealStart);
                const render::SpriteGeometry* sprite = geometryOf(context.archive.sprites, step);
                if (sprite == nullptr) {
                    continue;
                }
                const auto column = static_cast<std::int32_t>(slot % 3) - 1;
                // An eater sits at the entrance tile's top-left corner, not at the tile centre where a
                // walking unit stands, so the walking foot offset is left out.
                const std::int32_t footX5 = tile.x * kTileFifths + column * kTileFifths / 2;
                const std::int32_t offsetY5 = column * kTileFifths / 20;
                const std::int32_t footY5 = tile.y * kTileFifths + offsetY5;
                push(context, roundFifths(footX5) + sprite->pivotX,
                     liftedPixelY(context.view, footX5, footY5) + sprite->pivotY, step,
                     static_cast<std::uint8_t>(unit->owner + 1),
                     (tile.y + 1) * kTileFifths + offsetY5 + static_cast<std::int32_t>(slot), {},
                     liftAt(context.view, footX5, footY5));
            }
        }

        void addUnit(const Context& context, sim::EntityId<sim::Unit> id, const sim::Unit& unit) {
            const std::optional<Placement> place = placementOf(context, id, unit);
            if (!place) {
                return;
            }
            const Pose& pose = place->pose;
            const data::AnimLoop& loop = recordOf(context, unit.type)->anim(pose.action, pose.direction);
            const std::int16_t step = loopStep(loop, pose.animStep);
            const render::SpriteGeometry* sprite = geometryOf(context.archive.sprites, step);
            if (sprite == nullptr) {
                return;
            }
            const auto team = static_cast<std::uint8_t>(sim::isAnimal(unit) ? kNoTeam : unit.owner + 1);
            const std::int32_t x = roundFifths(pose.footX5);
            const std::int32_t y = liftedPixelY(context.view, pose.footX5, pose.footY5);
            const std::int32_t lift = roundFifths(pose.footY5) - y;
            push(context, x + sprite->pivotX, y + sprite->pivotY, step, team, place->sortKey, id, lift);
            addThought(context, unit, pose, place->sortKey);

            // The hand layer: the body's step and direction, drawn just over the body (economy-woodcutter-
            // render.md Q3).
            const sim::UnitSnapshot& current = context.world.unitSnapshot().current;
            if (id.slot >= current.size() || current.generation[id.slot] != id.generation) {
                return;
            }
            // A carrier's ware replaces the hand layer, shifted by its loop's move (unit-render.md §1-§2;
            // serfCarry is indexed by our ware id, both in KaM Remake's ware order).
            if (const std::optional<std::uint8_t> ware = current.carry[id.slot];
                ware && *ware < context.unitDat.serfCarry.size()) {
                const data::AnimLoop& carryLoop =
                    context.unitDat.serfCarry[*ware][static_cast<std::size_t>(pose.direction)];
                const std::int16_t carryStep = loopStep(carryLoop, pose.animStep);
                const render::SpriteGeometry* carried = geometryOf(context.archive.sprites, carryStep);
                if (carried != nullptr) {
                    push(context, x + carried->pivotX + carryLoop.moveX,
                         y + carried->pivotY + carryLoop.moveY, carryStep, team, place->sortKey + 1, id,
                         lift);
                }
                return;
            }
            if (!current.hand[id.slot]) {
                return;
            }
            const data::AnimLoop& handLoop =
                recordOf(context, unit.type)->anim(*current.hand[id.slot], pose.direction);
            const std::int16_t handStep = loopStep(handLoop, pose.animStep);
            const render::SpriteGeometry* hand = geometryOf(context.archive.sprites, handStep);
            if (hand != nullptr) {
                push(context, x + hand->pivotX, y + hand->pivotY, handStep, team, place->sortKey + 1, id,
                     lift);
            }
        }

        // IsFlagRenderBeforeUnit: the flag hides behind its bearer when he faces down or left.
        bool flagBehind(data::UnitDirection direction) noexcept {
            using enum data::UnitDirection;
            return direction == SE || direction == S || direction == SW || direction == W;
        }

        void addFlag(const Context& context, sim::EntityId<sim::Group> groupId, const sim::Group& group) {
            if (group.members.empty()) {
                return;
            }
            const sim::Unit* bearer = context.world.units().get(group.members[0]);
            const data::UnitTypeTable& types = context.world.unitDefinitions().types;
            if (bearer == nullptr || static_cast<std::size_t>(bearer->type) >= types.types.size()) {
                return;
            }
            const std::optional<data::UnitGroupType> groupType =
                types.types[static_cast<std::size_t>(bearer->type)].groupType;
            const std::optional<Placement> place = placementOf(context, group.members[0], *bearer);
            if (!groupType || !place) {
                return;
            }
            const Pose& pose = place->pose;
            const data::AnimLoop& loop =
                recordOf(context, bearer->type)->anim(data::UnitAction::WalkArm, pose.direction);
            const std::int16_t step = loopStep(loop, group.flagFrame(context.animTick));
            const render::SpriteGeometry* sprite = geometryOf(context.archive.sprites, step);
            if (sprite == nullptr) {
                return;
            }
            const std::int32_t shift5 = flagBehind(pose.direction) ? -kFlagShift5 : kFlagShift5;
            const data::UnitFlagOffset& offset = types.render.flagOffset(*groupType, pose.direction);
            const bool selected = !groupId.empty() && groupId == context.selected.group;
            const auto team = selected ? context.selected.team : static_cast<std::uint8_t>(group.owner + 1);
            push(context, roundFifths(pose.footX5) + sprite->pivotX + offset.x - kFlagLeft,
                 liftedPixelY(context.view, pose.footX5, pose.footY5 + shift5) + sprite->pivotY + offset.y -
                     kFlagUp,
                 step, team, place->sortKey + shift5, {},
                 liftAt(context.view, pose.footX5, pose.footY5 + shift5));
        }

        // Appends the slots of `pool` grouped by owner, slot order kept within an owner (owner << 32 | slot),
        // and returns where they start in `order`.
        template <class T>
        std::size_t orderByOwner(const sim::Pool<T>& pool, bool includeDying,
                                 std::vector<std::uint64_t>& order) {
            const std::size_t begin = order.size();
            const auto collect = [&order](sim::EntityId<T> id, const T& value) {
                order.push_back((std::uint64_t{value.owner} << 32U) | id.slot);
            };
            if (includeDying) {
                pool.forEach(collect);
            } else {
                pool.forEachAlive(collect);
            }
            std::sort(order.begin() + static_cast<std::ptrdiff_t>(begin), order.end());
            return begin;
        }

        // Ends the run of `kind` that started at `begin`, joining it to the previous batch when adjacent.
        void closeRun(WorldDrawList& out, WorldDrawBatch::Kind kind, std::uint32_t begin) {
            const auto end = static_cast<std::uint32_t>(
                kind == WorldDrawBatch::Kind::Sprites ? out.sprites.size() : out.houses.size());
            if (end == begin) {
                return;
            }
            if (!out.batches.empty() && out.batches.back().kind == kind && out.batches.back().end == begin) {
                out.batches.back().end = end;
            } else {
                out.batches.push_back({kind, begin, end});
            }
        }

        // Cursor over one owner-ordered slot list.
        struct OwnerRun {
            std::span<const std::uint64_t> order;
            std::size_t next = 0;

            // Skips owners below `owner` (none in a valid world: players, then nature).
            template <class F> void take(std::uint32_t owner, F&& f) {
                while (next < order.size() && (order[next] >> 32U) < owner) {
                    ++next;
                }
                for (; next < order.size() && (order[next] >> 32U) == owner; ++next) {
                    f(static_cast<std::uint32_t>(order[next] & 0xFFFF'FFFFU));
                }
            }
        };

        // The frames of a shot are the Special loop of the shooter type that fires its kind (arrow: bowman,
        // bolt: crossbowman, sling rock: rogue), so the rules name the type, not a table here.
        void addProjectiles(const Context& context, const WorldDrawFilter& filter) {
            const sim::ProjectileSnapshot& snapshot = context.world.projectileSnapshot();
            const data::RangedRules& ranged = context.world.unitDefinitions().combat.ranged;
            for (std::size_t slot = 0; slot < snapshot.size(); ++slot) {
                if (snapshot.generation[slot] == 0) {
                    continue;
                }
                const auto rule = std::find_if(ranged.types.begin(), ranged.types.end(),
                                               [&](const data::RangedUnitRules& candidate) {
                                                   return candidate.projectile == snapshot.type[slot];
                                               });
                const data::UnitDatRecord* record =
                    rule == ranged.types.end()
                        ? nullptr
                        : recordOf(context, static_cast<sim::UnitType>(rule->unitType));
                const std::optional<ProjectilePlacement> place =
                    record == nullptr ? std::nullopt : placeProjectile(snapshot, slot, ranged.maxRange100);
                if (!place) {
                    continue;
                }
                const sim::TilePos tile{static_cast<std::int32_t>(std::floor(place->tileX)),
                                        static_cast<std::int32_t>(std::floor(place->tileY))};
                if (!inClip(filter.unitClip, tile) || !isVisible(filter, context.view, tile)) {
                    continue;
                }
                const data::AnimLoop& loop = record->anim(data::UnitAction::Special, place->direction);
                const std::int16_t step =
                    loopStep(loop, static_cast<std::uint32_t>(projectileFrame(place->phase, loop.count)));
                const render::SpriteGeometry* sprite = geometryOf(context.archive.sprites, step);
                if (sprite != nullptr) {
                    // The fog of the ground track under the shot, not of the point its arc lifts it to.
                    const auto y = static_cast<std::int32_t>(std::lround(place->y * kTile));
                    push(context, static_cast<std::int32_t>(std::lround(place->x * kTile)) + sprite->pivotX,
                         y + sprite->pivotY, step, kNoTeam,
                         static_cast<std::int32_t>(std::lround(place->sortY * kTileFifths)), {},
                         static_cast<std::int32_t>(std::lround(place->tileY * kTile)) - y);
                }
            }
        }

    }

    void addStandingUnit(const data::UnitTypeTable& types, const data::UnitDatFile& unitDat,
                         const UnitSpriteArchive& archive, const sim::TerrainView& terrain,
                         const StandingUnit& unit, std::vector<render::SpriteInstance>& out) {
        const auto index = static_cast<std::size_t>(unit.type);
        if (index >= types.types.size() || types.types[index].datRecord >= unitDat.records.size()) {
            return;
        }
        const data::UnitTypeDefinition& type = types.types[index];
        const data::UnitDatRecord& record = unitDat.records[type.datRecord];
        const auto direction = static_cast<data::UnitDirection>(unit.direction);
        const std::int32_t footX5 = unit.tile.x * kTileFifths + kFootX5;
        const std::int32_t footY5 = unit.tile.y * kTileFifths + kFootY5;
        const auto add = [&](std::int16_t step, std::int32_t shiftX, std::int32_t shiftY,
                             std::int32_t sortShift5) {
            const render::SpriteGeometry* sprite = geometryOf(archive.sprites, step);
            if (sprite == nullptr) {
                return;
            }
            const std::uint32_t slot = archive.archiveBase + static_cast<std::uint32_t>(step);
            out.push_back({.x = roundFifths(footX5) + sprite->pivotX + shiftX,
                           .y = liftedPixelY(terrain, footX5, footY5) + sprite->pivotY + shiftY,
                           .sprite = render::spriteWithTeam(slot, unit.team),
                           .sortKey = footY5 + sortShift5});
        };
        const data::UnitAction action = drawnAction(types, unit.type, data::UnitAction::Walk, unit.fishCount);
        add(loopStep(record.anim(action, direction),
                     types.render.stillFrames[static_cast<std::size_t>(direction)]),
            0, 0, 0);
        if (unit.flag && type.groupType) {
            const data::UnitFlagOffset& offset = types.render.flagOffset(*type.groupType, direction);
            add(loopStep(record.anim(data::UnitAction::WalkArm, direction), 0), offset.x - kFlagLeft,
                offset.y - kFlagUp, flagBehind(direction) ? -kFlagShift5 : kFlagShift5);
        }
    }

    void buildWorldDrawList(const sim::World& world, const data::UnitDatFile& unitDat,
                            const UnitSpriteArchive& archive, core::Fixed alpha, std::uint32_t animTick,
                            const WorldDrawFilter& filter, WorldDrawList& out, const SelectedFlag& selected) {
        out.sprites.clear();
        out.spriteUnits.clear();
        out.houses.clear();
        out.batches.clear();
        sim::TerrainView view = world.terrainView();
        if (!filter.heights.empty()) {
            view.heights = filter.heights;
        }
        const Context context{world, unitDat, archive, alpha, animTick, view, out, selected};

        // Each pool ordered by owner once, into one scratch list; the three runs then merge owner by owner.
        // Houses include dying ones, which are still drawn.
        std::vector<std::uint64_t>& order = out.scratch;
        order.clear();
        const std::size_t unitsBegin = orderByOwner(world.units(), false, order);
        const std::size_t groupsBegin = orderByOwner(world.groups(), false, order);
        const std::size_t housesBegin = orderByOwner(world.houses(), true, order);
        const std::span<const std::uint64_t> all(order);
        OwnerRun units{all.subspan(unitsBegin, groupsBegin - unitsBegin)};
        OwnerRun groups{all.subspan(groupsBegin, housesBegin - groupsBegin)};
        OwnerRun houses{all.subspan(housesBegin)};

        const auto redden = [&](sim::TilePos tile, std::size_t from) {
            if (std::ranges::find(filter.redTiles, tile) == filter.redTiles.end()) {
                return;
            }
            for (std::size_t i = from; i < out.sprites.size(); ++i) {
                out.sprites[i].reveal = render::kRevealDoomed;
            }
        };
        const auto addUnits = [&](std::uint32_t owner) {
            const auto begin = static_cast<std::uint32_t>(out.sprites.size());
            units.take(owner, [&](std::uint32_t slot) {
                const sim::EntityId<sim::Unit> id = world.units().idAt(slot);
                const sim::Unit& unit = *world.units().get(id);
                if (inClip(filter.unitClip, unit.tile) && isVisible(filter, context.view, unit.tile)) {
                    const std::size_t from = out.sprites.size();
                    addUnit(context, id, unit);
                    redden(unit.tile, from);
                }
            });
            closeRun(out, WorldDrawBatch::Kind::Sprites, begin);
        };
        const auto addFlags = [&](std::uint32_t owner) {
            const auto begin = static_cast<std::uint32_t>(out.sprites.size());
            groups.take(owner, [&](std::uint32_t slot) {
                const sim::EntityId<sim::Group> groupId = world.groups().idAt(slot);
                const sim::Group& group = *world.groups().get(groupId);
                const sim::Unit* bearer =
                    group.members.empty() ? nullptr : world.units().get(group.members[0]);
                if (bearer != nullptr && inClip(filter.unitClip, bearer->tile) &&
                    isVisible(filter, context.view, bearer->tile)) {
                    const std::size_t from = out.sprites.size();
                    addFlag(context, groupId, group);
                    redden(bearer->tile, from);
                }
            });
            closeRun(out, WorldDrawBatch::Kind::Sprites, begin);
        };
        const auto addHouses = [&](std::uint32_t owner) {
            const auto begin = static_cast<std::uint32_t>(out.houses.size());
            // Another hand's house is drawn live while a vertex of its view extent is lit, else as last seen
            // (frozen, no live state); own and allied houses are always live. Ghosts merge by slot.
            std::size_t ghost = 0;
            const auto addGhosts = [&](std::uint32_t untilSlot) {
                for (; ghost < filter.seenHouses.size() && filter.seenHouses[ghost].slot < untilSlot;
                     ++ghost) {
                    const sim::SeenHouse& look = filter.seenHouses[ghost];
                    if (look.owner == owner && !viewVisible(filter, world, look.type, {look.x, look.y})) {
                        out.houses.push_back(houseItem(world, look));
                    }
                }
            };
            houses.take(owner, [&](std::uint32_t slot) {
                addGhosts(slot);
                const sim::EntityId<sim::House> id = world.houses().idAt(slot);
                const sim::House& house = *world.houses().get(id);
                const bool live = filter.ownHand && world.fog().receivesFrom(*filter.ownHand, house.owner);
                if (!live && !viewVisible(filter, world, house.type, {house.x, house.y})) {
                    return;
                }
                render::HouseDrawItem item = houseItem(world, sim::seenHouseOf(id, house));
                if (house.buildState != sim::BuildState::Done) {
                    out.houses.push_back(item);
                    return;
                }
                const sim::HouseAnimation animation = sim::houseAnimation(world, house);
                item.state = animation.state;
                item.work = animation.work;
                // The simulation's step, carried on by however far the animation clock is ahead of it, so an
                // idle house keeps moving in a world that stands still.
                item.workStep = animation.step + (animTick - world.tickCount());
                item.wareIn = house.wareIn;
                item.wareOut = house.wareOut;
                item.beastAge = house.beastAge;
                // The marketplace shows the one ware with the most In + Out (lowest id on a tie).
                for (std::size_t ware = 0; ware < house.stock.size(); ++ware) {
                    const auto total = static_cast<std::uint16_t>(
                        std::min<std::uint32_t>(std::uint32_t{house.stock[ware]} + house.marketOut[ware],
                                                std::numeric_limits<std::uint16_t>::max()));
                    if (total > item.marketCount) {
                        item.marketWare = static_cast<std::uint8_t>(ware);
                        item.marketCount = total;
                    }
                }
                out.houses.push_back(item);
            });
            addGhosts(std::numeric_limits<std::uint32_t>::max());
            closeRun(out, WorldDrawBatch::Kind::Houses, begin);
        };

        // Hand by hand (units, groups, houses), then the animals: the order decides which of two sprites with
        // the same sort key lies on top.
        for (std::uint32_t owner = 0; owner < sim::kMaxPlayers; ++owner) {
            addUnits(owner);
            addFlags(owner);
            addHouses(owner);
        }
        addUnits(sim::kNatureOwner);
        const auto eatersBegin = static_cast<std::uint32_t>(out.sprites.size());
        world.houses().forEachAlive([&](sim::EntityId<sim::House>, const sim::House& house) {
            if (house.buildState == sim::BuildState::Done) {
                addEaters(context, house, filter);
            }
        });
        closeRun(out, WorldDrawBatch::Kind::Sprites, eatersBegin);
        // Shots come last, so a tie of the stable sort goes to the shot (combat-projectiles.md §11).
        const auto shotsBegin = static_cast<std::uint32_t>(out.sprites.size());
        addProjectiles(context, filter);
        closeRun(out, WorldDrawBatch::Kind::Sprites, shotsBegin);
    }

    data::UnitAction drawnAction(const data::UnitTypeTable& types, sim::UnitType type,
                                 data::UnitAction action, std::uint8_t fishCount) {
        if (types.rules.fishType == static_cast<std::uint8_t>(type)) {
            return types.render.fishAction(fishCount);
        }
        return action;
    }

    SlideOffset exchangeSlide(const data::SlideTable& table, sim::TilePos tile, sim::TilePos next,
                              std::int32_t progress5) {
        const std::int32_t dx = (next.x > tile.x) - (next.x < tile.x);
        const std::int32_t dy = (next.y > tile.y) - (next.y < tile.y);
        if (dx == 0 && dy == 0) {
            return {};
        }
        // Round(progress * 40 * sqrt(d)) with d = 1 straight, 2 diagonal; progress5 / 5 is progress * 40.
        constexpr std::int64_t kMicro = 1'000'000;
        constexpr std::int64_t kSqrt2Micro = 1'414'214;
        const bool diagonal = dx != 0 && dy != 0;
        const std::int64_t num = std::clamp(progress5, 0, kTileFifths) * (diagonal ? kSqrt2Micro : kMicro);
        const auto index =
            static_cast<std::int32_t>(floorDiv(2 * num + kScale * kMicro, 2 * kScale * kMicro));
        // Perpendicular to the step, on the unit's left on screen (y grows down): x += dy * pixels,
        // y -= dx * pixels.
        const std::int32_t pixels5 = table.pixels(diagonal, index) * kScale;
        return {dy * pixels5, -dx * pixels5};
    }

    SlideOffset poseSlide(const data::SlideTable& table, sim::TilePos tile, sim::TilePos next,
                          const UnitPose& pose) {
        if (!pose.exchanging || tile == next) {
            return {};
        }
        // The drawn feet minus the start tile's feet: how far along the step, on the axis that changes.
        const std::int32_t along = next.x != tile.x ? pose.footX5 - kFootX5 - tile.x * kTileFifths
                                                    : pose.footY5 - kFootY5 - tile.y * kTileFifths;
        return exchangeSlide(table, tile, next, std::abs(along));
    }

    UnitPose unitPose(const sim::UnitSnapshotView& snapshot, sim::EntityId<sim::Unit> id,
                      const sim::Unit& unit, core::Fixed alpha) {
        return poseOf(snapshot, id, unit, alpha);
    }

    render::TileRect unitClip(const render::TerrainCamera& camera, render::Viewport viewport,
                              std::int32_t mapWidth, std::int32_t mapHeight) {
        const render::TileRect view = render::mapObjectClip(camera, viewport, mapWidth, mapHeight, 0);
        if (view.empty()) {
            return view;
        }
        return {std::max(view.x0 - kUnitClipMargin, 0), std::max(view.y0 - kUnitClipMargin, 0),
                std::min(view.x1 + kUnitClipMargin, mapWidth),
                std::min(view.y1 + kUnitClipMargin, mapHeight)};
    }

    std::int32_t liftedPixelY(const sim::TerrainView& view, std::int32_t x5, std::int32_t y5) {
        if (view.width <= 0 || view.height <= 0) {
            return roundFifths(y5);
        }
        const std::int32_t px = std::clamp(x5, 0, view.width * kTileFifths);
        const std::int32_t py = std::clamp(y5, 0, view.height * kTileFifths);
        const std::int32_t tileX = std::min(px / kTileFifths, view.width - 1);
        const std::int32_t tileY = std::min(py / kTileFifths, view.height - 1);
        const std::int64_t fx = px - tileX * kTileFifths;
        const std::int64_t fy = py - tileY * kTileFifths;
        const auto heightAt = [&view](std::int32_t vertexX, std::int32_t vertexY) {
            return std::int64_t{view.heights[view.vertexIndex(vertexX, vertexY)]};
        };
        constexpr std::int64_t kSide = kTileFifths;
        const std::int64_t mixed = heightAt(tileX, tileY) * (kSide - fx) * (kSide - fy) +
                                   heightAt(tileX + 1, tileY) * fx * (kSide - fy) +
                                   heightAt(tileX, tileY + 1) * (kSide - fx) * fy +
                                   heightAt(tileX + 1, tileY + 1) * fx * fy;
        // y5 / 5 - mixed / kSide^2 * kLiftNum / kLiftDen over the common denominator, rounded half up.
        constexpr std::int64_t kDen = kSide * kSide * kLiftDen;
        const std::int64_t num = std::int64_t{y5} * (kDen / kScale) - mixed * kLiftNum;
        return static_cast<std::int32_t>(floorDiv(2 * num + kDen, 2 * kDen));
    }

}
