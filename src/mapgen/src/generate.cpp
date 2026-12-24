#include "work.hpp"

#include <kr/content/kr_map.hpp>
#include <kr/core/isqrt.hpp>
#include <kr/core/logger.hpp>
#include <kr/mapdoc/display_world.hpp>
#include <kr/mapdoc/validate.hpp>
#include <kr/mapgen/sketch.hpp>

#include <algorithm>

namespace kr::mapgen {

    namespace {

        using detail::Context;
        using detail::Pass;

        Character drawCharacter(const Context& context) {
            // The first attempts share one draw, so that a demanding character does not quietly vanish.
            Context drawn = context;
            drawn.candidate = 0;
            if (context.attempt < context.numbers.keepCharacter) {
                drawn.attempt = 0;
            }
            core::RandomStream random = drawn.random(Pass::Character, 0);
            const auto value = [&](Range range) { return random.between(range.low, range.high); };
            const GeneratorNumbers& numbers = context.numbers;
            Character character;
            character.openness = value(numbers.openness);
            character.wetness = value(numbers.wetness);
            character.ruggedness = value(numbers.ruggedness);
            character.unevenness = value(numbers.unevenness);
            character.middle = value(numbers.middle);
            return character;
        }

        Plan drawPlan(Context& context) {
            Plan plan;
            plan.size = context.size;
            context.candidate = 0;
            plan.character = drawCharacter(context);
            plan.sketch = drawSketch(context.seed, context.nonce(), context.size, context.size);
            // The kind of the main feature lasts as long as the character, for the same reason; on each
            // retry it takes less ground.
            const std::int32_t kept = context.attempt < context.numbers.keepCharacter ? 0 : context.attempt;
            const Range wet = context.numbers.wetness;
            drawElement(plan.sketch, context.seed, static_cast<std::uint32_t>(kept * 256), context.nonce(),
                        context.players,
                        (plan.character.wetness - wet.low) * 1000 / std::max(wet.high - wet.low, 1),
                        100 - 12 * context.attempt);
            std::int32_t widest = -1;
            std::int32_t chosen = 0;
            for (std::int32_t candidate = 0; candidate < context.numbers.candidates; ++candidate) {
                context.candidate = candidate;
                std::int32_t spacing = 0;
                const bool fits = detail::layoutHomes(context, plan, spacing);
                if (spacing > widest) {
                    widest = spacing;
                    chosen = candidate;
                }
                if (fits) {
                    chosen = candidate;
                    break;
                }
            }
            context.candidate = chosen;
            std::int32_t spacing = 0;
            (void)detail::layoutHomes(context, plan, spacing);
            settleTowns(plan.sketch, plan.homes);
            // The nonce without the candidate, as for the places themselves.
            blendSketch(plan.sketch, context.seed, static_cast<std::uint32_t>(context.attempt * 256));
            detail::partition(context, plan);
            detail::closeBorders(context, plan);
            return plan;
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
        for (std::int32_t attempt = 0; attempt < numbers.maps; ++attempt) {
            context.attempt = attempt;
            Plan plan = drawPlan(context);
            detail::Masks masks;
            detail::rasterise(context, plan, masks);
            detail::stampElement(plan.sketch, masks);
            detail::Content content;
            detail::buildHomes(context, plan, masks, content);
            detail::routeWays(context, plan, masks);
            detail::buildGround(context, plan, masks, content);
            detail::shapeWater(context, content);
            detail::paveCrossings(context, plan, content);
            detail::separateKinds(context, masks, content);
            detail::settleShores(context, masks, content);
            detail::buildGroves(context, plan, masks, content);
            Report report{.size = size, .teams = context.teams, .attempt = attempt};
            report.failures = detail::accept(context, plan, content, report);
            if (attempt == 0 || report.failures.size() < result.report.failures.size()) {
                result.report = std::move(report);
                result.plan = std::move(plan);
                best = std::move(content);
                bestMasks = std::move(masks);
            }
            result.report.mapsBuilt = attempt + 1;
            if (result.report.failures.empty()) {
                break;
            }
        }
        // Only on the chosen map, after it is judged, so that scenery never decides which map is taken. Its
        // draws hang on the seed alone.
        context.attempt = 0;
        context.candidate = 0;
        result.report.smallObjects = detail::placeScenery(context, result.plan, bestMasks, best);
        result.map = detail::toDocument(context, result.plan, best);
        checkDocument(*result.map, rules, result.report.failures);
        result.accepted = result.report.failures.empty();
        return result;
    }

}
