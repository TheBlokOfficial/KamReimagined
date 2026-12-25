#include "town_layout.hpp"
#include "work.hpp"

#include <kr/content/kr_map.hpp>
#include <kr/core/isqrt.hpp>
#include <kr/core/logger.hpp>
#include <kr/mapdoc/display_world.hpp>
#include <kr/mapdoc/validate.hpp>

#include <algorithm>

namespace kr::mapgen {

    namespace {

        using detail::Context;

        pencil::Plan drawPlan(const GeneratorSettings& settings, const Context& context) {
            // Neighbouring seeds must not share their retries.
            const std::uint64_t seed =
                settings.seed ^ (static_cast<std::uint64_t>(context.attempt) * 0x9E3779B97F4A7C15U);
            const auto& [stone, coal, iron, gold] = context.numbers.deposits;
            return pencil::composePlan({.seed = seed,
                                        .width = context.size,
                                        .height = context.size,
                                        .players = settings.players,
                                        .teams = settings.teams},
                                       {.coalTiles = coal.tiles, .stoneTiles = stone.tiles});
        }

        // Whether the plan has a town, gold, coal and stone for every player, and iron for all or none.
        bool complete(const pencil::Plan& plan, std::int32_t players) {
            if (std::ssize(plan.towns) != players) {
                return false;
            }
            const auto holders = [&](pencil::DepositKind kind) {
                std::int32_t held = 0;
                for (std::int32_t p = 0; p < players; ++p) {
                    held += std::ranges::any_of(plan.deposits,
                                                [&](const pencil::Deposit& deposit) {
                                                    return deposit.kind == kind && deposit.player == p;
                                                })
                                ? 1
                                : 0;
                }
                return held;
            };
            const std::int32_t iron = holders(pencil::DepositKind::Iron);
            return holders(pencil::DepositKind::Gold) == players &&
                   holders(pencil::DepositKind::Coal) == players &&
                   holders(pencil::DepositKind::Stone) == players && (iron == 0 || iron == players);
        }

        // What the game's own checks say against the map; players who own nothing are meant to.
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
                if (problem.kind != mapdoc::ProblemKind::NothingOwned) {
                    failures.push_back("map check " + std::to_string(static_cast<int>(problem.kind)));
                }
            }
        }

    }

    std::int32_t recommendedEdge(std::int32_t players, const GeneratorNumbers& numbers) {
        const auto root = static_cast<std::int32_t>(
            core::isqrt(static_cast<std::uint64_t>(std::max(players, 0)) * 1'000'000 / 8));
        return std::clamp(numbers.recommendedEdgeAt8 * root / 1000, numbers.minEdge, numbers.maxEdge);
    }

    std::int32_t smallestEdge(std::int32_t players, const GeneratorNumbers& numbers) {
        const std::int32_t tiles = pencil::kTilesPerPlayer * std::max(players, 0);
        auto edge = static_cast<std::int32_t>(core::isqrt(static_cast<std::uint64_t>(tiles)));
        edge += edge * edge < tiles ? 1 : 0;
        return std::clamp(edge, numbers.minEdge, numbers.maxEdge);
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
        Context context{.rules = rules,
                        .numbers = numbers,
                        .seed = settings.seed,
                        .size = size,
                        .players = settings.players,
                        .teams = settings.teams == 0 ? settings.players : settings.teams};
        detail::Content best;
        detail::Masks bestMasks;
        detail::Layout bestLayout;
        for (std::int32_t attempt = 0; attempt < numbers.maps; ++attempt) {
            context.attempt = attempt;
            pencil::Plan plan = drawPlan(settings, context);
            if (!complete(plan, context.players)) {
                if (result.report.mapsBuilt == 0) {
                    result.report.failures = plan.failures;
                }
                // The size is too small for the players, whatever the seed.
                if (!plan.failures.empty() && plan.failures.front().starts_with("refused")) {
                    return result;
                }
                continue;
            }
            detail::Layout layout = detail::layoutOf(context, plan);
            detail::Masks masks;
            detail::rasterise(context, plan, layout, masks);
            detail::Content content;
            detail::buildHomes(context, layout, masks, content);
            detail::buildGround(context, layout, masks, content);
            detail::shapeWater(context, content);
            detail::paveCrossings(context, layout, content);
            detail::separateKinds(context, masks, content);
            detail::settleShores(context, masks, content);
            detail::buildGroves(context, layout, masks, content);
            Report report{.size = size, .teams = context.teams, .attempt = attempt};
            report.failures = detail::accept(context, layout, content, report);
            const std::int32_t built = result.report.mapsBuilt + 1;
            if (built == 1 || report.failures.size() < result.report.failures.size()) {
                report.planFailures = plan.failures;
                result.report = std::move(report);
                result.plan = std::move(plan);
                bestLayout = std::move(layout);
                best = std::move(content);
                bestMasks = std::move(masks);
            }
            result.report.mapsBuilt = built;
            if (result.report.failures.empty()) {
                break;
            }
        }
        if (result.report.mapsBuilt == 0) {
            if (result.report.failures.empty()) {
                result.report.failures.emplace_back("no plan with deposits for every player");
            }
            return result;
        }
        // Only on the chosen map, after it is judged, so that scenery never decides which map is taken. Its
        // draws hang on the seed alone.
        context.attempt = 0;
        result.report.smallObjects = detail::placeScenery(context, bestLayout, bestMasks, best);
        result.map = detail::toDocument(context, bestLayout, best);
        result.strips = std::move(bestLayout.strips);
        checkDocument(*result.map, rules, result.report.failures);
        result.accepted = result.report.failures.empty();
        return result;
    }

}
