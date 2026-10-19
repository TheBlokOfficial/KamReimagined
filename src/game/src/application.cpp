#include <kr/core/version.hpp>
#include <kr/data/rxx_file.hpp>
#include <kr/data/terrain_kinds.hpp>
#include <kr/game/application.hpp>
#include <kr/game/camera.hpp>
#include <kr/game/fixed_step_loop.hpp>
#include <kr/game/terrain_editor.hpp>
#include <kr/platform/clock.hpp>
#include <kr/platform/gl.hpp>
#include <kr/platform/window.hpp>
#include <kr/render/terrain_appearance.hpp>
#include <kr/render/terrain_picking.hpp>
#include <kr/render/terrain_renderer.hpp>
#include <kr/sim/terrain_generator.hpp>
#include <kr/sim/world.hpp>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace kr::game {

    namespace {

        constexpr int kInitialWidth = 1280;
        constexpr int kInitialHeight = 720;
        constexpr std::int64_t kTitleRefreshNs = 1'000'000'000;
        constexpr std::int32_t kMapEdge = 128;
        // Longest frame the camera integrates, so a stall (window drag, breakpoint) does not fling the view
        // away.
        constexpr float kMaxCameraStepSeconds = 0.1F;

        std::optional<std::int64_t> parsePositive(std::string_view text) noexcept {
            std::int64_t value = 0;
            const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
            if (error != std::errc{} || end != text.data() + text.size() || value <= 0) {
                return std::nullopt;
            }
            return value;
        }

        std::optional<std::uint64_t> parseUnsigned(std::string_view text) noexcept {
            std::uint64_t value = 0;
            const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
            if (text.empty() || error != std::errc{} || end != text.data() + text.size()) {
                return std::nullopt;
            }
            return value;
        }

        // Frames per second and tick count in the title bar, refreshed about once per second, plus a status
        // text (edit mode, hover) that is shown as soon as it changes.
        class TitleStats {
        public:
            explicit TitleStats(std::string baseTitle) : m_baseTitle(std::move(baseTitle)) {}

            void onFrame(platform::Window& window, std::int64_t nowNs, std::int64_t tickCount,
                         std::string status) {
                ++m_framesSinceRefresh;
                const std::int64_t spanNs = nowNs - m_refreshStartNs;
                const bool statsDue = spanNs >= kTitleRefreshNs;
                if (!statsDue && status == m_status) {
                    return;
                }
                if (statsDue) {
                    m_fps = (m_framesSinceRefresh * 1'000'000'000 + spanNs / 2) / spanNs;
                    m_tickCount = tickCount;
                    m_framesSinceRefresh = 0;
                    m_refreshStartNs = nowNs;
                }
                m_status = std::move(status);
                window.setTitle(m_baseTitle + " | " + std::to_string(m_fps) + " FPS | tick " +
                                std::to_string(m_tickCount) + " | " + m_status);
            }

        private:
            std::string m_baseTitle;
            std::string m_status;
            std::int64_t m_fps = 0;
            std::int64_t m_tickCount = 0;
            std::int64_t m_framesSinceRefresh = 0;
            std::int64_t m_refreshStartNs = 0;
        };

        std::string editStatus(const TerrainEditor& editor, const std::optional<render::TerrainPick>& hover,
                               const sim::TerrainView& terrain) {
            std::string status = "mode " + std::string(toString(editor.mode())) + " [H/K] | kind " +
                                 std::string(paintKindName(editor.paintKind())) + " [Q/E]";
            if (!hover) {
                return status;
            }
            const std::uint8_t height = terrain.heights[terrain.vertexIndex(hover->vertexX, hover->vertexY)];
            return status + " | tile " + std::to_string(hover->tileX) + "," + std::to_string(hover->tileY) +
                   " | vertex " + std::to_string(hover->vertexX) + "," + std::to_string(hover->vertexY) +
                   " height " + std::to_string(height);
        }

        // Game files loaded before the window opens, so a bad installation fails fast with a clear message.
        struct StartupAssets {
            std::vector<data::TerrainBaseTile> baseTiles;
            std::vector<data::RxxSprite> tileset;
        };

        std::filesystem::path resolveKamDir(const ApplicationOptions& options) {
            if (!options.kamDir.empty()) {
                return options.kamDir;
            }
            const char* fromEnvironment = std::getenv("KR_KAM_REMAKE_DIR");
            return fromEnvironment != nullptr ? std::filesystem::path(fromEnvironment)
                                              : std::filesystem::path();
        }

        std::optional<StartupAssets> loadStartupAssets(const ApplicationOptions& options,
                                                       std::string& error) {
            const std::filesystem::path kamDir = resolveKamDir(options);
            if (kamDir.empty()) {
                error = "no KaM Remake directory: pass --kam-dir <path> or set KR_KAM_REMAKE_DIR";
                return std::nullopt;
            }
            const auto terrainKinds =
                data::readTerrainKinds(options.dataDir / "terrain" / "terrain_kinds.json");
            if (!terrainKinds.ok()) {
                error = terrainKinds.error.toString();
                return std::nullopt;
            }
            // Reading the .rxx directly is a temporary shortcut ADR-0003 allows until the asset importer
            // exists.
            const std::filesystem::path tilesetPath = kamDir / "data" / "Sprites" / "Tileset.rxx";
            auto tileset = data::readRxx(tilesetPath, data::RxxLayout::Standard);
            if (!tileset.ok()) {
                error = "cannot load '" + tilesetPath.string() +
                        "': " + std::string(data::toString(tileset.error));
                return std::nullopt;
            }
            return StartupAssets{terrainKinds.table.baseTiles(), std::move(tileset.file.sprites)};
        }

        class Application {
        public:
            Application(platform::Window window, render::TerrainRenderer terrainRenderer,
                        const ApplicationOptions& options)
                : m_window(std::move(window)), m_options(options), m_title(baseTitle()),
                  m_world(sim::generateTerrain({kMapEdge, kMapEdge, options.seed})),
                  m_terrainRenderer(std::move(terrainRenderer)) {
                m_terrainRenderer.setTerrain(m_world.terrainView(), options.seed);
                m_camera.centreX = static_cast<float>(kMapEdge) * 0.5F;
                m_camera.centreY = static_cast<float>(kMapEdge) * 0.5F;
            }

            int run() {
                std::int64_t previousNs = m_clock.nowNs();
                std::int64_t frames = 0;
                while (!m_window.shouldClose()) {
                    m_window.pollEvents();

                    const std::int64_t nowNs = m_clock.nowNs();
                    const std::int64_t elapsedNs = nowNs - previousNs;
                    previousNs = nowNs;
                    handleInput(static_cast<float>(elapsedNs) * 1.0e-9F);

                    const FrameSteps steps = m_loop.advance(elapsedNs);
                    for (int i = 0; i < steps.ticks; ++i) {
                        simulateTick();
                    }

                    render(steps.alpha);
                    m_window.swapBuffers();

                    ++frames;
                    m_title.onFrame(m_window, nowNs, m_world.tickCount(),
                                    editStatus(m_editor, m_hover, m_world.terrainView()));
                    if (m_options.maxFrames && frames >= *m_options.maxFrames) {
                        break;
                    }
                }
                return 0;
            }

        private:
            static std::string baseTitle() {
                const auto version = core::engineVersion();
                return std::string(core::engineName()) + " " + std::to_string(version.major) + "." +
                       std::to_string(version.minor) + "." + std::to_string(version.patch);
            }

            [[nodiscard]] render::Viewport viewport() const {
                const platform::FramebufferSize size = m_window.framebufferSize();
                return {size.width, size.height};
            }

            void handleInput(float seconds) {
                const platform::Input& input = m_window.input();
                if (input.wasPressed(platform::Key::Escape)) {
                    m_window.requestClose();
                }
                const sim::TerrainView terrain = m_world.terrainView();
                updateCamera(m_camera, input, std::min(seconds, kMaxCameraStepSeconds), terrain.width,
                             terrain.height, viewport());
                m_hover = pickUnderPointer(input.pointer());
                m_editor.onFrame(input, m_hover);
            }

            [[nodiscard]] std::optional<render::TerrainPick>
            pickUnderPointer(platform::PointerPosition pointer) const {
                const render::Viewport view = viewport();
                if (pointer.x < 0.0F || pointer.y < 0.0F || pointer.x >= static_cast<float>(view.width) ||
                    pointer.y >= static_cast<float>(view.height)) {
                    return std::nullopt;
                }
                // The drawn colour of a pixel is sampled at its centre.
                const render::ScreenPoint centre{std::floor(pointer.x) + 0.5F, std::floor(pointer.y) + 0.5F};
                return render::pickTerrain(m_world.terrainView(), m_camera.terrainCamera(), view, centre);
            }

            void simulateTick() {
                if (const auto command = m_editor.commandForTick()) {
                    m_world.enqueue(*command);
                }
                m_world.tick();
                m_terrainRenderer.update(m_world.terrainView(), m_world.lastTerrainDirty());
            }

            // The terrain is static between ticks, so alpha has nothing to interpolate yet.
            void render(float /*alpha*/) {
                const platform::FramebufferSize size = m_window.framebufferSize();
                glViewport(0, 0, size.width, size.height);
                glClearColor(0.0F, 0.0F, 0.0F, 1.0F);
                glClear(GL_COLOR_BUFFER_BIT);
                if (size.width > 0 && size.height > 0) {
                    m_terrainRenderer.draw(m_camera.terrainCamera(), {size.width, size.height});
                    if (m_hover) {
                        m_terrainRenderer.drawHighlight(m_camera.terrainCamera(), {size.width, size.height},
                                                        *m_hover);
                    }
                }
            }

            platform::Window m_window;
            ApplicationOptions m_options;
            platform::Clock m_clock;
            FixedStepLoop m_loop;
            TitleStats m_title;
            sim::World m_world;
            render::TerrainRenderer m_terrainRenderer;
            Camera m_camera;
            TerrainEditor m_editor;
            std::optional<render::TerrainPick> m_hover;
        };

    }

    CommandLineResult parseCommandLine(std::span<const std::string_view> args) {
        CommandLineResult result;
        for (std::size_t i = 0; i < args.size(); ++i) {
            const std::string_view arg = args[i];
            const bool hasValue = i + 1 < args.size();
            if (arg == "--frames") {
                const auto frames = hasValue ? parsePositive(args[++i]) : std::nullopt;
                if (!frames) {
                    result.error = "--frames needs a positive frame count";
                    if (hasValue) {
                        result.error += ", got '" + std::string(args[i]) + "'";
                    }
                    return result;
                }
                result.options.maxFrames = frames;
                continue;
            }
            if (arg == "--seed") {
                const auto seed = hasValue ? parseUnsigned(args[++i]) : std::nullopt;
                if (!seed) {
                    result.error = "--seed needs a non-negative integer";
                    if (hasValue) {
                        result.error += ", got '" + std::string(args[i]) + "'";
                    }
                    return result;
                }
                result.options.seed = *seed;
                continue;
            }
            if (arg == "--kam-dir") {
                if (!hasValue || args[i + 1].empty()) {
                    result.error = "--kam-dir needs the KaM Remake directory";
                    return result;
                }
                result.options.kamDir = std::filesystem::path(args[++i]);
                continue;
            }
            result.error = "unknown argument '" + std::string(arg) + "'";
            return result;
        }
        return result;
    }

    int runApplication(const ApplicationOptions& options) {
        std::string error;
        auto assets = loadStartupAssets(options, error);
        if (!assets) {
            std::fprintf(stderr, "error: %s\n", error.c_str());
            return 1;
        }
        auto created =
            platform::Window::create(kInitialWidth, kInitialHeight, std::string(core::engineName()));
        if (!created.ok()) {
            std::fprintf(stderr, "error: %s\n", created.error.c_str());
            return 1;
        }
        auto terrainRenderer = render::TerrainRenderer::create(
            assets->tileset, render::TerrainStyle(std::move(assets->baseTiles)));
        if (!terrainRenderer.ok()) {
            std::fprintf(stderr, "error: %s\n", terrainRenderer.error.c_str());
            return 1;
        }
        if (const std::size_t layers = terrainRenderer.renderer->tileLayerCount();
            layers < assets->tileset.size()) {
            // Base tiles are all far below the limit; only later sprites (transition masks) are missing.
            std::fprintf(stderr, "warning: GPU holds %zu of the %zu tileset sprites\n", layers,
                         assets->tileset.size());
        }
        assets.reset(); // the tileset now lives on the GPU
        Application application(std::move(*created.window), std::move(*terrainRenderer.renderer), options);
        return application.run();
    }

}
