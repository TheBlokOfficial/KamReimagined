#include <kr/data/deposit_table.hpp>
#include <kr/data/json_fields.hpp>

#include <algorithm>
#include <array>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace kr::data {

    namespace {

        using namespace json_fields;

        constexpr std::array<std::string_view, 4> kResourceNames{"stone", "coal", "iron", "gold"};
        constexpr int kStageCount = 5;

        bool readOptionalFlag(const JsonValue& object, std::string_view key, bool& out, JsonError& error) {
            const JsonValue value = object.find(key);
            return !value.valid() || readBool(value, inQuotes(key), out, error);
        }

        bool readFlags(const JsonValue& entry, DepositFlags& flags, JsonError& error) {
            JsonValue value;
            return requireMember(entry, "flags", value, error) && expectObject(value, "'flags'", error) &&
                   checkKeys(value, {"walkable", "water", "sand", "soil", "roadable"}, error) &&
                   readOptionalFlag(value, "walkable", flags.walkable, error) &&
                   readOptionalFlag(value, "water", flags.water, error) &&
                   readOptionalFlag(value, "sand", flags.sand, error) &&
                   readOptionalFlag(value, "soil", flags.soil, error) &&
                   readOptionalFlag(value, "roadable", flags.roadable, error);
        }

        bool readTiles(const JsonValue& entry, std::vector<std::uint16_t>& tiles, JsonError& error) {
            JsonValue value;
            std::vector<JsonValue> elements;
            if (!requireMember(entry, "tiles", value, error) ||
                !readArray(value, "'tiles'", elements, error)) {
                return false;
            }
            if (elements.empty()) {
                error = value.error("'tiles' must not be empty");
                return false;
            }
            for (const JsonValue& element : elements) {
                if (!readInteger(element, "a tile id", tiles.emplace_back(), error)) {
                    return false;
                }
            }
            return true;
        }

        bool readGround(const JsonValue& entry, const TerrainKindTable& kinds, DepositEntry& out,
                        JsonError& error) {
            const JsonValue value = entry.find("ground");
            if (!value.valid()) {
                return true;
            }
            std::string_view name;
            if (!readString(value, "'ground'", name, error)) {
                return false;
            }
            out.ground = kinds.findByName(name);
            if (!out.ground) {
                error = value.error("'ground': unknown terrain kind '" + std::string(name) + "'");
            }
            return out.ground.has_value();
        }

        bool readStage(const JsonValue& entry, DepositEntry& out, JsonError& error) {
            Deposit& deposit = out.deposit;
            const JsonValue exhausted = entry.find("exhausted");
            if (exhausted.valid() && !readBool(exhausted, "'exhausted'", deposit.exhausted, error)) {
                return false;
            }
            const JsonValue stage = entry.find("stage");
            if (deposit.exhausted) {
                if (stage.valid()) {
                    error = stage.error("an exhausted deposit has no 'stage'");
                    return false;
                }
                if (deposit.resource != DepositResource::Iron && deposit.resource != DepositResource::Gold) {
                    error = exhausted.error("only iron and gold have an exhausted look");
                    return false;
                }
                return true;
            }
            if (!stage.valid()) {
                error = entry.error("missing key 'stage'");
                return false;
            }
            return readInteger<std::uint8_t>(stage, "'stage'", deposit.stage, error, 1, kStageCount);
        }

        bool readEntry(const JsonValue& entry, const TerrainKindTable& kinds, DepositEntry& out,
                       JsonError& error) {
            return expectObject(entry, "a deposit", error) &&
                   checkKeys(entry, {"resource", "stage", "exhausted", "ground", "tiles", "flags"}, error) &&
                   readNameMember(entry, "resource", kResourceNames, out.deposit.resource, error) &&
                   readStage(entry, out, error) && readGround(entry, kinds, out, error) &&
                   readTiles(entry, out.tiles, error) && readFlags(entry, out.flags, error);
        }

        const DepositEntry* findEntry(const DepositTable& table, const Deposit& deposit,
                                      std::optional<std::uint8_t> ground) noexcept {
            const DepositEntry* fallback = nullptr;
            for (const DepositEntry& entry : table.entries) {
                if (entry.deposit != deposit) {
                    continue;
                }
                if (entry.ground == ground) {
                    return &entry;
                }
                if (!entry.ground) {
                    fallback = &entry;
                }
            }
            return fallback;
        }

        // A tile id and a (deposit, ground) look are unique; every stage has a default look, and iron and
        // gold an exhausted one.
        bool validate(const DepositTable& table, const std::vector<JsonValue>& entries, JsonError& error) {
            for (std::size_t i = 0; i < table.entries.size(); ++i) {
                const DepositEntry& entry = table.entries[i];
                for (std::size_t j = 0; j < i; ++j) {
                    const DepositEntry& other = table.entries[j];
                    if (other.deposit == entry.deposit && other.ground == entry.ground) {
                        error = entries[i].error("this deposit look is already defined");
                        return false;
                    }
                    for (const std::uint16_t tile : entry.tiles) {
                        if (std::ranges::find(other.tiles, tile) != other.tiles.end()) {
                            error = entries[i].error("tile " + std::to_string(tile) + " is already used");
                            return false;
                        }
                    }
                }
            }
            for (std::uint8_t resource = 0; resource < kResourceNames.size(); ++resource) {
                Deposit deposit{static_cast<DepositResource>(resource), 0, false};
                for (int stage = 1; stage <= kStageCount; ++stage) {
                    deposit.stage = static_cast<std::uint8_t>(stage);
                    if (!findEntry(table, deposit, std::nullopt)) {
                        error.message = std::string("no default entry for ") +
                                        std::string(kResourceNames[resource]) + " stage " +
                                        std::to_string(stage);
                        return false;
                    }
                }
                const bool needsExhausted =
                    deposit.resource == DepositResource::Iron || deposit.resource == DepositResource::Gold;
                if (needsExhausted && !findEntry(table, Deposit{deposit.resource, 0, true}, std::nullopt)) {
                    error.message =
                        std::string("no exhausted entry for ") + std::string(kResourceNames[resource]);
                    return false;
                }
            }
            return true;
        }

        DepositsResult failure(JsonError error) {
            DepositsResult result;
            result.error = std::move(error);
            return result;
        }

    }

    std::optional<Deposit> DepositTable::fromTile(std::uint16_t tileId) const noexcept {
        for (const DepositEntry& entry : entries) {
            if (std::ranges::find(entry.tiles, tileId) != entry.tiles.end()) {
                return entry.deposit;
            }
        }
        return std::nullopt;
    }

    std::span<const std::uint16_t> DepositTable::tiles(const Deposit& deposit,
                                                       std::optional<std::uint8_t> ground) const noexcept {
        const DepositEntry* entry = findEntry(*this, deposit, ground);
        return entry ? std::span<const std::uint16_t>(entry->tiles) : std::span<const std::uint16_t>();
    }

    DepositFlags DepositTable::flags(const Deposit& deposit) const noexcept {
        const DepositEntry* entry = findEntry(*this, deposit, std::nullopt);
        return entry ? entry->flags : DepositFlags{};
    }

    DepositsResult parseDeposits(std::string_view json, const TerrainKindTable& kinds) {
        const JsonParseResult parsed = parseJson(json);
        if (!parsed.ok()) {
            return failure(parsed.error);
        }
        const JsonValue root = parsed.document.root();
        JsonError error;
        JsonValue depositsValue;
        std::vector<JsonValue> entries;
        if (!expectObject(root, "the file", error) || !checkKeys(root, {"deposits"}, error) ||
            !requireMember(root, "deposits", depositsValue, error) ||
            !readArray(depositsValue, "'deposits'", entries, error)) {
            return failure(std::move(error));
        }

        DepositsResult result;
        for (const JsonValue& entry : entries) {
            if (!readEntry(entry, kinds, result.table.entries.emplace_back(), error)) {
                return failure(std::move(error));
            }
        }
        if (!validate(result.table, entries, error)) {
            return failure(std::move(error));
        }
        return result;
    }

    DepositsResult readDeposits(const std::filesystem::path& path, const TerrainKindTable& kinds) {
        DepositsResult result;
        if (const auto text = readTextFile(path)) {
            result = parseDeposits(*text, kinds);
        } else {
            result.error.message = "cannot read the file";
        }
        if (!result.ok()) {
            result.error.file = path.string();
        }
        return result;
    }

}
