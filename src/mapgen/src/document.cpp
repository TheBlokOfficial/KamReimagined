#include "town_layout.hpp"
#include "work.hpp"

#include <kr/data/saved_terrain_look.hpp>
#include <kr/mapdoc/editor_document.hpp>

#include <algorithm>

namespace kr::mapgen::detail {

    content::MapDocument toDocument(const Context& context, const Layout& layout, const Content& content) {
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
                if (content.turn[i] != 0) {
                    stroke.setStyle(
                        x, y, data::makeTileStyle(static_cast<std::uint8_t>(content.turn[i] - 1), true));
                }
            }
        }
        // Water drifts the way its tile is turned: down the course on a river, one turn for still water.
        const VertexMask turns = flowTurns(context, layout);
        for (std::int32_t y = 0; y < size; ++y) {
            for (std::int32_t x = 0; x < size; ++x) {
                // A turn would spin a bridge piece.
                const std::uint16_t own = content.looks[cell(size, x, y)].baseTile;
                if (own != data::kNoSavedLook) {
                    continue;
                }
                for (const auto [vx, vy] :
                     {std::pair{x, y}, std::pair{x + 1, y}, std::pair{x, y + 1}, std::pair{x + 1, y + 1}}) {
                    if (content.kind[cell(side, vx, vy)] ==
                        static_cast<std::uint8_t>(sim::TerrainKind::Water)) {
                        const std::uint8_t turn = turns.at(vx, vy);
                        stroke.setStyle(
                            x, y,
                            data::makeTileStyle(static_cast<std::uint8_t>(turn == 0 ? 0 : turn - 1), true));
                        break;
                    }
                }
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
            settings.start = sim::TilePos{layout.homes[at(p)].x / kSub, layout.homes[at(p)].y / kSub};
            (void)stroke.setPlayer(player, settings);
        }
        (void)stroke.takeChange(); // empties the terrain's write journals before the copy
        content::MapDocument document = flat.data();
        // A saved look is drawn only beside the vertex kinds it was made over, so both go in together.
        if (std::ranges::any_of(content.looks, [](const data::TileLook& look) {
                return look.baseTile != data::kNoSavedLook;
            })) {
            sim::Terrain& terrain = document.map.terrain;
            document.map.look.looks = content.looks;
            document.map.look.kindSnapshot.assign(terrain.kinds().begin(), terrain.kinds().end());
            for (std::int32_t y = 0; y < size; ++y) {
                for (std::int32_t x = 0; x < size; ++x) {
                    terrain.setTileBase(x, y,
                                        tileBaseOf(context.rules.import, content.looks[cell(size, x, y)]));
                }
            }
        }
        document.meta.fog = content::MapFog{};
        document.meta.title = "Generated " + std::to_string(context.seed);
        return document;
    }

}
