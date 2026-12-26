#include "vein_labels.hpp"

#include <kr/game/unit_sprites.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <string>

namespace kr::game {

    namespace {

        // The original editor's label, in UI pixels.
        constexpr int kHeight = 20;
        constexpr int kPadding = 10;
        constexpr int kPerDigit = 10;
        constexpr int kTextY = 3;
        constexpr int kRimWidth = 2;
        constexpr float kBackAlpha = 0.5F;
        // Rim colours as ABGR, in VeinResource's order: grey stone, dark grey coal, blue iron, yellow gold,
        // light blue fish, so the resources are told apart at a glance.
        constexpr std::array<std::uint32_t, 5> kColours{0xFFBFBFBFU, 0xFF606060U, 0xFFBF4040U, 0xFF00FFFFU,
                                                        0xFFE3BB5BU};

    }

    VeinLabels::Label VeinLabels::addLabel() {
        Label label{};
        label.root = m_tree.addPanel({0, 0, 0, kHeight});
        label.back = m_tree.addBevel({0, 0, 0, kHeight}, label.root);
        m_tree.control(label.back).backAlpha = kBackAlpha;
        m_tree.control(label.back).edgeAlpha = 0.0F;
        label.rim = m_tree.addFrame({0, 0, 0, kHeight}, label.root);
        m_tree.control(label.rim).frameWidth = kRimWidth;
        label.text = m_tree.addLabel({0, kTextY, 0, kHeight - kTextY}, {}, ui::FontId::Metal, label.root,
                                     ui::TextAlign::Center);
        return label;
    }

    void VeinLabels::count(const sim::World& shown) {
        m_veins = mapdoc::depositVeins(shown);
        while (m_labels.size() < m_veins.size()) {
            m_labels.push_back(addLabel());
        }
        for (std::size_t i = 0; i < m_labels.size(); ++i) {
            const Label& label = m_labels[i];
            m_tree.control(label.root).visible = i < m_veins.size();
            if (i >= m_veins.size()) {
                continue;
            }
            const std::string text = std::to_string(m_veins[i].amount);
            const int width = kPadding + kPerDigit * static_cast<int>(text.size());
            for (const ui::ControlId id : {label.root, label.back, label.rim, label.text}) {
                m_tree.control(id).box.width = width;
            }
            m_tree.control(label.text).text = text;
            m_tree.control(label.rim).frameColor = kColours[static_cast<std::size_t>(m_veins[i].resource)];
        }
    }

    void VeinLabels::draw(GameUi& ui, const sim::World& shown, const sim::TerrainView& terrain,
                          std::uint64_t revision, const render::TerrainCamera& camera, const MapRect& map,
                          int uiScale, render::Viewport framebuffer, bool mountainsShown) {
        const Key key{revision, terrain.width, terrain.height};
        if (m_counted != key) {
            count(shown);
            m_counted = key;
        }

        const render::ScreenPoint origin = render::terrainOrigin(camera, map.size);
        const float scale = camera.texelScale();
        std::vector<ui::Box> placed;
        // Veins of one resource are in row order, but the resources are not, so sort by height first.
        std::vector<std::size_t> order(m_veins.size());
        for (std::size_t i = 0; i < order.size(); ++i) {
            order[i] = i;
        }
        std::ranges::stable_sort(order, {}, [this](std::size_t i) { return m_veins[i].centreY; });
        for (const std::size_t i : order) {
            const mapdoc::DepositVein& vein = m_veins[i];
            // Map points (256 a tile) to the sprites' fifths of a pixel, then to terrain texels.
            constexpr std::int32_t kFifths = render::kSpritePixelsPerTile * render::kSortKeyScale;
            const std::int32_t x5 = vein.centreX * kFifths / 256;
            const std::int32_t y5 = vein.centreY * kFifths / 256;
            constexpr float kToTexels =
                static_cast<float>(render::kTileTexels) / static_cast<float>(render::kSpritePixelsPerTile);
            const float x = origin.x + static_cast<float>(x5) / render::kSortKeyScale * kToTexels * scale;
            const float y = origin.y + static_cast<float>(liftedPixelY(terrain, x5, y5)) * kToTexels * scale;
            ui::Control& root = m_tree.control(m_labels[i].root);
            root.visible = x >= 0.0F && y >= 0.0F && x < static_cast<float>(map.size.width) &&
                           y < static_cast<float>(map.size.height);
            // A hidden mountain's ore has nothing to label.
            root.visible = root.visible && (mountainsShown || vein.resource == mapdoc::VeinResource::Coal ||
                                            vein.resource == mapdoc::VeinResource::Fish);
            if (!root.visible) {
                continue;
            }
            const float logical = 100.0F / static_cast<float>(uiScale);
            ui::Box box = root.box;
            box.x = static_cast<int>(std::lround((static_cast<float>(map.x) + x) * logical)) - box.width / 2;
            box.y = static_cast<int>(std::lround(y * logical)) - box.height / 2;
            // A label that would cover another one moves down until it is clear.
            for (bool moved = true; moved;) {
                moved = false;
                for (const ui::Box& other : placed) {
                    if (box.x < other.x + other.width && other.x < box.x + box.width &&
                        box.y < other.y + other.height && other.y < box.y + box.height) {
                        box.y = other.y + other.height;
                        moved = true;
                    }
                }
            }
            placed.push_back(box);
            root.box = box;
        }
        ui.drawTree(m_tree, framebuffer);
    }

}
