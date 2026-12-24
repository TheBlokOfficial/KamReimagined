#include "game_ui.hpp"
#include "shell.hpp"
#include "startup_assets.hpp"

#include <kr/audio/audio.hpp>
#include <kr/core/logger.hpp>
#include <kr/core/version.hpp>
#include <kr/data/rxx_file.hpp>
#include <kr/data/settings.hpp>
#include <kr/game/application.hpp>
#include <kr/menu/loading_screen.hpp>
#include <kr/platform/gl.hpp>
#include <kr/platform/window.hpp>
#include <kr/render/sprite_renderer.hpp>
#include <kr/render/terrain_renderer.hpp>
#include <kr/render/world_sprite_layer.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <filesystem>
#include <memory>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

namespace kr::game {

    namespace {

        constexpr int kMinWidth = data::kMinWindowWidth; // the main menu's page size, the smallest window
        constexpr int kMinHeight = data::kMinWindowHeight;

        // Map objects, houses and units in one layer (ADR-0007 point 4, ADR-0008 point 5); an archive whose
        // files are missing is empty. Needs the GL context; a failure only leaves all three out, like
        // missing files.
        std::optional<render::WorldSpriteLayer> createWorldSpriteLayer(const StartupAssets& assets,
                                                                       core::Logger& log) {
            if (assets.trees.empty() && assets.houses.empty() && assets.units.empty()) {
                return std::nullopt;
            }
            const std::array<std::span<const data::RxxSprite>, render::kWorldArchiveCount> archives{
                assets.trees, assets.houses, assets.units, assets.gui};
            auto sprites = render::SpriteRenderer::create(archives);
            if (!sprites.ok()) {
                log.log(core::LogLevel::Warning, "{}; map objects, houses and units are not drawn",
                        sprites.error);
                return std::nullopt;
            }
            return render::WorldSpriteLayer(
                std::move(*sprites.renderer),
                {render::spriteGeometry(assets.trees), render::spriteGeometry(assets.houses),
                 render::spriteGeometry(assets.units), render::spriteGeometry(assets.gui)},
                assets.sim.mapElements, assets.houseDat, assets.sim.houseTypes, assets.sim.marketLook);
        }

        // The formats Remake's Music scan accepts (the importer copies the folder as it is).
        bool isMusicFile(const std::filesystem::path& file) {
            std::string extension = file.extension().string();
            std::ranges::transform(extension, extension.begin(),
                                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return extension == ".mp3" || extension == ".mp2" || extension == ".mp1" || extension == ".wav" ||
                   extension == ".ogg";
        }

        // The tracks of the packs' music folder in name order: the first plays from the menu on and carries
        // into the match, and the rest follow it. Without the folder or a sound device the game runs silent.
        // Silent runs (--frames, --scenario) stay silent.
        std::unique_ptr<audio::Audio> startMusic(const ApplicationOptions& options,
                                                 const std::filesystem::path& dataDir,
                                                 const data::AudioSettings& settings, core::Logger& log) {
            if (!shouldPersistSettings(options)) {
                return nullptr;
            }
            std::error_code ignored;
            std::vector<std::filesystem::path> tracks;
            for (const auto& entry :
                 std::filesystem::directory_iterator(dataDir / "packs" / "music", ignored)) {
                if (entry.is_regular_file(ignored) && isMusicFile(entry.path())) {
                    tracks.push_back(entry.path());
                }
            }
            std::ranges::sort(tracks, {}, [](const std::filesystem::path& file) { return file.filename(); });
            if (tracks.empty()) {
                log.log(core::LogLevel::Warning, "no music found in the packs' music folder; no music");
                return nullptr;
            }
            auto created = audio::Audio::create({});
            if (!created.ok()) {
                log.log(core::LogLevel::Warning, "{}; no sound", created.error);
                return nullptr;
            }
            applyAudioSettings(*created.audio, settings); // before the track, so it starts at its volume
            if (const std::string playError = created.audio->startPlaylist(std::move(tracks));
                !playError.empty()) {
                log.log(core::LogLevel::Warning, "{}; no music", playError);
                return nullptr;
            }
            return std::move(created.audio);
        }

        // Logs how long each start-up phase took, per thread ("lane"), so the GPU upload's
        // chunking (B-057b) is sized from measurements.
        class StartupClock {
        public:
            explicit StartupClock(core::Logger& log) : StartupClock(log, "main", Clock::now()) {}

            // A clock for another thread, counting the total from the same start.
            [[nodiscard]] StartupClock lane(const char* name) const { return {*m_log, name, m_start}; }

            // The time since the previous mark (or the lane's creation) as `phase`.
            void mark(std::string_view phase) {
                const Clock::time_point now = Clock::now();
                m_log->log(core::LogLevel::Info, "startup: {}: {}: {} ms", m_lane, phase,
                           milliseconds(now - m_last));
                m_last = now;
            }

            void total() const {
                m_log->log(core::LogLevel::Info, "startup: menu ready after {} ms",
                           milliseconds(Clock::now() - m_start));
            }

        private:
            using Clock = std::chrono::steady_clock;

            StartupClock(core::Logger& log, const char* lane, Clock::time_point start)
                : m_log(&log), m_lane(lane), m_start(start), m_last(Clock::now()) {}

            static std::string milliseconds(Clock::duration duration) {
                return std::to_string(
                    std::chrono::duration_cast<std::chrono::milliseconds>(duration).count());
            }

            core::Logger* m_log;
            const char* m_lane;
            Clock::time_point m_start;
            Clock::time_point m_last;
        };

        // The language the UI files are read in.
        struct UiRequest {
            std::string language;
            bool fullFonts = false;
        };

        // What loadStartupFiles reads. `ui` and `houses` are complete once LoadProgress::uiReady is set and
        // the loader no longer touches them; `assets` (or `error`) once `done` is.
        struct LoadedFiles {
            std::optional<UiFiles> ui;
            std::vector<data::RxxSprite> houses; // Houses_a.rxx, for the UI atlas's flags and the world
            std::optional<StartupAssets> assets;
            std::string error;
        };

        // The loader's state the main thread reads while it draws the loading page.
        struct LoadProgress {
            std::mutex mutex;
            std::string caption;
            int step = 0; // steps begun
            bool uiReady = false;
            bool done = false;
        };

        // The loader's eight steps and the main thread's GPU step, for the bar.
        constexpr int kLoadSteps = 9;

        // Reads the start's files, the UI's first (GUI, GUIMain, language and fonts, campaign images, house
        // sprites), so the loading page can be drawn while the rest loads. Touches no GL, so it may run on a
        // worker thread; `stop` ends it between steps, leaving `assets` empty.
        void loadStartupFiles(const RunPaths& paths, const UiRequest& request, LoadedFiles& files,
                              LoadProgress& progress, const std::stop_token& stop, StartupClock clock,
                              core::Logger& log) {
            std::string current;
            const auto step = [&](std::string_view caption) {
                if (!current.empty()) {
                    clock.mark(current);
                }
                current = caption;
                const std::scoped_lock lock(progress.mutex);
                progress.caption = current;
                ++progress.step;
                return !stop.stop_requested();
            };
            if (step("Reading interface ...")) {
                files.ui = loadUiAssets(paths.dataDir / "packs", paths.dataDir, request.language,
                                        request.fullFonts, log);
            }
            if (files.ui && step("Reading campaigns ...")) {
                loadCampaignImages(paths.campaignsDir, *files.ui);
            }
            if (step("Reading Houses_a.rxx ...")) {
                files.houses = loadHouseSprites(paths.dataDir / "packs", log);
            }
            {
                const std::scoped_lock lock(progress.mutex);
                progress.uiReady = true;
            }
            if (!stop.stop_requested()) {
                files.assets = loadStartupAssets(paths.dataDir, files.error, log, step);
            }
            if (!current.empty()) {
                clock.mark(current);
            }
            const std::scoped_lock lock(progress.mutex);
            progress.done = true;
        }

        void drawLoadingFrame(platform::Window& window, std::optional<GameUi>& ui,
                              std::optional<menu::LoadingScreen>& screen) {
            const platform::FramebufferSize size = window.framebufferSize();
            glViewport(0, 0, size.width, size.height);
            glClearColor(0.0F, 0.0F, 0.0F, 1.0F);
            glClear(GL_COLOR_BUFFER_BIT);
            if (ui && screen && size.width > 0 && size.height > 0) {
                (void)ui->frameScale(size);
                ui->showCursor(window, CursorKind::Default);
                ui->drawLoading(*screen, {size.width, size.height});
            }
            window.swapBuffers();
        }

        // Loads the files on a worker thread while the window pumps its events and draws the loading page, so
        // the window stays responsive; the GL work stays here, on the window's thread. Takes the window
        // hidden and shows it with the first page drawn (without the UI files, once loading ends). Returns
        // the exit code when the start ends here (the window was closed: 0), none when `files` are loaded
        // and `ui` is built.
        std::optional<int> runLoadingScreen(platform::Window& window, const RunPaths& paths,
                                            const UiRequest& request, const data::Settings& settings,
                                            LoadedFiles& files, std::optional<GameUi>& ui,
                                            StartupClock& clock, core::Logger& log) {
            LoadProgress progress;
            std::optional<menu::LoadingScreen> screen;
            bool uiTaken = false;
            const auto takeUi = [&] {
                uiTaken = true;
                clock.mark("waiting for the UI files");
                if (files.ui) {
                    ui = GameUi::create(std::move(*files.ui), files.houses, log);
                    files.ui.reset();
                }
                if (ui) {
                    ui->setChosenScale(settings.display.uiScale);
                    screen.emplace(ui->assets(), std::string(ui->texts().text(314)));
                }
                clock.mark("UI renderer (pack + upload)");
            };
            std::jthread loader([&paths, &request, &files, &progress, &log,
                                 lane = clock.lane("loader")](const std::stop_token& stop) {
                loadStartupFiles(paths, request, files, progress, stop, lane, log);
            });
            // The window stays hidden until there is a page to draw, or the player would watch a black frame
            // while the UI files are read. Cloaking covers the refresh between showing it and presenting.
            bool shown = false;
            const auto present = [&] {
                const bool first = !shown && ui && screen;
                if (first) {
                    window.setCloaked(true);
                    window.show();
                    shown = true;
                }
                if (shown) {
                    drawLoadingFrame(window, ui, screen);
                }
                if (first) {
                    window.setCloaked(false);
                    clock.mark("window shown");
                }
            };
            const auto frame = [&] {
                window.pollEvents();
                std::string caption;
                int step = 0;
                bool uiReady = false;
                {
                    const std::scoped_lock lock(progress.mutex);
                    caption = progress.caption;
                    step = progress.step;
                    uiReady = progress.uiReady;
                }
                if (uiReady && !uiTaken) {
                    takeUi();
                }
                if (screen) {
                    screen->setStatus(std::move(caption), static_cast<float>(std::max(step - 1, 0)) /
                                                              static_cast<float>(kLoadSteps));
                }
                present();
            };
            // Dragging the window runs Windows' modal loop, which would otherwise freeze the page.
            window.setModalFrameHandler(frame);
            for (;;) {
                {
                    const std::scoped_lock lock(progress.mutex);
                    if (progress.done) {
                        break;
                    }
                }
                frame();
                if (window.shouldClose()) {
                    window.setModalFrameHandler({});
                    loader.request_stop();
                    loader.join(); // the step under way finishes first
                    return 0;
                }
                if (!shown) {
                    // No presents yet, so no vsync to pace the loop.
                    std::this_thread::sleep_for(std::chrono::milliseconds(5));
                }
            }
            loader.join();
            window.setModalFrameHandler({});
            clock.mark("loading page until the files were read");
            if (!uiTaken) {
                takeUi();
            }
            // The GPU upload that follows blocks this thread until the menu; its caption stays on screen
            // meanwhile.
            if (screen) {
                screen->setStatus("Preparing graphics ...",
                                  static_cast<float>(kLoadSteps - 1) / static_cast<float>(kLoadSteps));
            }
            present();
            if (!shown) {
                window.show(); // no UI files, so there is no page to wait for
                drawLoadingFrame(window, ui, screen);
            }
            return std::nullopt;
        }

    }

    int runApplication(const ApplicationOptions& options, const RunPaths& paths, core::Logger& logger) {
        StartupClock clock(logger);
        // Read once here: the window opens at the remembered size, and the shell keeps the value.
        data::Settings settings;
        if (shouldPersistSettings(options)) {
            data::JsonError settingsError;
            settings = data::readSettings(paths.settingsPath, &settingsError);
            if (!settingsError.empty()) {
                logger.log(core::LogLevel::Warning, "settings file ignored, defaults used: {}",
                           settingsError.toString());
            }
        }
        if (options.windowSize) {
            settings.display.windowWidth = options.windowSize->width;
            settings.display.windowHeight = options.windowSize->height;
            settings.display.windowMaximized = false;
            settings.display.windowMode = data::WindowMode::Windowed;
        }
        // An explicit --lang beats the stored language, which beats the default.
        const std::string& language =
            options.languageGiven || settings.language.empty() ? options.language : settings.language;
        const UiRequest uiRequest{language, settings.display.loadFullFonts};
        auto created = platform::Window::create(settings.display.windowWidth, settings.display.windowHeight,
                                                std::string(core::engineName()), logger);
        if (!created.ok()) {
            logger.log(core::LogLevel::Error, "{}", created.error);
            return 1;
        }
        platform::Window& window = *created.window;
        window.setMinimumSize(kMinWidth, kMinHeight);
        window.applyPlacement({settings.display.windowX, settings.display.windowY,
                               settings.display.windowWidth, settings.display.windowHeight,
                               settings.display.windowMaximized},
                              settings.display.windowPositioned);
        // Borderless before the window shows, so it does not flash framed first; the shell's applyDisplay
        // then finds it applied.
        window.setBorderless(settings.display.windowMode == data::WindowMode::BorderlessFullscreen);
        // The UI is shared by the menu and the match; without it there is no menu either.
        std::optional<GameUi> ui;
        LoadedFiles files;
        if (shouldPersistSettings(options)) {
            std::optional<int> exitCode =
                runLoadingScreen(window, paths, uiRequest, settings, files, ui, clock, logger);
            if (exitCode) {
                return *exitCode;
            }
        } else {
            // Silent runs (--frames, --scenario) load in place, with no loading page and no extra frame.
            LoadProgress unread;
            loadStartupFiles(paths, uiRequest, files, unread, std::stop_token{}, clock.lane("loader"),
                             logger);
            if (files.ui) {
                ui = GameUi::create(std::move(*files.ui), files.houses, logger);
            }
            window.show();
        }
        if (!files.assets) {
            logger.log(core::LogLevel::Error, "{}", files.error);
            return 1;
        }
        std::optional<StartupAssets>& assets = files.assets;
        attachHouseSprites(*assets, std::move(files.houses));
        if (ui) {
            ui->setTerrainPictures(assets->baseTiles, assets->tileset);
            ui->setObjectPictures(assets->sim.mapElements, assets->trees, assets->sim.treeRules);
        }
        auto terrainRenderer = render::TerrainRenderer::create(
            assets->tileset,
            render::TerrainStyle(std::move(assets->baseTiles), assets->importData.transitions,
                                 assets->sim.deposits),
            render::TerrainTileInputs{.maskTiles = assets->maskTiles,
                                      .tiles = assets->importData.tileDefinitions,
                                      .overlays = assets->overlays ? &*assets->overlays : nullptr});
        if (!terrainRenderer.ok()) {
            logger.log(core::LogLevel::Error, "{}", terrainRenderer.error);
            return 1;
        }
        clock.mark("terrain renderer (pack + upload)");
        auto sprites = createWorldSpriteLayer(*assets, logger);
        clock.mark("world sprites (pack + upload)");
        // The sprites now live on the GPU; the game data (sim, importData) stays for the whole run.
        assets->tileset = {};
        assets->maskTiles = {};
        assets->overlays.reset();
        assets->baseTiles = {};
        assets->trees = {};
        assets->houses = {};
        assets->units = {};
        assets->gui = {};
        // Declared before the shell, so the music outlives it and keeps playing into a match.
        const auto music = startMusic(options, paths.dataDir, settings.audio, logger);
        clock.mark("music");
        // The shell owns the window, so the renderers built above are destroyed before it.
        Shell shell(options, paths, settings, logger, music.get(), std::move(*created.window),
                    std::move(*assets), std::move(ui), std::move(*terrainRenderer.renderer),
                    std::move(sprites));
        clock.mark("shell");
        clock.total();
        return shell.run();
    }

}
