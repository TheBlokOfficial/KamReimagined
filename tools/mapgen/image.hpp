#pragma once

#include <stb_image_write.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

namespace tool {

    struct Color {
        int r = 0;
        int g = 0;
        int b = 0;
    };

    struct Image {
        int width = 0;
        int height = 0;
        std::vector<unsigned char> pixels;

        Image(int w, int h) : width(w), height(h), pixels(static_cast<std::size_t>(w * h * 3), 30) {}

        void set(int x, int y, Color color) {
            if (x < 0 || y < 0 || x >= width || y >= height) {
                return;
            }
            const auto i = static_cast<std::size_t>((y * width + x) * 3);
            pixels[i] = static_cast<unsigned char>(std::clamp(color.r, 0, 255));
            pixels[i + 1] = static_cast<unsigned char>(std::clamp(color.g, 0, 255));
            pixels[i + 2] = static_cast<unsigned char>(std::clamp(color.b, 0, 255));
        }
        void fill(int x, int y, int w, int h, Color color) {
            for (int dy = 0; dy < h; ++dy) {
                for (int dx = 0; dx < w; ++dx) {
                    set(x + dx, y + dy, color);
                }
            }
        }
        void disc(int cx, int cy, int radius, Color color) {
            for (int y = -radius; y <= radius; ++y) {
                for (int x = -radius; x <= radius; ++x) {
                    if (x * x + y * y <= radius * radius) {
                        set(cx + x, cy + y, color);
                    }
                }
            }
        }
        // Digits, '/' and small letters in a 3 by 5 font, `scale` pixels per dot; other characters are
        // left blank.
        void text(int x, int y, const std::string& value, int scale) {
            static constexpr std::array<int, 11> kDigits{075557, 026227, 071747, 071717, 055711, 074717,
                                                         074757, 071111, 075757, 075717, 011244};
            static constexpr std::array<int, 26> kLetters{
                025755, 065656, 034443, 065556, 074647, 074644, 034553, 055755, 072227,
                011152, 055655, 044447, 057755, 065555, 025552, 065644, 025563, 065655,
                034216, 072222, 055557, 055552, 055775, 000525, 055222, 071247};
            for (const char c : value) {
                int glyph = 0;
                if (c >= '0' && c <= '9') {
                    glyph = kDigits[static_cast<std::size_t>(c - '0')];
                } else if (c == '/') {
                    glyph = kDigits[10];
                } else if (c >= 'a' && c <= 'z') {
                    glyph = kLetters[static_cast<std::size_t>(c - 'a')];
                }
                for (int row = 0; row < 5; ++row) {
                    for (int column = 0; column < 3; ++column) {
                        if ((glyph >> ((4 - row) * 3 + (2 - column))) & 1) {
                            fill(x + column * scale, y + row * scale, scale, scale, {255, 255, 255});
                        }
                    }
                }
                x += 4 * scale;
            }
        }
        bool save(const std::filesystem::path& path) const {
            return stbi_write_png(path.string().c_str(), width, height, 3, pixels.data(), width * 3) != 0;
        }
    };

    inline constexpr std::array<Color, 12> kPlayers{{{230, 30, 30},
                                                     {40, 90, 250},
                                                     {250, 230, 40},
                                                     {240, 60, 220},
                                                     {255, 140, 0},
                                                     {0, 220, 220},
                                                     {255, 255, 255},
                                                     {20, 20, 20},
                                                     {150, 0, 0},
                                                     {0, 0, 150},
                                                     {150, 110, 250},
                                                     {120, 255, 120}}};

}
