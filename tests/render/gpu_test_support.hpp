#pragma once

// Shared by the GPU tests: a GL 4.6 window (or SKIP when none can be created) and an offscreen target to
// render the terrain into and read back.

#include <kr/core/logger.hpp>
#include <kr/platform/gl.hpp>
#include <kr/platform/window.hpp>
#include <kr/render/terrain_picking.hpp>
#include <kr/render/terrain_renderer.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace gpu_test {

    inline std::optional<kr::platform::Window> createWindowOrSkip() {
        // The GL context keeps the logger for its debug callback, so it lives for the whole process.
        static kr::core::Logger logger(kr::core::LogLevel::Debug, {});
        auto created = kr::platform::Window::create(160, 120, "kr_render_gpu_tests", logger);
        if (!created.ok()) {
            SKIP("no GL 4.6 context: " + created.error);
        }
        return std::move(created.window);
    }

    inline kr::render::TerrainRenderer createRenderer(std::span<const kr::data::RxxSprite> tileset,
                                                      kr::render::TerrainStyle style,
                                                      const kr::render::TerrainTileInputs& inputs = {}) {
        auto created = kr::render::TerrainRenderer::create(tileset, std::move(style), inputs);
        INFO(created.error);
        REQUIRE(created.ok());
        return std::move(*created.renderer);
    }

    // Offscreen RGBA8 colour target, so the result does not depend on the window's size, DPI or visibility.
    class OffscreenTarget {
    public:
        explicit OffscreenTarget(kr::render::Viewport size) : m_size(size) {
            glCreateFramebuffers(1, &m_framebuffer);
            glCreateRenderbuffers(1, &m_colour);
            glNamedRenderbufferStorage(m_colour, GL_RGBA8, size.width, size.height);
            glNamedFramebufferRenderbuffer(m_framebuffer, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, m_colour);
        }
        OffscreenTarget(const OffscreenTarget&) = delete;
        OffscreenTarget& operator=(const OffscreenTarget&) = delete;
        ~OffscreenTarget() {
            glDeleteFramebuffers(1, &m_framebuffer);
            glDeleteRenderbuffers(1, &m_colour);
        }

        [[nodiscard]] bool complete() const {
            return glCheckNamedFramebufferStatus(m_framebuffer, GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
        }

        // Returns RGBA rows top-down (screen order).
        std::vector<std::uint8_t>
        render(const kr::render::TerrainRenderer& renderer, const kr::render::TerrainCamera& camera,
               const std::optional<kr::render::TerrainPick>& highlight = std::nullopt,
               std::uint32_t tick = 0) {
            return renderWith([&] {
                renderer.draw(camera, m_size, tick);
                if (highlight) {
                    renderer.drawHighlight(camera, m_size, *highlight);
                }
            });
        }

        // Clears to magenta, runs `draw` and returns RGBA rows top-down (screen order).
        template <typename Draw> std::vector<std::uint8_t> renderWith(Draw&& draw) {
            glBindFramebuffer(GL_FRAMEBUFFER, m_framebuffer);
            glViewport(0, 0, m_size.width, m_size.height);
            glClearColor(1.0F, 0.0F, 1.0F, 1.0F);
            glClear(GL_COLOR_BUFFER_BIT);
            draw();
            const auto rowBytes = static_cast<std::size_t>(m_size.width) * 4;
            std::vector<std::uint8_t> bottomUp(rowBytes * static_cast<std::size_t>(m_size.height));
            glPixelStorei(GL_PACK_ALIGNMENT, 1);
            glReadPixels(0, 0, m_size.width, m_size.height, GL_RGBA, GL_UNSIGNED_BYTE, bottomUp.data());
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            std::vector<std::uint8_t> topDown(bottomUp.size());
            for (std::size_t row = 0; row < static_cast<std::size_t>(m_size.height); ++row) {
                const std::size_t source = static_cast<std::size_t>(m_size.height) - 1 - row;
                std::copy_n(bottomUp.begin() + static_cast<std::ptrdiff_t>(source * rowBytes), rowBytes,
                            topDown.begin() + static_cast<std::ptrdiff_t>(row * rowBytes));
            }
            return topDown;
        }

    private:
        kr::render::Viewport m_size;
        GLuint m_framebuffer = 0;
        GLuint m_colour = 0;
    };

    // Writes top-down RGBA rows as a 32-bit BMP (screenshots of the GPU tests).
    inline void writeBmp(const std::filesystem::path& path, const std::vector<std::uint8_t>& rgbaTopDown,
                         kr::render::Viewport size) {
        const auto width = static_cast<std::uint32_t>(size.width);
        const auto height = static_cast<std::uint32_t>(size.height);
        const std::uint32_t imageBytes = width * height * 4;
        std::vector<std::uint8_t> header(54, 0);
        const auto put32 = [&header](std::size_t at, std::uint32_t value) {
            for (std::size_t i = 0; i < 4; ++i) {
                header[at + i] = static_cast<std::uint8_t>(value >> (8 * i));
            }
        };
        header[0] = 'B';
        header[1] = 'M';
        put32(2, 54 + imageBytes);
        put32(10, 54);
        put32(14, 40);
        put32(18, width);
        put32(22, static_cast<std::uint32_t>(-static_cast<std::int32_t>(height))); // negative: rows top-down
        header[26] = 1;
        header[28] = 32;
        put32(34, imageBytes);
        std::vector<std::uint8_t> bgra(rgbaTopDown.size());
        for (std::size_t i = 0; i < rgbaTopDown.size(); i += 4) {
            bgra[i] = rgbaTopDown[i + 2];
            bgra[i + 1] = rgbaTopDown[i + 1];
            bgra[i + 2] = rgbaTopDown[i];
            bgra[i + 3] = rgbaTopDown[i + 3];
        }
        std::ofstream file(path, std::ios::binary);
        file.write(reinterpret_cast<const char*>(header.data()), static_cast<std::streamsize>(header.size()));
        file.write(reinterpret_cast<const char*>(bgra.data()), static_cast<std::streamsize>(bgra.size()));
    }

}
