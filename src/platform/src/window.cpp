#ifdef _WIN32
#define _WIN32_WINNT 0x0A00 // GetDpiForWindow and AdjustWindowRectExForDpi (Windows 10)
#endif
#include <kr/core/logger.hpp>
#include <kr/platform/gl.hpp> // before GLFW, which is built with GLFW_INCLUDE_NONE (see CMakeLists.txt)
#include <kr/platform/window.hpp>

#include <GLFW/glfw3.h>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>
#include <dwmapi.h>
#endif

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace kr::platform {

    namespace {

#ifdef NDEBUG
        constexpr bool kDebugContext = false;
#else
        constexpr bool kDebugContext = true;
#endif

        std::string lastGlfwError() {
            const char* description = nullptr;
            glfwGetError(&description);
            return description != nullptr ? std::string(description) : std::string("unknown GLFW error");
        }

        std::optional<Key> mapKey(int glfwKey) noexcept {
            if (glfwKey >= GLFW_KEY_A && glfwKey <= GLFW_KEY_Z) {
                return static_cast<Key>(static_cast<int>(Key::A) + (glfwKey - GLFW_KEY_A));
            }
            if (glfwKey >= GLFW_KEY_0 && glfwKey <= GLFW_KEY_9) {
                return static_cast<Key>(static_cast<int>(Key::Num0) + (glfwKey - GLFW_KEY_0));
            }
            if (glfwKey >= GLFW_KEY_F1 && glfwKey <= GLFW_KEY_F12) {
                return static_cast<Key>(static_cast<int>(Key::F1) + (glfwKey - GLFW_KEY_F1));
            }
            switch (glfwKey) {
            case GLFW_KEY_LEFT:
                return Key::Left;
            case GLFW_KEY_RIGHT:
                return Key::Right;
            case GLFW_KEY_UP:
                return Key::Up;
            case GLFW_KEY_DOWN:
                return Key::Down;
            case GLFW_KEY_ESCAPE:
                return Key::Escape;
            case GLFW_KEY_SPACE:
                return Key::Space;
            case GLFW_KEY_LEFT_SHIFT:
            case GLFW_KEY_RIGHT_SHIFT:
                return Key::Shift;
            case GLFW_KEY_LEFT_CONTROL:
            case GLFW_KEY_RIGHT_CONTROL:
                return Key::Ctrl;
            case GLFW_KEY_LEFT_ALT:
            case GLFW_KEY_RIGHT_ALT:
                return Key::Alt;
            case GLFW_KEY_EQUAL:
                return Key::Equal;
            case GLFW_KEY_MINUS:
                return Key::Minus;
            case GLFW_KEY_KP_ADD:
                return Key::KeypadPlus;
            case GLFW_KEY_KP_SUBTRACT:
                return Key::KeypadMinus;
            case GLFW_KEY_PAGE_UP:
                return Key::PageUp;
            case GLFW_KEY_PAGE_DOWN:
                return Key::PageDown;
            case GLFW_KEY_BACKSPACE:
                return Key::Backspace;
            case GLFW_KEY_TAB:
                return Key::Tab;
            case GLFW_KEY_ENTER:
            case GLFW_KEY_KP_ENTER:
                return Key::Enter;
            case GLFW_KEY_DELETE:
                return Key::Delete;
            case GLFW_KEY_COMMA:
                return Key::Comma;
            case GLFW_KEY_PERIOD:
                return Key::Period;
            case GLFW_KEY_HOME:
                return Key::Home;
            case GLFW_KEY_END:
                return Key::End;
            default:
                return std::nullopt;
            }
        }

        std::optional<MouseButton> mapMouseButton(int glfwButton) noexcept {
            switch (glfwButton) {
            case GLFW_MOUSE_BUTTON_LEFT:
                return MouseButton::Left;
            case GLFW_MOUSE_BUTTON_RIGHT:
                return MouseButton::Right;
            case GLFW_MOUSE_BUTTON_MIDDLE:
                return MouseButton::Middle;
            default:
                return std::nullopt;
            }
        }

        struct PixelScale {
            double x = 1.0; // framebuffer pixels per window (screen) coordinate unit
            double y = 1.0;
        };

        // GLFW reports the cursor in screen coordinates; rendering works in framebuffer pixels, which differ
        // on scaled (high-DPI) displays.
        PixelScale framebufferPixelScale(GLFWwindow* window) noexcept {
            int windowWidth = 0;
            int windowHeight = 0;
            int framebufferWidth = 0;
            int framebufferHeight = 0;
            glfwGetWindowSize(window, &windowWidth, &windowHeight);
            glfwGetFramebufferSize(window, &framebufferWidth, &framebufferHeight);
            return {windowWidth > 0 ? static_cast<double>(framebufferWidth) / windowWidth : 1.0,
                    windowHeight > 0 ? static_cast<double>(framebufferHeight) / windowHeight : 1.0};
        }

        PointerPosition toFramebufferPixels(GLFWwindow* window, double x, double y) noexcept {
            const PixelScale scale = framebufferPixelScale(window);
            return {static_cast<float>(x * scale.x), static_cast<float>(y * scale.y)};
        }

        // A rectangle in GLFW screen coordinates; right and bottom exclusive.
        struct ScreenRect {
            int left = 0;
            int top = 0;
            int right = 0;
            int bottom = 0;
        };

        std::int64_t overlapArea(const ScreenRect& a, const ScreenRect& b) noexcept {
            const std::int64_t width = std::min(a.right, b.right) - std::max(a.left, b.left);
            const std::int64_t height = std::min(a.bottom, b.bottom) - std::max(a.top, b.top);
            return width > 0 && height > 0 ? width * height : 0;
        }

#ifdef _WIN32
        struct Win32Placement {
            WINDOWPLACEMENT placement{};
            WindowPlacement info;
        };

        // The restored client rectangle in screen coordinates plus the raw placement to give back to
        // SetWindowPlacement (its showCmd normalised to maximised or normal). Must run while the window
        // has its frame, which the client-to-frame conversion needs.
        Win32Placement readWin32Placement(HWND hwnd) noexcept {
            Win32Placement result;
            result.placement.length = sizeof(WINDOWPLACEMENT);
            GetWindowPlacement(hwnd, &result.placement);
            const bool maximized =
                IsZoomed(hwnd) != FALSE || (result.placement.flags & WPF_RESTORETOMAXIMIZED) != 0;
            result.placement.showCmd = maximized ? SW_SHOWMAXIMIZED : SW_SHOWNORMAL;

            RECT outer{};
            if (!maximized && IsIconic(hwnd) == FALSE) {
                GetWindowRect(hwnd, &outer); // screen coordinates
            } else {
                // rcNormalPosition is in workspace coordinates: relative to the primary monitor's work area.
                outer = result.placement.rcNormalPosition;
                MONITORINFO primary{};
                primary.cbSize = sizeof(primary);
                if (GetMonitorInfoW(MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY), &primary) != FALSE) {
                    const int dx = primary.rcWork.left - primary.rcMonitor.left;
                    const int dy = primary.rcWork.top - primary.rcMonitor.top;
                    OffsetRect(&outer, dx, dy);
                }
            }
            // What the frame adds around a zero-size client area.
            RECT frame{};
            AdjustWindowRectExForDpi(&frame, static_cast<DWORD>(GetWindowLongW(hwnd, GWL_STYLE)), FALSE,
                                     static_cast<DWORD>(GetWindowLongW(hwnd, GWL_EXSTYLE)),
                                     GetDpiForWindow(hwnd));
            result.info.x = outer.left - frame.left;
            result.info.y = outer.top - frame.top;
            result.info.width = (outer.right - outer.left) - (frame.right - frame.left);
            result.info.height = (outer.bottom - outer.top) - (frame.bottom - frame.top);
            result.info.maximized = maximized;
            return result;
        }
#endif

#ifdef _WIN32
        // Startup diagnostics for the missing maximise animation: the window style bits and whether DWM has
        // window transitions forced off for it.
        void logWindowStyle(HWND hwnd, core::Logger& log) {
            BOOL transitionsDisabled = FALSE;
            const HRESULT result = DwmGetWindowAttribute(hwnd, DWMWA_TRANSITIONS_FORCEDISABLED,
                                                         &transitionsDisabled, sizeof(transitionsDisabled));
            log.log(core::LogLevel::Info,
                    "window: style=0x{:08x} exstyle=0x{:08x} dwmTransitionsForceDisabled={} (hr=0x{:08x})",
                    static_cast<unsigned long>(GetWindowLongW(hwnd, GWL_STYLE)),
                    static_cast<unsigned long>(GetWindowLongW(hwnd, GWL_EXSTYLE)),
                    transitionsDisabled != FALSE ? 1 : 0, static_cast<unsigned long>(result));
        }

        // Switches DWM window transitions (the zoom animations of maximise, restore and style changes) off
        // for its lifetime. The destructor waits for DWM to compose once so the switch is not animated after
        // the fact, then restores the transitions to enabled.
        class TransitionsOff {
        public:
            explicit TransitionsOff(HWND hwnd) noexcept : m_hwnd(hwnd) { set(TRUE); }
            ~TransitionsOff() {
                DwmFlush();
                set(FALSE);
            }
            TransitionsOff(const TransitionsOff&) = delete;
            TransitionsOff& operator=(const TransitionsOff&) = delete;

        private:
            void set(BOOL disabled) const noexcept {
                DwmSetWindowAttribute(m_hwnd, DWMWA_TRANSITIONS_FORCEDISABLED, &disabled, sizeof(disabled));
            }
            HWND m_hwnd;
        };
#endif

        // Counts the changes of the monitor setup. GLFW's monitor callback is global and has no user pointer;
        // the single Window compares this against the value its cached screen bounds were computed at.
        std::uint64_t monitorSetupChanges = 0;

        const char* debugSeverityName(GLenum severity) noexcept {
            switch (severity) {
            case GL_DEBUG_SEVERITY_HIGH:
                return "high";
            case GL_DEBUG_SEVERITY_MEDIUM:
                return "medium";
            case GL_DEBUG_SEVERITY_LOW:
                return "low";
            default:
                return "?";
            }
        }

        core::LogLevel debugSeverityLevel(GLenum severity) noexcept {
            switch (severity) {
            case GL_DEBUG_SEVERITY_HIGH:
                return core::LogLevel::Error;
            case GL_DEBUG_SEVERITY_MEDIUM:
                return core::LogLevel::Warning;
            default:
                return core::LogLevel::Info;
            }
        }

        void GLAD_API_PTR onGlDebugMessage(GLenum source, GLenum type, GLuint id, GLenum severity,
                                           GLsizei length, const GLchar* message, const void* userParam) {
            // Notifications are driver chatter (buffer placement and the like), not problems.
            if (severity == GL_DEBUG_SEVERITY_NOTIFICATION) {
                return;
            }
            const int messageLength = length >= 0 ? length : static_cast<int>(std::strlen(message));
            // userParam is the logger installGlDebugOutput registered.
            auto& log = *static_cast<core::Logger*>(const_cast<void*>(userParam));
            log.log(debugSeverityLevel(severity), "[GL {}] source 0x{:X}, type 0x{:X}, id {}: {}",
                    debugSeverityName(severity), source, type, id,
                    std::string_view(message, static_cast<std::size_t>(messageLength)));
        }

        void installGlDebugOutput(core::Logger& log) {
            GLint flags = 0;
            glGetIntegerv(GL_CONTEXT_FLAGS, &flags);
            if ((flags & GL_CONTEXT_FLAG_DEBUG_BIT) == 0) {
                return; // the driver ignored the debug-context hint
            }
            glEnable(GL_DEBUG_OUTPUT);
            // Synchronous, so the message is printed inside the GL call that caused it (useful under a
            // debugger).
            glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
            glDebugMessageCallback(onGlDebugMessage, &log);
        }

    }

    struct Window::Impl final : Clipboard {
        Impl() = default;

        [[nodiscard]] std::string text() const override {
            const char* text = glfwGetClipboardString(handle);
            return text != nullptr ? std::string(text) : std::string();
        }
        void setText(std::string_view text) override {
            const std::string terminated(text);
            glfwSetClipboardString(handle, terminated.c_str());
        }

        Impl(const Impl&) = delete;
        Impl& operator=(const Impl&) = delete;

        ~Impl() {
            releaseConfinement(); // ClipCursor is process-wide and would outlive the window
            for (GLFWcursor* cursor : cursors) {
                if (cursor != nullptr) {
                    glfwDestroyCursor(cursor);
                }
            }
            if (handle != nullptr) {
                glfwDestroyWindow(handle);
            }
            if (glfwInitialized) {
                glfwTerminate();
            }
        }

        // GLFW callbacks are plain C function pointers; the window's user pointer leads back to this Impl,
        // whose address stays fixed when the owning Window moves.
        static Impl& of(GLFWwindow* window) noexcept {
            return *static_cast<Impl*>(glfwGetWindowUserPointer(window));
        }

        void installCallbacks() noexcept {
            glfwSetWindowUserPointer(handle, this);
            input.setClipboard(this);
            glfwSetKeyCallback(handle,
                               [](GLFWwindow* window, int key, int /*scancode*/, int action, int /*mods*/) {
                                   if (const auto mapped = mapKey(key)) {
                                       if (action == GLFW_REPEAT) {
                                           of(window).input.onKeyRepeat(*mapped);
                                       } else {
                                           of(window).input.onKey(*mapped, action == GLFW_PRESS);
                                       }
                                   }
                               });
            glfwSetCharCallback(handle, [](GLFWwindow* window, unsigned int codepoint) {
                of(window).input.onChar(static_cast<char32_t>(codepoint));
            });
            glfwSetMouseButtonCallback(handle, [](GLFWwindow* window, int button, int action, int /*mods*/) {
                if (const auto mapped = mapMouseButton(button)) {
                    of(window).input.onMouseButton(*mapped, action == GLFW_PRESS);
                }
            });
            glfwSetCursorPosCallback(handle, [](GLFWwindow* window, double x, double y) {
                of(window).input.onPointerMoved(toFramebufferPixels(window, x, y));
            });
            // Entering needs no event of its own: the position callback follows and marks the pointer inside.
            glfwSetCursorEnterCallback(handle, [](GLFWwindow* window, int entered) {
                if (entered == GLFW_FALSE) {
                    of(window).input.onPointerLeft();
                }
            });
            // The cached screen bounds depend on where the window is and how large; a monitor may change
            // unnoticed by these (hot-plug, resolution), hence the monitor callback and the refresh on focus.
            glfwSetWindowPosCallback(handle, [](GLFWwindow* window, int /*x*/, int /*y*/) {
                of(window).screenBoundsStale = true;
            });
            glfwSetWindowSizeCallback(handle, [](GLFWwindow* window, int /*width*/, int /*height*/) {
                of(window).screenBoundsStale = true;
            });
            glfwSetWindowMaximizeCallback(
                handle, [](GLFWwindow* window, int /*maximized*/) { of(window).screenBoundsStale = true; });
            glfwSetWindowIconifyCallback(
                handle, [](GLFWwindow* window, int /*iconified*/) { of(window).screenBoundsStale = true; });
            glfwSetWindowContentScaleCallback(handle, [](GLFWwindow* window, float /*x*/, float /*y*/) {
                of(window).screenBoundsStale = true;
            });
            glfwSetMonitorCallback([](GLFWmonitor* /*monitor*/, int /*event*/) { ++monitorSetupChanges; });
            glfwSetWindowFocusCallback(handle, [](GLFWwindow* window, int focused) {
                Impl& impl = of(window);
                if (focused == GLFW_FALSE) {
                    impl.releaseConfinement(); // the caller asks again once the window is focused
                } else {
                    impl.screenBoundsStale = true;
                }
                impl.input.onFocusChanged(focused != GLFW_FALSE);
            });
            glfwSetScrollCallback(handle, [](GLFWwindow* window, double dx, double dy) {
                of(window).input.onScroll({static_cast<float>(dx), static_cast<float>(dy)});
            });
        }

        GLFWwindow* handle = nullptr;
        bool glfwInitialized = false;
        Input input;

        // Window::setModalFrameHandler. `inModalFrame` makes pollEvents skip glfwPollEvents, which must not
        // be re-entered from inside the frame the handler runs.
        std::function<void()> modalFrame;
        bool inModalFrame = false;
        std::function<void()> present; // Window::setPresentHandler
#ifdef _WIN32
        static constexpr UINT_PTR kModalTimerId = 0x4B52; // "KR"
        static constexpr UINT kModalTimerMs = 16;
        static constexpr const wchar_t* kPropName = L"KrWindowImpl";
        WNDPROC originalProc = nullptr;
        bool inSizeMove = false;

        // Windows runs a modal loop while the user drags the border or the title bar and GLFW's
        // glfwPollEvents does not return meanwhile. Frames are produced from inside it: on the size and
        // move messages and on a timer, which also fires while the mouse is held still.
        static LRESULT CALLBACK modalProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
            auto* impl = static_cast<Impl*>(GetPropW(hwnd, kPropName));
            const WNDPROC original = impl->originalProc;
            switch (message) {
            case WM_ENTERSIZEMOVE:
                impl->inSizeMove = true;
                SetTimer(hwnd, kModalTimerId, kModalTimerMs, nullptr);
                break;
            case WM_EXITSIZEMOVE:
                impl->inSizeMove = false;
                KillTimer(hwnd, kModalTimerId);
                break;
            case WM_NCDESTROY:
                RemovePropW(hwnd, kPropName);
                SetWindowLongPtrW(hwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(original));
                break;
            default:
                break;
            }
            const LRESULT result = CallWindowProcW(original, hwnd, message, wParam, lParam);
            const bool frameMessage =
                message == WM_SIZE || message == WM_MOVE || (message == WM_TIMER && wParam == kModalTimerId);
            // After GLFW handled the message, so the size it reports is the new one.
            if (frameMessage && impl->inSizeMove && !impl->inModalFrame && impl->modalFrame) {
                impl->inModalFrame = true;
                impl->modalFrame();
                impl->inModalFrame = false;
            }
            return result;
        }

        void installModalHook() noexcept {
            const HWND native = glfwGetWin32Window(handle);
            if (native == nullptr || originalProc != nullptr) {
                return;
            }
            SetPropW(native, kPropName, this);
            originalProc = reinterpret_cast<WNDPROC>(
                SetWindowLongPtrW(native, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&modalProc)));
        }
#endif
        // CursorHandle::id - 1 indexes this list; destroyed slots stay null so a stale handle never aliases a
        // newer cursor.
        std::vector<GLFWcursor*> cursors;

        [[nodiscard]] GLFWcursor* cursorOf(CursorHandle cursor) const noexcept {
            return cursor.id >= 1 && cursor.id <= cursors.size() ? cursors[cursor.id - 1] : nullptr;
        }

        // Window::screenBounds() is cached: queried from the monitors again when stale or when the monitor
        // setup changed since.
        bool screenBoundsStale = true;
        // Window::setBorderless: the windowed placement to return to.
        bool borderless = false;
        ScreenRect windowedRect;
        bool windowedMaximized = false;
#ifdef _WIN32
        WINDOWPLACEMENT savedPlacement{};
#endif
        std::uint64_t screenBoundsSetup = 0;
        ScreenBounds screenBoundsCache;

        // The request of setCursorConfined(); empty while the pointer is free. Dropped with the focus.
        std::optional<int> confineInset;

        // Clips the OS pointer to the client area less the inset; follows a moved or resized window when
        // called again. An area emptied by the inset (or a minimised window) clips nothing.
        void applyConfinement() noexcept {
#ifdef _WIN32
            if (!confineInset) {
                return;
            }
            const HWND native = glfwGetWin32Window(handle);
            RECT client{};
            POINT origin{0, 0};
            if (native == nullptr || GetClientRect(native, &client) == FALSE ||
                ClientToScreen(native, &origin) == FALSE) {
                return;
            }
            const RECT area{origin.x + *confineInset, origin.y + *confineInset,
                            origin.x + client.right - *confineInset,
                            origin.y + client.bottom - *confineInset};
            if (area.right > area.left && area.bottom > area.top) {
                ClipCursor(&area);
            } else {
                ClipCursor(nullptr);
            }
#endif
        }

        void releaseConfinement() noexcept {
#ifdef _WIN32
            if (confineInset) {
                ClipCursor(nullptr);
            }
#endif
            confineInset.reset();
        }
    };

    WindowCreateResult Window::create(int width, int height, std::string_view title, core::Logger& logger) {
        auto impl = std::make_unique<Impl>();
        if (glfwInit() == GLFW_FALSE) {
            return {std::nullopt, "GLFW initialisation failed: " + lastGlfwError()};
        }
        impl->glfwInitialized = true;

        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
        glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
        glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, kDebugContext ? GLFW_TRUE : GLFW_FALSE);
        glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);
        // Hidden until the caller has placed it (Window::show), so a saved placement never flashes.
        glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);

        const std::string titleText(title);
        impl->handle = glfwCreateWindow(width, height, titleText.c_str(), nullptr, nullptr);
        if (impl->handle == nullptr) {
            return {std::nullopt, "cannot create an OpenGL 4.6 core window: " + lastGlfwError()};
        }

        glfwMakeContextCurrent(impl->handle);
        if (gladLoadGL(glfwGetProcAddress) == 0) {
            return {std::nullopt, std::string("cannot load OpenGL 4.6 functions")};
        }
        glfwSwapInterval(1); // Window::setVSync changes it later
#ifdef _WIN32
        logWindowStyle(glfwGetWin32Window(impl->handle), logger);
#endif
        impl->installCallbacks();
        if constexpr (kDebugContext) {
            installGlDebugOutput(logger);
        }

        WindowCreateResult result;
        result.window = Window(std::move(impl));
        return result;
    }

    Window::Window(std::unique_ptr<Impl> impl) noexcept : m_impl(std::move(impl)) {
    }
    Window::Window(Window&& other) noexcept = default;
    Window& Window::operator=(Window&& other) noexcept = default;
    Window::~Window() = default;

    void Window::pollEvents() {
        m_impl->input.beginFrame();
        if (!m_impl->inModalFrame) {
            glfwPollEvents();
        }
        m_impl->applyConfinement(); // the window may have moved or been resized
    }

    void Window::setModalFrameHandler(std::function<void()> handler) {
        m_impl->modalFrame = std::move(handler);
#ifdef _WIN32
        m_impl->installModalHook();
#endif
    }

    const Input& Window::input() const noexcept {
        return m_impl->input;
    }

    Clipboard& Window::clipboard() noexcept {
        return *m_impl;
    }

    bool Window::shouldClose() const noexcept {
        return glfwWindowShouldClose(m_impl->handle) != GLFW_FALSE;
    }

    void Window::requestClose() noexcept {
        glfwSetWindowShouldClose(m_impl->handle, GLFW_TRUE);
    }

    void Window::cancelClose() noexcept {
        glfwSetWindowShouldClose(m_impl->handle, GLFW_FALSE);
    }

    FramebufferSize Window::framebufferSize() const noexcept {
        FramebufferSize size;
        glfwGetFramebufferSize(m_impl->handle, &size.width, &size.height);
        return size;
    }

    float Window::contentScale() const noexcept {
        float x = 1.0F;
        float y = 1.0F;
        glfwGetWindowContentScale(m_impl->handle, &x, &y);
        return x;
    }

    WindowSize Window::size() const noexcept {
        WindowSize size;
        glfwGetWindowSize(m_impl->handle, &size.width, &size.height);
        return size;
    }

    void Window::setTitle(std::string_view title) {
        const std::string titleText(title);
        glfwSetWindowTitle(m_impl->handle, titleText.c_str());
    }

    void Window::setMinimumSize(int width, int height) noexcept {
        glfwSetWindowSizeLimits(m_impl->handle, width, height, GLFW_DONT_CARE, GLFW_DONT_CARE);
    }

    void Window::setVSync(bool enabled) noexcept {
        glfwSwapInterval(enabled ? 1 : 0); // acts on the context current on this thread, the window's
    }

    void Window::show() noexcept {
        glfwShowWindow(m_impl->handle);
        glfwFocusWindow(m_impl->handle);
    }

    void Window::setCloaked([[maybe_unused]] bool cloaked) noexcept {
#ifdef _WIN32
        const BOOL value = cloaked ? TRUE : FALSE;
        DwmSetWindowAttribute(glfwGetWin32Window(m_impl->handle), DWMWA_CLOAK, &value, sizeof(value));
#endif
    }

    WindowPlacement Window::placement() const noexcept {
        const Impl& impl = *m_impl;
        if (impl.borderless) {
            return {impl.windowedRect.left, impl.windowedRect.top,
                    impl.windowedRect.right - impl.windowedRect.left,
                    impl.windowedRect.bottom - impl.windowedRect.top, impl.windowedMaximized};
        }
#ifdef _WIN32
        return readWin32Placement(glfwGetWin32Window(impl.handle)).info;
#else
        WindowPlacement result;
        glfwGetWindowPos(impl.handle, &result.x, &result.y);
        glfwGetWindowSize(impl.handle, &result.width, &result.height);
        result.maximized = glfwGetWindowAttrib(impl.handle, GLFW_MAXIMIZED) != GLFW_FALSE;
        return result;
#endif
    }

    void Window::applyPlacement(const WindowPlacement& placement, bool positioned) noexcept {
        GLFWwindow* handle = m_impl->handle;
        if (placement.width > 0 && placement.height > 0) {
            glfwSetWindowSize(handle, placement.width, placement.height);
        }
        if (positioned) {
            // Shown enough on some monitor (a disconnected one leaves the saved position off every screen).
            const ScreenRect client{placement.x, placement.y, placement.x + placement.width,
                                    placement.y + placement.height};
            const std::int64_t needed = std::min<std::int64_t>(
                static_cast<std::int64_t>(placement.width) * placement.height, 200 * 100);
            int monitorCount = 0;
            GLFWmonitor** monitors = glfwGetMonitors(&monitorCount);
            for (int i = 0; monitors != nullptr && i < monitorCount; ++i) {
                const GLFWvidmode* mode = glfwGetVideoMode(monitors[i]);
                if (mode == nullptr) {
                    continue;
                }
                ScreenRect monitor;
                glfwGetMonitorPos(monitors[i], &monitor.left, &monitor.top);
                monitor.right = monitor.left + mode->width;
                monitor.bottom = monitor.top + mode->height;
                if (client.top >= monitor.top && client.top < monitor.bottom - 100 &&
                    overlapArea(client, monitor) >= needed) {
                    glfwSetWindowPos(handle, placement.x, placement.y);
                    break;
                }
            }
        }
        if (placement.maximized) {
            glfwMaximizeWindow(handle);
        }
    }

    void Window::setBorderless(bool enabled) noexcept {
        Impl& impl = *m_impl;
        GLFWwindow* handle = impl.handle;
        if (enabled == impl.borderless) {
            return;
        }
        impl.borderless = enabled;
        impl.input.onPointerLeft(); // the pointer position is stale until the next move event
#ifdef _WIN32
        const HWND native = glfwGetWin32Window(handle);
        const TransitionsOff transitionsOff(native);
        if (!enabled) {
            // Frame style first and the whole placement (restored rectangle, maximised state) in one call, so
            // the title bar never shows on the monitor-sized window and a maximised window does not pass
            // through its small restored size.
            SetWindowLongPtrW(native, GWL_STYLE,
                              (GetWindowLongPtrW(native, GWL_STYLE) & ~static_cast<LONG_PTR>(WS_POPUP)) |
                                  WS_OVERLAPPEDWINDOW);
            SetWindowPlacement(native, &impl.savedPlacement);
            SetWindowPos(native, nullptr, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
            // Only brings GLFW's own decorated flag in line (it sizes later requests by it); the style
            // and rectangle are already final, so it changes nothing visible.
            glfwSetWindowAttrib(handle, GLFW_DECORATED, GLFW_TRUE);
            return;
        }
        MONITORINFO monitorInfo{};
        monitorInfo.cbSize = sizeof(monitorInfo);
        if (GetMonitorInfoW(MonitorFromWindow(native, MONITOR_DEFAULTTONEAREST), &monitorInfo) == FALSE) {
            impl.borderless = false; // no monitor to cover: stay as we are
            return;
        }
        const Win32Placement saved = readWin32Placement(native);
        impl.savedPlacement = saved.placement;
        impl.windowedRect = {saved.info.x, saved.info.y, saved.info.x + saved.info.width,
                             saved.info.y + saved.info.height};
        impl.windowedMaximized = saved.info.maximized;
        if (IsWindowVisible(native) != FALSE && IsIconic(native) != FALSE) {
            ShowWindow(native, SW_SHOWNORMAL); // a minimised window needs a real restore (taskbar state)
        }
        // The maximised state goes by style bit, not by a restore, which would animate the window down
        // first; the single SetWindowPos below moves it. The placement is saved above.
        SetWindowLongPtrW(native, GWL_STYLE,
                          GetWindowLongPtrW(native, GWL_STYLE) &
                              ~static_cast<LONG_PTR>(WS_MAXIMIZE | WS_MINIMIZE));
        const int left = monitorInfo.rcMonitor.left;
        const int top = monitorInfo.rcMonitor.top;
        const int width = monitorInfo.rcMonitor.right - left;
        const int height = monitorInfo.rcMonitor.bottom - top;
#else
        if (!enabled) {
            glfwSetWindowAttrib(handle, GLFW_DECORATED, GLFW_TRUE);
            const ScreenRect& rect = impl.windowedRect;
            glfwSetWindowSize(handle, rect.right - rect.left, rect.bottom - rect.top);
            glfwSetWindowPos(handle, rect.left, rect.top);
            if (impl.windowedMaximized) {
                glfwMaximizeWindow(handle);
            }
            return;
        }
        impl.windowedMaximized = glfwGetWindowAttrib(handle, GLFW_MAXIMIZED) != GLFW_FALSE;
        if (impl.windowedMaximized) {
            glfwRestoreWindow(handle); // so the remembered placement is the windowed one
        }
        ScreenRect client;
        int clientWidth = 0;
        int clientHeight = 0;
        glfwGetWindowPos(handle, &client.left, &client.top);
        glfwGetWindowSize(handle, &clientWidth, &clientHeight);
        client.right = client.left + clientWidth;
        client.bottom = client.top + clientHeight;
        impl.windowedRect = client;

        // The monitor holding most of the window; the primary one when the window is off every screen.
        GLFWmonitor* target = glfwGetPrimaryMonitor();
        std::int64_t bestOverlap = 0;
        int monitorCount = 0;
        GLFWmonitor** monitors = glfwGetMonitors(&monitorCount);
        for (int i = 0; monitors != nullptr && i < monitorCount; ++i) {
            const GLFWvidmode* mode = glfwGetVideoMode(monitors[i]);
            if (mode == nullptr) {
                continue;
            }
            ScreenRect monitor;
            glfwGetMonitorPos(monitors[i], &monitor.left, &monitor.top);
            monitor.right = monitor.left + mode->width;
            monitor.bottom = monitor.top + mode->height;
            if (const std::int64_t overlap = overlapArea(client, monitor); overlap > bestOverlap) {
                bestOverlap = overlap;
                target = monitors[i];
            }
        }
        const GLFWvidmode* mode = target != nullptr ? glfwGetVideoMode(target) : nullptr;
        if (mode == nullptr) {
            impl.borderless = false; // no monitor to cover: stay as we are
            return;
        }
        int left = 0;
        int top = 0;
        glfwGetMonitorPos(target, &left, &top);
        const int width = mode->width;
        const int height = mode->height;
#endif
        glfwSetWindowAttrib(handle, GLFW_DECORATED, GLFW_FALSE);
        // One row taller than the monitor on purpose: a window that exactly covers a monitor is promoted by
        // the driver/DWM to exclusive fullscreen (black flash on entering, blanking on Alt-Tab). The extra
        // row lies off-screen.
#ifdef _WIN32
        // One native call: position and size together, so there is no intermediate rectangle to compose.
        SetWindowPos(native, HWND_TOP, left, top, width, height + 1,
                     SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
#else
        glfwSetWindowPos(handle, left, top);
        glfwSetWindowSize(handle, width, height + 1);
#endif
    }
    CursorHandle Window::createCursor(const CursorImage& image) {
        const auto expectedBytes = static_cast<std::size_t>(std::max(image.width, 0)) *
                                   static_cast<std::size_t>(std::max(image.height, 0)) * 4;
        if (image.width <= 0 || image.height <= 0 || image.rgba.size() != expectedBytes) {
            return {};
        }
        // GLFW only reads the pixels (it copies them) but takes a non-const pointer.
        GLFWimage glfwImage{image.width, image.height, const_cast<unsigned char*>(image.rgba.data())};
        GLFWcursor* cursor = glfwCreateCursor(&glfwImage, image.hotspotX, image.hotspotY);
        if (cursor == nullptr) {
            return {};
        }
        m_impl->cursors.push_back(cursor);
        return {static_cast<std::uint32_t>(m_impl->cursors.size())};
    }

    void Window::setCursor(CursorHandle cursor) noexcept {
        if (GLFWcursor* native = m_impl->cursorOf(cursor)) {
            glfwSetCursor(m_impl->handle, native);
        }
    }

    void Window::resetCursor() noexcept {
        glfwSetCursor(m_impl->handle, nullptr);
    }

    void Window::destroyCursor(CursorHandle cursor) noexcept {
        if (GLFWcursor* native = m_impl->cursorOf(cursor)) {
            glfwDestroyCursor(native); // windows still showing it fall back to the default cursor
            m_impl->cursors[cursor.id - 1] = nullptr;
        }
    }

    void Window::setCursorVisible(bool visible) noexcept {
        glfwSetInputMode(m_impl->handle, GLFW_CURSOR, visible ? GLFW_CURSOR_NORMAL : GLFW_CURSOR_HIDDEN);
    }

    void Window::setCursorConfined(std::optional<int> inset) noexcept {
        if (!inset) {
            m_impl->releaseConfinement();
            return;
        }
        // Not while unfocused: the pointer then belongs to another window, and the focus loss already dropped
        // the request.
        if (glfwGetWindowAttrib(m_impl->handle, GLFW_FOCUSED) == GLFW_FALSE) {
            return;
        }
        const int clamped = std::max(*inset, 0);
        if (m_impl->confineInset == clamped) {
            return; // pollEvents already re-applies it each frame
        }
        m_impl->confineInset = clamped;
        m_impl->applyConfinement();
    }

    void Window::requestAttention() noexcept {
        // GLFW would flash a focused window too on some platforms, so the focus check is ours.
        if (glfwGetWindowAttrib(m_impl->handle, GLFW_FOCUSED) != GLFW_FALSE) {
            return;
        }
        glfwRequestWindowAttention(m_impl->handle);
    }

    void Window::setCursorPosition(PointerPosition position) noexcept {
        // GLFW ignores the call while the window is unfocused, so the input state must not move either.
        if (glfwGetWindowAttrib(m_impl->handle, GLFW_FOCUSED) == GLFW_FALSE) {
            return;
        }
        // GLFW truncates window coordinates to whole units, so warp to a whole unit and report exactly that;
        // otherwise the next poll would show a phantom move of under one unit.
        const PixelScale scale = framebufferPixelScale(m_impl->handle);
        const double windowX = std::round(static_cast<double>(position.x) / scale.x);
        const double windowY = std::round(static_cast<double>(position.y) / scale.y);
        glfwSetCursorPos(m_impl->handle, windowX, windowY);
        // The matching GLFW cursor event arrives with the next poll; readers of this frame see the move now.
        m_impl->input.onPointerMoved(
            {static_cast<float>(windowX * scale.x), static_cast<float>(windowY * scale.y)});
    }

    PointerPosition Window::screenPointer() const noexcept {
        double x = 0.0;
        double y = 0.0;
        glfwGetCursorPos(m_impl->handle, &x, &y);
        return toFramebufferPixels(m_impl->handle, x, y);
    }

    ScreenBounds Window::screenBounds() const noexcept {
        Impl& impl = *m_impl;
        if (!impl.screenBoundsStale && impl.screenBoundsSetup == monitorSetupChanges) {
            return impl.screenBoundsCache;
        }
        GLFWwindow* handle = impl.handle;
        ScreenRect window;
        int width = 0;
        int height = 0;
        glfwGetWindowPos(handle, &window.left, &window.top);
        glfwGetWindowSize(handle, &width, &height);
        const ScreenRect client{window.left, window.top, window.left + width, window.top + height};
        // The frame counts as window, as the title bar does when it reaches onto a neighbouring monitor.
        int frameLeft = 0;
        int frameTop = 0;
        int frameRight = 0;
        int frameBottom = 0;
        glfwGetWindowFrameSize(handle, &frameLeft, &frameTop, &frameRight, &frameBottom);
        window = {client.left - frameLeft, client.top - frameTop, client.right + frameRight,
                  client.bottom + frameBottom};

        const bool maximised = glfwGetWindowAttrib(handle, GLFW_MAXIMIZED) != GLFW_FALSE;
        std::optional<ScreenRect> screen;
        std::int64_t bestOverlap = 0;
        int monitorCount = 0;
        GLFWmonitor** monitors = glfwGetMonitors(&monitorCount);
        for (int i = 0; monitors != nullptr && i < monitorCount; ++i) {
            const GLFWvidmode* mode = glfwGetVideoMode(monitors[i]);
            if (mode == nullptr) {
                continue;
            }
            ScreenRect monitor;
            glfwGetMonitorPos(monitors[i], &monitor.left, &monitor.top);
            monitor.right = monitor.left + mode->width;
            monitor.bottom = monitor.top + mode->height;
            const std::int64_t overlap = overlapArea(window, monitor);
            if (overlap <= 0) {
                continue;
            }
            if (maximised) {
                if (overlap > bestOverlap) {
                    bestOverlap = overlap;
                    screen = monitor;
                }
            } else {
                screen = screen ? ScreenRect{std::min(screen->left, monitor.left),
                                             std::min(screen->top, monitor.top),
                                             std::max(screen->right, monitor.right),
                                             std::max(screen->bottom, monitor.bottom)}
                                : monitor;
            }
        }
        const ScreenRect bounds = screen ? *screen : client;

        const PixelScale scale = framebufferPixelScale(handle);
        impl.screenBoundsCache = {static_cast<float>((bounds.left - client.left) * scale.x),
                                  static_cast<float>((bounds.top - client.top) * scale.y),
                                  static_cast<float>((bounds.right - client.left) * scale.x),
                                  static_cast<float>((bounds.bottom - client.top) * scale.y)};
        impl.screenBoundsStale = false;
        impl.screenBoundsSetup = monitorSetupChanges;
        return impl.screenBoundsCache;
    }

    void Window::swapBuffers() {
        if (m_impl->present) {
            m_impl->present();
        }
        glfwSwapBuffers(m_impl->handle);
    }

    void Window::setPresentHandler(std::function<void()> handler) {
        m_impl->present = std::move(handler);
    }

}
