#include "minimap_view.hpp"

#include "../game_ui.hpp"
#include "../startup_assets.hpp"

#include <kr/mapdoc/editor_document.hpp>
#include <kr/render/terrain_renderer.hpp>

#include <algorithm>
#include <array>
#include <utility>

namespace kr::game {

    namespace {

        // Every player, computer-only ones too: the author places them all. One without a start is marked
        // where what they own stands, so that their team shows. Without `all`, only the starts of players
        // who own nothing: nothing else in the picture shows where those are.
        std::vector<content::MapPreviewMarker> startMarkers(const mapdoc::EditorDocument& document,
                                                            const data::HouseTypeTable& houses, bool all) {
            std::vector<content::MapPreviewMarker> markers;
            for (std::size_t player = 0; player < document.playerCount(); ++player) {
                const mapdoc::PlayerSettings settings = document.player(static_cast<std::uint8_t>(player));
                const std::optional<sim::TilePos> owned =
                    content::playerStandIn(document.data().map, houses, static_cast<std::uint8_t>(player));
                if (owned && !all) {
                    continue;
                }
                const std::optional<sim::TilePos> at = settings.start ? settings.start : owned;
                if (at) {
                    markers.push_back({.tile = {at->x, at->y},
                                       .color = settings.color,
                                       .location = static_cast<int>(player),
                                       .team = settings.team});
                }
            }
            return markers;
        }

        // Redraws `rgba`, the map fitted as `fit` says, smaller when the new bounds `by` gives reach past the
        // map, so that both show, and draws those bounds. Returns how the redrawn picture maps to tiles.
        MinimapFit drawResizeFrame(std::vector<std::uint8_t>& rgba, const MinimapFit& fit,
                                   const mapdoc::MapResize& by, std::int32_t width, std::int32_t height) {
            constexpr std::array<std::uint8_t, 4> kFrame{255, 210, 0, 255};
            const std::int32_t side = fit.imageSize;
            const std::int32_t x0 = std::min(0, -by.left);
            const std::int32_t y0 = std::min(0, -by.top);
            const std::int32_t spanX = std::max(width, width + by.right) - x0;
            const std::int32_t spanY = std::max(height, height + by.bottom) - y0;
            MinimapFit shown = fit;
            if (spanX > width || spanY > height) {
                const float scale = static_cast<float>(side) / static_cast<float>(std::max(spanX, spanY));
                const auto pixels = [scale](std::int32_t tiles) {
                    return static_cast<std::int32_t>(static_cast<float>(tiles) * scale);
                };
                shown.offsetX = (side - pixels(spanX)) / 2 + pixels(-x0);
                shown.offsetY = (side - pixels(spanY)) / 2 + pixels(-y0);
                shown.drawWidth = std::max(pixels(width), 1);
                shown.drawHeight = std::max(pixels(height), 1);
                const std::vector<std::uint8_t> source = rgba;
                std::ranges::fill(rgba, std::uint8_t{0});
                for (std::size_t i = 3; i < rgba.size(); i += 4) {
                    rgba[i] = 255;
                }
                for (std::int32_t y = 0; y < shown.drawHeight; ++y) {
                    for (std::int32_t x = 0; x < shown.drawWidth; ++x) {
                        const std::int32_t fromX = fit.offsetX + x * fit.drawWidth / shown.drawWidth;
                        const std::int32_t fromY = fit.offsetY + y * fit.drawHeight / shown.drawHeight;
                        const auto from = static_cast<std::size_t>(fromY * side + fromX) * 4;
                        const auto to =
                            static_cast<std::size_t>((shown.offsetY + y) * side + shown.offsetX + x) * 4;
                        std::copy_n(source.begin() + static_cast<std::ptrdiff_t>(from), 4,
                                    rgba.begin() + static_cast<std::ptrdiff_t>(to));
                    }
                }
            }
            const auto pixel = [&](std::int32_t tileX, std::int32_t tileY) {
                const MinimapPoint at =
                    tileToPixel(shown, {static_cast<std::int64_t>(tileX) << kMinimapFractionBits,
                                        static_cast<std::int64_t>(tileY) << kMinimapFractionBits});
                return std::pair{static_cast<std::int32_t>(at.x >> kMinimapFractionBits),
                                 static_cast<std::int32_t>(at.y >> kMinimapFractionBits)};
            };
            const auto [left, top] = pixel(-by.left, -by.top);
            const auto [right, bottom] = pixel(width + by.right, height + by.bottom);
            const auto fill = [&](std::int32_t fromX, std::int32_t fromY, std::int32_t toX,
                                  std::int32_t toY) {
                for (std::int32_t y = std::clamp(fromY, 0, side - 1); y <= std::clamp(toY, 0, side - 1);
                     ++y) {
                    for (std::int32_t x = std::clamp(fromX, 0, side - 1); x <= std::clamp(toX, 0, side - 1);
                         ++x) {
                        std::ranges::copy(kFrame,
                                          rgba.begin() + static_cast<std::ptrdiff_t>(y * side + x) * 4);
                    }
                }
            };
            fill(left, top, right - 1, top + 1);
            fill(left, bottom - 2, right - 1, bottom - 1);
            fill(left, top, left + 1, bottom - 1);
            fill(right - 2, top, right - 1, bottom - 1);
            return shown;
        }

        bool sameMarker(const content::MapPreviewMarker& a, const content::MapPreviewMarker& b) {
            return a.tile == b.tile && a.color == b.color && a.location == b.location && a.team == b.team;
        }

    }

    MinimapView::MinimapView(ui::UiTree& tree, ui::ControlId minimap, const EditorContext& context)
        : m_minimap(minimap), m_ui(context.ui), m_terrain(context.terrain),
          m_image(context.assets.minimapSettings, context.assets.minimapColours, context.assets.kindWater) {
        tree.control(m_minimap).visible = false;
    }

    void MinimapView::show(ui::UiTree& tree, bool columnShown) {
        tree.control(m_minimap).visible = columnShown;
    }

    void MinimapView::handle(const EditorFrame& frame, const MinimapTint& tint, std::uint32_t tintRevision,
                             bool showStarts, const mapdoc::MapResize& resize) {
        const sim::World& world = frame.session.display.world();
        const sim::TerrainView terrain = world.terrainView();

        // A right button held is a stroke from the map, which a second button must not turn into an aim.
        const bool mayStart = hovered(frame.tree) && !frame.input.isDown(platform::MouseButton::Right);
        const std::optional<platform::PointerPosition> aim =
            m_drag.update(frame.input, mayStart, frame.tree.modalActive(), frame.uiScale);
        if (aim && m_fit.imageSize > 0) {
            aimCamera(frame.camera, m_fit, *aim, frame.cameraMap, frame.map.size);
        }

        // A start, a team or a colour of a player without houses or units does not count as a map change.
        std::vector<content::MapPreviewMarker> markers =
            startMarkers(frame.session.document, world.houseTypes(), showStarts);
        if (!std::ranges::equal(markers, m_markers, sameMarker)) {
            m_markers = std::move(markers);
            ++m_markerRevision;
        }
        if (showStarts != m_showStarts) {
            m_showStarts = showStarts;
            m_refresh = {}; // the player changed the page, so the interval does not hold the drawing back
        }

        if (resize != m_resize) {
            m_resize = resize;
            ++m_markerRevision;
            m_refresh = {}; // the frame follows the fields at once
        }

        const std::int32_t side = m_ui.minimapImageSize();
        // All only rise, so their sum differs whenever one of them does.
        if (m_refresh.due(frame.mapChanges + tintRevision + m_markerRevision, side, frame.nowNs)) {
            // No hand: every object and no fog.
            const MinimapRebuildKey key{.hand = sim::kNoHand, .imageSize = side};
            m_image.rebuild(world, terrain, m_terrain.looks(), key,
                            frame.session.document.data().map.playerColors, tint);
            const std::span<const std::uint8_t> base = m_image.rgba();
            content::MapPreviewImage picture{
                .width = side, .height = side, .rgba = {base.begin(), base.end()}, .markers = {}};
            m_ui.drawMapMarkers(
                picture,
                {.width = terrain.width, .height = terrain.height, .rgba = {}, .markers = m_markers});
            m_fit = m_image.fit();
            if (m_resize != mapdoc::MapResize{}) {
                m_fit = drawResizeFrame(picture.rgba, m_fit, m_resize, terrain.width, terrain.height);
            }
            m_ui.setMinimapImage(side, picture.rgba);
        }

        frame.tree.setMinimapEdges(
            m_minimap, m_ui.minimapEdgeBoxes(minimapCameraEdges(m_fit, frame.camera, frame.map.size)));
    }

}
