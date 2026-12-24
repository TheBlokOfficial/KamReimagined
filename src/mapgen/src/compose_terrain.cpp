#include "work.hpp"

#include <kr/mapgen/compose.hpp>

#include <algorithm>
#include <optional>

namespace kr::mapgen::compose {

    namespace {

        using detail::at;
        using detail::cell;
        using sim::TerrainKind;

        std::uint8_t kindByte(TerrainKind kind) {
            return static_cast<std::uint8_t>(kind);
        }

        // What the terrain stages read of a plan: the starts, the crossings as openings of short borders,
        // hills and woods, and the rock that climbs inwards.
        Plan planOf(const Layout& layout, const Covers& covers, const detail::Context& context) {
            Plan plan;
            plan.size = context.size;
            plan.homes = layout.homes;
            plan.regions.push_back({.kind = RegionKind::Field});
            plan.regionOf.assign(covers.values.size(), 0);
            const core::ValueNoise hills = context.noise(detail::Pass::Sketch, 0, 28);
            plan.sketch.width = plan.sketch.height = context.size;
            plan.sketch.stone.assign(covers.values.size(), 60);
            plan.sketch.element.material = Material::Rock;
            for (std::int32_t y = 0; y < covers.side; ++y) {
                for (std::int32_t x = 0; x < covers.side; ++x) {
                    const Cover here = covers.at(x, y);
                    plan.sketch.element.area.push_back(isRock(here) ? 1 : 0);
                    // Bare ground is rougher country than the meadow.
                    const std::int32_t rough = here == Cover::Wood ? 235
                                               : here == Cover::Earth
                                                   ? 165
                                                   : hills.sample(x, y).toInt() * 120 / 255;
                    plan.sketch.rough.push_back(static_cast<std::uint8_t>(rough));
                }
            }
            for (const Cut& cut : layout.cuts) {
                const Mass& mass = layout.masses[at(cut.mass)];
                if (mass.material != Material::Water) {
                    continue;
                }
                Border border;
                Opening opening{.centre = cut.centre, .width = cut.width, .river = true};
                std::int32_t nearest = context.size * kSub;
                for (std::size_t i = 0; i + 1 < mass.spine.size(); ++i) {
                    const Point a = mass.spine[i];
                    const Point b = mass.spine[i + 1];
                    const std::int32_t steps = std::max(detail::length(b.x - a.x, b.y - a.y) / kSub, 1);
                    for (std::int32_t k = 0; k < steps; ++k) {
                        const Point p{(a.x + (b.x - a.x) * k / steps) / kSub * kSub,
                                      (a.y + (b.y - a.y) * k / steps) / kSub * kSub};
                        const std::int32_t away = detail::length(p.x - cut.centre.x, p.y - cut.centre.y);
                        if (away > 13 * kSub) {
                            continue;
                        }
                        if (away < nearest) {
                            nearest = away;
                            opening.index = border.path.size();
                        }
                        border.path.push_back(p);
                    }
                }
                border.openings.push_back(opening);
                plan.borders.push_back(std::move(border));
            }
            return plan;
        }

        // Calls `visit(x, y)` for the lowest ore vertex of every column of the foot.
        template <typename Visit>
        void alongFoot(const Covers& covers, const MineFoot& foot, const Visit& visit) {
            const Cover ore = foot.metal == Metal::Iron ? Cover::IronOre : Cover::GoldOre;
            const std::int32_t cx = foot.centre.x / kSub;
            const std::int32_t cy = foot.centre.y / kSub;
            for (std::int32_t y = std::max(cy - 13, 1); y <= std::min(cy + 13, covers.side - 5); ++y) {
                for (std::int32_t x = std::max(cx - 9, 0); x <= std::min(cx + 9, covers.side - 1); ++x) {
                    if (covers.at(x, y) == ore && !isRock(covers.at(x, y + 1))) {
                        visit(x, y);
                    }
                }
            }
        }

        detail::Masks masksOf(const Layout& layout, const Covers& covers) {
            detail::Masks masks;
            masks.barrier = masks.keepOpen = masks.stamped = masks.bare = VertexMask(covers.side);
            for (std::size_t i = 0; i < covers.values.size(); ++i) {
                const Cover here = covers.values[i];
                if (here == Cover::Water || here == Cover::Ford) {
                    masks.barrier.values[i] = detail::kWater;
                } else if (isRock(here)) {
                    masks.barrier.values[i] = detail::kRock;
                    masks.stamped.values[i] = detail::kBlocking;
                } else if (here == Cover::Stone) {
                    masks.stamped.values[i] = detail::kBlocking;
                } else if (here == Cover::Coal) {
                    masks.stamped.values[i] = detail::kWalked;
                    masks.bare.values[i] = 1;
                }
            }
            for (const Point& home : layout.homes) {
                stampSegment(masks.keepOpen, home, home, 11 * kSub, 1);
            }
            for (const MineFoot& foot : layout.feet) {
                alongFoot(covers, foot, [&](std::int32_t x, std::int32_t y) {
                    for (std::int32_t row = y + 1; row <= y + 4; ++row) {
                        masks.keepOpen.at(x, row) = 1;
                    }
                });
            }
            return masks;
        }

        std::optional<data::DepositResource> resourceOf(Cover here) {
            switch (here) {
            case Cover::Coal:
                return data::DepositResource::Coal;
            case Cover::Stone:
                return data::DepositResource::Stone;
            case Cover::IronOre:
                return data::DepositResource::Iron;
            case Cover::GoldOre:
                return data::DepositResource::Gold;
            default:
                return std::nullopt;
            }
        }

        // The kinds of the covers over the finished relief, and the deposits.
        void layCovers(const Layout& layout, const Covers& covers, const detail::Context& context,
                       const detail::Masks& masks, detail::Content& content) {
            for (const MineFoot& foot : layout.feet) {
                const std::uint8_t level =
                    content.under[cell(covers.side, foot.centre.x / kSub, foot.centre.y / kSub)];
                alongFoot(covers, foot, [&](std::int32_t x, std::int32_t y) {
                    for (std::int32_t row = y - 1; row <= y + 3; ++row) {
                        const std::size_t i = cell(covers.side, x, row);
                        if (masks.barrier.values[i] != detail::kWater) {
                            content.under[i] = content.height[i] = level;
                            content.pinned[i] = 1;
                        }
                    }
                });
            }
            for (std::size_t i = 0; i < covers.values.size(); ++i) {
                const Cover here = covers.values[i];
                if (masks.barrier.values[i] == detail::kWater) {
                    content.kind[i] = content.ground[i] = kindByte(TerrainKind::Water);
                    content.height[i] = content.under[i] =
                        static_cast<std::uint8_t>(std::max(content.under[i] - detail::kShoreStep, 0));
                } else if (masks.barrier.values[i] == detail::kRock) {
                    content.kind[i] = kindByte(here == Cover::IronRock   ? TerrainKind::IronMount
                                               : here == Cover::GoldRock ? TerrainKind::GoldMount
                                               : here == Cover::IronOre  ? TerrainKind::Iron
                                                                         : TerrainKind::Gold);
                } else if (here == Cover::Stone) {
                    content.kind[i] = kindByte(TerrainKind::Stone);
                } else if (here == Cover::Wood) {
                    content.kind[i] = content.ground[i] = kindByte(TerrainKind::GrassDirt);
                } else if (here == Cover::Earth || here == Cover::Coal) {
                    content.kind[i] = content.ground[i] = kindByte(TerrainKind::Dirt);
                }
            }
            core::RandomStream random = context.random(detail::Pass::Compose, 1000);
            std::vector<std::uint8_t> coal(covers.values.size(), 0); // coal tiles round each vertex
            for (std::int32_t y = 0; y < context.size; ++y) {
                for (std::int32_t x = 0; x < context.size; ++x) {
                    const Cover here = covers.at(x, y);
                    const auto resource = resourceOf(here);
                    if (!resource || covers.at(x + 1, y) != here || covers.at(x, y + 1) != here ||
                        covers.at(x + 1, y + 1) != here) {
                        continue;
                    }
                    const bool poor = here == Cover::Coal && random.below(3) == 0;
                    content.deposit[cell(context.size, x, y)] = sim::encodeDeposit(
                        {*resource, static_cast<std::uint8_t>(poor ? random.between(1, 3) : 4), false});
                    if (here == Cover::Coal) {
                        for (const std::size_t i :
                             {cell(covers.side, x, y), cell(covers.side, x + 1, y),
                              cell(covers.side, x, y + 1), cell(covers.side, x + 1, y + 1)}) {
                            ++coal[i];
                        }
                    }
                }
            }
            for (std::size_t i = 0; i < coal.size(); ++i) {
                if (coal[i] == 4) {
                    content.kind[i] = kindByte(TerrainKind::Coal);
                }
            }
        }

    }

    content::MapDocument buildMap(const Layout& layout, const Covers& covers, const GeneratorRules& rules) {
        const Settings& settings = layout.settings;
        const detail::Context context{.rules = rules,
                                      .numbers = rules.numbers,
                                      .seed = settings.seed,
                                      .size = covers.side - 1,
                                      .players = settings.players,
                                      .teams = settings.teams == 0 ? settings.players : settings.teams};
        Plan plan = planOf(layout, covers, context);
        detail::Masks masks = masksOf(layout, covers);
        detail::layCrossings(context, plan, masks);
        detail::Content content;
        detail::buildRelief(context, plan, masks, content);
        detail::limitSlopes(context, content);
        content.turn.assign(content.deposit.size(), 0);
        layCovers(layout, covers, context, masks, content);
        detail::limitSlopes(context, content);
        detail::shapeWater(context, content);
        detail::paveCrossings(context, plan, content);
        detail::separateKinds(context, masks, content);
        detail::buildGroves(context, plan, masks, content);
        return detail::toDocument(context, plan, content);
    }

}
