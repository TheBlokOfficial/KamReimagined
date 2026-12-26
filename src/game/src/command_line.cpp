#include "editor/terrain_page.hpp"

#include <kr/content/original_map.hpp>
#include <kr/data/settings.hpp>
#include <kr/game/application.hpp>
#include <kr/gizmo/registry.hpp>
#include <kr/sim/terrain_generator.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace kr::game {

    namespace {

        static_assert(kMaxMapEdge <= sim::Terrain::kMaxEdge,
                      "--map-size must stay inside the simulation's maps");

        std::optional<std::int64_t> parsePositive(std::string_view text) noexcept {
            std::int64_t value = 0;
            const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
            if (error != std::errc{} || end != text.data() + text.size() || value <= 0) {
                return std::nullopt;
            }
            return value;
        }

        std::optional<std::uint64_t> parseUnsigned(std::string_view text) noexcept {
            std::uint64_t value = 0;
            const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
            if (text.empty() || error != std::errc{} || end != text.data() + text.size()) {
                return std::nullopt;
            }
            return value;
        }

        // "N" (square) or "WxH", each edge within kMinMapEdge..kMaxMapEdge; false on anything else.
        bool parseMapSize(std::string_view text, std::int32_t& width, std::int32_t& height) noexcept {
            const std::size_t cross = text.find('x');
            const auto width64 = parsePositive(text.substr(0, cross));
            const auto height64 =
                cross == std::string_view::npos ? width64 : parsePositive(text.substr(cross + 1));
            const auto inRange = [](const std::optional<std::int64_t>& edge) {
                return edge && *edge >= kMinMapEdge && *edge <= kMaxMapEdge;
            };
            if (!inRange(width64) || !inRange(height64)) {
                return false;
            }
            width = static_cast<std::int32_t>(*width64);
            height = static_cast<std::int32_t>(*height64);
            return true;
        }

        // "x,y" or "x,y,zoom": the tile at the view centre and the zoom factor.
        std::optional<Camera> parseCamera(std::string_view text) noexcept {
            const std::size_t first = text.find(',');
            if (first == std::string_view::npos) {
                return std::nullopt;
            }
            const std::size_t second = text.find(',', first + 1);
            const auto x = parseUnsigned(text.substr(0, first));
            const auto y = parseUnsigned(text.substr(
                first + 1, second == std::string_view::npos ? std::string_view::npos : second - first - 1));
            if (!x || !y || *x >= kMaxMapEdge || *y >= kMaxMapEdge) {
                return std::nullopt;
            }
            float zoom = kDefaultZoom;
            if (second != std::string_view::npos) {
                const std::string_view given = text.substr(second + 1);
                const auto [end, error] = std::from_chars(given.data(), given.data() + given.size(), zoom);
                if (error != std::errc{} || end != given.data() + given.size() ||
                    !(zoom >= kMinZoomFloor && zoom <= kMaxZoom)) {
                    return std::nullopt;
                }
            }
            return Camera{.centreX = static_cast<float>(*x) + 0.5F,
                          .centreY = static_cast<float>(*y) + 0.5F,
                          .zoom = zoom};
        }

        std::optional<WindowSize> parseWindowSize(std::string_view text) noexcept {
            const std::size_t cross = text.find('x');
            if (cross == std::string_view::npos) {
                return std::nullopt;
            }
            const auto width = parsePositive(text.substr(0, cross));
            const auto height = parsePositive(text.substr(cross + 1));
            if (!width || !height || *width < data::kMinWindowWidth || *height < data::kMinWindowHeight ||
                *width > data::kMaxWindowSize || *height > data::kMaxWindowSize) {
                return std::nullopt;
            }
            return WindowSize{static_cast<int>(*width), static_cast<int>(*height)};
        }

        // The offending argument echoed back; empty when the option was the last argument and had no value.
        std::string gotSuffix(bool hasValue, std::string_view given) {
            return hasValue ? ", got '" + std::string(given) + "'" : std::string();
        }

        // Appends the comma-separated layer ids of `list` to `ids`. Returns the error text for an empty or
        // unknown id, which names the known ones; empty on success.
        std::string parseGizmoLayers(std::string_view list, std::vector<std::string>& ids) {
            const gizmo::Registry registry = gizmo::makeStandardRegistry();
            while (true) {
                const std::size_t comma = list.find(',');
                const std::string_view id = list.substr(0, comma);
                const bool known = std::ranges::any_of(
                    registry.layers(), [id](const auto& layer) { return layer->info().id == id; });
                if (!known) {
                    std::string error = "--gizmo: unknown layer '" + std::string(id) + "', the layers are:";
                    for (const auto& layer : registry.layers()) {
                        error += " " + std::string(layer->info().id);
                    }
                    return error;
                }
                ids.emplace_back(id);
                if (comma == std::string_view::npos) {
                    return {};
                }
                list.remove_prefix(comma + 1);
            }
        }

        // Sets what one "key=value" item of --editor-show names; false on an unknown key or a bad value.
        bool parseEditorShowItem(std::string_view item, EditorShow& show) {
            using Page = EditorShow::Page;
            constexpr std::array<std::pair<std::string_view, Page>, 13> kPages{
                {{"painting", Page::Painting},
                 {"height", Page::Height},
                 {"objects", Page::Objects},
                 {"houses", Page::Houses},
                 {"units", Page::Units},
                 {"players", Page::Players},
                 {"menu", Page::Menu},
                 {"house-locks", Page::HouseLocks},
                 {"unit-locks", Page::UnitLocks},
                 {"trade-locks", Page::TradeLocks},
                 {"problems", Page::Problems},
                 {"resize", Page::Resize},
                 {"generator", Page::Generator}}};
            if (item == "paint") {
                show.paint = true;
                return true;
            }
            if (item == "select") {
                show.select = true;
                return true;
            }
            constexpr std::array<std::pair<std::string_view, bool EditorShow::*>, 8> kPresses{
                {{"flat", &EditorShow::flat},
                 {"hide-mountains", &EditorShow::hideMountains},
                 {"hide-objects", &EditorShow::hideObjects},
                 {"view-layers", &EditorShow::viewLayers},
                 {"generate", &EditorShow::generate},
                 {"confirm", &EditorShow::confirm},
                 {"undo", &EditorShow::undo},
                 {"redo", &EditorShow::redo}}};
            const auto press =
                std::ranges::find(kPresses, item, &std::pair<std::string_view, bool EditorShow::*>::first);
            if (press != kPresses.end()) {
                show.*press->second = true;
                return true;
            }
            const std::size_t equals = item.find('=');
            if (equals == std::string_view::npos) {
                return false;
            }
            const std::string_view key = item.substr(0, equals);
            const std::string_view value = item.substr(equals + 1);
            if (key == "players" || key == "teams" || key == "map-size") {
                const auto number = parseUnsigned(value);
                if (!number || *number > static_cast<std::uint32_t>(kMaxMapEdge)) {
                    return false;
                }
                (key == "players" ? show.players
                 : key == "teams" ? show.teams
                                  : show.mapSize) = static_cast<std::int32_t>(*number);
            } else if (key == "seed") {
                show.seed = parseUnsigned(value);
                return show.seed.has_value();
            } else if (key == "tab") {
                const auto page = std::ranges::find(kPages, value, &std::pair<std::string_view, Page>::first);
                if (page == kPages.end()) {
                    return false;
                }
                show.page = page->second;
            } else if (key == "kind") {
                const auto kind = parseUnsigned(value);
                if (!kind || *kind > 255 || !isPaletteKind(static_cast<std::uint8_t>(*kind))) {
                    return false;
                }
                show.kind = static_cast<std::uint8_t>(*kind);
            } else if (key == "size") {
                const auto size = parseUnsigned(value);
                if (!size || *size > mapdoc::kMaxBrushSize) {
                    return false;
                }
                show.size = static_cast<std::int32_t>(*size);
            } else if (key == "shape") {
                if (value != "circle" && value != "square") {
                    return false;
                }
                show.squareBrush = value == "square";
            } else if (key == "tool") {
                constexpr std::array<std::pair<std::string_view, ui::BuildMode>, 4> kTools{
                    {{"road", ui::BuildMode::Road},
                     {"field", ui::BuildMode::Field},
                     {"vineyard", ui::BuildMode::Wine},
                     {"erase", ui::BuildMode::Erase}}};
                const auto tool =
                    std::ranges::find(kTools, value, &std::pair<std::string_view, ui::BuildMode>::first);
                if (tool == kTools.end()) {
                    return false;
                }
                show.build = tool->second;
            } else if (key == "species") {
                const auto species = parseUnsigned(value);
                if (!species || *species > 255) {
                    return false;
                }
                show.species = static_cast<std::uint8_t>(*species);
            } else if (key == "object") {
                const auto object = parseUnsigned(value);
                if (!object || *object > 255) {
                    return false;
                }
                show.object = static_cast<std::uint8_t>(*object);
            } else if (key == "house") {
                const auto house = parseUnsigned(value);
                if (!house || *house > 255) {
                    return false;
                }
                show.house = static_cast<std::uint8_t>(*house);
            } else if (key == "unit" || key == "direction") {
                const auto number = parseUnsigned(value);
                if (!number || *number > (key == "unit" ? 255U : 7U)) {
                    return false;
                }
                (key == "unit" ? show.unit : show.direction) = static_cast<std::uint8_t>(*number);
            } else if (key == "count" || key == "columns" || key == "fish") {
                const auto number = parseUnsigned(value);
                if (!number || *number > 255) {
                    return false;
                }
                (key == "count"     ? show.count
                 : key == "columns" ? show.columns
                                    : show.fish) = static_cast<std::int32_t>(*number);
            } else if (key == "sides") {
                std::string_view rest = value;
                for (std::size_t side = 0; side < show.sides.size(); ++side) {
                    const std::size_t colon = rest.find(':');
                    if ((colon == std::string_view::npos) != (side + 1 == show.sides.size())) {
                        return false;
                    }
                    const std::string_view number = rest.substr(0, colon);
                    const bool cut = number.starts_with('-');
                    const auto tiles = parseUnsigned(number.substr(cut ? 1 : 0));
                    if (!tiles || *tiles > static_cast<std::uint32_t>(kMaxMapEdge)) {
                        return false;
                    }
                    const auto count = static_cast<std::int32_t>(*tiles);
                    show.sides[side] = cut ? -count : count;
                    rest.remove_prefix(colon == std::string_view::npos ? rest.size() : colon + 1);
                }
            } else if (key == "at") {
                const std::size_t colon = value.find(':');
                if (colon == std::string_view::npos) {
                    return false;
                }
                const auto x = parseUnsigned(value.substr(0, colon));
                const auto y = parseUnsigned(value.substr(colon + 1));
                if (!x || !y || *x >= kMaxMapEdge || *y >= kMaxMapEdge) {
                    return false;
                }
                show.tile = sim::TilePos{static_cast<std::int32_t>(*x), static_cast<std::int32_t>(*y)};
            } else {
                return false;
            }
            return true;
        }

        // The comma-separated list of --editor-show. Returns the error text; empty on success.
        std::string parseEditorShow(std::string_view list, EditorShow& show) {
            while (true) {
                const std::size_t comma = list.find(',');
                const std::string_view item = list.substr(0, comma);
                if (!parseEditorShowItem(item, show)) {
                    return "--editor-show: bad '" + std::string(item) +
                           "'; it takes tab=painting|height|objects|houses|units|players|menu|house-locks|"
                           "unit-locks|trade-locks|problems|resize|generator, sides=L:T:R:B (of resize), "
                           "kind=N (a "
                           "ground "
                           "kind of the Painting page), size=0.." +
                           std::to_string(mapdoc::kMaxBrushSize) +
                           ", shape=circle|square, species=N (a tree species of the Objects page, by its "
                           "young tree's object), object=N (a map object of the Objects page), "
                           "tool=road|field|vineyard|erase, house=N (a house type), "
                           "unit=N (a unit type), count=N, columns=N, fish=N, direction=0..7, at=X:Y, paint, "
                           "select, players=N, teams=N, map-size=N, seed=N (of the Generator page), "
                           "generate, "
                           "confirm, undo, redo";
                }
                if (comma == std::string_view::npos) {
                    break;
                }
                list.remove_prefix(comma + 1);
            }
            if (show.paint && !show.tile) {
                return "--editor-show: paint needs at=X:Y";
            }
            if (show.select && !show.tile) {
                return "--editor-show: select needs at=X:Y";
            }
            if (show.confirm && !show.generate) {
                return "--editor-show: confirm needs generate";
            }
            if (show.paint && show.page && *show.page > EditorShow::Page::Units) {
                return "--editor-show: paint needs tab=painting, height, objects, houses or units, which "
                       "have a tool";
            }
            return {};
        }

        bool hasMapExtension(const std::filesystem::path& path) {
            std::string extension = path.extension().string();
            std::transform(extension.begin(), extension.end(), extension.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return extension == ".map";
        }
    }

    MapPathResult resolveMapPath(const std::filesystem::path& path) {
        namespace fs = std::filesystem;
        std::error_code ec;
        if (!fs::is_directory(path, ec)) {
            return {path, {}};
        }
        // A trailing separator leaves the last path element empty, and "." or ".." have no usable name.
        fs::path named = fs::absolute(path, ec).lexically_normal();
        if (!named.has_filename()) {
            named = named.parent_path();
        }
        // Built as a path, not through a narrow string: the directory name may not fit the active code page.
        // A map of the project's own format wins over a Remake one of the same name, as in the map lists.
        for (const char* extension : {".krmap", ".map"}) {
            fs::path stem = named.filename();
            stem += extension;
            const fs::path sameName = path / stem;
            if (fs::is_regular_file(sameName, ec)) {
                return {sameName, {}};
            }
        }
        // Error text must never throw: path::string() can throw on a name outside the code page.
        const auto text = [](const fs::path& p) {
            try {
                const std::u8string utf8 = p.u8string();
                return std::string(utf8.begin(), utf8.end());
            } catch (const std::exception&) {
                return std::string("<unprintable path>");
            }
        };
        std::vector<fs::path> maps;
        for (fs::directory_iterator it(path, ec), end; !ec && it != end; it.increment(ec)) {
            std::error_code entryEc;
            if (it->is_regular_file(entryEc) && !entryEc && hasMapExtension(it->path())) {
                maps.push_back(it->path());
            }
        }
        if (ec) {
            return {{}, "cannot read map directory '" + text(path) + "': " + ec.message()};
        }
        if (maps.size() == 1) {
            return {maps.front(), {}};
        }
        if (maps.empty()) {
            return {{}, "map directory '" + text(path) + "' has no .map file"};
        }
        std::sort(maps.begin(), maps.end());
        std::string error = "map directory '" + text(path) + "' has no " + text(named.filename()) + ".map" +
                            " and holds several .map files, name one of them:";
        for (const fs::path& map : maps) {
            error += " " + text(map.filename());
        }
        return {{}, error};
    }

    CommandLineResult parseCommandLine(std::span<const std::string_view> args) {
        CommandLineResult result;
        bool mapSeedGiven = false;
        bool mapSizeGiven = false;
        for (std::size_t i = 0; i < args.size(); ++i) {
            const std::string_view arg = args[i];
            const bool hasValue = i + 1 < args.size();
            if (arg == "--frames") {
                const auto frames = hasValue ? parsePositive(args[++i]) : std::nullopt;
                if (!frames) {
                    result.error = "--frames needs a positive frame count";
                    result.error += gotSuffix(hasValue, args[i]);
                    return result;
                }
                result.options.maxFrames = frames;
                continue;
            }
            if (arg == "--screenshot") {
                if (!hasValue || args[i + 1].empty()) {
                    result.error = "--screenshot needs the path of the .png file to write";
                    return result;
                }
                result.options.screenshotPath = std::filesystem::path(args[++i]);
                continue;
            }
            if (arg == "--camera") {
                result.options.camera = hasValue ? parseCamera(args[++i]) : std::nullopt;
                if (!result.options.camera) {
                    result.error = "--camera needs x,y or x,y,zoom: a tile and a zoom factor in 0.01..8";
                    result.error += gotSuffix(hasValue, args[i]);
                    return result;
                }
                continue;
            }
            if (arg == "--window-size") {
                result.options.windowSize = hasValue ? parseWindowSize(args[++i]) : std::nullopt;
                if (!result.options.windowSize) {
                    result.error = "--window-size needs WxH, at least " +
                                   std::to_string(data::kMinWindowWidth) + "x" +
                                   std::to_string(data::kMinWindowHeight);
                    result.error += gotSuffix(hasValue, args[i]);
                    return result;
                }
                continue;
            }
            if (arg == "--seed" || arg == "--map-seed") {
                const auto seed = hasValue ? parseUnsigned(args[++i]) : std::nullopt;
                if (!seed) {
                    result.error = std::string(arg) + " needs a non-negative integer";
                    result.error += gotSuffix(hasValue, args[i]);
                    return result;
                }
                if (arg == "--seed") {
                    result.options.matchSeed = *seed;
                } else {
                    result.options.mapSeed = *seed;
                    mapSeedGiven = true;
                    result.options.startMatch = true;
                }
                continue;
            }
            if (arg == "--map-size") {
                if (!hasValue ||
                    !parseMapSize(args[++i], result.options.mapWidth, result.options.mapHeight)) {
                    result.error = "--map-size needs N or WxH with each edge in " +
                                   std::to_string(kMinMapEdge) + ".." + std::to_string(kMaxMapEdge);
                    result.error += gotSuffix(hasValue, args[i]);
                    return result;
                }
                mapSizeGiven = true;
                result.options.startMatch = true;
                continue;
            }
            if (arg == "--map") {
                if (!hasValue || args[i + 1].empty()) {
                    result.error = "--map needs the path of a .map file or of a map directory";
                    return result;
                }
                const MapPathResult resolved = resolveMapPath(std::filesystem::path(args[++i]));
                if (!resolved.ok()) {
                    result.error = "--map: " + resolved.error;
                    return result;
                }
                result.options.mapPath = resolved.path;
                result.options.startMatch = true;
                continue;
            }
            if (arg == "--editor") {
                if (!hasValue || args[i + 1].empty()) {
                    result.error = "--editor needs the path of a .map file or of a map directory, or new";
                    return result;
                }
                const std::string_view given = args[++i];
                if (given == "new") {
                    result.options.editorMap.emplace();
                    continue;
                }
                const MapPathResult resolved = resolveMapPath(std::filesystem::path(given));
                if (!resolved.ok()) {
                    result.error = "--editor: " + resolved.error;
                    return result;
                }
                result.options.editorMap = resolved.path;
                continue;
            }
            if (arg == "--editor-show") {
                if (!hasValue || args[i + 1].empty()) {
                    result.error = "--editor-show needs a list such as tab=height,size=3,at=40:40";
                    return result;
                }
                result.error = parseEditorShow(args[++i], result.options.editorShow.emplace());
                if (!result.ok()) {
                    return result;
                }
                continue;
            }
            if (arg == "--scenario") {
                if (!hasValue || args[i + 1].empty()) {
                    result.error = "--scenario needs the path of a scenario file";
                    return result;
                }
                result.options.scenarioPath = std::filesystem::path(args[++i]);
                result.options.startMatch = true;
                continue;
            }
            if (arg == "--smooth-units") {
                result.options.smoothUnits = true;
                continue;
            }
            if (arg == "--dynamic-fog") {
                result.options.dynamicFog = true;
                continue;
            }
            if (arg == "--unlock-campaigns") {
                result.options.unlockCampaigns = true;
                continue;
            }
            if (arg == "--dev" || arg == "--player") {
                result.options.playerMode = arg == "--player";
                continue;
            }
            if (arg == "--gizmo") {
                result.options.gizmo = true;
                continue;
            }
            if (constexpr std::string_view kGizmoWithLayers = "--gizmo="; arg.starts_with(kGizmoWithLayers)) {
                result.options.gizmo = true;
                result.error =
                    parseGizmoLayers(arg.substr(kGizmoWithLayers.size()), result.options.gizmoLayers);
                if (!result.ok()) {
                    return result;
                }
                continue;
            }
            if (arg == "--lang") {
                if (!hasValue || args[i + 1].empty()) {
                    result.error = "--lang needs a language code of the KaM Remake's locales.txt";
                    return result;
                }
                result.options.language = std::string(args[++i]);
                result.options.languageGiven = true;
                continue;
            }
            if (arg == "--hand") {
                const auto hand = hasValue ? parseUnsigned(args[++i]) : std::nullopt;
                if (!hand || *hand >= content::kMaxPlayers) {
                    result.error =
                        "--hand needs a hand number in 0.." + std::to_string(content::kMaxPlayers - 1);
                    result.error += gotSuffix(hasValue, args[i]);
                    return result;
                }
                result.options.hand = static_cast<std::uint8_t>(*hand);
                continue;
            }
            result.error = "unknown argument '" + std::string(arg) + "'";
            return result;
        }
        if (!result.options.screenshotPath.empty() && !result.options.maxFrames) {
            result.error = "--screenshot needs --frames: it writes the last of those frames";
            return result;
        }
        if (result.options.editorShow && !result.options.editorMap) {
            result.error = "--editor-show needs --editor";
            return result;
        }
        if (result.options.editorMap) {
            const char* excluded = !result.options.mapPath.empty()        ? "--map"
                                   : mapSeedGiven                         ? "--map-seed"
                                   : !result.options.scenarioPath.empty() ? "--scenario"
                                                                          : nullptr;
            if (excluded != nullptr) {
                result.error = std::string("--editor and ") + excluded +
                               " exclude each other: one opens the editor, the other starts a match";
            } else if (mapSizeGiven && !result.options.editorMap->empty()) {
                result.error = "--map-size goes with --editor new only: a map file brings its own size";
            }
            result.options.startMatch = false; // --map-size sizes the new map here
        } else if (!result.options.scenarioPath.empty()) {
            const char* excluded = !result.options.mapPath.empty() ? "--map"
                                   : mapSeedGiven                  ? "--map-seed"
                                   : mapSizeGiven                  ? "--map-size"
                                                                   : nullptr;
            if (excluded != nullptr) {
                result.error = std::string("--scenario and ") + excluded +
                               " exclude each other: a scenario brings its own world";
            }
        } else if (mapSeedGiven && !result.options.mapPath.empty()) {
            result.error =
                "--map-seed and --map exclude each other: the map seed only shapes a generated map";
        } else if (mapSizeGiven && !result.options.mapPath.empty()) {
            result.error =
                "--map-size and --map exclude each other: the map size only shapes a generated map";
        }
        return result;
    }

}
