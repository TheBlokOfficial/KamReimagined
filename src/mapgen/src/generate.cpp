#include "grove.hpp"
#include "meadow.hpp"
#include "start_place.hpp"

#include <kr/content/kr_map.hpp>
#include <kr/core/isqrt.hpp>
#include <kr/core/logger.hpp>
#include <kr/mapdoc/display_world.hpp>
#include <kr/mapdoc/editor_document.hpp>
#include <kr/mapdoc/validate.hpp>
#include <kr/mapgen/generate.hpp>
#include <kr/sim/rng_domain.hpp>

#include <algorithm>
#include <array>
#include <functional>
#include <string_view>

namespace kr::mapgen {

    namespace {

        // Spaced evenly clockwise round a square inside the map, so that players of one team, who have
        // consecutive numbers, start next to each other.
        sim::TilePos startOf(std::int32_t player, std::int32_t players, std::int32_t size) {
            const std::int32_t margin = size / 6;
            const std::int32_t side = size - 2 * margin;
            const std::int32_t at = player * 4 * side / players;
            const std::int32_t along = at % side;
            switch (at / side) {
            case 0:
                return {margin + along, margin};
            case 1:
                return {margin + side, margin + along};
            case 2:
                return {margin + side - along, margin + side};
            default:
                return {margin, margin + side - along};
            }
        }

        // Each element draws from the map generator's domain with a number of its own as the nonce, so
        // that adding one changes no draw of another.
        enum class Element : std::uint32_t { Meadow = 1, StartPlace = 2, Grove = 3 };

        struct ElementEntry {
            std::string_view name; // for GeneratorSettings::without
            Element number;
            std::function<void(const ElementInput&, mapdoc::Stroke&, std::vector<std::string>&)> lay;
        };

        ElementInput inputOf(Element element, const GeneratorSettings& settings, std::int32_t size,
                             std::span<const sim::TilePos> starts, const GeneratorRules& rules) {
            return {.size = size,
                    .starts = starts,
                    .numbers = rules.numbers,
                    .random = {.seed = settings.seed,
                               .domain = static_cast<std::uint16_t>(sim::RngDomain::MapGen),
                               .nonce = static_cast<std::uint32_t>(element)}};
        }

        // The elements in the order they are laid. `calm` is borrowed.
        std::array<ElementEntry, 3> elementsOf(const std::vector<std::uint8_t>& calm) {
            return {{{"meadow", Element::Meadow,
                      [](const ElementInput& in, mapdoc::Stroke& map, std::vector<std::string>&) {
                          layMeadow(in, map);
                      }},
                     {"start", Element::StartPlace,
                      [](const ElementInput& in, mapdoc::Stroke& map, std::vector<std::string>&) {
                          layStartPlace(in, map);
                      }},
                     {"grove", Element::Grove,
                      [&calm](const ElementInput& in, mapdoc::Stroke& map,
                              std::vector<std::string>& failures) { layGrove(in, calm, map, failures); }}}};
        }

        content::MapDocument buildMap(const GeneratorSettings& settings, std::int32_t size,
                                      std::span<const sim::TilePos> starts, const GeneratorRules& rules,
                                      const std::vector<std::uint8_t>& calm,
                                      std::vector<std::string>& failures) {
            const mapdoc::EditRules editRules{.sim = rules.sim, .import = rules.import};
            mapdoc::EditorDocument flat = mapdoc::EditorDocument::flat(size, size, editRules);
            mapdoc::Stroke& stroke = flat.beginStroke();
            for (std::int32_t p = 1; p < settings.players; ++p) {
                (void)stroke.addPlayer();
            }
            const bool teamed = settings.teams != 0 && settings.teams < settings.players;
            for (std::int32_t p = 0; p < settings.players; ++p) {
                const auto player = static_cast<std::uint8_t>(p);
                mapdoc::PlayerSettings wanted = flat.player(player);
                wanted.human = true;
                wanted.ai = true;
                wanted.team =
                    static_cast<std::uint8_t>(teamed ? p * settings.teams / settings.players + 1 : 0);
                wanted.start = starts[static_cast<std::size_t>(p)];
                (void)stroke.setPlayer(player, wanted);
            }
            for (const ElementEntry& element : elementsOf(calm)) {
                if (std::ranges::find(settings.without, element.name) == settings.without.end()) {
                    element.lay(inputOf(element.number, settings, size, starts, rules), stroke, failures);
                }
            }
            flat.endStroke();
            content::MapDocument document = flat.data();
            document.meta.fog = content::MapFog{};
            document.meta.title = "Generated " + std::to_string(settings.seed);
            return document;
        }

        // What the game's own checks say against the map.
        void checkDocument(const content::MapDocument& document, const GeneratorRules& rules,
                           std::vector<std::string>& failures) {
            const content::KrMapRules mapRules{.tiles = rules.import.tileDefinitions,
                                               .houses = rules.sim.houseTypes,
                                               .units = rules.sim.unitDefinitions.types,
                                               .wares = rules.sim.wares,
                                               .fieldStages = rules.sim.fieldStages,
                                               .playerColors = rules.import.playerColors};
            for (const content::MapIssue& issue : content::validateMap(document, mapRules)) {
                failures.push_back(issue.where + ": " + issue.message);
            }
            core::Logger log(core::LogLevel::Error, {});
            const mapdoc::DisplayWorld display(document, rules.sim, log);
            for (const mapdoc::Problem& problem : mapdoc::checkMap(document, display.world())) {
                failures.push_back("map check " + std::to_string(static_cast<int>(problem.kind)));
            }
        }

    }

    std::int32_t recommendedEdge(std::int32_t players, const GeneratorNumbers& numbers) {
        const auto root = static_cast<std::int32_t>(
            core::isqrt(static_cast<std::uint64_t>(std::max(players, 0)) * 1'000'000 / 8));
        return std::clamp(numbers.recommendedEdgeAt8 * root / 1000, numbers.minEdge, numbers.maxEdge);
    }

    std::int32_t smallestEdge(std::int32_t players, const GeneratorNumbers& numbers) {
        const std::int64_t tiles = std::int64_t{numbers.tilesPerPlayer} * std::max(players, 0);
        auto edge = static_cast<std::int64_t>(core::isqrt(static_cast<std::uint64_t>(tiles)));
        edge += edge * edge < tiles ? 1 : 0;
        return static_cast<std::int32_t>(std::clamp<std::int64_t>(edge, numbers.minEdge, numbers.maxEdge));
    }

    GenerateResult generate(const GeneratorSettings& settings, const GeneratorRules& rules) {
        GenerateResult result;
        const GeneratorNumbers& numbers = rules.numbers;
        const std::int32_t size =
            settings.size == 0 ? recommendedEdge(settings.players, numbers) : settings.size;
        if (settings.players < kMinPlayers || settings.players > kMaxPlayers || settings.teams == 1 ||
            settings.teams < 0 || settings.teams > settings.players || size < numbers.minEdge ||
            size > numbers.maxEdge) {
            result.report.failures.emplace_back("settings out of range");
            return result;
        }
        const std::vector<std::uint8_t> noCalm; // only the names are read here
        const auto elements = elementsOf(noCalm);
        for (const std::string& name : settings.without) {
            if (std::ranges::find(elements, name, &ElementEntry::name) == elements.end()) {
                result.report.failures.push_back("unknown element: " + name);
            }
        }
        if (!result.report.failures.empty()) {
            return result;
        }
        std::vector<sim::TilePos> starts;
        for (std::int32_t p = 0; p < settings.players; ++p) {
            starts.push_back(startOf(p, settings.players, size));
        }
        result.calm = meadowCalm(inputOf(Element::Meadow, settings, size, starts, rules));
        result.map = buildMap(settings, size, starts, rules, result.calm, result.report.failures);
        result.report.size = size;
        checkDocument(*result.map, rules, result.report.failures);
        result.accepted = result.report.failures.empty();
        return result;
    }

}
