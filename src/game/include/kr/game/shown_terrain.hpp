#pragma once

#include <kr/data/saved_terrain_look.hpp>
#include <kr/mapdoc/stroke.hpp>
#include <kr/sim/terrain.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
#include <cstdint>
#include <span>
#include <vector>

namespace kr::game {

    // What a view of a map leaves out or changes.
    struct ViewOptions {
        bool flat = false;          // every vertex at height 0
        bool hideMountains = false; // the ground under rock and ore is shown, without their deposits
        bool hideObjects = false;   // no trees, bushes, stones or other map objects; fields keep theirs

        friend bool operator==(const ViewOptions&, const ViewOptions&) = default;
    };

    // A map as it is looked at. A view only: the terrain itself is never changed. Whatever puts something on
    // screen or finds it under the pointer takes the shown view, so picture and pointer agree; whatever edits
    // the map or tells what is on it takes the terrain's.
    //
    // With something hidden this holds its own copy of the arrays it changes, which the owner keeps up to
    // date: rebuild() after set() and for another map, follow() after every change of the terrain.
    class ShownTerrain {
    public:
        void set(const ViewOptions& options) noexcept { m_options = options; }
        [[nodiscard]] const ViewOptions& options() const noexcept { return m_options; }

        // `fields` are those lying on `terrain`.
        void rebuild(const sim::Terrain& terrain, std::span<const sim::FieldEntry> fields) {
            const auto vertices = static_cast<std::size_t>(terrain.vertexWidth()) *
                                  static_cast<std::size_t>(terrain.vertexHeight());
            const auto tiles =
                static_cast<std::size_t>(terrain.width()) * static_cast<std::size_t>(terrain.height());
            m_heights.assign(m_options.hideMountains ? vertices : 0, 0);
            m_kinds.assign(m_options.hideMountains ? vertices : 0, 0);
            m_deposits.assign(m_options.hideMountains ? tiles : 0, sim::kDepositNone);
            m_bare.assign(m_options.hideMountains ? tiles : 0, 0);
            m_objects.assign(m_options.hideObjects ? tiles : 0, sim::Terrain::kNoObject);
            follow(terrain, fields, {0, 0, terrain.vertexWidth(), terrain.vertexHeight()});
        }

        // Brings the copies up to `terrain` after writes to the vertices of `rect`, half open, and to the
        // tiles around them. Precondition: rebuild() was called for a terrain of this size.
        void follow(const sim::Terrain& terrain, std::span<const sim::FieldEntry> fields,
                    const sim::VertexRect& rect) {
            const std::int32_t x0 = std::max(rect.x0, 0);
            const std::int32_t y0 = std::max(rect.y0, 0);
            const std::int32_t x1 = std::min(rect.x1, terrain.vertexWidth());
            const std::int32_t y1 = std::min(rect.y1, terrain.vertexHeight());
            const sim::TerrainView view = terrain.view();
            const auto rock = [&view](std::size_t vertex) {
                return mapdoc::isMountainKind(static_cast<sim::TerrainKind>(view.kinds[vertex]));
            };
            if (m_options.hideMountains) {
                for (std::int32_t y = y0; y < y1; ++y) {
                    for (std::int32_t x = x0; x < x1; ++x) {
                        const std::size_t i = view.vertexIndex(x, y);
                        const bool hidden = rock(i);
                        m_heights[i] = hidden ? terrain.target()[i] : view.heights[i];
                        m_kinds[i] = hidden ? static_cast<std::uint8_t>(mapdoc::plainGround(
                                                  static_cast<sim::TerrainKind>(view.ground[i])))
                                            : view.kinds[i];
                    }
                }
            }
            // A vertex is a corner of the four tiles around it.
            const std::int32_t left = std::max(x0 - 1, 0);
            const std::int32_t top = std::max(y0 - 1, 0);
            const std::int32_t right = std::min(x1, view.width);
            const std::int32_t bottom = std::min(y1, view.height);
            for (std::int32_t y = top; y < bottom; ++y) {
                for (std::int32_t x = left; x < right; ++x) {
                    const std::size_t tile = view.tileIndex(x, y);
                    if (m_options.hideMountains) {
                        const std::uint8_t deposit = view.deposits[tile];
                        const auto decoded = sim::decodeDeposit(deposit);
                        // Coal lies flat on the ground: it and its picture stay.
                        const bool coal = decoded && decoded->resource == data::DepositResource::Coal;
                        const bool bare =
                            !coal &&
                            (rock(view.vertexIndex(x, y)) || rock(view.vertexIndex(x + 1, y)) ||
                             rock(view.vertexIndex(x, y + 1)) || rock(view.vertexIndex(x + 1, y + 1)));
                        m_bare[tile] = bare ? 1 : 0;
                        m_deposits[tile] = bare ? sim::kDepositNone : deposit;
                    }
                    if (m_options.hideObjects) {
                        m_objects[tile] = sim::Terrain::kNoObject;
                    }
                }
            }
            if (!m_options.hideObjects) {
                return;
            }
            // A field's crop is drawn as a map object and is part of the field.
            for (const sim::FieldEntry& field : fields) {
                const auto x = static_cast<std::int32_t>(field.tile % static_cast<std::uint32_t>(view.width));
                const auto y = static_cast<std::int32_t>(field.tile / static_cast<std::uint32_t>(view.width));
                if (x >= left && x < right && y >= top && y < bottom) {
                    m_objects[field.tile] = view.objects[field.tile];
                }
            }
        }

        // `terrain`, the one followed or one of the same size, as it is shown. The result may point into
        // this object: valid while it lives and until the next rebuild() or a call for another size.
        [[nodiscard]] sim::TerrainView shown(sim::TerrainView terrain) {
            if (m_options.hideMountains) {
                terrain.heights = m_heights;
                terrain.kinds = m_kinds;
                terrain.deposits = m_deposits;
            }
            if (m_options.hideObjects) {
                terrain.objects = m_objects;
            }
            if (m_options.flat) {
                m_level.resize(terrain.heights.size()); // only zeros are ever in it
                terrain.heights = m_level;
            }
            return terrain;
        }

        // `saved` as it is shown: the saved picture and the style of a tile whose mountain is hidden belong
        // to the rock, so the tile has neither and is drawn from the ground.
        [[nodiscard]] data::SavedTerrainLook shown(data::SavedTerrainLook saved) const {
            for (std::size_t tile = 0; tile < m_bare.size(); ++tile) {
                if (tile < saved.looks.size()) {
                    saved.looks[tile] = shownLook(tile, saved.looks[tile]);
                }
                if (tile < saved.styles.size()) {
                    saved.styles[tile] = shownStyle(tile, saved.styles[tile]);
                }
            }
            return saved;
        }

        // The same for one tile, row-major.
        [[nodiscard]] data::TileLook shownLook(std::size_t tile, const data::TileLook& saved) const {
            return isBare(tile) ? data::TileLook{.baseTile = data::kNoSavedLook} : saved;
        }
        [[nodiscard]] std::uint8_t shownStyle(std::size_t tile, std::uint8_t style) const {
            return isBare(tile) ? std::uint8_t{0} : style;
        }

    private:
        [[nodiscard]] bool isBare(std::size_t tile) const {
            return tile < m_bare.size() && m_bare[tile] != 0;
        }

        ViewOptions m_options;
        std::vector<std::uint8_t> m_level;
        std::vector<std::uint8_t> m_heights;
        std::vector<std::uint8_t> m_kinds;
        std::vector<std::uint8_t> m_deposits;
        std::vector<std::uint8_t> m_bare; // per tile, 1 where a hidden mountain takes the picture
        std::vector<std::uint8_t> m_objects;
    };

}
