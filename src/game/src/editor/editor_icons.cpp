#include "editor_icons.hpp"

#include <kr/sim/terrain_kind.hpp>

#include <stb_image.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iterator>
#include <memory>
#include <string_view>

namespace kr::game {

    namespace {

        constexpr std::array<std::string_view, static_cast<std::size_t>(EditorIcon::Count)> kFiles{"plus_16"};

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

    render::UiSpriteId objectPicture(const ui::UiTree& tree, std::uint8_t object) noexcept {
        return tree.picture(sim::kTerrainKindCount + static_cast<std::size_t>(EditorIcon::Count) + object);
    }

    data::RxxSprite fitObjectPicture(const data::RxxSprite& sprite, int scaleSide) {
        data::RxxSprite picture;
        picture.present = true;
        picture.width = kObjectPictureSize;
        picture.height = kObjectPictureSize;
        picture.rgba.assign(std::size_t{kObjectPictureSize} * kObjectPictureSize * 4, 0);
        const int width = sprite.width;
        const int height = sprite.height;
        if (width == 0 || height == 0) {
            return picture;
        }
        const int longer = std::max({width, height, scaleSide, kObjectPictureSize});
        const int shownWidth = std::max(1, width * kObjectPictureSize / longer);
        const int shownHeight = std::max(1, height * kObjectPictureSize / longer);
        for (int y = 0; y < shownHeight; ++y) {
            for (int x = 0; x < shownWidth; ++x) {
                // The mean of the source pixels this one covers, colours weighted by their alpha, so the
                // clear pixels around the drawing do not darken its edge.
                const int x0 = x * width / shownWidth;
                const int y0 = y * height / shownHeight;
                const int x1 = std::max(x0 + 1, (x + 1) * width / shownWidth);
                const int y1 = std::max(y0 + 1, (y + 1) * height / shownHeight);
                std::array<std::uint32_t, 3> colour{};
                std::uint32_t alpha = 0;
                for (int sy = y0; sy < y1; ++sy) {
                    for (int sx = x0; sx < x1; ++sx) {
                        const std::uint8_t* from =
                            &sprite.rgba[static_cast<std::size_t>(sy * width + sx) * 4];
                        for (std::size_t i = 0; i < 3; ++i) {
                            colour[i] += std::uint32_t{from[i]} * from[3];
                        }
                        alpha += from[3];
                    }
                }
                if (alpha == 0) {
                    continue;
                }
                const int atX = (kObjectPictureSize - shownWidth) / 2 + x;
                const int atY = (kObjectPictureSize - shownHeight) / 2 + y;
                std::uint8_t* to =
                    &picture.rgba[static_cast<std::size_t>(atY * kObjectPictureSize + atX) * 4];
                for (std::size_t i = 0; i < 3; ++i) {
                    to[i] = static_cast<std::uint8_t>(colour[i] / alpha);
                }
                to[3] = static_cast<std::uint8_t>(alpha / static_cast<std::uint32_t>((x1 - x0) * (y1 - y0)));
            }
        }
        return picture;
    }

}
