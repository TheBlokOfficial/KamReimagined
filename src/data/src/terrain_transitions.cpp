#include <kr/data/json_fields.hpp>
#include <kr/data/terrain_transitions.hpp>
#include <kr/data/tile_look.hpp>

#include <cstddef>
#include <utility>

namespace kr::data {

    namespace {

        using namespace json_fields;

        constexpr std::string_view kComboVariantKeys[] = {"oneCorner", "twoCorners", "threeCorners"};

        template <typename Info>
        std::optional<std::uint8_t> findNumberByName(const std::vector<Info>& infos, std::string_view name) {
            for (std::size_t number = 0; number < infos.size(); ++number) {
                if (infos[number].name == name) {
                    return static_cast<std::uint8_t>(number);
                }
            }
            return std::nullopt;
        }

        class Reader {
        public:
            explicit Reader(const TerrainKindTable& kinds) : m_kinds(kinds) {}

            bool read(const JsonValue& root, TerrainTransitions& out) {
                JsonValue combos;
                JsonValue randomTiling;
                JsonValue specialTiles;
                JsonValue maskKinds;
                JsonValue maskTypes;
                JsonValue masks;
                JsonValue computedLayers;
                return expectObject(root, "the file", m_error) &&
                       checkKeys(root,
                                 {"combo", "randomTiling", "specialTiles", "maskKinds", "maskTypes", "masks",
                                  "computedLayers"},
                                 m_error) &&
                       requireMember(root, "combo", combos, m_error) &&
                       requireMember(root, "randomTiling", randomTiling, m_error) &&
                       requireMember(root, "specialTiles", specialTiles, m_error) &&
                       requireMember(root, "maskKinds", maskKinds, m_error) &&
                       requireMember(root, "maskTypes", maskTypes, m_error) &&
                       requireMember(root, "masks", masks, m_error) &&
                       requireMember(root, "computedLayers", computedLayers, m_error) &&
                       readCombos(combos, out.combos) && readRandomTiling(randomTiling, out.randomTiling) &&
                       readSpecialTiles(specialTiles, out.specialTiles) &&
                       readMaskKinds(maskKinds, out.maskKinds) && readMaskTypes(maskTypes, out.maskTypes) &&
                       readMasks(masks, out) &&
                       readComputedLayers(computedLayers, out.maskKinds, out.computedLayers);
            }

            [[nodiscard]] JsonError takeError() { return std::move(m_error); }

        private:
            bool fail(const JsonValue& at, std::string message) {
                m_error = at.error(std::move(message));
                return false;
            }

            bool readKindMember(const JsonValue& object, std::string_view key, std::uint8_t& out) {
                std::string_view name;
                if (!readStringMember(object, key, name, m_error)) {
                    return false;
                }
                if (const auto kind = m_kinds.findByName(name)) {
                    out = *kind;
                    return true;
                }
                return fail(object.find(key), "unknown terrain kind " + inQuotes(name));
            }

            bool readComboTile(const JsonValue& value, ComboTile& out) {
                if (!expectObject(value, "a combo variant", m_error) ||
                    !checkKeys(value, {"tile", "rotation", "reversed"}, m_error) ||
                    !readIntegerMember(value, "tile", out.tileId, m_error) ||
                    !readIntegerMember(value, "rotation", out.rotation, m_error, std::uint8_t{0},
                                       std::uint8_t{3})) {
                    return false;
                }
                if (value.find("reversed").valid()) {
                    std::uint16_t reversed = 0;
                    if (!readIntegerMember(value, "reversed", reversed, m_error)) {
                        return false;
                    }
                    out.reversedTileId = reversed;
                }
                return true;
            }

            bool readCombo(const JsonValue& entry, ComboTransition& out) {
                if (!expectObject(entry, "a combo entry", m_error) ||
                    !checkKeys(entry, {"upper", "lower", "oneCorner", "twoCorners", "threeCorners"},
                               m_error) ||
                    !readKindMember(entry, "upper", out.upper) ||
                    !readKindMember(entry, "lower", out.lower)) {
                    return false;
                }
                if (out.upper <= out.lower) {
                    return fail(entry.find("upper"), "'upper' must have a higher kind number than 'lower'");
                }
                bool any = false;
                for (std::size_t i = 0; i < out.byUpperCorners.size(); ++i) {
                    const JsonValue variant = entry.find(kComboVariantKeys[i]);
                    if (!variant.valid()) {
                        continue;
                    }
                    ComboTile tile;
                    if (!readComboTile(variant, tile)) {
                        return false;
                    }
                    out.byUpperCorners[i] = tile;
                    any = true;
                }
                return any || fail(entry, "a combo entry needs at least one of 'oneCorner', 'twoCorners', "
                                          "'threeCorners'");
            }

            bool readCombos(const JsonValue& value, std::vector<ComboTransition>& out) {
                std::vector<JsonValue> entries;
                if (!readArray(value, "'combo'", entries, m_error)) {
                    return false;
                }
                for (const JsonValue& entry : entries) {
                    ComboTransition combo;
                    if (!readCombo(entry, combo)) {
                        return false;
                    }
                    for (const ComboTransition& previous : out) {
                        if (previous.upper == combo.upper && previous.lower == combo.lower) {
                            return fail(entry, "this pair of kinds is already listed");
                        }
                    }
                    out.push_back(combo);
                }
                return true;
            }

            bool readVariant(const JsonValue& value, RandomTileVariant& out) {
                return expectObject(value, "a variant", m_error) &&
                       checkKeys(value, {"tile", "weight"}, m_error) &&
                       readIntegerMember(value, "tile", out.tileId, m_error) &&
                       readIntegerMember(value, "weight", out.weight, m_error, std::uint16_t{1});
            }

            bool readRandomTilingEntry(const JsonValue& entry, RandomTiling& out) {
                JsonValue variantsValue;
                std::vector<JsonValue> variants;
                if (!expectObject(entry, "a random tiling entry", m_error) ||
                    !checkKeys(entry, {"kind", "oneIn", "variants"}, m_error) ||
                    !readKindMember(entry, "kind", out.kind) ||
                    !readIntegerMember(entry, "oneIn", out.oneIn, m_error, std::uint16_t{1}) ||
                    !requireMember(entry, "variants", variantsValue, m_error) ||
                    !readArray(variantsValue, "'variants'", variants, m_error)) {
                    return false;
                }
                if (variants.empty()) {
                    return fail(variantsValue, "'variants' must not be empty");
                }
                out.variants.resize(variants.size());
                for (std::size_t i = 0; i < variants.size(); ++i) {
                    if (!readVariant(variants[i], out.variants[i])) {
                        return false;
                    }
                }
                return true;
            }

            bool readRandomTiling(const JsonValue& value, std::vector<RandomTiling>& out) {
                std::vector<JsonValue> entries;
                if (!readArray(value, "'randomTiling'", entries, m_error)) {
                    return false;
                }
                for (const JsonValue& entry : entries) {
                    RandomTiling tiling;
                    if (!readRandomTilingEntry(entry, tiling)) {
                        return false;
                    }
                    for (const RandomTiling& previous : out) {
                        if (previous.kind == tiling.kind) {
                            return fail(entry, "this kind already has random tiling");
                        }
                    }
                    out.push_back(std::move(tiling));
                }
                return true;
            }

            bool readSpecialTiles(const JsonValue& value, std::vector<SpecialTiles>& out) {
                std::vector<JsonValue> entries;
                if (!readArray(value, "'specialTiles'", entries, m_error)) {
                    return false;
                }
                for (const JsonValue& entry : entries) {
                    SpecialTiles special;
                    JsonValue tilesValue;
                    std::vector<JsonValue> tiles;
                    if (!expectObject(entry, "a special tiles entry", m_error) ||
                        !checkKeys(entry, {"kind", "tiles"}, m_error) ||
                        !readKindMember(entry, "kind", special.kind) ||
                        !requireMember(entry, "tiles", tilesValue, m_error) ||
                        !readArray(tilesValue, "'tiles'", tiles, m_error)) {
                        return false;
                    }
                    for (const JsonValue& tile : tiles) {
                        std::uint16_t tileId = 0;
                        if (!readInteger(tile, "a tile id", tileId, m_error)) {
                            return false;
                        }
                        if (isSpecial(out, special, tileId)) {
                            return fail(tile,
                                        "tile " + std::to_string(tileId) + " is already a special tile");
                        }
                        special.tileIds.push_back(tileId);
                    }
                    out.push_back(std::move(special));
                }
                return true;
            }

            static bool isSpecial(const std::vector<SpecialTiles>& lists, const SpecialTiles& current,
                                  std::uint16_t tileId) {
                const auto contains = [tileId](const SpecialTiles& list) {
                    for (const std::uint16_t id : list.tileIds) {
                        if (id == tileId) {
                            return true;
                        }
                    }
                    return false;
                };
                if (contains(current)) {
                    return true;
                }
                for (const SpecialTiles& list : lists) {
                    if (contains(list)) {
                        return true;
                    }
                }
                return false;
            }

            // Lists of enum values: every number from 0 exactly once, unique names, plus one field read by
            // `readExtra`.
            template <typename Info, typename ReadExtra>
            bool readNumbered(const JsonValue& value, std::string_view what, std::string_view extraKey,
                              ReadExtra readExtra, std::vector<Info>& out) {
                std::vector<JsonValue> entries;
                if (!readArray(value, inQuotes(what), entries, m_error)) {
                    return false;
                }
                std::vector<std::optional<Info>> slots(entries.size());
                for (const JsonValue& entry : entries) {
                    std::uint8_t number = 0;
                    std::string_view name;
                    Info info;
                    if (!expectObject(entry, "an entry", m_error) ||
                        !checkKeys(entry, {"number", "name", extraKey}, m_error) ||
                        !readIntegerMember(entry, "number", number, m_error) ||
                        !readStringMember(entry, "name", name, m_error) || !readExtra(entry, info)) {
                        return false;
                    }
                    if (number >= slots.size()) {
                        return fail(entry.find("number"), "number " + std::to_string(number) +
                                                              " is outside 0.." +
                                                              std::to_string(slots.size() - 1) +
                                                              " (numbers must cover 0..N-1 without gaps)");
                    }
                    if (slots[number]) {
                        return fail(entry.find("number"),
                                    "number " + std::to_string(number) + " is defined twice");
                    }
                    for (const std::optional<Info>& slot : slots) {
                        if (slot && slot->name == name) {
                            return fail(entry.find("name"), "name " + inQuotes(name) + " is defined twice");
                        }
                    }
                    info.name = std::string(name);
                    slots[number] = std::move(info);
                }
                for (std::optional<Info>& slot : slots) {
                    out.push_back(
                        std::move(*slot)); // N entries with N distinct numbers below N fill every slot
                }
                return true;
            }

            bool readMaskKinds(const JsonValue& value, std::vector<MaskKindInfo>& out) {
                const auto readUsage = [this](const JsonValue& entry, MaskKindInfo& info) {
                    std::string_view usage;
                    if (!readStringMember(entry, "usage", usage, m_error)) {
                        return false;
                    }
                    if (usage == "pixel" || usage == "alpha") {
                        info.usage = usage == "pixel" ? MaskUsage::Pixel : MaskUsage::Alpha;
                        return true;
                    }
                    return fail(entry.find("usage"), "'usage' must be \"pixel\" or \"alpha\"");
                };
                return readNumbered(value, "maskKinds", "usage", readUsage, out);
            }

            bool readMaskTypes(const JsonValue& value, std::vector<MaskTypeInfo>& out) {
                const auto readLayers = [this](const JsonValue& entry, MaskTypeInfo& info) {
                    return readIntegerMember(entry, "layers", info.layers, m_error, std::uint8_t{1});
                };
                return readNumbered(value, "maskTypes", "layers", readLayers, out);
            }

            template <typename Info>
            bool readEnumMember(const JsonValue& entry, std::string_view key, const std::vector<Info>& infos,
                                std::uint8_t& out) {
                std::string_view name;
                if (!readStringMember(entry, key, name, m_error)) {
                    return false;
                }
                const auto number = findNumberByName(infos, name);
                if (!number) {
                    return fail(entry.find(key), "unknown " + inQuotes(key) + " " + inQuotes(name));
                }
                if (*number == 0) {
                    return fail(entry.find(key), inQuotes(name) + " has no mask images");
                }
                out = *number;
                return true;
            }

            bool readMask(const JsonValue& entry, const TerrainTransitions& transitions, MaskImages& out) {
                if (!expectObject(entry, "a mask entry", m_error) ||
                    !checkKeys(entry, {"kind", "type", "main", "extra"}, m_error) ||
                    !readEnumMember(entry, "kind", transitions.maskKinds, out.kind) ||
                    !readEnumMember(entry, "type", transitions.maskTypes, out.type) ||
                    !readIntegerMember(entry, "main", out.mainTileId, m_error)) {
                    return false;
                }
                if (const JsonValue extra = entry.find("extra"); extra.valid()) {
                    std::uint16_t extraTileId = 0;
                    if (!readInteger(extra, "'extra'", extraTileId, m_error)) {
                        return false;
                    }
                    out.extraTileId = extraTileId;
                }
                return true;
            }

            bool readMasks(const JsonValue& value, TerrainTransitions& transitions) {
                std::vector<JsonValue> entries;
                if (!readArray(value, "'masks'", entries, m_error)) {
                    return false;
                }
                for (const JsonValue& entry : entries) {
                    MaskImages mask;
                    if (!readMask(entry, transitions, mask)) {
                        return false;
                    }
                    if (transitions.findMask(mask.kind, mask.type) != nullptr) {
                        return fail(entry, "this mask kind and type are already listed");
                    }
                    transitions.masks.push_back(mask);
                }
                // Every kind/type pair must be drawable, so a missing line cannot turn into a missing layer.
                for (std::size_t kind = 1; kind < transitions.maskKinds.size(); ++kind) {
                    for (std::size_t type = 1; type < transitions.maskTypes.size(); ++type) {
                        if (transitions.findMask(static_cast<std::uint8_t>(kind),
                                                 static_cast<std::uint8_t>(type)) == nullptr) {
                            return fail(value, "no mask for " + inQuotes(transitions.maskKinds[kind].name) +
                                                   " and " + inQuotes(transitions.maskTypes[type].name));
                        }
                    }
                }
                return true;
            }

            bool readComputedLayers(const JsonValue& value, const std::vector<MaskKindInfo>& maskKinds,
                                    ComputedLayers& out) {
                return expectObject(value, "'computedLayers'", m_error) &&
                       checkKeys(value, {"maskKind", "blendingLvl"}, m_error) &&
                       readEnumMember(value, "maskKind", maskKinds, out.maskKind) &&
                       readIntegerMember(value, "blendingLvl", out.blendingLvl, m_error, std::uint8_t{0},
                                         kTileLookMaxBlending);
            }

            const TerrainKindTable& m_kinds;
            JsonError m_error;
        };

        TerrainTransitionsResult failure(JsonError error) {
            TerrainTransitionsResult result;
            result.error = std::move(error);
            return result;
        }

    }

    const ComboTransition* TerrainTransitions::findCombo(std::uint8_t kindA,
                                                         std::uint8_t kindB) const noexcept {
        const std::uint8_t upper = kindA > kindB ? kindA : kindB;
        const std::uint8_t lower = kindA > kindB ? kindB : kindA;
        for (const ComboTransition& combo : combos) {
            if (combo.upper == upper && combo.lower == lower) {
                return &combo;
            }
        }
        return nullptr;
    }

    const RandomTiling* TerrainTransitions::findRandomTiling(std::uint8_t kind) const noexcept {
        for (const RandomTiling& tiling : randomTiling) {
            if (tiling.kind == kind) {
                return &tiling;
            }
        }
        return nullptr;
    }

    const MaskImages* TerrainTransitions::findMask(std::uint8_t maskKind,
                                                   std::uint8_t maskType) const noexcept {
        for (const MaskImages& mask : masks) {
            if (mask.kind == maskKind && mask.type == maskType) {
                return &mask;
            }
        }
        return nullptr;
    }

    TerrainTransitionsResult parseTerrainTransitions(std::string_view json, const TerrainKindTable& kinds) {
        const JsonParseResult parsed = parseJson(json);
        if (!parsed.ok()) {
            return failure(parsed.error);
        }
        Reader reader(kinds);
        TerrainTransitionsResult result;
        if (!reader.read(parsed.document.root(), result.transitions)) {
            return failure(reader.takeError());
        }
        return result;
    }

    TerrainTransitionsResult readTerrainTransitions(const std::filesystem::path& path,
                                                    const TerrainKindTable& kinds) {
        TerrainTransitionsResult result;
        if (const auto text = readTextFile(path)) {
            result = parseTerrainTransitions(*text, kinds);
        } else {
            result.error.message = "cannot read the file";
        }
        if (!result.ok()) {
            result.error.file = path.string();
        }
        return result;
    }

}
