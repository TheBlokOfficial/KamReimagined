#include <kr/platform/gl.hpp> // before GLFW, which is built with GLFW_INCLUDE_NONE (see CMakeLists.txt)
#include <kr/platform/window.hpp>

#include <GLFW/glfw3.h>

#include <cstdio>
#include <cstring>
#include <optional>
#include <string>
#include <utility>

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
            case GLFW_KEY_EQUAL:
            case GLFW_KEY_KP_ADD:
                return Key::Plus;
            case GLFW_KEY_MINUS:
            case GLFW_KEY_KP_SUBTRACT:
                return Key::Minus;
            case GLFW_KEY_PAGE_UP:
                return Key::PageUp;
            case GLFW_KEY_PAGE_DOWN:
                return Key::PageDown;
            case GLFW_KEY_BACKSPACE:
                return Key::Backspace;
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

        // GLFW reports the cursor in screen coordinates; rendering works in framebuffer pixels, which differ
        // on scaled (high-DPI) displays.
        PointerPosition toFramebufferPixels(GLFWwindow* window, double x, double y) noexcept {
            int windowWidth = 0;
            int windowHeight = 0;
            int framebufferWidth = 0;
            int framebufferHeight = 0;
            glfwGetWindowSize(window, &windowWidth, &windowHeight);
            glfwGetFramebufferSize(window, &framebufferWidth, &framebufferHeight);
            const double scaleX = windowWidth > 0 ? static_cast<double>(framebufferWidth) / windowWidth : 1.0;
            const double scaleY =
                windowHeight > 0 ? static_cast<double>(framebufferHeight) / windowHeight : 1.0;
            return {static_cast<float>(x * scaleX), static_cast<float>(y * scaleY)};
        }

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

        void GLAD_API_PTR onGlDebugMessage(GLenum source, GLenum type, GLuint id, GLenum severity,
                                           GLsizei length, const GLchar* message, const void* /*userParam*/) {
            // Notifications are driver chatter (buffer placement and the like), not problems.
            if (severity == GL_DEBUG_SEVERITY_NOTIFICATION) {
                return;
            }
            const int messageLength = length >= 0 ? length : static_cast<int>(std::strlen(message));
            std::fprintf(stderr, "[GL %s] source 0x%X, type 0x%X, id %u: %.*s\n", debugSeverityName(severity),
                         source, type, id, messageLength, message);
        }

        void installGlDebugOutput() {
            GLint flags = 0;
            glGetIntegerv(GL_CONTEXT_FLAGS, &flags);
            if ((flags & GL_CONTEXT_FLAG_DEBUG_BIT) == 0) {
                return; // the driver ignored the debug-context hint
            }
            glEnable(GL_DEBUG_OUTPUT);
            // Synchronous, so the message is printed inside the GL call that caused it (useful under a
            // debugger).
            glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
            glDebugMessageCallback(onGlDebugMessage, nullptr);
        }

    }

    struct Window::Impl {
        Impl() = default;
        Impl(const Impl&) = delete;
        Impl& operator=(const Impl&) = delete;

        ~Impl() {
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
            glfwSetKeyCallback(handle,
                               [](GLFWwindow* window, int key, int /*scancode*/, int action, int /*mods*/) {
                                   if (action == GLFW_REPEAT) {
                                       return;
                                   }
                                   if (const auto mapped = mapKey(key)) {
                                       of(window).input.onKey(*mapped, action == GLFW_PRESS);
                                   }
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
            glfwSetWindowFocusCallback(handle, [](GLFWwindow* window, int focused) {
                of(window).input.onFocusChanged(focused != GLFW_FALSE);
            });
            glfwSetScrollCallback(handle, [](GLFWwindow* window, double dx, double dy) {
                of(window).input.onScroll({static_cast<float>(dx), static_cast<float>(dy)});
            });
        }

        GLFWwindow* handle = nullptr;
        bool glfwInitialized = false;
        Input input;
    };

    WindowCreateResult Window::create(int width, int height, std::string_view title) {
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

        const std::string titleText(title);
        impl->handle = glfwCreateWindow(width, height, titleText.c_str(), nullptr, nullptr);
        if (impl->handle == nullptr) {
            return {std::nullopt, "cannot create an OpenGL 4.6 core window: " + lastGlfwError()};
        }

        glfwMakeContextCurrent(impl->handle);
        if (gladLoadGL(glfwGetProcAddress) == 0) {
            return {std::nullopt, std::string("cannot load OpenGL 4.6 functions")};
        }
        glfwSwapInterval(1);
        impl->installCallbacks();
        if constexpr (kDebugContext) {
            installGlDebugOutput();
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
        glfwPollEvents();
    }

    const Input& Window::input() const noexcept {
        return m_impl->input;
    }

    bool Window::shouldClose() const noexcept {
        return glfwWindowShouldClose(m_impl->handle) != GLFW_FALSE;
    }

    void Window::requestClose() noexcept {
        glfwSetWindowShouldClose(m_impl->handle, GLFW_TRUE);
    }

    FramebufferSize Window::framebufferSize() const noexcept {
        FramebufferSize size;
        glfwGetFramebufferSize(m_impl->handle, &size.width, &size.height);
        return size;
    }

    void Window::setTitle(std::string_view title) {
        const std::string titleText(title);
        glfwSetWindowTitle(m_impl->handle, titleText.c_str());
    }

    void Window::swapBuffers() noexcept {
        glfwSwapBuffers(m_impl->handle);
    }

}
