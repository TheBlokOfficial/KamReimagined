#include "scenario_expect_table.hpp"

#include <kr/core/fixed.hpp>
#include <kr/sim/fog.hpp>
#include <kr/sim/house_cells.hpp>
#include <kr/sim/placement.hpp>
#include <kr/sim/snapshot.hpp>

#include <algorithm>
#include <array>
#include <limits>
#include <optional>
#include <variant>

namespace kr::content {

    namespace {

        using scenario_parse::IdKind;
        using scenario_parse::indexPath;
        using scenario_parse::memberPath;
        using scenario_parse::Parser;
        using E = ScenarioExpect;
        using C = ExpectContext;
        using data::JsonValue;

        constexpr unsigned bit(ScenarioSubjectKind kind) {
            return 1U << static_cast<unsigned>(kind);
        }
        constexpr unsigned kGroup = bit(ScenarioSubjectKind::Group);
        constexpr unsigned kUnit = bit(ScenarioSubjectKind::Unit);
        constexpr unsigned kHouse = bit(ScenarioSubjectKind::House);
        constexpr unsigned kArea = bit(ScenarioSubjectKind::Area);
        constexpr unsigned kTile = bit(ScenarioSubjectKind::Tile);
        constexpr unsigned kCount = bit(ScenarioSubjectKind::Units) | bit(ScenarioSubjectKind::Groups);
        constexpr unsigned kHand = bit(ScenarioSubjectKind::Hand);

        // The names of the values, indexed by the enum value; the data enums list the sim ones in the same
        // order (or one further, for the tile values that start with "none"), so a cast maps them.
        static_assert(static_cast<int>(sim::UnitThought::Death) == static_cast<int>(ScenarioThought::Death));
        static_assert(static_cast<int>(sim::HouseExhaustion::CannotCatch) ==
                      static_cast<int>(ScenarioExhaustion::CannotCatch));
        static_assert(static_cast<int>(sim::DeliveryMode::Closed) ==
                          static_cast<int>(ScenarioDeliveryMode::Closed) &&
                      static_cast<int>(sim::DeliveryMode::TakeOut) ==
                          static_cast<int>(ScenarioDeliveryMode::TakeOut));
        static_assert(static_cast<int>(sim::WoodcutterMode::FellOnly) ==
                          static_cast<int>(ScenarioWoodcutterMode::FellOnly) &&
                      static_cast<int>(sim::WoodcutterMode::PlantOnly) ==
                          static_cast<int>(ScenarioWoodcutterMode::PlantOnly));
        static_assert(static_cast<int>(sim::HouseWorkState::Work) ==
                      static_cast<int>(ScenarioWorkState::Work));
        static_assert(static_cast<int>(sim::TileOverlay::WineSoil) ==
                      static_cast<int>(ScenarioOverlay::WineSoil));
        static_assert(static_cast<int>(sim::TileLock::FieldWork) ==
                      static_cast<int>(ScenarioLock::FieldWork));
        static_assert(sim::kMineSiteIron == static_cast<int>(ScenarioMineSite::Iron) &&
                      sim::kMineSiteGold == static_cast<int>(ScenarioMineSite::Gold) &&
                      sim::kMineSiteMask == static_cast<int>(ScenarioMineSite::Both));
        static_assert(static_cast<int>(sim::FieldKind::Wine) + 1 == static_cast<int>(ScenarioField::Wine));
        static_assert(static_cast<int>(sim::BuildState::Done) + 1 ==
                      static_cast<int>(ScenarioHouseState::Done));
        static_assert(static_cast<int>(sim::PlanKind::Wine) + 1 == static_cast<int>(ScenarioPlan::Wine));

        constexpr std::array<std::string_view, 8> kThoughtNames{"none",  "quest", "home", "build",
                                                                "stone", "wood",  "eat",  "death"};
        constexpr std::array<std::string_view, 8> kExhaustionNames{
            "none", "noTrees", "stone", "coal", "iron", "gold", "fishTooFar", "cannotCatch"};
        constexpr std::array<std::string_view, 3> kDeliveryModeNames{"delivery", "closed", "takeOut"};
        constexpr std::array<std::string_view, 3> kWoodcutterModeNames{"plantAndFell", "fellOnly",
                                                                       "plantOnly"};
        constexpr std::array<std::string_view, 3> kWorkStateNames{"empty", "idle", "work"};
        constexpr std::array<std::string_view, 7> kOverlayNames{"none", "dig1", "dig2",    "dig3",
                                                                "dig4", "road", "wineSoil"};
        constexpr std::array<std::string_view, 6> kLockNames{"none",   "house",    "fenced",
                                                             "digged", "roadWork", "fieldWork"};
        constexpr std::array<std::string_view, 4> kMineSiteNames{"none", "iron", "gold", "both"};
        constexpr std::array<std::string_view, 4> kDepositNames{"stone", "coal", "iron", "gold"};
        constexpr std::array<std::string_view, 3> kFieldNames{"none", "corn", "wine"};
        constexpr std::array<std::string_view, 5> kHouseStateNames{"none", "fenced", "wood", "stone", "done"};
        static_assert(static_cast<int>(sim::HandOutcome::Won) == static_cast<int>(ScenarioOutcome::Won) &&
                      static_cast<int>(sim::HandOutcome::Lost) == static_cast<int>(ScenarioOutcome::Lost));
        constexpr std::array<std::string_view, 3> kOutcomeNames{"none", "won", "lost"};
        constexpr std::array<std::string_view, 5> kPlanNames{"none", "house", "road", "corn", "wine"};
        static_assert(static_cast<int>(sim::Passability::Fish) == 2 &&
                      static_cast<int>(sim::Passability::Crab) == 3);
        constexpr std::array<std::string_view, 4> kPassableNames{"walk", "wolf", "fish", "crab"};

        // Parse functions. The generic ones are named by the member of the entry that holds the subject's
        // conditions (Sub) and the member of that for the condition (Field); the bounds are the type's, or
        // from Lo when it is not 0.

        template <auto Sub, auto Field> auto& slot(E& entry) {
            return (entry.*Sub).*Field;
        }

        template <auto Sub, auto Field>
        using Value =
            typename std::remove_cvref_t<decltype(slot<Sub, Field>(std::declval<E&>()))>::value_type;

        template <auto Sub, auto Field, long long Lo = 0>
        bool parseInt(Parser& p, const JsonValue& object, const ExpectCondition& row, const std::string& path,
                      E& entry) {
            using T = Value<Sub, Field>;
            return p.optionalInteger(object, row.key, path, slot<Sub, Field>(entry), static_cast<T>(Lo),
                                     std::numeric_limits<T>::max());
        }

        // The Max of a pair: not below its Min, which is parsed first.
        template <auto Sub, auto Field, auto MinField, long long Lo = 0>
        bool parseMax(Parser& p, const JsonValue& object, const ExpectCondition& row, const std::string& path,
                      E& entry) {
            const auto& least = (entry.*Sub).*MinField;
            const auto& most = slot<Sub, Field>(entry);
            if (!parseInt<Sub, Field, Lo>(p, object, row, path, entry)) {
                return false;
            }
            return !(least && most && *least > *most) ||
                   p.fail(object.find(row.partner), memberPath(path, row.partner),
                          "must not exceed " + std::string(row.key));
        }

        template <auto Sub, auto Field>
        bool parseBool(Parser& p, const JsonValue& object, const ExpectCondition& row,
                       const std::string& path, E& entry) {
            return p.optionalBool(object, row.key, path, slot<Sub, Field>(entry));
        }

        template <auto Sub, auto Field, const auto& Words>
        bool parseName(Parser& p, const JsonValue& object, const ExpectCondition& row,
                       const std::string& path, E& entry) {
            return p.optionalName(object, row.key, path, Words, slot<Sub, Field>(entry));
        }

        template <auto Sub, auto Field>
        bool parseString(Parser& p, const JsonValue& object, const ExpectCondition& row,
                         const std::string& path, E& entry) {
            return p.optionalString(object, row.key, path, slot<Sub, Field>(entry));
        }

        template <auto Sub, auto Field>
        bool parseWares(Parser& p, const JsonValue& object, const ExpectCondition& row,
                        const std::string& path, E& entry) {
            return p.optionalWareCounts(object, row.key, path, 0, slot<Sub, Field>(entry));
        }

        template <auto Sub, auto Field>
        bool parseRect(Parser& p, const JsonValue& object, const ExpectCondition& row,
                       const std::string& path, E& entry) {
            return p.rect(object.find(row.key), memberPath(path, row.key), slot<Sub, Field>(entry).emplace());
        }

        // A list of strings; at most Max of them.
        template <auto Field, std::size_t Max = std::numeric_limits<std::size_t>::max()>
        bool parseList(Parser& p, const JsonValue& object, const ExpectCondition& row,
                       const std::string& path, E& entry) {
            const JsonValue list = object.find(row.key);
            const std::string where = memberPath(path, row.key);
            std::vector<JsonValue> parts;
            if (!data::json_fields::readArray(list, where, parts, p.error())) {
                return false;
            }
            if (parts.size() > Max) {
                return p.fail(list, where, "has at most 5 waiting slots");
            }
            auto& items = (entry.house.*Field).emplace();
            for (std::size_t i = 0; i < parts.size(); ++i) {
                std::string_view text;
                if (!data::json_fields::readString(parts[i], indexPath(where, i), text, p.error())) {
                    return false;
                }
                items.emplace_back(text);
            }
            return true;
        }

        template <bool Houses>
        bool parseStats(Parser& p, const JsonValue& object, const ExpectCondition& row,
                        const std::string& path, E& entry) {
            return p.statCounts(object.find(row.key), memberPath(path, row.key), Houses,
                                Houses ? entry.hand.houses : entry.hand.units);
        }

        // {"<house key>": true | false, ...}; the keys are resolved with the other hand conditions.
        bool parseUnlocked(Parser& p, const JsonValue& object, const ExpectCondition& row,
                           const std::string& path, E& entry) {
            const JsonValue list = object.find(row.key);
            const std::string where = memberPath(path, row.key);
            if (!p.isObject(list, where)) {
                return false;
            }
            for (const data::JsonMember& member : list.members()) {
                ScenarioUnlockedExpect expected;
                expected.type = std::string(member.key);
                if (!data::json_fields::readBool(member.value, memberPath(where, member.key),
                                                 expected.unlocked, p.error())) {
                    return false;
                }
                entry.hand.unlocked.push_back(std::move(expected));
            }
            return !entry.hand.unlocked.empty() || p.fail(list, where, "must not be empty");
        }

        bool parseMovedSince(Parser& p, const JsonValue& object, const ExpectCondition& row,
                             const std::string& path, E& entry) {
            const auto& since = entry.group.movedSince;
            return parseInt<&E::group, &ScenarioGroupExpect::movedSince>(p, object, row, path, entry) &&
                   (!since || *since <= entry.lastTick ||
                    p.fail(object.find(row.key), memberPath(path, row.key),
                           "must not be after the last tick of the entry"));
        }

        bool parseDistance(Parser& p, const JsonValue& object, const ExpectCondition& row,
                           const std::string& path, E& entry) {
            return p.distance(object.find(row.key), memberPath(path, row.key),
                              entry.group.distance.emplace());
        }

        // {"tile": [x, y], "allowed": true | false}
        bool parseCanOrderWalk(Parser& p, const JsonValue& object, const ExpectCondition& row,
                               const std::string& path, E& entry) {
            const JsonValue value = object.find(row.key);
            const std::string where = memberPath(path, row.key);
            std::optional<bool> allowed;
            if (!p.isObject(value, where) || !p.keys(value, where, {"tile", "allowed"}) ||
                !p.point(value.find("tile"), memberPath(where, "tile"),
                         entry.group.canOrderWalk.emplace().tile) ||
                !p.optionalBool(value, "allowed", where, allowed)) {
                return false;
            }
            if (!allowed) {
                return p.fail(value, where, "needs allowed");
            }
            entry.group.canOrderWalk->allowed = *allowed;
            return true;
        }

        // [x, y] for a point set there, false for none.
        bool parseRallyPoint(Parser& p, const JsonValue& object, const ExpectCondition& row,
                             const std::string& path, E& entry) {
            const JsonValue value = object.find(row.key);
            const std::string where = memberPath(path, row.key);
            auto& want = entry.house.rallyPoint.emplace();
            if (value.isArray()) {
                want.set = true;
                return p.point(value, where, want.tile);
            }
            bool none = true;
            if (!data::json_fields::readBool(value, where, none, p.error())) {
                return false;
            }
            return !none || p.fail(value, where, "must be [x, y] or false");
        }

        bool parseOnTile(Parser& p, const JsonValue& object, const ExpectCondition& row,
                         const std::string& path, E& entry) {
            return p.point(object.find(row.key), memberPath(path, row.key), entry.unit.onTile.emplace());
        }

        bool parsePosition(Parser& p, const JsonValue& object, const ExpectCondition& row,
                           const std::string& path, E& entry) {
            return p.point(object.find(row.key), memberPath(path, row.key), entry.unit.position.emplace());
        }

        // A Fixed raw position (never negative on the map) to hundredths of a tile, half up.
        std::int64_t hundredths(std::int32_t raw) {
            constexpr std::int64_t kOne = core::Fixed::kOneRaw;
            return (std::int64_t{raw} * 100 + kOne / 2) / kOne;
        }

        // The body is read whether alive or dying: a corpse lies where its death found it.
        void unitPosition(C& c) {
            const auto& want = c.entry.unit.position;
            if (!want) {
                return;
            }
            const sim::Unit* body = c.world.units().get(c.unitId);
            if (body == nullptr) {
                c.add(c.subject + "is gone, so it has no position");
                return;
            }
            const std::int64_t x = hundredths(sim::unitPositionX(*body));
            const std::int64_t y = hundredths(sim::unitPositionY(*body));
            if (x != want->x || y != want->y) {
                c.add(c.subject + "position [" + std::to_string(x) + ", " + std::to_string(y) +
                      "], expected [" + std::to_string(want->x) + ", " + std::to_string(want->y) +
                      "] (x100)");
            }
        }

        bool parseEatingIn(Parser& p, const JsonValue& object, const ExpectCondition& row,
                           const std::string& path, E& entry) {
            return parseString<&E::unit, &ScenarioUnitExpect::eatingIn>(p, object, row, path, entry) &&
                   p.checkId(object.find(row.key), memberPath(path, row.key), *entry.unit.eatingIn,
                             {IdKind::House});
        }

        bool parseAttacking(Parser& p, const JsonValue& object, const ExpectCondition& row,
                            const std::string& path, E& entry) {
            return parseString<&E::group, &ScenarioGroupExpect::attacking>(p, object, row, path, entry) &&
                   p.checkId(object.find(row.key), memberPath(path, row.key), *entry.group.attacking,
                             {IdKind::Unit, IdKind::Group, IdKind::House});
        }

        bool parseDeposit(Parser& p, const JsonValue& object, const ExpectCondition&, const std::string& path,
                          E& entry) {
            return p.optionalDeposit(object, path, entry.tile.deposit);
        }

        // {"walk" | "wolf" | "fish" | "crab": true | false, ...}, at least one.
        bool parsePassable(Parser& p, const JsonValue& object, const ExpectCondition& row,
                           const std::string& path, E& entry) {
            const JsonValue list = object.find(row.key);
            const std::string where = memberPath(path, row.key);
            if (!p.isObject(list, where) || !p.keys(list, where, {"walk", "wolf", "fish", "crab"})) {
                return false;
            }
            bool any = false;
            for (std::size_t i = 0; i < kPassableNames.size(); ++i) {
                if (list.find(kPassableNames[i]).valid()) {
                    any = true;
                    if (!p.optionalBool(list, kPassableNames[i], where, entry.tile.passable[i])) {
                        return false;
                    }
                }
            }
            return any || p.fail(list, where, "must not be empty");
        }

        bool parseBeastAges(Parser& p, const JsonValue& object, const ExpectCondition&,
                            const std::string& path, E& entry) {
            return p.optionalBeastAges(object, path, entry.house.beastAges);
        }

        bool parseTraining(Parser& p, const JsonValue& object, const ExpectCondition& row,
                           const std::string& path, E& entry) {
            std::string_view type;
            if (!data::json_fields::readString(object.find(row.key), memberPath(path, row.key), type,
                                               p.error())) {
                return false;
            }
            entry.house.training = type == "none" ? std::string() : std::string(type);
            return true;
        }

        // Check helpers: each adds a failure when the condition was given and does not hold.

        const char* yes(bool value) {
            return value ? "true" : "false";
        }

        void flag(C& c, std::string_view key, const std::optional<bool>& want, bool held) {
            if (want && held != *want) {
                c.add(c.subject + std::string(key) + " = " + yes(held) + ", expected " + yes(*want));
            }
        }

        template <typename H, typename T>
        void number(C& c, std::string_view key, H held, const std::optional<T>& want) {
            if (want && static_cast<std::int64_t>(held) != static_cast<std::int64_t>(*want)) {
                c.add(c.subject + std::string(key) + " = " + std::to_string(held) + ", expected " +
                      std::to_string(*want));
            }
        }

        template <typename H, typename T>
        void bound(C& c, std::string_view what, H held, const std::optional<T>& limit, bool atLeast) {
            if (limit && (atLeast ? held < *limit : held > *limit)) {
                c.add(c.subject + std::string(what) + " = " + std::to_string(held) + ", expected " +
                      (atLeast ? "at least " : "at most ") + std::to_string(*limit));
            }
        }

        template <typename Enum, std::size_t N>
        void nameOf(C& c, std::string_view key, std::size_t held, const std::optional<Enum>& want,
                    const std::array<std::string_view, N>& words) {
            if (want && held != static_cast<std::size_t>(*want)) {
                c.add(c.subject + std::string(key) + " = " + std::string(words[held]) + ", expected " +
                      std::string(words[static_cast<std::size_t>(*want)]));
            }
        }

        // A house condition that was given: false, with the failure added, when the house is gone.
        bool known(C& c, bool given, std::string_view key) {
            if (given && c.house == nullptr) {
                c.add(c.subject + "is destroyed, " + std::string(key) + " unknown");
            }
            return given && c.house != nullptr;
        }

        // A unit condition that was given: false, with the failure added, when the unit is not alive.
        bool seen(C& c, bool given, const char* why) {
            if (given && c.unit == nullptr) {
                c.add(c.subject + "is not alive, so it " + why);
            }
            return given && c.unit != nullptr;
        }

        // The count a house holds of `ware`: its stock for a store or a barracks, else the slot that holds
        // the ware.
        std::optional<std::uint16_t> wareCount(const sim::World& world, const sim::House& house,
                                               std::uint8_t ware, bool output) {
            if (world.houseTypes().types[house.type].accepts != data::HouseAccepts::None) {
                return house.stock[ware];
            }
            if (house.type >= world.houseEconomy().size()) {
                return std::nullopt;
            }
            const data::HouseEconomy& economy = world.houseEconomy()[house.type];
            const std::vector<std::uint8_t>& slots = output ? economy.outputs : economy.inputs;
            const auto found = std::ranges::find(slots, ware);
            if (found == slots.end()) {
                return std::nullopt;
            }
            const auto index = static_cast<std::size_t>(found - slots.begin());
            return output ? house.wareOut[index] : house.wareIn[index];
        }

        // `atLeast` says Min (count >= n) against Max (count <= n).
        void wares(C& c, std::string_view key, const std::vector<ScenarioWareCount>& wants, bool output,
                   bool atLeast) {
            for (const ScenarioWareCount& want : wants) {
                const std::string what = c.subject + std::string(key) + " " + want.ware;
                if (c.house == nullptr) {
                    c.add(what + ": the house is destroyed, wares unknown");
                    continue;
                }
                const std::optional<std::uint16_t> held = wareCount(c.world, *c.house, want.id, output);
                if (!held) {
                    c.add(what + ": the house has no such slot");
                } else if (atLeast ? *held < want.count : *held > want.count) {
                    c.add(what + " = " + std::to_string(*held) + ", expected " +
                          (atLeast ? "at least " : "at most ") + std::to_string(want.count));
                }
            }
        }

        // A market's In is its stock, its Out a list of its own; the load checked the type.
        void market(C& c, std::string_view key, const std::vector<ScenarioWareCount>& wants, bool out) {
            for (const ScenarioWareCount& ware : wants) {
                if (c.house == nullptr) {
                    c.add(c.subject + std::string(key) + " " + ware.ware +
                          ": the house is destroyed, wares unknown");
                    continue;
                }
                const std::uint16_t held = out ? c.house->marketOut[ware.id] : c.house->stock[ware.id];
                if (held != ware.count) {
                    c.add(c.subject + std::string(key) + " " + ware.ware + " = " + std::to_string(held) +
                          ", expected " + std::to_string(ware.count));
                }
            }
        }

        void damage(C& c, const std::optional<std::int32_t>& limit, bool atLeast) {
            if (limit && c.house == nullptr) {
                c.add(c.subject + "is destroyed, damage unknown, expected " +
                      (atLeast ? "at least " : "at most ") + std::to_string(*limit));
            } else if (c.house != nullptr) {
                bound(c, "damage", c.house->damage, limit, atLeast);
            }
        }

        // Squared distance from `tile` to the target of `distance`, or -1 when its house is gone.
        std::int64_t distance2(const C& c, const ScenarioDistance& distance, sim::TilePos tile) {
            if (distance.house.empty()) {
                const std::int64_t dx = tile.x - distance.tile.x;
                const std::int64_t dy = tile.y - distance.tile.y;
                return dx * dx + dy * dy;
            }
            const auto found = c.ids.find(distance.house);
            const auto* id =
                found == c.ids.end() ? nullptr : std::get_if<sim::EntityId<sim::House>>(&found->second);
            const sim::House* house = id != nullptr ? c.world.houses().get(*id) : nullptr;
            if (house == nullptr) {
                return -1;
            }
            return sim::nearestCellDistance2(
                tile, sim::houseCells(c.world.houseTypes().types[house->type].plan, {house->x, house->y}));
        }

        std::string text(const std::optional<std::int32_t>& limit, const char* fallback) {
            return limit ? std::to_string(*limit) : std::string(fallback);
        }

        // "member 2 at (3,4) <what>" for every living member of the group that `fails`.
        template <typename Fails, typename What> void members(C& c, Fails fails, What what) {
            for (const auto& [slot, unit] : c.living) {
                if (fails(slot, *unit)) {
                    c.add(c.subject + "member " + std::to_string(slot) + " " + what(slot, *unit));
                }
            }
        }

        void groupCondition(C& c) {
            const ScenarioGroupExpect& w = c.entry.group;
            const auto outside = [&](std::size_t, const sim::Unit& unit) {
                return (w.conditionMin && unit.condition < *w.conditionMin) ||
                       (w.conditionMax && unit.condition > *w.conditionMax);
            };
            members(c, outside, [&](std::size_t, const sim::Unit& unit) {
                return "condition = " + std::to_string(unit.condition) + ", expected between " +
                       text(w.conditionMin, "0") + " and " + text(w.conditionMax, "any");
            });
        }

        void groupDistance(C& c) {
            if (!c.entry.group.distance) {
                return;
            }
            const ScenarioDistance& d = *c.entry.group.distance;
            for (const auto& [slot, unit] : c.living) {
                const std::int64_t d2 = distance2(c, d, unit->tile);
                if (d2 < 0) {
                    c.add(c.subject + "distance: house " + d.house + " is gone");
                    break;
                }
                // Exact, in squares, like the sim's houseGoalReached.
                const std::uint64_t scaled = 10000 * static_cast<std::uint64_t>(d2);
                const bool tooFar = d.max100 && scaled > std::uint64_t{*d.max100} * *d.max100;
                const bool tooNear = d.min100 && scaled < std::uint64_t{*d.min100} * *d.min100;
                if (tooFar || tooNear) {
                    c.add(c.subject + "member " + std::to_string(slot) + " at " + tileText(unit->tile) +
                          " distance^2 x10000 = " + std::to_string(scaled) + ", expected between " +
                          (d.min100 ? std::to_string(*d.min100) : "0") + " and " +
                          (d.max100 ? std::to_string(*d.max100) : "any") + " (x100)");
                }
            }
        }

        void groupMovedSince(C& c) {
            const auto& since = c.entry.group.movedSince;
            if (!since) {
                return;
            }
            if (c.world.tickCount() < *since) {
                c.add(c.subject + "movedSince " + std::to_string(*since) + ": tracking starts at that tick");
                return;
            }
            members(
                c,
                [&](std::size_t slot, const sim::Unit&) {
                    const auto mover = std::ranges::find(c.track.movers, c.group->members[slot],
                                                         &ScenarioTrack::Mover::unit);
                    return mover == c.track.movers.end() || !mover->moved;
                },
                [&](std::size_t, const sim::Unit& unit) {
                    return "at " + tileText(unit.tile) + " has not changed tile since tick " +
                           std::to_string(*since);
                });
        }

        void groupPendingOrders(C& c) {
            std::size_t pending = 0;
            for (const auto& [slot, unit] : c.living) {
                const auto* order = std::get_if<sim::MemberOrderTask>(&unit->task);
                pending += order != nullptr && order->pending != sim::PendingOrder::None ? 1 : 0;
            }
            number(c, "pendingOrders", pending, c.entry.group.pendingOrders);
        }

        void groupOnSlots(C& c) {
            const auto& want = c.entry.group.onSlots;
            if (!want || c.group == nullptr) {
                return;
            }
            const auto slotTile = [&](std::size_t slot) {
                const sim::TilePos offset = sim::groupOffset(
                    c.group->direction, static_cast<std::int32_t>(slot), c.group->unitsPerRow);
                return sim::TilePos{c.group->orderTile.x + offset.x, c.group->orderTile.y + offset.y};
            };
            const auto on = [&](std::size_t slot, const sim::Unit& unit) {
                return unit.tile == slotTile(slot) && !unit.isStepping() &&
                       std::holds_alternative<sim::NoTask>(unit.task) && unit.direction == c.group->direction;
            };
            members(
                c, [&](std::size_t slot, const sim::Unit& unit) { return on(slot, unit) != *want; },
                [&](std::size_t slot, const sim::Unit& unit) {
                    return "at " + tileText(unit.tile) + (unit.isStepping() ? " (stepping)" : "") +
                           ", slot " + tileText(slotTile(slot)) + ", onSlots expected " + yes(*want);
                });
        }

        void groupProjectiles(C& c) {
            const auto& least = c.entry.group.projectilesMin;
            if (!least) {
                return;
            }
            std::size_t flying = 0;
            c.world.projectiles().forEachAlive([&](sim::EntityId<sim::Projectile>,
                                                   const sim::Projectile& shot) {
                flying += std::ranges::find(c.track.shooters, shot.shooter) != c.track.shooters.end() ? 1 : 0;
            });
            if (flying < *least) {
                c.add(c.subject + "projectiles in flight = " + std::to_string(flying) +
                      ", expected at least " + std::to_string(*least));
            }
        }

        void groupNoShots(C& c) {
            const auto& since = c.entry.group.noShotsSince;
            if (!since) {
                return;
            }
            c.world.projectiles().forEachAlive(
                [&](sim::EntityId<sim::Projectile>, const sim::Projectile& shot) {
                    if (shot.fireTick > *since &&
                        std::ranges::find(c.track.shooters, shot.shooter) != c.track.shooters.end()) {
                        c.add(c.subject + "a shot fired at tick " + std::to_string(shot.fireTick) +
                              ", expected none after " + std::to_string(*since));
                    }
                });
        }

        void unitCondition(C& c) {
            const ScenarioUnitExpect& w = c.entry.unit;
            if (!seen(c, w.condition || w.conditionMin || w.conditionMax, "has no condition")) {
                return;
            }
            const std::int32_t held = c.unit->condition;
            if ((w.condition && held != *w.condition) || (w.conditionMin && held < *w.conditionMin) ||
                (w.conditionMax && held > *w.conditionMax)) {
                c.add(c.subject + "condition = " + std::to_string(held) + ", expected " +
                      (w.condition
                           ? std::to_string(*w.condition)
                           : "between " + text(w.conditionMin, "0") + " and " + text(w.conditionMax, "any")));
            }
        }

        void unitCarrying(C& c) {
            const ScenarioUnitExpect& w = c.entry.unit;
            if (seen(c, w.carrying.has_value(), "carries nothing")) {
                const auto held = sim::carriedWareOf(*c.unit, c.world.deliveries());
                if (held != (w.carryingId == 0xFF ? std::nullopt : std::optional(w.carryingId))) {
                    c.add(c.subject + "carrying " + (held ? "ware " + std::to_string(*held) : "nothing") +
                          ", expected " + *w.carrying);
                }
            }
        }

        void unitThought(C& c) {
            const auto& want = c.entry.unit.thought;
            if (seen(c, want.has_value(), "shows no thought")) {
                nameOf(c, "thought",
                       static_cast<std::size_t>(
                           sim::shownThought(*c.unit, c.world.unitDefinitions().types.rules)),
                       want, kThoughtNames);
            }
        }

        void unitEatingIn(C& c) {
            const auto& inn = c.entry.unit.eatingIn;
            if (!seen(c, inn.has_value(), "eats nowhere")) {
                return;
            }
            const auto found = c.ids.find(*inn);
            const auto* houseId =
                found == c.ids.end() ? nullptr : std::get_if<sim::EntityId<sim::House>>(&found->second);
            const sim::House* house = houseId != nullptr ? c.world.houses().get(*houseId) : nullptr;
            const bool seated =
                house != nullptr && std::ranges::any_of(house->eaters, [&](const sim::InnEater& eater) {
                    return eater.unit == c.unitId;
                });
            if (!seated) {
                c.add(c.subject + "has no seat in " + *inn);
            }
        }

        void groupCanOrderWalk(C& c) {
            const auto& want = c.entry.group.canOrderWalk;
            if (!want) {
                return;
            }
            const sim::TilePos tile{want->tile.x, want->tile.y};
            flag(c, "canOrderWalk " + tileText(tile), want->allowed, c.world.canOrderWalk(c.groupId, tile));
        }

        // The order's target, not a fight a member happens to be in: that tells a group sent against an
        // attacker from one only defending itself on the way home.
        void groupAttacking(C& c) {
            const auto& want = c.entry.group.attacking;
            if (!want) {
                return;
            }
            const bool isAttack = c.group != nullptr && c.group->order == sim::GroupOrder::AttackUnit;
            const bool isHouseAttack = c.group != nullptr && c.group->order == sim::GroupOrder::AttackHouse;
            // An attack on a named unit, on a member of a named group or on a named house.
            const auto targets = [&](const ScenarioEntity& entity) {
                const auto* unit = std::get_if<sim::EntityId<sim::Unit>>(&entity);
                const auto* group = std::get_if<sim::EntityId<sim::Group>>(&entity);
                const auto* house = std::get_if<sim::EntityId<sim::House>>(&entity);
                return (isAttack &&
                        ((unit != nullptr && !unit->empty() && *unit == c.group->targetUnit) ||
                         (group != nullptr && !group->empty() && *group == c.group->targetGroup))) ||
                       (isHouseAttack && house != nullptr && !house->empty() &&
                        *house == c.group->targetHouse);
            };
            const auto found = c.ids.find(*want);
            if (found != c.ids.end() && targets(found->second)) {
                return;
            }
            std::string held = isAttack        ? "an unnamed unit"
                               : isHouseAttack ? "an unnamed house"
                                               : "no attack";
            const auto named =
                std::ranges::find_if(c.ids, [&](const auto& pair) { return targets(pair.second); });
            if (named != c.ids.end()) {
                held = named->first;
            }
            c.add(c.subject + "attacking " + held + ", expected " + *want);
        }

        void houseRallyPoint(C& c) {
            const auto& want = c.entry.house.rallyPoint;
            if (!known(c, want.has_value(), "rallyPoint")) {
                return;
            }
            const auto text = [](const std::optional<sim::TilePos>& tile) {
                return tile ? tileText(*tile) : std::string("none");
            };
            const std::optional<sim::TilePos> expected =
                want->set ? std::optional(sim::TilePos{want->tile.x, want->tile.y}) : std::nullopt;
            if (c.house->rallyPoint != expected) {
                c.add(c.subject + "rallyPoint = " + text(c.house->rallyPoint) + ", expected " +
                      text(expected));
            }
        }

        void houseDestroyed(C& c) {
            flag(c, "destroyed", c.entry.house.destroyed, c.house == nullptr);
        }

        void houseWorker(C& c) {
            const ScenarioHouseExpect& w = c.entry.house;
            if (c.house == nullptr && (w.closedForWorker || w.hasWorker || w.workState)) {
                c.add(c.subject + "is destroyed, closedForWorker, hasWorker and workState unknown");
            } else if (c.house != nullptr) {
                flag(c, "closedForWorker", w.closedForWorker, c.house->closedForWorker);
            }
        }

        void houseNoTakeOut(C& c) {
            if (!known(c, c.entry.house.noTakeOut.has_value(), "noTakeOut")) {
                return;
            }
            std::vector<std::uint8_t> wanted = c.entry.house.noTakeOutIds;
            std::ranges::sort(wanted);
            std::vector<std::uint8_t> held;
            for (std::size_t ware = 0; ware < c.house->notTakeOut.size(); ++ware) {
                if (c.house->notTakeOut[ware]) {
                    held.push_back(static_cast<std::uint8_t>(ware));
                }
            }
            if (held != wanted) {
                const auto list = [&](const std::vector<std::uint8_t>& ids) {
                    std::string out;
                    for (const std::uint8_t ware : ids) {
                        out += (out.empty() ? "[" : ", ") + c.world.wares().types[ware].key;
                    }
                    return out.empty() ? std::string("[]") : out + "]";
                };
                c.add(c.subject + "noTakeOut = " + list(held) + ", expected " + list(wanted));
            }
        }

        void houseBeastAges(C& c) {
            const auto& want = c.entry.house.beastAges;
            if (!known(c, want.has_value(), "beastAges")) {
                return;
            }
            const auto list = [](const ScenarioBeastAges& ages) {
                std::string out;
                for (const std::uint8_t age : ages) {
                    out += (out.empty() ? "[" : ", ") + std::to_string(age);
                }
                return out + "]";
            };
            const std::vector<data::HouseEconomy>& economy = c.world.houseEconomy();
            if (c.house->type >= economy.size() || !economy[c.house->type].beasts) {
                c.add(c.subject + "breeds no beasts, expected beastAges " + list(*want));
            } else if (c.house->beastAge != *want) {
                c.add(c.subject + "beastAges = " + list(c.house->beastAge) + ", expected " + list(*want));
            }
        }

        std::string traineeName(const C& c, std::uint8_t typeId) {
            if (typeId == sim::kNoTrainee) {
                return "none";
            }
            const auto& types = c.world.unitDefinitions().types.types;
            const auto found = std::ranges::find_if(
                types, [typeId](const data::UnitTypeDefinition& type) { return type.id == typeId; });
            return found != types.end() ? found->key : "#" + std::to_string(typeId);
        }

        void houseTraining(C& c) {
            const ScenarioHouseExpect& w = c.entry.house;
            if (!known(c, w.schoolQueue || w.training, "school queue")) {
                return;
            }
            const std::uint8_t held = c.house->schoolQueue[0];
            if (w.training && held != w.trainingId) {
                c.add(c.subject + "training = " + traineeName(c, held) + ", expected " +
                      traineeName(c, w.trainingId));
            }
        }

        void houseSchoolQueue(C& c) {
            const auto& want = c.entry.house.schoolQueue;
            if (!want || c.house == nullptr) {
                return;
            }
            std::string held;
            for (std::size_t slot = 1; slot < c.house->schoolQueue.size(); ++slot) {
                if (c.house->schoolQueue[slot] != sim::kNoTrainee) {
                    held += (held.empty() ? "[" : ", ") + traineeName(c, c.house->schoolQueue[slot]);
                }
            }
            std::string wanted;
            for (const std::string& type : *want) {
                wanted += (wanted.empty() ? "[" : ", ") + type;
            }
            held += held.empty() ? "[]" : "]";
            wanted += wanted.empty() ? "[]" : "]";
            if (held != wanted) {
                c.add(c.subject + "schoolQueue = " + held + ", expected " + wanted);
            }
        }

        void tileDeposit(C& c) {
            const auto& want = c.entry.tile.deposit;
            if (!want) {
                return;
            }
            const std::optional<data::Deposit> held =
                sim::decodeDeposit(c.world.terrain().depositAt(c.tile.x, c.tile.y));
            const std::optional<data::Deposit> wanted =
                want->none ? std::optional<data::Deposit>{} : std::optional<data::Deposit>{want->deposit};
            if (held != wanted) {
                const auto words = [](const std::optional<data::Deposit>& deposit) {
                    if (!deposit) {
                        return std::string("none");
                    }
                    return std::string(kDepositNames[static_cast<std::size_t>(deposit->resource)]) + ":" +
                           (deposit->exhausted ? "exhausted" : std::to_string(deposit->stage));
                };
                c.add(c.subject + "deposit = " + words(held) + ", expected " + words(wanted));
            }
        }

        void tileFieldStage(C& c) {
            const auto& want = c.entry.tile.fieldStage;
            if (!want) {
                return;
            }
            if (!c.field) {
                c.add(c.subject + "has no field, fieldStage unknown");
                return;
            }
            // The visual stage the field's age and stubble show.
            const data::FieldStages& stages = c.world.fieldStages();
            const std::optional<std::size_t> stage =
                data::fieldStageIndex(c.field->kind == sim::FieldKind::Corn ? stages.corn : stages.wine,
                                      c.field->age, c.field->stubble);
            if (stage != static_cast<std::size_t>(*want)) {
                c.add(c.subject + "fieldStage = " + (stage ? std::to_string(*stage) : "none") +
                      ", expected " + std::to_string(*want));
            }
        }

        void tilePlan(C& c) {
            const auto& want = c.entry.tile.plan;
            if (!want) {
                return;
            }
            const std::span<const sim::PlanOnTile> plans = c.world.plansAt(c.tile);
            const auto wanted = static_cast<std::size_t>(*want);
            const bool holds =
                wanted == 0 ? plans.empty() : std::ranges::any_of(plans, [&](const sim::PlanOnTile& plan) {
                    return static_cast<std::size_t>(plan.kind) + 1 == wanted;
                });
            if (!holds) {
                c.add(c.subject + "plan: expected " + std::string(kPlanNames[wanted]) + ", the tile has " +
                      std::string(plans.empty()
                                      ? "none"
                                      : kPlanNames[static_cast<std::size_t>(plans.front().kind) + 1]));
            }
        }

        void tileHouseBound(C& c, std::string_view what, const std::optional<std::int32_t>& limit,
                            bool atLeast, bool health) {
            if (c.house != nullptr) {
                bound(c, what, health ? c.world.houseHealth(c.houseId) : c.house->progress, limit, atLeast);
            }
        }

        void tileNoHouse(C& c) {
            const ScenarioTileExpect& w = c.entry.tile;
            if (c.house == nullptr && (w.progressMin || w.progressMax || w.healthMin || w.healthMax)) {
                c.add(c.subject + "has no house, progress and health unknown");
            }
        }

        template <auto Field, const auto& Words> void tileName(C& c, std::string_view key, std::size_t held) {
            nameOf(c, key, held, c.entry.tile.*Field, Words);
        }

        void tileHouseState(C& c) {
            tileName<&ScenarioTileExpect::houseState, kHouseStateNames>(
                c, "houseState", c.house != nullptr ? static_cast<std::size_t>(c.house->buildState) + 1 : 0);
        }

        void handHouses(C& c) {
            for (const ScenarioStatCount& stat : c.entry.hand.houses) {
                const sim::HouseStats& held = c.world.handStats(c.entry.hand.hand).houses[stat.typeId];
                number(c, "house " + stat.type + " quantity", held.quantity, stat.quantity);
                number(c, "house " + stat.type + " wip", held.wip, stat.wip);
                number(c, "house " + stat.type + " open", held.open, stat.open);
            }
        }

        void handUnlocked(C& c) {
            for (const ScenarioUnlockedExpect& expected : c.entry.hand.unlocked) {
                flag(c, "house " + expected.type + " unlocked", expected.unlocked,
                     c.world.houseUnlocked(c.entry.hand.hand, expected.typeId));
            }
        }

        void handOutcome(C& c) {
            nameOf(c, "outcome", static_cast<std::size_t>(c.world.handOutcome(c.entry.hand.hand)),
                   c.entry.hand.outcome, kOutcomeNames);
        }

        template <auto Want, auto Held> void handCounter(C& c, std::string_view key) {
            number(c, key, c.world.handStats(c.entry.hand.hand).*Held, c.entry.hand.*Want);
        }

        void handUnits(C& c) {
            for (const ScenarioStatCount& stat : c.entry.hand.units) {
                const sim::UnitStats& held = c.world.handStats(c.entry.hand.hand).units[stat.typeId];
                number(c, "unit " + stat.type + " quantity", held.quantity, stat.quantity);
                number(c, "unit " + stat.type + " training", held.training, stat.training);
            }
        }

    }

    std::span<const ExpectCondition> expectTable() {
        using GE = ScenarioGroupExpect;
        using UE = ScenarioUnitExpect;
        using HE = ScenarioHouseExpect;
        using AE = ScenarioAreaExpect;
        using TE = ScenarioTileExpect;
        using HandE = ScenarioHandExpect;
        using CE = ScenarioCountExpect;
        constexpr auto g = &E::group;
        constexpr auto u = &E::unit;
        constexpr auto h = &E::house;
        constexpr auto a = &E::area;
        constexpr auto t = &E::tile;
        constexpr auto n = &E::count;
        constexpr auto hd = &E::hand;
        static constexpr ExpectCondition kTable[] = {
            // Group: every living member, in the order the failures are listed.
            {"alive", kGroup, parseInt<g, &GE::alive>, [](C& c) { number(c, "alive", c.living.size(), c.entry.group.alive); }},
            {"aliveMin", kGroup, parseInt<g, &GE::aliveMin>,
             [](C& c) { bound(c, "alive", c.living.size(), c.entry.group.aliveMin, true); }},
            {"aliveMax", kGroup, parseMax<g, &GE::aliveMax, &GE::aliveMin>,
             [](C& c) { bound(c, "alive", c.living.size(), c.entry.group.aliveMax, false); }, "aliveMin"},
            {"orderDone", kGroup, parseBool<g, &GE::orderDone>,
             [](C& c) {
                 flag(c, "orderDone", c.entry.group.orderDone,
                      c.group == nullptr || c.group->order == sim::GroupOrder::None);
             }},
            {"onSlots", kGroup, parseBool<g, &GE::onSlots>, groupOnSlots},
            {"pushbacksMax", kGroup, parseInt<g, &GE::pushbacksMax>,
             [](C& c) {
                 if (c.group != nullptr) {
                     bound(c, "pushbacks", c.group->pushbackCount, c.entry.group.pushbacksMax, false);
                 }
             }},
            {"inside", kGroup, parseRect<g, &GE::inside>,
             [](C& c) {
                 const auto& rect = c.entry.group.inside;
                 members(
                     c, [&](std::size_t, const sim::Unit& unit) { return rect && !inRect(unit.tile, *rect); },
                     [&](std::size_t, const sim::Unit& unit) {
                         return "at " + tileText(unit.tile) + ", expected inside " + rectText(*rect);
                     });
             }},
            {"distance", kGroup, parseDistance, groupDistance},
            {"movedSince", kGroup, parseMovedSince, groupMovedSince},
            {"pendingOrders", kGroup, parseInt<g, &GE::pendingOrders>, groupPendingOrders},
            {"conditionMin", kGroup, parseInt<g, &GE::conditionMin>, groupCondition},
            {"conditionMax", kGroup, parseMax<g, &GE::conditionMax, &GE::conditionMin>, nullptr, "conditionMin"},
            {"foodRequested", kGroup, parseBool<g, &GE::foodRequested>,
             [](C& c) {
                 const auto& want = c.entry.group.foodRequested;
                 members(
                     c, [&](std::size_t, const sim::Unit& unit) { return want && unit.foodRequested != *want; },
                     [&](std::size_t, const sim::Unit& unit) {
                         return std::string("foodRequested = ") + yes(unit.foodRequested) + ", expected " +
                                yes(*want);
                     });
             }},
            {"projectilesMin", kGroup, parseInt<g, &GE::projectilesMin, 1>, groupProjectiles},
            {"noShotsSince", kGroup, parseInt<g, &GE::noShotsSince>, groupNoShots},
            {"canOrderWalk", kGroup, parseCanOrderWalk, groupCanOrderWalk},
            {"unitsPerRow", kGroup, parseInt<g, &GE::unitsPerRow, 1>,
             [](C& c) {
                 if (c.group != nullptr) {
                     number(c, "unitsPerRow", c.group->unitsPerRow, c.entry.group.unitsPerRow);
                 }
             }},
            {"attacking", kGroup, parseAttacking, groupAttacking},

            // Unit.
            {"alive", kUnit, parseBool<u, &UE::alive>,
             [](C& c) { flag(c, "alive", c.entry.unit.alive, c.unit != nullptr); }},
            {"carrying", kUnit, parseString<u, &UE::carrying>, unitCarrying},
            {"condition", kUnit, parseInt<u, &UE::condition>, unitCondition},
            {"conditionMin", kUnit, parseInt<u, &UE::conditionMin>, nullptr},
            {"conditionMax", kUnit, parseMax<u, &UE::conditionMax, &UE::conditionMin>, nullptr, "conditionMin"},
            {"thought", kUnit, parseName<u, &UE::thought, kThoughtNames>, unitThought},
            {"fishCount", kUnit, parseInt<u, &UE::fishCount, 1>,
             [](C& c) {
                 if (seen(c, c.entry.unit.fishCount.has_value(), "has no fish")) {
                     number(c, "fishCount", c.unit->fishCount, c.entry.unit.fishCount);
                 }
             }},
            {"insideHouse", kUnit, parseBool<u, &UE::insideHouse>,
             [](C& c) {
                 if (seen(c, c.entry.unit.insideHouse.has_value(), "is in no house")) {
                     flag(c, "insideHouse", c.entry.unit.insideHouse, c.unit->insideHouse);
                 }
             }},
            {"hasHome", kUnit, parseBool<u, &UE::hasHome>,
             [](C& c) {
                 if (seen(c, c.entry.unit.hasHome.has_value(), "has no home")) {
                     flag(c, "hasHome", c.entry.unit.hasHome, !c.unit->home.empty());
                 }
             }},
            {"eatingIn", kUnit, parseEatingIn, unitEatingIn},
            {"onTile", kUnit, parseOnTile,
             [](C& c) {
                 const auto& tile = c.entry.unit.onTile;
                 if (seen(c, tile.has_value(), "is on no tile") &&
                     c.unit->tile != sim::TilePos{tile->x, tile->y}) {
                     c.add(c.subject + "at " + tileText(c.unit->tile) + ", expected " +
                           tileText({tile->x, tile->y}));
                 }
             }},
            {"position", kUnit, parsePosition, unitPosition},
            {"inside", kUnit, parseRect<u, &UE::inside>,
             [](C& c) {
                 const auto& rect = c.entry.unit.inside;
                 // A dead unit is "on no tile" once, whichever of onTile and inside are given.
                 const bool reachable = c.unit != nullptr || !c.entry.unit.onTile;
                 if (reachable && seen(c, rect.has_value(), "is on no tile") && !inRect(c.unit->tile, *rect)) {
                     c.add(c.subject + "at " + tileText(c.unit->tile) + ", expected inside " + rectText(*rect));
                 }
             }},

            // House.
            {"destroyed", kHouse, parseBool<h, &HE::destroyed>, houseDestroyed},
            {"closedForWorker", kHouse, parseBool<h, &HE::closedForWorker>, houseWorker},
            {"hasWorker", kHouse, parseBool<h, &HE::hasWorker>,
             [](C& c) {
                 if (c.house != nullptr) {
                     flag(c, "hasWorker", c.entry.house.hasWorker, !c.house->worker.empty());
                 }
             }},
            {"workState", kHouse, parseName<h, &HE::workState, kWorkStateNames>,
             [](C& c) {
                 if (c.house != nullptr) {
                     nameOf(c, "workState", static_cast<std::size_t>(c.house->workState), c.entry.house.workState,
                            kWorkStateNames);
                 }
             }},
            {"noTakeOut", kHouse, parseList<&HE::noTakeOut>, houseNoTakeOut},
            {"exhausted", kHouse, parseName<h, &HE::exhausted, kExhaustionNames>,
             [](C& c) {
                 if (known(c, c.entry.house.exhausted.has_value(), "exhausted")) {
                     nameOf(c, "exhausted", static_cast<std::size_t>(c.house->exhausted), c.entry.house.exhausted,
                            kExhaustionNames);
                 }
             }},
            {"damageAtLeast", kHouse, parseInt<h, &HE::damageAtLeast>,
             [](C& c) { damage(c, c.entry.house.damageAtLeast, true); }},
            {"damageAtMost", kHouse, parseMax<h, &HE::damageAtMost, &HE::damageAtLeast>,
             [](C& c) { damage(c, c.entry.house.damageAtMost, false); }, "damageAtLeast"},
            {"outputMin", kHouse, parseWares<h, &HE::outputMin>,
             [](C& c) { wares(c, "outputMin", c.entry.house.outputMin, true, true); }},
            {"outputMax", kHouse, parseWares<h, &HE::outputMax>,
             [](C& c) { wares(c, "outputMax", c.entry.house.outputMax, true, false); }},
            {"inputMin", kHouse, parseWares<h, &HE::inputMin>,
             [](C& c) { wares(c, "inputMin", c.entry.house.inputMin, false, true); }},
            {"inputMax", kHouse, parseWares<h, &HE::inputMax>,
             [](C& c) { wares(c, "inputMax", c.entry.house.inputMax, false, false); }},
            {"marketIn", kHouse, parseWares<h, &HE::marketIn>,
             [](C& c) { market(c, "marketIn", c.entry.house.marketIn, false); }},
            {"marketOut", kHouse, parseWares<h, &HE::marketOut>,
             [](C& c) { market(c, "marketOut", c.entry.house.marketOut, true); }},
            {"deliveryMode", kHouse, parseName<h, &HE::deliveryMode, kDeliveryModeNames>,
             [](C& c) {
                 if (known(c, c.entry.house.deliveryMode.has_value(), "deliveryMode")) {
                     nameOf(c, "deliveryMode", static_cast<std::size_t>(c.house->deliveryMode),
                            c.entry.house.deliveryMode, kDeliveryModeNames);
                 }
             }},
            {"pendingMode", kHouse, parseName<h, &HE::pendingMode, kDeliveryModeNames>,
             [](C& c) {
                 if (known(c, c.entry.house.pendingMode.has_value(), "pendingMode")) {
                     nameOf(c, "pendingMode", static_cast<std::size_t>(c.house->pendingMode),
                            c.entry.house.pendingMode, kDeliveryModeNames);
                 }
             }},
            {"woodcutterMode", kHouse, parseName<h, &HE::woodcutterMode, kWoodcutterModeNames>,
             [](C& c) {
                 if (known(c, c.entry.house.woodcutterMode.has_value(), "woodcutterMode")) {
                     nameOf(c, "woodcutterMode", static_cast<std::size_t>(c.house->woodcutterMode),
                            c.entry.house.woodcutterMode, kWoodcutterModeNames);
                 }
             }},
            {"beastAges", kHouse, parseBeastAges, houseBeastAges},
            {"recruits", kHouse, parseInt<h, &HE::recruits>,
             [](C& c) {
                 if (known(c, c.entry.house.recruits.has_value(), "recruits")) {
                     number(c, "recruits", c.house->recruits.size(), c.entry.house.recruits);
                 }
             }},
            {"eaters", kHouse, parseInt<h, &HE::eaters>,
             [](C& c) {
                 if (known(c, c.entry.house.eaters.has_value(), "eaters")) {
                     number(c, "eaters",
                            std::ranges::count_if(c.house->eaters,
                                                  [](const sim::InnEater& eater) { return !eater.unit.empty(); }),
                            c.entry.house.eaters);
                 }
             }},
            {"rallyPoint", kHouse, parseRallyPoint, houseRallyPoint},
            {"training", kHouse, parseTraining, houseTraining},
            {"schoolQueue", kHouse, parseList<&HE::schoolQueue, 5>, houseSchoolQueue},

            // Area.
            {"treesMin", kArea, parseInt<a, &AE::treesMin>,
             [](C& c) { bound(c, "trees", c.trees, c.entry.area.treesMin, true); }},
            {"treesMax", kArea, parseMax<a, &AE::treesMax, &AE::treesMin>,
             [](C& c) { bound(c, "trees", c.trees, c.entry.area.treesMax, false); }, "treesMin"},
            {"saplingsMin", kArea, parseInt<a, &AE::saplingsMin>,
             [](C& c) { bound(c, "saplings", c.saplings, c.entry.area.saplingsMin, true); }},
            {"saplingsMax", kArea, parseMax<a, &AE::saplingsMax, &AE::saplingsMin>,
             [](C& c) { bound(c, "saplings", c.saplings, c.entry.area.saplingsMax, false); }, "saplingsMin"},

            // Tile.
            {"deposit", kTile, parseDeposit, tileDeposit},
            {"kind", kTile, parseString<t, &TE::kind>,
             [](C& c) {
                 const auto held = static_cast<std::uint8_t>(c.world.terrain().kindAt(c.tile.x, c.tile.y));
                 if (c.entry.tile.kind && held != c.entry.tile.kindId) {
                     c.add(c.subject + "kind = " + std::to_string(held) + ", expected " + *c.entry.tile.kind);
                 }
             }},
            {"overlay", kTile, parseName<t, &TE::overlay, kOverlayNames>,
             [](C& c) {
                 tileName<&TE::overlay, kOverlayNames>(
                     c, "overlay", static_cast<std::size_t>(c.world.terrain().overlayAt(c.tile.x, c.tile.y)));
             }},
            {"explored", kTile, parseBool<t, &TE::explored>,
             [](C& c) {
                 flag(c, "explored", c.entry.tile.explored,
                      c.world.fog().isExplored(c.entry.tile.forHand, c.tile));
             }},
            {"visible", kTile, parseBool<t, &TE::visible>,
             [](C& c) {
                 flag(c, "visible", c.entry.tile.visible, c.world.fog().isVisible(c.entry.tile.forHand, c.tile));
             }},
            {"seenHouse", kTile, parseBool<t, &TE::seenHouse>,
             [](C& c) {
                 const auto& types = c.world.houseTypes().types;
                 const bool seen =
                     std::ranges::any_of(c.world.fog().seenHouses(c.entry.tile.forHand), [&](const sim::SeenHouse& r) {
                         if (r.type >= types.size()) {
                             return false;
                         }
                         const sim::HouseCells cells = sim::houseCells(types[r.type].plan, {r.x, r.y});
                         return std::find(cells.tiles.begin(), cells.tiles.begin() + cells.count, c.tile) !=
                                cells.tiles.begin() + cells.count;
                     });
                 flag(c, "seenHouse", c.entry.tile.seenHouse, seen);
             }},
            {"remembered", kTile, parseBool<t, &TE::remembered>,
             [](C& c) {
                 const auto index = static_cast<std::uint32_t>(c.world.terrain().tileIndex(c.tile.x, c.tile.y));
                 flag(c, "remembered", c.entry.tile.remembered,
                      c.world.fog().seenTileAt(c.entry.tile.forHand, index) != nullptr);
             }},
            {"seenObject", kTile, parseInt<t, &TE::seenObject>,
             [](C& c) {
                 number(c, "seenObject", c.world.seenTile(c.entry.tile.forHand, c.tile).object,
                        c.entry.tile.seenObject);
             }},
            {"seenOverlay", kTile, parseName<t, &TE::seenOverlay, kOverlayNames>,
             [](C& c) {
                 tileName<&TE::seenOverlay, kOverlayNames>(
                     c, "seenOverlay", static_cast<std::size_t>(c.world.seenTile(c.entry.tile.forHand, c.tile).overlay));
             }},
            {"seenHeight", kTile, parseInt<t, &TE::seenHeight>,
             [](C& c) {
                 number(c, "seenHeight", c.world.seenVertex(c.entry.tile.forHand, c.tile).height,
                        c.entry.tile.seenHeight);
             }},
            {"seenVertexKind", kTile, parseString<t, &TE::seenVertexKind>,
             [](C& c) {
                 const auto held = static_cast<std::uint8_t>(c.world.seenVertex(c.entry.tile.forHand, c.tile).kind);
                 if (c.entry.tile.seenVertexKind && held != c.entry.tile.seenVertexKindId) {
                     c.add(c.subject + "seenVertexKind = " + std::to_string(held) + ", expected " +
                           *c.entry.tile.seenVertexKind);
                 }
             }},
            {"lock", kTile, parseName<t, &TE::lock, kLockNames>,
             [](C& c) {
                 tileName<&TE::lock, kLockNames>(
                     c, "lock", static_cast<std::size_t>(c.world.terrain().lockAt(c.tile.x, c.tile.y)));
             }},
            {"mineSite", kTile, parseName<t, &TE::mineSite, kMineSiteNames>,
             [](C& c) {
                 tileName<&TE::mineSite, kMineSiteNames>(
                     c, "mineSite", static_cast<std::size_t>(c.world.terrain().mineSiteAt(c.tile.x, c.tile.y)));
             }},
            {"passable", kTile, parsePassable,
             [](C& c) {
                 for (std::size_t i = 0; i < kPassableNames.size(); ++i) {
                     flag(c, "passable " + std::string(kPassableNames[i]), c.entry.tile.passable[i],
                          c.world.passability().passable(c.tile.x, c.tile.y, static_cast<sim::Passability>(i)));
                 }
             }},
            {"field", kTile, parseName<t, &TE::field, kFieldNames>,
             [](C& c) {
                 tileName<&TE::field, kFieldNames>(c, "field",
                                                   c.field ? static_cast<std::size_t>(c.field->kind) + 1 : 0);
             }},
            {"fieldStage", kTile, parseInt<t, &TE::fieldStage>, tileFieldStage},
            {"fieldAge", kTile, parseInt<t, &TE::fieldAge>,
             [](C& c) {
                 if (!c.entry.tile.fieldAge) {
                     return;
                 }
                 if (!c.field) {
                     c.add(c.subject + "has no field, fieldAge unknown");
                 } else {
                     number(c, "fieldAge", c.field->age, c.entry.tile.fieldAge);
                 }
             }},
            {"object", kTile, parseInt<t, &TE::object>,
             [](C& c) { number(c, "object", c.world.terrain().objectAt(c.tile.x, c.tile.y), c.entry.tile.object); }},
            {"plan", kTile, parseName<t, &TE::plan, kPlanNames>, tilePlan},
            {"houseState", kTile, parseName<t, &TE::houseState, kHouseStateNames>, tileHouseState},
            {"progressMin", kTile, parseInt<t, &TE::progressMin>,
             [](C& c) {
                 tileNoHouse(c);
                 tileHouseBound(c, "progress", c.entry.tile.progressMin, true, false);
             }},
            {"progressMax", kTile, parseMax<t, &TE::progressMax, &TE::progressMin>,
             [](C& c) { tileHouseBound(c, "progress", c.entry.tile.progressMax, false, false); }, "progressMin"},
            {"healthMin", kTile, parseInt<t, &TE::healthMin>,
             [](C& c) { tileHouseBound(c, "health", c.entry.tile.healthMin, true, true); }},
            {"healthMax", kTile, parseMax<t, &TE::healthMax, &TE::healthMin>,
             [](C& c) { tileHouseBound(c, "health", c.entry.tile.healthMax, false, true); }, "healthMin"},

            // Units and groups of one type; owner, in and the rest only narrow the count.
            {"owner", kCount, parseInt<n, &CE::owner>, nullptr},
            {"in", kCount, parseRect<n, &CE::in>, nullptr},
            {"conditionMin", kCount, parseInt<n, &CE::conditionMin>, nullptr},
            {"conditionMax", kCount, parseMax<n, &CE::conditionMax, &CE::conditionMin>, nullptr, "conditionMin"},
            {"thought", kCount, parseName<n, &CE::thought, kThoughtNames>, nullptr},
            {"min", kCount, parseInt<n, &CE::min>, [](C& c) { bound(c, "", c.held, c.entry.count.min, true); }},
            {"max", kCount, parseMax<n, &CE::max, &CE::min>,
             [](C& c) { bound(c, "", c.held, c.entry.count.max, false); }, "min"},

            // Hand: the statistics counters, exact values.
            {"statsHouses", kHand, parseStats<true>, handHouses},
            {"houseUnlocked", kHand, parseUnlocked, handUnlocked},
            {"statsUnits", kHand, parseStats<false>, handUnits},
            {"outcome", kHand, parseName<hd, &HandE::outcome, kOutcomeNames>, handOutcome},
            {"citizensLost", kHand, parseInt<hd, &HandE::citizensLost>,
             [](C& c) { handCounter<&HandE::citizensLost, &sim::HandStats::citizensLost>(c, "citizensLost"); }},
            {"warriorsLost", kHand, parseInt<hd, &HandE::warriorsLost>,
             [](C& c) { handCounter<&HandE::warriorsLost, &sim::HandStats::warriorsLost>(c, "warriorsLost"); }},
            {"unitsKilled", kHand, parseInt<hd, &HandE::unitsKilled>,
             [](C& c) { handCounter<&HandE::unitsKilled, &sim::HandStats::unitsKilled>(c, "unitsKilled"); }},
            {"citizensTrained", kHand, parseInt<hd, &HandE::citizensTrained>,
             [](C& c) {
                 handCounter<&HandE::citizensTrained, &sim::HandStats::citizensTrained>(c, "citizensTrained");
             }},
            {"warriorsEquipped", kHand, parseInt<hd, &HandE::warriorsEquipped>,
             [](C& c) {
                 handCounter<&HandE::warriorsEquipped, &sim::HandStats::warriorsEquipped>(c, "warriorsEquipped");
             }},
            {"housesBuilt", kHand, parseInt<hd, &HandE::housesBuilt>,
             [](C& c) { handCounter<&HandE::housesBuilt, &sim::HandStats::housesBuilt>(c, "housesBuilt"); }},
            {"housesLost", kHand, parseInt<hd, &HandE::housesLost>,
             [](C& c) { handCounter<&HandE::housesLost, &sim::HandStats::housesLost>(c, "housesLost"); }},
            {"housesDestroyed", kHand, parseInt<hd, &HandE::housesDestroyed>,
             [](C& c) {
                 handCounter<&HandE::housesDestroyed, &sim::HandStats::housesDestroyed>(c, "housesDestroyed");
             }},
            {"housesSelfDemolished", kHand, parseInt<hd, &HandE::housesSelfDemolished>,
             [](C& c) {
                 handCounter<&HandE::housesSelfDemolished, &sim::HandStats::housesSelfDemolished>(
                     c, "housesSelfDemolished");
             }},
            {"warfareProduced", kHand, parseInt<hd, &HandE::warfareProduced>,
             [](C& c) {
                 handCounter<&HandE::warfareProduced, &sim::HandStats::warfareProduced>(c, "warfareProduced");
             }},
            {"messageCount", kHand, parseInt<hd, &HandE::messageCount>,
             [](C& c) {
                 number(c, "messageCount", c.world.messageLog(c.entry.hand.hand).size(),
                        c.entry.hand.messageCount);
             }},
            {"message", kHand, parseInt<hd, &HandE::message>,
             [](C& c) {
                 const auto want = c.entry.hand.message;
                 const auto log = c.world.messageLog(c.entry.hand.hand);
                 if (want && std::ranges::none_of(log, [&](const sim::MessageLogEntry& entry) {
                         return entry.text == *want;
                     })) {
                     c.add(c.subject + "message " + std::to_string(*want) + " not delivered, log holds " +
                           std::to_string(log.size()));
                 }
             }},
            {"troopHungryCount", kHand, parseInt<hd, &HandE::troopHungryCount>,
             [](C& c) { number(c, "troopHungryCount", c.track.troopHungry, c.entry.hand.troopHungryCount); }},
            {"chartSamples", kHand, parseInt<hd, &HandE::chartSamples>,
             [](C& c) {
                 number(c, "chartSamples", c.world.handChart(c.entry.hand.hand).size(), c.entry.hand.chartSamples);
             }},
        };
        return kTable;
    }

}
