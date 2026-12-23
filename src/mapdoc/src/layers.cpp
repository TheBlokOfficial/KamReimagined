#include <kr/content/mine_sites.hpp>
#include <kr/mapdoc/layers.hpp>
#include <kr/mapdoc/stroke.hpp>

#include <algorithm>
#include <cassert>
#include <utility>

namespace kr::mapdoc {

    namespace {

        template <typename T> T& unshared(std::shared_ptr<T>& pointer) {
            if (!pointer) {
                pointer = std::make_shared<T>();
            } else if (pointer.use_count() > 1) {
                pointer = std::make_shared<T>(*pointer);
            }
            return *pointer;
        }

    }

    LayerContent::LandChunk::LandChunk() noexcept {
        ground.fill(kNoKind);
        cover.fill(kNoKind);
        groundHeight.fill(kNoHeight);
        surfaceHeight.fill(kNoHeight);
    }

    LayerContent::LayerContent(std::int32_t width, std::int32_t height)
        : m_width(width), m_height(height), m_chunksAcross(static_cast<std::size_t>(width / kChunkEdge + 1)),
          m_land(m_chunksAcross * static_cast<std::size_t>(height / kChunkEdge + 1)),
          m_pictures(m_land.size()) {
    }

    LayerContent::LandChunk& LayerContent::writableLand(std::int32_t x, std::int32_t y) {
        assert(x >= 0 && x <= m_width && y >= 0 && y <= m_height);
        return unshared(m_land[chunkIndex(x, y)]);
    }

    void LayerContent::setGround(std::int32_t x, std::int32_t y, std::optional<sim::TerrainKind> kind) {
        if (ground(x, y) != kind) {
            writableLand(x, y).ground[cell(x, y)] = kind ? static_cast<std::uint8_t>(*kind) : kNoKind;
        }
    }

    void LayerContent::setCover(std::int32_t x, std::int32_t y, std::optional<sim::TerrainKind> kind) {
        assert(!kind || *kind == kNoCover || sim::isValidTerrainKind(static_cast<std::uint8_t>(*kind)));
        if (cover(x, y) != kind) {
            writableLand(x, y).cover[cell(x, y)] = kind ? static_cast<std::uint8_t>(*kind) : kNoKind;
        }
    }

    void LayerContent::setGroundHeight(std::int32_t x, std::int32_t y, std::optional<LayerHeight> height) {
        if (groundHeight(x, y) != height) {
            writableLand(x, y).groundHeight[cell(x, y)] =
                height ? static_cast<std::int16_t>(height->value + (height->constant ? kConstantHeight : 0))
                       : kNoHeight;
        }
    }

    void LayerContent::setSurfaceHeight(std::int32_t x, std::int32_t y, std::optional<LayerHeight> height) {
        if (surfaceHeight(x, y) != height) {
            writableLand(x, y).surfaceHeight[cell(x, y)] =
                height ? static_cast<std::int16_t>(height->value + (height->constant ? kConstantHeight : 0))
                       : kNoHeight;
        }
    }

    void LayerContent::setTileByte(std::int32_t x, std::int32_t y, std::uint8_t bit, TileBytes bytes,
                                   std::optional<std::uint8_t> value) {
        if (tileByte(x, y, bit, bytes) == value) {
            return;
        }
        LandChunk& chunk = writableLand(x, y);
        const std::size_t at = cell(x, y);
        chunk.set[at] = static_cast<std::uint8_t>(value ? chunk.set[at] | bit : chunk.set[at] & ~bit);
        (chunk.*bytes)[at] = value.value_or(0);
    }

    void LayerContent::setObject(std::int32_t x, std::int32_t y, std::optional<std::uint8_t> object) {
        setTileByte(x, y, kHasObject, &LandChunk::object, object);
    }

    void LayerContent::setStyle(std::int32_t x, std::int32_t y, std::optional<std::uint8_t> style) {
        setTileByte(x, y, kHasStyle, &LandChunk::style, style);
    }

    void LayerContent::setDeposit(std::int32_t x, std::int32_t y, std::optional<std::uint8_t> deposit) {
        setTileByte(x, y, kHasDeposit, &LandChunk::deposit, deposit);
    }

    void LayerContent::setPicture(std::int32_t x, std::int32_t y, const std::optional<TilePicture>& picture) {
        assert(x >= 0 && x < m_width && y >= 0 && y < m_height);
        const TilePicture* present = this->picture(x, y);
        if (picture ? present != nullptr && *present == *picture : present == nullptr) {
            return;
        }
        unshared(m_pictures[chunkIndex(x, y)]).pictures[cell(x, y)] = picture;
    }

    std::size_t LayerContent::bytesBeyond(const LayerContent& other) const noexcept {
        std::size_t bytes = m_land.size() * (sizeof(m_land[0]) + sizeof(m_pictures[0]));
        const auto count = [&bytes](const auto& own, const auto& others, std::size_t size) {
            for (std::size_t i = 0; i < own.size(); ++i) {
                if (own[i] && (i >= others.size() || others[i] != own[i])) {
                    bytes += size;
                }
            }
        };
        count(m_land, other.m_land, sizeof(LandChunk));
        count(m_pictures, other.m_pictures, sizeof(PictureChunk));
        return bytes;
    }

    Layer& LayerStack::editLayer(std::size_t index) {
        std::shared_ptr<const Layer>& layer = layers[index];
        if (layer.use_count() > 1) {
            layer = std::make_shared<Layer>(*layer);
        }
        // Every layer is made as a non-const object, and this stack is now its only holder.
        return const_cast<Layer&>(*layer);
    }

    LayerStack splitFlatMap(const content::MapDocument& document, const EditRules& rules) {
        const sim::Terrain& terrain = document.map.terrain;
        const std::int32_t width = terrain.width();
        const std::int32_t height = terrain.height();
        const std::vector<data::TileLook>& looks = document.map.look.looks;
        const std::vector<std::uint8_t>& styles = document.map.look.styles;

        const std::size_t vertices = terrain.heights().size();
        LayerBase base{
            .kinds = std::vector<std::uint8_t>(vertices, static_cast<std::uint8_t>(sim::TerrainKind::Grass)),
            .heights = std::vector<std::uint8_t>(vertices, 0)};
        Layer layer{.name = {}, .full = true, .content = LayerContent(width, height)};
        LayerContent& content = layer.content;

        for (std::int32_t y = 0; y <= height; ++y) {
            for (std::int32_t x = 0; x <= width; ++x) {
                const sim::TerrainKind kind = terrain.kindAt(x, y);
                const sim::TerrainKind ground = terrain.groundAt(x, y);
                // Digging uncovers the ground, and an imported map may hold one under a plain kind too, at
                // the edge of its stone and coal.
                const bool covered = keepsGroundKind(kind) || ground != kind;
                content.setCover(x, y, covered ? kind : kNoCover);
                content.setGround(x, y, ground);
                // The base is at 0, so a difference is the height itself.
                const int target = terrain.targetAt(x, y);
                const int surface = terrain.heightAt(x, y) - target;
                content.setGroundHeight(x, y, LayerHeight{.value = static_cast<std::int16_t>(target)});
                if (surface != 0) {
                    content.setSurfaceHeight(x, y, LayerHeight{.value = static_cast<std::int16_t>(surface)});
                }
            }
        }

        // The fields are in row-major order.
        auto field = document.map.fields.begin();
        for (std::int32_t y = 0; y < height; ++y) {
            for (std::int32_t x = 0; x < width; ++x) {
                const std::size_t i = terrain.tileIndex(x, y);
                const bool sown = field != document.map.fields.end() && field->tile == sim::TilePos{x, y};
                if (sown) {
                    ++field;
                }
                content.setObject(x, y, sown ? sim::Terrain::kNoObject : terrain.objectAt(x, y));
                content.setStyle(x, y, styles.empty() ? std::uint8_t{0} : styles[i]);
                content.setDeposit(x, y, terrain.depositAt(x, y));

                const std::array corners{terrain.kindAt(x, y), terrain.kindAt(x + 1, y),
                                         terrain.kindAt(x + 1, y + 1), terrain.kindAt(x, y + 1)};
                const std::uint8_t derived = content::mineSiteFromCorners(corners, rules.sim.terrainKinds,
                                                                          rules.import.tileDefinitions);
                TilePicture picture{.mineSite = terrain.mineSiteAt(x, y),
                                    .look = {.baseTile = data::kNoSavedLook}};
                std::ranges::transform(corners, picture.corners.begin(),
                                       [](sim::TerrainKind kind) { return static_cast<std::uint8_t>(kind); });
                if (!sown) {
                    picture.tileBase = terrain.tileBaseAt(x, y);
                    if (!looks.empty()) {
                        picture.look = looks[i];
                    }
                }
                if (picture.mineSite != derived || picture.tileBase != sim::kTileBaseNone ||
                    picture.look != data::TileLook{.baseTile = data::kNoSavedLook}) {
                    content.setPicture(x, y, picture);
                }
            }
        }

        LayerStack stack{.width = width,
                         .height = height,
                         .base = std::make_shared<const LayerBase>(std::move(base)),
                         .layers = {}};
        stack.layers.push_back(std::make_shared<Layer>(std::move(layer)));
        return stack;
    }

}
