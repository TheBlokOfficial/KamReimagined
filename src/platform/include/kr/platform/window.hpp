#pragma once

#include <kr/core/logger.hpp>
#include <kr/platform/clipboard.hpp>
#include <kr/platform/input.hpp>

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace kr::platform {

    struct FramebufferSize {
        int width = 0; // pixels
        int height = 0;
    };

    struct WindowSize {
        int width = 0; // screen coordinates of the client area, which is what window creation takes
        int height = 0;
    };

    // The window's restored (not maximised) client rectangle in screen coordinates, and whether it is
    // maximised.
    struct WindowPlacement {
        int x = 0;
        int y = 0;
        int width = 0;
        int height = 0;
        bool maximized = false;
    };

    // RGBA, 8 bits per channel, rows top to bottom, not premultiplied.
    struct CursorImage {
        int width = 0;
        int height = 0;
        std::span<const std::uint8_t> rgba; // width * height * 4 bytes
        int hotspotX = 0;                   // pixels from the top-left corner
        int hotspotY = 0;
    };

    struct CursorHandle {
        std::uint32_t id = 0; // 0 = none

        [[nodiscard]] bool valid() const noexcept { return id != 0; }
    };

    struct WindowCreateResult;

    // A resizable OS window with a current OpenGL 4.6 core context (vsync on; debug context with a
    // GL_KHR_debug callback logging to `logger` in Debug builds) and the GL functions loaded.
    //
    // The window owns the GLFW library lifetime, which is process-wide: create at most one Window at a time,
    // and use it only from the thread that created it. `logger` receives the window style and the GL debug
    // messages; it is kept by the GL context and must outlive the window.
    class Window {
    public:
        [[nodiscard]] static WindowCreateResult create(int width, int height, std::string_view title,
                                                       core::Logger& logger);

        Window(Window&& other) noexcept;
        Window& operator=(Window&& other) noexcept;
        Window(const Window&) = delete;
        Window& operator=(const Window&) = delete;
        ~Window();

        // Starts a new input frame and processes pending OS events into input().
        void pollEvents();
        // While the user drags the window border or moves the window, Windows blocks pollEvents in a modal
        // loop. The handler is called from inside it, on each size or move message and every ~16 ms (so also
        // while the pointer is held still), and should run one whole frame, including pollEvents (which does
        // not poll again then) and swapBuffers. Never re-entered. Windows only; elsewhere never called.
        void setModalFrameHandler(std::function<void()> handler);
        [[nodiscard]] const Input& input() const noexcept;
        // The system clipboard of this window; also reachable as input().clipboard(). Valid while the window
        // lives, and not after it is moved from.
        [[nodiscard]] Clipboard& clipboard() noexcept;

        [[nodiscard]] bool shouldClose() const noexcept;
        void requestClose() noexcept;
        // Takes back a close that the player or requestClose() asked for: shouldClose() is false until the
        // next one.
        void cancelClose() noexcept;

        [[nodiscard]] FramebufferSize framebufferSize() const noexcept;
        // The client area in screen coordinates (the size to remember and to create a window with); it
        // differs from framebufferSize() on a scaled display.
        [[nodiscard]] WindowSize size() const noexcept;
        // The system's display scale of the monitor the window is on (1.5 for Windows' 150%), horizontal.
        [[nodiscard]] float contentScale() const noexcept;
        void setTitle(std::string_view title);
        void swapBuffers();
        // `handler` is called at the start of each swapBuffers, while the drawn frame is still in the back
        // buffer; an empty one turns it off.
        void setPresentHandler(std::function<void()> handler);
        // The smallest size the user can drag the window to, in screen coordinates.
        void setMinimumSize(int width, int height) noexcept;
        // Waits for the display's refresh (true, the state at creation) or presents at once.
        void setVSync(bool enabled) noexcept;
        // The window is created hidden; shows it once placed (applyPlacement, setBorderless) and focuses it.
        void show() noexcept;
        // A cloaked window counts as shown to the system and can be drawn and presented to, but nothing of it
        // appears on screen until uncloaked. No effect outside Windows.
        void setCloaked(bool cloaked) noexcept;
        // Flashes the window's task bar entry (dock bounce elsewhere) until the user focuses the window. No
        // effect while the window is focused, so a caller may call it for every event worth attention.
        void requestAttention() noexcept;
        // The placement to remember across runs. While borderless it is the one to come back to.
        [[nodiscard]] WindowPlacement placement() const noexcept;
        // Moves and sizes the window to a remembered placement and maximises it when it was. A position
        // that no monitor shows enough of is ignored (the size and the maximised state still apply).
        void applyPlacement(const WindowPlacement& placement, bool positioned) noexcept;
        // Borderless full screen: drops the frame and covers the monitor the window is on, with no video
        // mode change; false restores the frame and the previous placement, maximised or not. A
        // framebuffer size change follows as for a user resize.
        void setBorderless(bool enabled) noexcept;

        // OS cursors. The window owns them (released at the latest with the window); a handle stays unique,
        // so a destroyed one is simply ignored later. The image is shown at its own size, unscaled.
        // Invalid handle on a bad image (size mismatch, non-positive size) or a GLFW failure.
        [[nodiscard]] CursorHandle createCursor(const CursorImage& image);
        void setCursor(CursorHandle cursor) noexcept; // unknown or destroyed handle: no change
        void resetCursor() noexcept;                  // back to the system arrow
        void destroyCursor(CursorHandle cursor) noexcept;
        // Hidden only over this window (the pointer is not captured), so the position still tracks and
        // setCursorPosition keeps working.
        void setCursorVisible(bool visible) noexcept;
        // Keeps the OS pointer inside the window's client area shrunk by `inset` pixels on every side (0 =
        // the whole area); nullopt frees it. Follows the window when it moves or is resized (re-applied in
        // pollEvents). Calling again with the current value is cheap, so a caller may simply state the wanted
        // confinement every frame. Losing the focus drops the request, and a request made while the window is
        // unfocused is ignored, so the pointer is never held in a window that is not active; the caller asks
        // again after the focus returns. The window's destruction releases it. Windows only; elsewhere it
        // does nothing.
        void setCursorConfined(std::optional<int> inset) noexcept;
        // Warps the OS pointer to a position in framebuffer pixels (converted to window coordinates here) and
        // updates input().pointer() at once. No effect while the window is unfocused.
        void setCursorPosition(PointerPosition position) noexcept;

        // The OS pointer read now, in framebuffer pixels from the window's top-left corner. Unlike
        // input().pointer() it is valid wherever the pointer is, also outside the window (negative or past
        // the framebuffer), and needs no event.
        [[nodiscard]] PointerPosition screenPointer() const noexcept;
        // The screen the window can pan against, in the same pixels as screenPointer(): the monitor with the
        // largest share of the window when it is maximised, else the bounding box of all monitors the window
        // overlaps (KaM Remake's edge scrolling). The window itself when no monitor is known. Cheap to call
        // every frame: the monitors are queried again only after the window moved, resized, was maximised,
        // minimised or focused, or the monitor setup changed.
        [[nodiscard]] ScreenBounds screenBounds() const noexcept;

    private:
        struct Impl;
        explicit Window(std::unique_ptr<Impl> impl) noexcept;

        std::unique_ptr<Impl> m_impl;
    };

    // No exceptions for platform failures (no GL 4.6 driver, no display): the result carries either a window
    // or a readable error. (Allocation failure still throws std::bad_alloc, as everywhere else.)
    struct WindowCreateResult {
        std::optional<Window> window;
        std::string error;

        [[nodiscard]] bool ok() const noexcept { return window.has_value(); }
    };

}
