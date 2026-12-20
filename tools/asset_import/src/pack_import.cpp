#include <kr/asset_import/input_files.hpp>
#include <kr/asset_import/pack_import.hpp>
#include <kr/data/fntx_file.hpp>
#include <kr/data/house_dat.hpp>
#include <kr/data/json.hpp>
#include <kr/data/json_fields.hpp>
#include <kr/data/kam_tiles.hpp>
#include <kr/data/libx_file.hpp>
#include <kr/data/locales_json.hpp>
#include <kr/data/map_elements.hpp>
#include <kr/data/own_texts.hpp>
#include <kr/data/pack_file.hpp>
#include <kr/data/palette.hpp>
#include <kr/data/rxx_file.hpp>
#include <kr/data/sound_bank.hpp>
#include <kr/data/unit_dat.hpp>

#include <algorithm>
#include <array>
#include <filesystem>
#include <system_error>
#include <tuple>
#include <utility>

namespace kr::asset_import {

    namespace {

        namespace jf = data::json_fields;

        constexpr std::array<std::string_view, 3> kProvenanceNames{"original", "remake", "ours"};

        // The fonts the game uses (consolas8 is not imported); the order is the pack's entry
        // order.
        constexpr std::array<std::string_view, 7> kFontNames{"outline", "grey",    "metal", "game",
                                                             "mini",    "antiqua", "arial"};

        // Maps and campaigns are shipped next to data/, two levels above the manifest (data/packs/).
        constexpr std::string_view kPackageRoot = "../../";

        bool readRange(const data::JsonValue& value, ProvenanceRange& range, data::JsonError& error) {
            return jf::expectObject(value, "a range", error) &&
                   jf::checkKeys(value, {"from", "to", "provenance"}, error) &&
                   jf::readIntegerMember(value, "from", range.from, error) &&
                   jf::readIntegerMember(value, "to", range.to, error) &&
                   jf::readNameMember(value, "provenance", kProvenanceNames, range.provenance, error);
        }

        bool readRule(const data::JsonValue& value, ProvenanceRule& rule, data::JsonError& error) {
            std::string_view source;
            if (!jf::expectObject(value, "a rule", error) ||
                !jf::checkKeys(value, {"source", "provenance", "ranges", "basis"}, error) ||
                !jf::readStringMember(value, "source", source, error) ||
                !jf::readNameMember(value, "provenance", kProvenanceNames, rule.provenance, error)) {
                return false;
            }
            rule.source = source;
            if (const data::JsonValue ranges = value.find("ranges"); ranges.valid()) {
                std::vector<data::JsonValue> elements;
                if (!jf::readArray(ranges, "'ranges'", elements, error)) {
                    return false;
                }
                for (const data::JsonValue& element : elements) {
                    ProvenanceRange range;
                    if (!readRange(element, range, error)) {
                        return false;
                    }
                    if (range.from > range.to) {
                        error = element.error("'from' is greater than 'to'");
                        return false;
                    }
                    for (const ProvenanceRange& other : rule.ranges) {
                        if (range.from <= other.to && other.from <= range.to) {
                            error =
                                element.error("the range overlaps another range of '" + rule.source + "'");
                            return false;
                        }
                    }
                    rule.ranges.push_back(range);
                }
            }
            const bool original = rule.provenance == Provenance::Original ||
                                  std::ranges::any_of(rule.ranges, [](const ProvenanceRange& range) {
                                      return range.provenance == Provenance::Original;
                                  });
            std::string_view basis;
            if (const data::JsonValue basisValue = value.find("basis"); basisValue.valid()) {
                if (!jf::readString(basisValue, "'basis'", basis, error)) {
                    return false;
                }
            } else if (original) {
                error = value.error("'original' needs a 'basis' citing its verification");
                return false;
            }
            return true;
        }

        const ProvenanceRule* findRule(std::span<const ProvenanceRule> rules, std::string_view source) {
            const auto found = std::ranges::find(rules, source, &ProvenanceRule::source);
            return found == rules.end() ? nullptr : &*found;
        }

        Provenance classOf(const ProvenanceRule& rule, std::uint32_t id) {
            for (const ProvenanceRange& range : rule.ranges) {
                if (id >= range.from && id <= range.to) {
                    return range.provenance;
                }
            }
            return rule.provenance;
        }

        // Rows of consecutive present ids of one class.
        std::string classifyIds(const ProvenanceRule& rule, const EmittedItem& item,
                                std::vector<ManifestRow>& rows) {
            for (const ProvenanceRange& range : rule.ranges) {
                const bool matched = std::ranges::any_of(
                    item.ids, [&](std::uint32_t id) { return id >= range.from && id <= range.to; });
                if (!matched) {
                    return item.source + ": range " + std::to_string(range.from) + "-" +
                           std::to_string(range.to) + " matches no id present in " + item.path + " entry '" +
                           item.entry + "'";
                }
            }
            for (std::size_t i = 0; i < item.ids.size();) {
                const Provenance provenance = classOf(rule, item.ids[i]);
                std::size_t end = i + 1;
                while (end < item.ids.size() && item.ids[end] == item.ids[end - 1] + 1 &&
                       classOf(rule, item.ids[end]) == provenance) {
                    ++end;
                }
                rows.push_back(
                    {item.path, item.entry, item.ids[i], item.ids[end - 1], item.source, provenance});
                i = end;
            }
            return {};
        }

        bool writeBinaryFile(const std::filesystem::path& path, std::span<const std::byte> bytes) {
            return data::writeTextFileAtomic(
                path, std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size()));
        }

        // Replaces `to` by a byte-for-byte copy of the file or folder `from`; false when nothing was copied.
        bool copyReplacing(const std::filesystem::path& from, const std::filesystem::path& to) {
            std::error_code error;
            std::filesystem::remove_all(to, error);
            std::filesystem::create_directories(to.parent_path(), error);
            if (std::filesystem::is_directory(from, error)) {
                std::filesystem::copy(from, to, std::filesystem::copy_options::recursive, error);
            } else {
                std::filesystem::copy_file(from, to, error);
            }
            return !error;
        }

    }

    std::string_view toString(Provenance provenance) noexcept {
        return kProvenanceNames[static_cast<std::size_t>(provenance)];
    }

    ProvenanceTableResult parseProvenanceTable(std::string_view text) {
        ProvenanceTableResult out;
        const data::JsonParseResult parsed = data::parseJson(text);
        if (!parsed.ok()) {
            out.error = parsed.error.toString();
            return out;
        }
        const data::JsonValue root = parsed.document.root();
        data::JsonError error;
        std::uint32_t format = 0;
        data::JsonValue rules;
        std::vector<data::JsonValue> elements;
        if (!jf::expectObject(root, "the provenance table", error) ||
            !jf::checkKeys(root, {"format", "rules"}, error) ||
            !jf::readIntegerMember(root, "format", format, error, 1U, 1U) ||
            !jf::requireMember(root, "rules", rules, error) ||
            !jf::readArray(rules, "'rules'", elements, error)) {
            out.error = error.toString();
            return out;
        }
        for (const data::JsonValue& element : elements) {
            ProvenanceRule rule;
            if (!readRule(element, rule, error)) {
                out.error = error.toString();
                return out;
            }
            if (findRule(out.rules, rule.source) != nullptr) {
                out.error = element.error("source '" + rule.source + "' has two rules").toString();
                return out;
            }
            out.rules.push_back(std::move(rule));
        }
        return out;
    }

    ManifestResult classifyItems(std::span<const ProvenanceRule> rules, std::span<const EmittedItem> items) {
        ManifestResult out;
        for (const EmittedItem& item : items) {
            const ProvenanceRule* rule = findRule(rules, item.source);
            if (rule == nullptr) {
                out.error = "provenance.json has no rule for '" + item.source + "'";
                return out;
            }
            if (item.ids.empty()) {
                if (!rule->ranges.empty()) {
                    out.error = item.source + ": ranges given, but " + item.path + " has no ids";
                    return out;
                }
                out.rows.push_back(
                    {item.path, item.entry, std::nullopt, std::nullopt, item.source, rule->provenance});
            } else if (std::string error = classifyIds(*rule, item, out.rows); !error.empty()) {
                out.error = std::move(error);
                return out;
            }
        }
        std::ranges::sort(out.rows, [](const ManifestRow& a, const ManifestRow& b) {
            return std::tie(a.path, a.entry, a.from) < std::tie(b.path, b.entry, b.from);
        });
        return out;
    }

    std::string writeManifest(std::span<const ManifestRow> rows) {
        data::JsonWriter writer;
        writer.beginObject();
        writer.addInt("format", 1);
        writer.addString("input", kImportInput);
        writer.beginArray("rows");
        for (const ManifestRow& row : rows) {
            writer.beginObject();
            writer.addString("path", row.path);
            if (!row.entry.empty()) {
                writer.addString("entry", row.entry);
            }
            if (row.from && row.to) {
                writer.addInt("from", *row.from);
                writer.addInt("to", *row.to);
            }
            writer.addString("source", row.source);
            writer.addString("provenance", toString(row.provenance));
            writer.endObject();
        }
        writer.endArray();
        writer.endObject();
        return writer.finish();
    }

    std::string importPacks(const std::filesystem::path& kamDir, const std::filesystem::path& assetsSrc,
                            const std::filesystem::path& outDir) {
        const std::filesystem::path tablePath = assetsSrc / "import" / "provenance.json";
        const std::optional<std::string> tableText = data::readTextFile(tablePath);
        if (!tableText) {
            return tablePath.generic_string() + ": cannot read the file";
        }
        const ProvenanceTableResult table = parseProvenanceTable(*tableText);
        if (!table.ok()) {
            return tablePath.generic_string() + ": " + table.error;
        }

        const std::filesystem::path recordPath = assetsSrc / "import" / "input_files.json";
        const std::optional<std::string> recordText = data::readTextFile(recordPath);
        if (!recordText) {
            return recordPath.generic_string() + ": cannot read the file";
        }
        if (std::string error = checkInputFiles(kamDir, *recordText); !error.empty()) {
            return error;
        }

        std::vector<EmittedItem> items;
        std::error_code ignored;
        std::filesystem::create_directories(outDir, ignored);

        const std::string paletteSource = "data/gfx/pal0.bbm";
        const data::PaletteResult palette = data::readPalette(kamDir / paletteSource);
        if (!palette.ok()) {
            return paletteSource + ": " + palette.message;
        }
        const std::string mapElementsSource = "data/defines/mapelem.dat";
        const data::MapElementsResult mapElements = data::readMapElements(kamDir / mapElementsSource);
        if (!mapElements.ok()) {
            return mapElementsSource + ": " + mapElements.message;
        }
        const std::string housesSource = "data/defines/houses.dat";
        const data::HouseDatResult houses = data::readHouseDat(kamDir / housesSource);
        if (!houses.ok()) {
            return housesSource + ": " + houses.message;
        }
        const std::string unitsSource = "data/defines/unit.dat";
        const data::UnitDatResult units = data::readUnitDat(kamDir / unitsSource);
        if (!units.ok()) {
            return unitsSource + ": " + units.message;
        }
        // Kind names resolve against our table at import, so the runtime never reads tiles.json.
        const data::TerrainKindsResult kinds =
            data::readTerrainKinds(assetsSrc / "terrain" / "terrain_kinds.json");
        if (!kinds.ok()) {
            return kinds.error.toString();
        }
        const std::string tilesSource = "data/defines/tiles.json";
        const data::TileDefinitionsResult tiles = data::readKamTiles(kamDir / tilesSource, kinds.table);
        if (!tiles.ok()) {
            return tiles.error.toString();
        }

        // Entry order is fixed (runtime-packs.md): palette, mapelem, houses, units, tiles.
        data::PackWriter defines;
        defines.add("palette", palette.colors);
        defines.add("mapelem", mapElements.elements);
        defines.add("houses", houses.file);
        defines.add("units", units.file);
        defines.add("tiles", tiles.tiles);
        if (!writeBinaryFile(outDir / "defines.krpk", defines.finish())) {
            return "cannot write defines.krpk";
        }
        items.push_back({"defines.krpk", "palette", paletteSource, {}});
        items.push_back({"defines.krpk", "mapelem", mapElementsSource, {}});
        items.push_back({"defines.krpk", "houses", housesSource, {}});
        items.push_back({"defines.krpk", "units", unitsSource, {}});
        items.push_back({"defines.krpk", "tiles", tilesSource, {}});

        // Only Units carries the body bounds rectangle; the pack keeps it as the reader found it.
        struct SpriteSource {
            std::string_view pack;
            std::string_view file;
            data::RxxLayout layout;
        };
        constexpr std::array<SpriteSource, 6> kSpriteSources{{
            {"tileset", "Tileset", data::RxxLayout::Standard},
            {"trees", "Trees_a", data::RxxLayout::Standard},
            {"units", "Units_a", data::RxxLayout::WithBodyBounds},
            {"houses", "Houses_a", data::RxxLayout::Standard},
            {"gui", "GUI_a", data::RxxLayout::Standard},
            {"guimain", "GUIMain", data::RxxLayout::Standard},
        }};
        std::filesystem::create_directories(outDir / "sprites", ignored);
        for (const SpriteSource& spriteSource : kSpriteSources) {
            const std::string source = "data/Sprites/" + std::string(spriteSource.file) + ".rxx";
            const data::RxxReadResult rxx = data::readRxx(kamDir / source, spriteSource.layout);
            if (!rxx.ok()) {
                return source + ": " + std::string(data::toString(rxx.error));
            }
            const std::string packPath = "sprites/" + std::string(spriteSource.pack) + ".krpk";
            data::PackWriter sprites;
            sprites.add("sprites", rxx.file.sprites);
            if (!writeBinaryFile(outDir / packPath, sprites.finish())) {
                return "cannot write " + packPath;
            }
            EmittedItem item{packPath, "sprites", source, {}};
            for (const data::RxxSprite& sprite : rxx.file.sprites) {
                if (sprite.present) {
                    item.ids.push_back(static_cast<std::uint32_t>(sprite.index));
                }
            }
            items.push_back(std::move(item));
        }

        // Texts: the language list and one file per language, in the own-texts shape (all 30 languages, the
        // menu lists every one that has a file).
        const std::string localesSource = "data/locales.txt";
        const data::LocalesReadResult locales = data::readLocales(kamDir / localesSource);
        if (!locales.ok()) {
            return localesSource + ": " + std::string(data::toString(locales.error));
        }
        std::filesystem::create_directories(outDir / "texts", ignored);
        const std::string localesJson = data::writeLocalesJson(locales.list);
        if (const auto check = data::parseLocalesJson(localesJson); !check.ok()) {
            return localesSource + ": " + check.error.toString();
        }
        if (!data::writeTextFileAtomic(outDir / "texts" / "locales.json", localesJson)) {
            return "cannot write texts/locales.json";
        }
        items.push_back({"texts/locales.json", "", localesSource, {}});
        for (const data::LocaleInfo& locale : locales.list.locales) {
            const std::string source = "data/text/text." + locale.code + ".libx";
            const data::LibxReadResult libx = data::readLibx(kamDir / source);
            if (!libx.ok()) {
                // A listed language without a file simply is not offered (as when the game read the install).
                continue;
            }
            const std::string json = data::writeOwnTexts(locale.code, libx.library);
            if (!data::parseJson(json).ok()) {
                return source + ": a text is not valid UTF-8";
            }
            const std::string packPath = "texts/game_texts." + locale.code + ".json";
            if (!data::writeTextFileAtomic(outDir / packPath, json)) {
                return "cannot write " + packPath;
            }
            items.push_back({packPath, "", "data/text/", {}});
        }

        // Fonts: all glyphs and atlases; the runtime picks the atlas set (FirstOnly or All) per language.
        data::PackWriter fonts;
        std::vector<std::string> fontEntries;
        for (const std::string_view name : kFontNames) {
            const std::string source = "data/gfx/fonts/" + std::string(name) + ".fntx";
            const data::FntxReadResult font = data::readFntx(kamDir / source, data::FntxAtlasSet::All);
            if (!font.ok()) {
                return source + ": " + std::string(data::toString(font.error));
            }
            data::addFontToPack(fonts, name, font.font);
            fontEntries.emplace_back(name);
            for (std::size_t i = 0; i < font.font.atlases.size(); ++i) {
                fontEntries.push_back(std::string(name) + "/atlas/" + std::to_string(i));
            }
        }
        if (!writeBinaryFile(outDir / "fonts.krpk", fonts.finish())) {
            return "cannot write fonts.krpk";
        }
        for (std::string& entry : fontEntries) {
            items.push_back({"fonts.krpk", std::move(entry), "data/gfx/fonts/", {}});
        }

        // Sounds: the effects bank in one pack, the standard-format files copied as they are. Folders of
        // copied files get one manifest row each.
        const std::string soundsSource = "data/sfx/sounds.dat";
        const data::SoundBankResult sounds = data::readSoundBank(kamDir / soundsSource);
        if (!sounds.bank) {
            return sounds.error;
        }
        data::PackWriter effects;
        effects.add("effects", *sounds.bank);
        if (!writeBinaryFile(outDir / "sounds.krpk", effects.finish())) {
            return "cannot write sounds.krpk";
        }
        items.push_back({"sounds.krpk", "effects", soundsSource, {}});
        struct CopiedSource {
            std::string_view source; // relative to the install; a trailing '/' marks a folder
            std::string_view path;   // relative to outDir
        };
        // Every speech folder of the install, in name order so that the manifest does not depend on the
        // directory iteration order. The language chosen at run time picks one of them.
        std::vector<std::string> speechLocales;
        std::error_code scanError;
        for (const auto& entry : std::filesystem::directory_iterator(kamDir / "data" / "sfx", scanError)) {
            const std::string name = entry.path().filename().string();
            if (entry.is_directory() && name.starts_with("speech.") && name.size() > 7) {
                speechLocales.push_back(name.substr(7));
            }
        }
        if (scanError || speechLocales.empty()) {
            return "no speech folders in data/sfx";
        }
        std::ranges::sort(speechLocales);
        std::vector<std::pair<std::string, std::string>> copiedSources; // install source, path in outDir
        for (const std::string& locale : speechLocales) {
            copiedSources.emplace_back("data/sfx/speech." + locale + "/", "speech/" + locale + "/");
        }
        for (const CopiedSource& copied : std::array<CopiedSource, 10>{{
                 {"Sounds/UI/ButtonClick.wav", "sounds/UI/ButtonClick.wav"},
                 {"Sounds/Misc/Victory.wav", "sounds/Misc/Victory.wav"},
                 {"Sounds/Misc/Defeat.wav", "sounds/Misc/Defeat.wav"},
                 {"Sounds/Buildings/MarketPlace/Trade.wav", "sounds/Buildings/MarketPlace/Trade.wav"},
                 {"Sounds/Chat/ChatOpen.wav", "sounds/Chat/ChatOpen.wav"},
                 {"Sounds/Chat/ChatClose.wav", "sounds/Chat/ChatClose.wav"},
                 {"Sounds/Chat/ChatArrive.wav", "sounds/Chat/ChatArrive.wav"},
                 {"Sounds/Chat/ChatTeam.wav", "sounds/Chat/ChatTeam.wav"},
                 {"Sounds/Chat/ChatSystem.wav", "sounds/Chat/ChatSystem.wav"},
                 {"Music/", "music/"},
             }}) {
            copiedSources.emplace_back(copied.source, copied.path);
        }
        for (const auto& [source, path] : copiedSources) {
            if (!copyReplacing(kamDir / source, outDir / path)) {
                return "cannot copy " + source;
            }
            items.push_back({path, "", source, {}});
        }
        // Rows only: maps and campaigns are still copied from the install by the build (ADR-0035 point 6).
        for (const std::string_view folder : {"Maps/", "Campaigns/"}) {
            items.push_back({std::string(kPackageRoot) + std::string(folder), "", std::string(folder), {}});
        }

        const ManifestResult manifest = classifyItems(table.rules, items);
        if (!manifest.ok()) {
            return manifest.error;
        }
        if (!data::writeTextFileAtomic(outDir / "manifest.json", writeManifest(manifest.rows))) {
            return "cannot write manifest.json";
        }
        return {};
    }

}
