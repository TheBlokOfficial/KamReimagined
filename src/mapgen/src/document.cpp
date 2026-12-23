#include "work.hpp"

#include <kr/mapdoc/editor_document.hpp>

namespace kr::mapgen::detail {

    content::MapDocument toDocument(const Context& context, const Plan& plan, const Content& content) {
        const mapdoc::EditRules rules{.sim = context.rules.sim, .import = context.rules.import};
        const std::int32_t size = context.size;
        const std::int32_t side = context.side();
        mapdoc::EditorDocument flat = mapdoc::EditorDocument::flat(size, size, rules);
        mapdoc::Stroke& stroke = flat.beginStroke();
        for (std::int32_t y = 0; y < side; ++y) {
            for (std::int32_t x = 0; x < side; ++x) {
                const std::size_t i = cell(side, x, y);
                const auto kind = static_cast<sim::TerrainKind>(content.kind[i]);
                // The plain kind and the height under it first, so that a mountain keeps them.
                stroke.setHeight(x, y, sim::scaleMapHeight(content.under[i]));
                stroke.setKind(x, y, static_cast<sim::TerrainKind>(content.ground[i]));
                if (content.kind[i] != content.ground[i]) {
                    stroke.setKind(x, y, kind);
                    stroke.setHeight(x, y, sim::scaleMapHeight(content.height[i]));
                }
            }
        }
        for (std::int32_t y = 0; y < size; ++y) {
            for (std::int32_t x = 0; x < size; ++x) {
                const std::size_t i = cell(size, x, y);
                if (content.object[i] == sim::Terrain::kNoObject && content.deposit[i] == sim::kDepositNone) {
                    continue;
                }
                mapdoc::TileState state = stroke.tile(x, y);
                state.object = content.object[i];
                state.deposit = content.deposit[i];
                stroke.setTile(x, y, state);
            }
        }
        for (std::int32_t p = 0; p < context.players; ++p) {
            if (p > 0) {
                (void)stroke.addPlayer();
            }
        }
        for (std::int32_t p = 0; p < context.players; ++p) {
            const auto player = static_cast<std::uint8_t>(p);
            mapdoc::PlayerSettings settings = flat.player(player);
            settings.human = true;
            settings.ai = true;
            settings.team =
                static_cast<std::uint8_t>(context.teams < context.players ? context.teamOf(p) + 1 : 0);
            settings.start = sim::TilePos{plan.homes[at(p)].x / kSub, plan.homes[at(p)].y / kSub};
            (void)stroke.setPlayer(player, settings);
        }
        (void)stroke.takeChange(); // empties the terrain's write journals before the copy
        content::MapDocument document = flat.data();
        document.meta.fog = content::MapFog{};
        document.meta.title = "Generated " + std::to_string(context.seed);
        return document;
    }

}
