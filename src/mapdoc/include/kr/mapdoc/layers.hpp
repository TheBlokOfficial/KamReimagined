#pragma once

#include <kr/content/map_document.hpp>
#include <kr/data/tile_look.hpp>
#include <kr/mapdoc/edit_rules.hpp>
#include <kr/sim/terrain.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <vector>

// The editor's layers: the landscape of a map (ground, mountains, heights, objects, deposits and tile
// pictures) as a stack that compose.hpp flattens into the document's terrain. Every channel of a layer has
// an unset state, in which the layer says nothing and what lies below shows.
namespace kr::mapdoc {

    // The cover value for "nothing lies over the ground here", which hides a mountain of a lower layer. No
    // terrain kind has this number.
    inline constexpr sim::TerrainKind kNoCover{0xFE};

    // A layer's ground or surface height at a vertex: a difference from what lies below (-255..255), or a
    // height of its own (0..255).
    struct LayerHeight {
        std::int16_t value = 0;
        bool constant = false;

        friend bool operator==(const LayerHeight&, const LayerHeight&) = default;
    };

    // A tile's saved picture, base override and mine site, together with the corner kinds they were made
    // for: top left, top right, bottom right, bottom left. They describe the tile only while its corners
    // have those kinds.
    struct TilePicture {
        std::uint8_t tileBase = sim::kTileBaseNone;
        std::uint8_t mineSite = 0;
        std::array<std::uint8_t, 4> corners{}; // sim::TerrainKind
        data::TileLook look{};                 // unused on a map without saved looks

        friend bool operator==(const TilePicture&, const TilePicture&) = default;
    };

    // What one layer says about a map of a fixed size. Vertex channels take 0 <= x <= width and
    // 0 <= y <= height, tile channels 0 <= x < width and 0 <= y < height (preconditions). No value means
    // unset. A copy is cheap: copies share their storage in blocks of kChunkEdge squared cells until one of
    // them writes there.
    class LayerContent {
    public:
        static constexpr std::int32_t kChunkEdge = 32;

        // Everything unset. Precondition: a map size sim::Terrain takes.
        LayerContent(std::int32_t width, std::int32_t height);

        [[nodiscard]] std::int32_t width() const noexcept { return m_width; }
        [[nodiscard]] std::int32_t height() const noexcept { return m_height; }

        [[nodiscard]] std::optional<sim::TerrainKind> ground(std::int32_t x, std::int32_t y) const noexcept {
            const LandChunk* chunk = landAt(x, y);
            return chunk ? kindOf(chunk->ground[cell(x, y)]) : std::nullopt;
        }
        // The kind lying over the ground, which is then the visible one: a mountain kind or coal, or, from
        // an imported map, a plain kind over another ground. kNoCover when the ground is what shows.
        [[nodiscard]] std::optional<sim::TerrainKind> cover(std::int32_t x, std::int32_t y) const noexcept {
            const LandChunk* chunk = landAt(x, y);
            return chunk ? kindOf(chunk->cover[cell(x, y)]) : std::nullopt;
        }
        [[nodiscard]] std::optional<LayerHeight> groundHeight(std::int32_t x, std::int32_t y) const noexcept {
            const LandChunk* chunk = landAt(x, y);
            return chunk ? heightOf(chunk->groundHeight[cell(x, y)]) : std::nullopt;
        }
        // The height above the ground height: a mountain's own.
        [[nodiscard]] std::optional<LayerHeight> surfaceHeight(std::int32_t x,
                                                               std::int32_t y) const noexcept {
            const LandChunk* chunk = landAt(x, y);
            return chunk ? heightOf(chunk->surfaceHeight[cell(x, y)]) : std::nullopt;
        }

        // sim::Terrain::kNoObject says that the tile is empty.
        [[nodiscard]] std::optional<std::uint8_t> object(std::int32_t x, std::int32_t y) const noexcept {
            return tileByte(x, y, kHasObject, &LandChunk::object);
        }
        // data::makeTileStyle.
        [[nodiscard]] std::optional<std::uint8_t> style(std::int32_t x, std::int32_t y) const noexcept {
            return tileByte(x, y, kHasStyle, &LandChunk::style);
        }
        // sim::kDepositNone says that the tile holds none.
        [[nodiscard]] std::optional<std::uint8_t> deposit(std::int32_t x, std::int32_t y) const noexcept {
            return tileByte(x, y, kHasDeposit, &LandChunk::deposit);
        }
        // Null when unset; valid until the next write to this content.
        [[nodiscard]] const TilePicture* picture(std::int32_t x, std::int32_t y) const noexcept {
            const PictureChunk* chunk = m_pictures[chunkIndex(x, y)].get();
            if (chunk == nullptr) {
                return nullptr;
            }
            const std::optional<TilePicture>& picture = chunk->pictures[cell(x, y)];
            return picture ? &*picture : nullptr;
        }

        // The writers change their own channel only; no value unsets it.
        void setGround(std::int32_t x, std::int32_t y, std::optional<sim::TerrainKind> kind);
        // Precondition: kNoCover or a terrain kind.
        void setCover(std::int32_t x, std::int32_t y, std::optional<sim::TerrainKind> kind);
        void setGroundHeight(std::int32_t x, std::int32_t y, std::optional<LayerHeight> height);
        void setSurfaceHeight(std::int32_t x, std::int32_t y, std::optional<LayerHeight> height);
        void setObject(std::int32_t x, std::int32_t y, std::optional<std::uint8_t> object);
        void setStyle(std::int32_t x, std::int32_t y, std::optional<std::uint8_t> style);
        void setDeposit(std::int32_t x, std::int32_t y, std::optional<std::uint8_t> deposit);
        void setPicture(std::int32_t x, std::int32_t y, const std::optional<TilePicture>& picture);

        // About how many bytes this content holds that `other`, of any size, does not share with it.
        [[nodiscard]] std::size_t bytesBeyond(const LayerContent& other) const noexcept;

    private:
        static constexpr std::size_t kChunkCells = static_cast<std::size_t>(kChunkEdge) * kChunkEdge;
        static constexpr std::uint8_t kNoKind = 0xFF;
        static constexpr std::int16_t kNoHeight = std::numeric_limits<std::int16_t>::min();
        static constexpr std::int16_t kConstantHeight = 1024; // added to a constant; above any difference
        static constexpr std::uint8_t kHasObject = 1;
        static constexpr std::uint8_t kHasStyle = 2;
        static constexpr std::uint8_t kHasDeposit = 4;

        struct LandChunk {
            LandChunk() noexcept;

            std::array<std::uint8_t, kChunkCells> ground;
            std::array<std::uint8_t, kChunkCells> cover;
            std::array<std::int16_t, kChunkCells> groundHeight;
            std::array<std::int16_t, kChunkCells> surfaceHeight;
            std::array<std::uint8_t, kChunkCells> set{}; // kHas* bits of the tile bytes
            std::array<std::uint8_t, kChunkCells> object{};
            std::array<std::uint8_t, kChunkCells> style{};
            std::array<std::uint8_t, kChunkCells> deposit{};
        };
        struct PictureChunk {
            std::array<std::optional<TilePicture>, kChunkCells> pictures{};
        };
        using TileBytes = std::array<std::uint8_t, kChunkCells> LandChunk::*;

        [[nodiscard]] static std::size_t cell(std::int32_t x, std::int32_t y) noexcept {
            return static_cast<std::size_t>(y % kChunkEdge) * kChunkEdge +
                   static_cast<std::size_t>(x % kChunkEdge);
        }
        [[nodiscard]] std::size_t chunkIndex(std::int32_t x, std::int32_t y) const noexcept {
            return static_cast<std::size_t>(y / kChunkEdge) * m_chunksAcross +
                   static_cast<std::size_t>(x / kChunkEdge);
        }
        [[nodiscard]] const LandChunk* landAt(std::int32_t x, std::int32_t y) const noexcept {
            return m_land[chunkIndex(x, y)].get();
        }
        [[nodiscard]] static std::optional<sim::TerrainKind> kindOf(std::uint8_t stored) noexcept {
            return stored == kNoKind ? std::nullopt : std::optional(static_cast<sim::TerrainKind>(stored));
        }
        [[nodiscard]] static std::optional<LayerHeight> heightOf(std::int16_t stored) noexcept {
            if (stored == kNoHeight) {
                return std::nullopt;
            }
            const bool constant = stored >= kConstantHeight;
            return LayerHeight{.value =
                                   static_cast<std::int16_t>(constant ? stored - kConstantHeight : stored),
                               .constant = constant};
        }
        [[nodiscard]] std::optional<std::uint8_t> tileByte(std::int32_t x, std::int32_t y, std::uint8_t bit,
                                                           TileBytes bytes) const noexcept {
            const LandChunk* chunk = landAt(x, y);
            if (chunk == nullptr || (chunk->set[cell(x, y)] & bit) == 0) {
                return std::nullopt;
            }
            return (chunk->*bytes)[cell(x, y)];
        }

        // The chunk of (x, y), made or copied so that only this content holds it.
        [[nodiscard]] LandChunk& writableLand(std::int32_t x, std::int32_t y);
        void setTileByte(std::int32_t x, std::int32_t y, std::uint8_t bit, TileBytes bytes,
                         std::optional<std::uint8_t> value);

        std::int32_t m_width;
        std::int32_t m_height;
        std::size_t m_chunksAcross;
        // Null where the whole block is unset. A chunk held by more than one content is never written.
        std::vector<std::shared_ptr<LandChunk>> m_land;
        std::vector<std::shared_ptr<PictureChunk>> m_pictures;
    };

    // What lies under every layer: a ground kind and a height per vertex, row-major, (width + 1) per row.
    struct LayerBase {
        std::vector<std::uint8_t> kinds; // sim::TerrainKind
        std::vector<std::uint8_t> heights;
    };

    struct Layer {
        std::string name;
        bool hidden = false; // a hidden layer is not part of the map
        bool full = false;   // holds a whole landscape, so that nothing below it shows
        LayerContent content;
    };

    // The base and the layers over it. A copy is cheap and independent: it shares the base and the layers,
    // and editLayer() copies a shared layer before it is written.
    struct LayerStack {
        std::int32_t width = 0;
        std::int32_t height = 0;
        std::shared_ptr<const LayerBase> base;            // of this size, never null
        std::vector<std::shared_ptr<const Layer>> layers; // bottom to top, each of this size

        // The layer at `index`, for writing; other copies of the stack keep theirs. Valid until the stack
        // is copied or `layers` changes. Precondition: index < layers.size().
        [[nodiscard]] Layer& editLayer(std::size_t index);
    };

    // The stack of a map that has none: a flat grass base of height 0 and one full layer holding the
    // document's landscape. Composing it gives the document's terrain back. A field's object and picture
    // stay the field's and are not taken.
    [[nodiscard]] LayerStack splitFlatMap(const content::MapDocument& document, const EditRules& rules);

}
