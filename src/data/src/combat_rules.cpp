#include "json_fields.hpp"

#include <kr/data/combat_rules.hpp>

#include <algorithm>
#include <array>
#include <functional>
#include <initializer_list>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace kr::data {

    using namespace json_fields;

    namespace {

        constexpr std::array<std::string_view, kProjectileKindCount> kProjectileNames{"arrow", "bolt",
                                                                                      "slingRock"};
        constexpr std::array<std::string_view, kUnitGroupTypeCount> kGroupNames{"melee", "antiHorse",
                                                                                "ranged", "mounted"};
        constexpr std::int32_t kMaxFraction = 50000;
        constexpr std::uint8_t kMaxStep = 31;     // an animation loop holds fewer than 32 steps
        constexpr std::uint16_t kMaxRange = 2000; // x100 tiles
        constexpr std::uint16_t kMaxTicks = 1000;
        constexpr std::uint8_t kLastAimTick = 15; // aim ticks fit the 16 values the shot countdown holds

        // One integer key of a section with its allowed range.
        template <typename T> struct Field {
            std::string_view key;
            T& out;
            T min;
            T max;
        };

        template <typename T>
        Field<T> field(std::string_view key, T& out, std::type_identity_t<T> min,
                       std::type_identity_t<T> max) {
            return {key, out, min, max};
        }

        template <typename... T>
        bool readInts(const JsonValue& section, JsonError& error, Field<T>... fields) {
            return (readIntegerMember(section, fields.key, fields.out, error, fields.min, fields.max) && ...);
        }

        bool openSection(const JsonValue& root, std::string_view name, JsonValue& out, JsonError& error) {
            return requireMember(root, name, out, error) && expectObject(out, inQuotes(name), error);
        }

        // A section of mixed keys: the caller lists them all and reads them.
        bool readSection(const JsonValue& root, std::string_view name,
                         std::initializer_list<std::string_view> keys, JsonValue& out, JsonError& error) {
            return openSection(root, name, out, error) && checkKeys(out, keys, error);
        }

        // A section of integer keys only.
        template <typename... T>
        bool readIntSection(const JsonValue& root, std::string_view name, JsonError& error,
                            Field<T>... fields) {
            JsonValue section;
            const std::array<std::string_view, sizeof...(T)> keys{fields.key...};
            return openSection(root, name, section, error) && checkKeySpan(section, keys, error) &&
                   readInts(section, error, fields...);
        }

        template <typename T>
        bool readIntegerList(const JsonValue& section, std::string_view key, std::vector<T>& out,
                             std::size_t minCount, std::size_t maxCount, T minimum, T maximum,
                             JsonError& error) {
            JsonValue value;
            std::vector<JsonValue> items;
            if (!requireMember(section, key, value, error) ||
                !readArray(value, inQuotes(key), items, error)) {
                return false;
            }
            if (items.size() < minCount || items.size() > maxCount) {
                error = value.error(inQuotes(key) + " must have " + std::to_string(minCount) + ".." +
                                    std::to_string(maxCount) + " entries");
                return false;
            }
            return std::ranges::all_of(items, [&](const JsonValue& item) {
                return readInteger(item, inQuotes(key), out.emplace_back(), error, minimum, maximum);
            });
        }

        // Calls visit(name, item) for each string of the array; visit reports its own error.
        template <typename Visit>
        bool forEachString(const JsonValue& section, std::string_view key, JsonError& error, Visit visit) {
            JsonValue value;
            std::vector<JsonValue> items;
            if (!requireMember(section, key, value, error) ||
                !readArray(value, inQuotes(key), items, error)) {
                return false;
            }
            for (const JsonValue& item : items) {
                std::string_view name;
                if (!readString(item, inQuotes(key), name, error) || !visit(name, item)) {
                    return false;
                }
            }
            return true;
        }

        bool findWarrior(const UnitTypeTable& units, std::string_view name, const JsonValue& at,
                         std::uint8_t& id, JsonError& error) {
            const auto found = std::ranges::find(units.types, name, &UnitTypeDefinition::key);
            if (found == units.types.end() || found->kind != UnitKind::Warrior) {
                error = at.error("no warrior unit type '" + std::string(name) + "'");
                return false;
            }
            id = found->id;
            return true;
        }

        bool readDetect(const JsonValue& root, DetectRules& rules, JsonError& error) {
            return readIntSection(root, "detect", error,
                                  field("enemyCheckEvery", rules.enemyCheckEvery, 1, 60),
                                  field("passingByRange100", rules.passingByRange100, 0, kMaxRange));
        }

        bool readMelee(const JsonValue& root, MeleeRules& rules, JsonError& error) {
            JsonValue s;
            std::vector<std::uint8_t> multipliers;
            if (!readSection(root, "melee",
                             {"strikeStep", "pauseSteps", "pauseRandom", "hitRoll", "damagePerHit",
                              "directionMultipliers", "searchRange100", "diagonalSearchRange100",
                              "keepRange100", "minRange100", "stormSearchRange100"},
                             s, error) ||
                !readInts(s, error, field("strikeStep", rules.strikeStep, 0, kMaxStep),
                          field("pauseRandom", rules.pauseRandom, 1, 10),
                          field("hitRoll", rules.hitRoll, 1, 1000),
                          field("damagePerHit", rules.damagePerHit, 1, 10),
                          field("searchRange100", rules.searchRange100, 0, kMaxRange),
                          field("diagonalSearchRange100", rules.diagonalSearchRange100, 0, kMaxRange),
                          field("keepRange100", rules.keepRange100, 0, kMaxRange),
                          field("minRange100", rules.minRange100, 0, kMaxRange),
                          field("stormSearchRange100", rules.stormSearchRange100, 0, kMaxRange)) ||
                !readIntegerList(s, "pauseSteps", rules.pauseSteps, 1, 16, std::uint8_t{0}, kMaxStep,
                                 error) ||
                !readIntegerList(s, "directionMultipliers", multipliers, 5, 5, std::uint8_t{1},
                                 std::uint8_t{20}, error)) {
                return false;
            }
            std::ranges::copy(multipliers, rules.directionMultipliers.begin());
            if (std::ranges::adjacent_find(rules.pauseSteps, std::greater_equal<>{}) !=
                rules.pauseSteps.end()) {
                error = s.find("pauseSteps").error("'pauseSteps' must be strictly ascending");
                return false;
            }
            const std::uint16_t nearest = std::min({rules.searchRange100, rules.diagonalSearchRange100,
                                                    rules.keepRange100, rules.stormSearchRange100});
            if (rules.minRange100 > nearest) {
                error = s.find("minRange100").error("'minRange100' must not exceed the other ranges");
                return false;
            }
            return true;
        }

        bool readProjectileKind(const JsonValue& entry, ProjectileKind& kind, JsonError& error) {
            std::string_view name;
            if (!readStringMember(entry, "projectile", name, error)) {
                return false;
            }
            const auto found = std::ranges::find(kProjectileNames, name);
            if (found == kProjectileNames.end()) {
                error = entry.find("projectile").error("unknown projectile '" + std::string(name) + "'");
                return false;
            }
            kind = static_cast<ProjectileKind>(found - kProjectileNames.begin());
            return true;
        }

        bool readRangedType(const JsonMember& member, const UnitTypeTable& units, RangedUnitRules& rules,
                            JsonError& error) {
            const JsonValue& entry = member.value;
            if (!expectObject(entry, inQuotes(member.key), error) ||
                !checkKeys(entry, {"aimMin", "aimRandom", "firingStep", "aimSoundStep", "projectile"},
                           error) ||
                !findWarrior(units, member.key, entry, rules.unitType, error) ||
                !readInts(entry, error, field("aimMin", rules.aimMin, 0, 100),
                          field("aimRandom", rules.aimRandom, 1, 100),
                          field("firingStep", rules.firingStep, 0, kMaxStep),
                          field("aimSoundStep", rules.aimSoundStep, 0, kMaxStep)) ||
                !readProjectileKind(entry, rules.projectile, error)) {
                return false;
            }
            if (rules.aimMin + rules.aimRandom - 1 > kLastAimTick) {
                error = entry.find("aimRandom").error("'aimMin' + 'aimRandom' - 1 must not exceed 15");
                return false;
            }
            return true;
        }

        bool readRanged(const JsonValue& root, const UnitTypeTable& units, RangedRules& rules,
                        JsonError& error) {
            JsonValue s;
            JsonValue types;
            if (!readSection(root, "ranged", {"minRange100", "maxRange100", "types"}, s, error) ||
                !readInts(s, error, field("minRange100", rules.minRange100, 0, kMaxRange),
                          field("maxRange100", rules.maxRange100, 0, kMaxRange))) {
                return false;
            }
            if (rules.minRange100 > rules.maxRange100) {
                error = s.find("minRange100").error("'minRange100' must not exceed 'maxRange100'");
                return false;
            }
            if (!requireMember(s, "types", types, error) || !expectObject(types, "'types'", error)) {
                return false;
            }
            for (const JsonMember& member : types.members()) {
                RangedUnitRules& type = rules.types.emplace_back();
                if (!readRangedType(member, units, type, error)) {
                    return false;
                }
                if (std::ranges::count(rules.types, type.unitType, &RangedUnitRules::unitType) > 1) {
                    error = member.value.error("unit type '" + std::string(member.key) + "' is listed twice");
                    return false;
                }
            }
            return true;
        }

        bool readProjectileTypes(const JsonValue& projectiles, ProjectileRules& rules, JsonError& error) {
            JsonValue types;
            if (!openSection(projectiles, "types", types, error) ||
                !checkKeySpan(types, kProjectileNames, error)) {
                return false;
            }
            for (std::size_t k = 0; k < kProjectileKindCount; ++k) {
                ProjectileTypeRules& r = rules.types[k];
                JsonValue t;
                if (!openSection(types, kProjectileNames[k], t, error) ||
                    !readIntSection(types, kProjectileNames[k], error,
                                    field("speed1e4", r.speed1e4, 1000, 20000),
                                    field("speedJitter1e4", r.speedJitter1e4, 0, kMaxFraction),
                                    field("arcBase1e4", r.arcBase1e4, 0, kMaxFraction),
                                    field("arcRandom1e4", r.arcRandom1e4, 0, kMaxFraction),
                                    field("jitter1e4", r.jitter1e4, 0, kMaxFraction),
                                    field("houseJitter1e4", r.houseJitter1e4, 0, kMaxFraction),
                                    field("predictJitter100", r.predictJitter100, 0, kMaxFraction))) {
                    return false;
                }
                // A zero speed would never land the shot.
                if (r.speedJitter1e4 >= r.speed1e4) {
                    error = t.find("speedJitter1e4").error("'speedJitter1e4' must be below 'speed1e4'");
                    return false;
                }
            }
            return true;
        }

        bool readStartOffsets(const JsonValue& projectiles, ProjectileRules& rules, JsonError& error) {
            JsonValue offsets;
            if (!openSection(projectiles, "startOffset", offsets, error) ||
                !checkKeySpan(offsets, kProjectileNames, error)) {
                return false;
            }
            for (std::size_t k = 0; k < kProjectileKindCount; ++k) {
                JsonValue o;
                std::vector<std::int32_t> x;
                std::vector<std::int32_t> y;
                if (!openSection(offsets, kProjectileNames[k], o, error) ||
                    !checkKeys(o, {"x1e4", "y1e4"}, error) ||
                    !readIntegerList(o, "x1e4", x, kProjectileStartDirections, kProjectileStartDirections,
                                     -kMaxFraction, kMaxFraction, error) ||
                    !readIntegerList(o, "y1e4", y, kProjectileStartDirections, kProjectileStartDirections,
                                     -kMaxFraction, kMaxFraction, error)) {
                    return false;
                }
                for (std::size_t d = 0; d < kProjectileStartDirections; ++d) {
                    rules.types[k].startOffset[d] = {x[d], y[d]};
                }
            }
            return true;
        }

        bool readShield(const JsonValue& projectiles, const UnitTypeTable& units, ShieldRules& shield,
                        JsonError& error) {
            JsonValue s;
            if (!readSection(projectiles, "shield", {"types", "arrow1e4", "bolt1e4", "slingRock1e4"}, s,
                             error) ||
                !readInts(s, error, field("arrow1e4", shield.factor1e4[0], 0, kMaxFraction),
                          field("bolt1e4", shield.factor1e4[1], 0, kMaxFraction),
                          field("slingRock1e4", shield.factor1e4[2], 0, kMaxFraction))) {
                return false;
            }
            return forEachString(s, "types", error, [&](std::string_view name, const JsonValue& at) {
                std::uint8_t id = 0;
                if (!findWarrior(units, name, at, id, error)) {
                    return false;
                }
                if (std::ranges::find(shield.unitTypes, id) != shield.unitTypes.end()) {
                    error = at.error("unit type '" + std::string(name) + "' is listed twice");
                    return false;
                }
                shield.unitTypes.push_back(id);
                return true;
            });
        }

        bool readProjectiles(const JsonValue& root, const UnitTypeTable& units, ProjectileRules& rules,
                             JsonError& error) {
            JsonValue s;
            JsonValue friendlyFire;
            return readSection(root, "projectiles",
                               {"friendlyFire", "predictDiagonal100", "hitSoundLead", "maxHitRadius100",
                                "heightScale1e4", "types", "startOffset", "shield"},
                               s, error) &&
                   requireMember(s, "friendlyFire", friendlyFire, error) &&
                   readBool(friendlyFire, "'friendlyFire'", rules.friendlyFire, error) &&
                   readInts(s, error, field("predictDiagonal100", rules.predictDiagonal100, 1, 200),
                            field("hitSoundLead", rules.hitSoundLead, 0, 60),
                            field("maxHitRadius100", rules.maxHitRadius100, 0, kMaxRange),
                            field("heightScale1e4", rules.heightScale1e4, 0, kMaxFraction)) &&
                   readProjectileTypes(s, rules, error) && readStartOffsets(s, rules, error) &&
                   readShield(s, units, rules.shield, error);
        }

        bool readHouseAttack(const JsonValue& root, HouseAttackRules& r, JsonError& error) {
            return readIntSection(root, "houseAttack", error,
                                  field("meleeDamage", r.meleeDamage, 1, kMaxTicks),
                                  field("swingTicks", r.swingTicks, 1, kMaxTicks),
                                  field("recoverTicks", r.recoverTicks, 1, kMaxTicks),
                                  field("recoverStartStep", r.recoverStartStep, 1, kMaxTicks),
                                  field("meleeReach100", r.meleeReach100, 1, kMaxTicks),
                                  field("meleeCheck100", r.meleeCheck100, 1, kMaxTicks),
                                  field("rangedTooCloseStay", r.rangedTooCloseStay, 1, kMaxTicks),
                                  field("projectileDamage", r.projectileDamage, 1, kMaxTicks),
                                  field("healthPerResource", r.healthPerResource, 1, kMaxTicks));
        }

        bool readStorm(const JsonValue& root, StormRules& rules, JsonError& error) {
            JsonValue s;
            if (!readSection(root, "storm", {"staminaMin", "staminaRandom", "rowDelay", "groupTypes"}, s,
                             error) ||
                !readInts(s, error, field("staminaMin", rules.staminaMin, 1, 255),
                          field("staminaRandom", rules.staminaRandom, 1, 255),
                          field("rowDelay", rules.rowDelay, 0, 100))) {
                return false;
            }
            return forEachString(s, "groupTypes", error, [&](std::string_view name, const JsonValue& at) {
                const auto found = std::ranges::find(kGroupNames, name);
                if (found == kGroupNames.end()) {
                    error = at.error("unknown group type '" + std::string(name) + "'");
                    return false;
                }
                bool& allowed = rules.groupTypes[static_cast<std::size_t>(found - kGroupNames.begin())];
                if (allowed) {
                    error = at.error("group type '" + std::string(name) + "' is listed twice");
                    return false;
                }
                allowed = true;
                return true;
            });
        }

        CombatRulesResult failure(JsonError error) {
            CombatRulesResult result;
            result.error = std::move(error);
            return result;
        }

    }

    CombatRulesResult parseCombatRules(std::string_view json, const UnitTypeTable& units) {
        const JsonParseResult parsed = parseJson(json);
        if (!parsed.ok()) {
            return failure(parsed.error);
        }
        const JsonValue root = parsed.document.root();
        JsonError error;
        CombatRulesResult result;
        CombatRules& rules = result.rules;
        if (!expectObject(root, "the file", error) ||
            !checkKeys(
                root,
                {"detect", "melee", "ranged", "projectiles", "hitPoints", "fight", "houseAttack", "storm"},
                error) ||
            !readDetect(root, rules.detect, error) || !readMelee(root, rules.melee, error) ||
            !readRanged(root, units, rules.ranged, error) ||
            !readProjectiles(root, units, rules.projectiles, error) ||
            !readIntSection(root, "hitPoints", error,
                            field("restorePace", rules.hitPoints.restorePace, 0, 10000)) ||
            !readIntSection(root, "fight", error,
                            field("afterFightStay", rules.fight.afterFightStay, 1, kMaxTicks),
                            field("rangedNoTargetStay", rules.fight.rangedNoTargetStay, 1, kMaxTicks),
                            field("followDistanceDivisor", rules.fight.followDistanceDivisor, 1, kMaxTicks),
                            field("followOctileMinor100", rules.fight.followOctileMinor100, 1, kMaxTicks)) ||
            !readHouseAttack(root, rules.houseAttack, error) || !readStorm(root, rules.storm, error)) {
            return failure(std::move(error));
        }
        return result;
    }

    CombatRulesResult readCombatRules(const std::filesystem::path& path, const UnitTypeTable& units) {
        CombatRulesResult result;
        if (const auto text = readTextFile(path)) {
            result = parseCombatRules(*text, units);
        } else {
            result.error.message = "cannot read the file";
        }
        if (!result.ok()) {
            result.error.file = path.string();
        }
        return result;
    }

}
