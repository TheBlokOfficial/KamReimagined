#include <kr/core/version.hpp>
#include <kr/game/application.hpp>
#include <kr/game/fixed_step_loop.hpp>
#include <kr/platform/clock.hpp>
#include <kr/platform/gl.hpp>
#include <kr/platform/window.hpp>

#include <charconv>
#include <cstdio>
#include <string>
#include <utility>

namespace kr::game {

namespace {

constexpr int kInitialWidth = 1280;
constexpr int kInitialHeight = 720;
constexpr std::int64_t kTitleRefreshNs = 1'000'000'000;

std::optional<std::int64_t> parsePositive(std::string_view text) noexcept {
    std::int64_t value = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (error != std::errc{} || end != text.data() + text.size() || value <= 0) {
        return std::nullopt;
    }
    return value;
}

// Frames per second and tick count in the title bar, refreshed about once per second.
class TitleStats {
public:
    explicit TitleStats(std::string baseTitle) : m_baseTitle(std::move(baseTitle)) {}

    void onFrame(platform::Window& window, std::int64_t nowNs, std::int64_t tickCount) {
        ++m_framesSinceRefresh;
        const std::int64_t spanNs = nowNs - m_refreshStartNs;
        if (spanNs < kTitleRefreshNs) {
            return;
        }
        const std::int64_t fps = (m_framesSinceRefresh * 1'000'000'000 + spanNs / 2) / spanNs;
        const std::string title =
            m_baseTitle + " | " + std::to_string(fps) + " FPS | tick " + std::to_string(tickCount);
        window.setTitle(title);
        m_framesSinceRefresh = 0;
        m_refreshStartNs = nowNs;
    }

private:
    std::string m_baseTitle;
    std::int64_t m_framesSinceRefresh = 0;
    std::int64_t m_refreshStartNs = 0;
};

class Application {
public:
    Application(platform::Window window, const ApplicationOptions& options)
        : m_window(std::move(window)), m_options(options), m_title(baseTitle()) {}

    int run() {
        std::int64_t previousNs = m_clock.nowNs();
        std::int64_t frames = 0;
        while (!m_window.shouldClose()) {
            m_window.pollEvents();
            handleInput();

            const std::int64_t nowNs = m_clock.nowNs();
            const FrameSteps steps = m_loop.advance(nowNs - previousNs);
            previousNs = nowNs;
            for (int i = 0; i < steps.ticks; ++i) {
                simulateTick();
            }

            render(steps.alpha);
            m_window.swapBuffers();

            ++frames;
            m_title.onFrame(m_window, nowNs, m_tickCount);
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

    void handleInput() {
        if (m_window.input().wasPressed(platform::Key::Escape)) {
            m_window.requestClose();
        }
    }

    // The simulation is not wired in yet; the tick only counts, so the title shows the 10 Hz cadence.
    void simulateTick() { ++m_tickCount; }

    void render(float /*alpha*/) {
        const platform::FramebufferSize size = m_window.framebufferSize();
        glViewport(0, 0, size.width, size.height);
        glClearColor(0.12F, 0.16F, 0.10F, 1.0F);
        glClear(GL_COLOR_BUFFER_BIT);
    }

    platform::Window m_window;
    ApplicationOptions m_options;
    platform::Clock m_clock;
    FixedStepLoop m_loop;
    TitleStats m_title;
    std::int64_t m_tickCount = 0;
};

} // namespace

CommandLineResult parseCommandLine(std::span<const std::string_view> args) {
    CommandLineResult result;
    for (std::size_t i = 0; i < args.size(); ++i) {
        const std::string_view arg = args[i];
        if (arg == "--frames") {
            if (i + 1 >= args.size()) {
                result.error = "--frames needs a positive frame count";
                return result;
            }
            const auto frames = parsePositive(args[++i]);
            if (!frames) {
                result.error = "--frames needs a positive frame count, got '" + std::string(args[i]) + "'";
                return result;
            }
            result.options.maxFrames = frames;
            continue;
        }
        result.error = "unknown argument '" + std::string(arg) + "'";
        return result;
    }
    return result;
}

int runApplication(const ApplicationOptions& options) {
    auto created = platform::Window::create(kInitialWidth, kInitialHeight, std::string(core::engineName()));
    if (!created.ok()) {
        std::fprintf(stderr, "error: %s\n", created.error.c_str());
        return 1;
    }
    Application application(std::move(*created.window), options);
    return application.run();
}

} // namespace kr::game
