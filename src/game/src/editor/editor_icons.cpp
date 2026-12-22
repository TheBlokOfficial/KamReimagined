#include "editor_icons.hpp"

#include <kr/sim/terrain_kind.hpp>

#include <stb_image.h>

#include <array>
#include <cmath>
#include <fstream>
#include <iterator>
#include <memory>
#include <string_view>

namespace kr::game {

    namespace {

        constexpr std::array<std::string_view, static_cast<std::size_t>(EditorIcon::Count)> kFiles{
            "terrain_24",  "town_24", "players_24", "menu_24",   "kind_20", "height_20",
            "deposit_20",  "tree_20", "object_20",  "undo_20",   "redo_20", "layers_20",
            "problems_20", "try_20",  "circle_16",  "square_16", "plus_16"};

        constexpr std::array<int, 3> kFace{250, 250, 244};
        constexpr std::array<int, 3> kShadow{20, 16, 10};
        constexpr float kShadowAlpha = 0.75F;

        // Draws one pixel of `color` at `alpha` (0..1) over `to`, both with straight alpha.
        void blend(std::uint8_t* to, const std::array<int, 3>& color, float alpha) {
            const float under = static_cast<float>(to[3]) / 255.0F * (1.0F - alpha);
            const float out = alpha + under;
            if (out <= 0.0F) {
                return;
            }
            for (std::size_t i = 0; i < 3; ++i) {
                const float mixed =
                    (static_cast<float>(color[i]) * alpha + static_cast<float>(to[i]) * under) / out;
                to[i] = static_cast<std::uint8_t>(std::lround(mixed));
            }
            to[3] = static_cast<std::uint8_t>(std::lround(out * 255.0F));
        }

        data::RxxSprite loadIcon(const std::filesystem::path& path, core::Logger& log) {
            data::RxxSprite sprite;
            sprite.present = true;
            sprite.width = 1;
            sprite.height = 1;
            sprite.rgba.assign(4, 0);

            std::ifstream file(path, std::ios::binary); // handles any path, which stb's own fopen does not
            const std::vector<unsigned char> bytes{std::istreambuf_iterator<char>(file), {}};
            int width = 0;
            int height = 0;
            int channels = 0;
            const std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> pixels(
                stbi_load_from_memory(bytes.data(), static_cast<int>(bytes.size()), &width, &height,
                                      &channels, 4),
                &stbi_image_free);
            if (pixels == nullptr) {
                log.log(core::LogLevel::Warning, "cannot read icon '{}'", path.string());
                return sprite;
            }
            sprite.width = static_cast<std::uint16_t>(width + 2);
            sprite.height = static_cast<std::uint16_t>(height + 2);
            const auto stride = static_cast<std::size_t>(width + 2);
            sprite.rgba.assign(stride * static_cast<std::size_t>(height + 2) * 4, 0);
            // The shadow first, then the face over it.
            for (const int offset : {2, 1}) {
                for (int y = 0; y < height; ++y) {
                    for (int x = 0; x < width; ++x) {
                        const float alpha =
                            static_cast<float>(pixels.get()[(y * width + x) * 4 + 3]) / 255.0F;
                        const std::size_t at = static_cast<std::size_t>(y + offset) * stride +
                                               static_cast<std::size_t>(x + offset);
                        blend(&sprite.rgba[at * 4], offset == 2 ? kShadow : kFace,
                              offset == 2 ? alpha * kShadowAlpha : alpha);
                    }
                }
            }
            return sprite;
        }

    }

    std::vector<data::RxxSprite> loadEditorIcons(const std::filesystem::path& ownDataDir, core::Logger& log) {
        std::vector<data::RxxSprite> icons;
        for (const std::string_view name : kFiles) {
            icons.push_back(loadIcon(ownDataDir / "ui" / "icons" / (std::string(name) + ".png"), log));
        }
        return icons;
    }

    render::UiSpriteId editorIcon(const ui::UiTree& tree, EditorIcon icon) noexcept {
        return tree.picture(sim::kTerrainKindCount + static_cast<std::size_t>(icon));
    }

}
