# P8: fullscreen transitions, research

Windowing library: GLFW 3.4.0 (`build/debug/_deps/glfw-src/include/GLFW/glfw3.h:287-301`), reached through
`#include <GLFW/glfw3.h>` and `glfw3native.h` (`src/platform/src/window.cpp:7,15-16`). `dwmapi` is already linked
(`src/platform/CMakeLists.txt:18-20`). Remake is not a reference for this (platform behaviour, not game behaviour).

## 1. Spec and callers

Row P8 in `docs/status.md:58`: leaving fullscreen shows the title bar first, then jumps to the remembered size;
with a maximised window both entering and leaving play a zoom animation into the top-left corner, and after leaving
the window is small and only then maximises.

Callers of `Window::setBorderless(bool)`:
- `src/game/src/application.cpp:335-337`: before the window is shown (startup, hidden window).
- `src/game/src/shell.cpp:182-185` (`applyDisplay`): the options checkbox, while the window is visible.

## 2. Current code (verbatim)

`src/platform/src/window.cpp:640-669` (Windows branch of `setBorderless`):

```cpp
        const HWND native = glfwGetWin32Window(handle);
        if (!enabled) {
            glfwSetWindowAttrib(handle, GLFW_DECORATED, GLFW_TRUE);
            // The placement carries the maximised state and the restored rectangle; the frame comes back
            // first so the rectangle is the one of a framed window.
            SetWindowPlacement(native, &impl.savedPlacement);
            SetWindowPos(native, nullptr, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
            return;
        }
        ...
        const Win32Placement saved = readWin32Placement(native);
        impl.savedPlacement = saved.placement;
        ...
        if (IsWindowVisible(native) == FALSE) {
            // ShowWindow would show it; only the state bits go (the placement is saved above).
            SetWindowLongPtrW(native, GWL_STYLE,
                              GetWindowLongPtrW(native, GWL_STYLE) &
                                  ~static_cast<LONG_PTR>(WS_MAXIMIZE | WS_MINIMIZE));
        } else if (IsZoomed(native) != FALSE || IsIconic(native) != FALSE) {
            ShowWindow(native, SW_SHOWNORMAL); // the frame must not change under a maximised window
        }
        const int left = monitorInfo.rcMonitor.left;
        ...
```

and the shared tail, `window.cpp:728-733`:

```cpp
        glfwSetWindowAttrib(handle, GLFW_DECORATED, GLFW_FALSE);
        glfwSetWindowPos(handle, left, top);
        // One row taller than the monitor on purpose: ...
        glfwSetWindowSize(handle, width, height + 1);
```

## 3. What GLFW 3.4 does (verbatim, `build/debug/_deps/glfw-src/src/win32_window.c`)

`glfwSetWindowAttrib(GLFW_DECORATED)` ends in `_glfwSetWindowDecoratedWin32` (`:2007-2010`) which is only
`updateWindowStyles(window);`. That function (`:342-367`):

```c
    DWORD style = GetWindowLongW(window->win32.handle, GWL_STYLE);
    style &= ~(WS_OVERLAPPEDWINDOW | WS_POPUP);
    style |= getWindowStyle(window);

    GetClientRect(window->win32.handle, &rect);
    ... AdjustWindowRectExForDpi(&rect, style, FALSE, getWindowExStyle(window), GetDpiForWindow(...));
    ClientToScreen(window->win32.handle, (POINT*) &rect.left);
    ClientToScreen(window->win32.handle, (POINT*) &rect.right);
    SetWindowLongW(window->win32.handle, GWL_STYLE, style);
    SetWindowPos(window->win32.handle, HWND_TOP,
                 rect.left, rect.top,
                 rect.right - rect.left, rect.bottom - rect.top,
                 SWP_FRAMECHANGED | SWP_NOACTIVATE | SWP_NOZORDER);
```

So one `SetWindowLong` plus one `SetWindowPos` is done immediately and synchronously, keeping the CURRENT client
rectangle and growing the frame around it. `WS_MAXIMIZE` and the other state bits survive (the mask removes only
`WS_OVERLAPPEDWINDOW | WS_POPUP`). `getWindowStyle` (`:40-62`): `WS_POPUP` when not decorated, otherwise
`WS_CAPTION` plus (resizable) `WS_MAXIMIZEBOX | WS_THICKFRAME`.

`_glfwSetWindowPosWin32` (`:1643-1661`) and `_glfwSetWindowSizeWin32` (`:1674-1699`) convert client to frame with
`getWindowStyle(window)` from GLFW's own `window->decorated` flag, then call `SetWindowPos(... SWP_NOACTIVATE |
SWP_NOZORDER | SWP_NOSIZE)` (pos) or the same with SWP_NOMOVE (size): two separate window changes per move+resize.

`_glfwMaximizeWindowWin32` (`:1794-1800`): `ShowWindow(SW_MAXIMIZE)` on a visible window (the DWM maximise
animation), `maximizeWindowManually` on a hidden one. `_glfwRestoreWindowWin32` (`:1789-1792`): `ShowWindow(SW_RESTORE)`.
GLFW itself does nothing for "fullscreen" here: this code is its own borderless emulation, so GLFW's
`glfwSetWindowMonitor` path is not involved.

## 4. Root cause (inference from the two listings above; not run, the brief forbids building)

Each step is its own visible window-state change; DWM composes between them and animates the state changes.

Leaving fullscreen (`window.cpp:642-649`):
1. `glfwSetWindowAttrib(DECORATED, TRUE)` runs `updateWindowStyles`: the window is still monitor-sized, so a
   title bar and thick frame appear around/above that area. This is the "title bar first" frame. (The comment at
   `:644-645` assumes the frame must come first to make the placement rectangle a framed one; that holds, but it
   exposes the intermediate state.)
2. `SetWindowPlacement(savedPlacement)` then moves to `rcNormalPosition`: the "jump to the remembered size".
   For a saved maximised placement (`showCmd = SW_SHOWMAXIMIZED`, `window.cpp:179`) the window is first put at
   `rcNormalPosition` (small) and then maximised by the shell, which DWM animates as a zoom: "small, only then
   maximises".
3. The trailing `SetWindowPos(... SWP_FRAMECHANGED)` is a no-op repeat of step 1's frame change.

Entering fullscreen from maximised (`window.cpp:667-668`): `ShowWindow(SW_SHOWNORMAL)` is a real restore, so DWM
plays the restore (shrink) animation, and only afterwards style, position and size are changed
(`:728-733`: three more separate changes). The animation target is the restored rectangle, and `GetWindowPlacement`
of a restore can be reported at a stale corner; the "zoom into the top-left corner" is DWM animating between the
maximised rectangle and the restored/popup rectangle (verify by hand; it is the part inferred, not read).
Not visible at startup because the window is hidden (`IsWindowVisible == FALSE` branch, `:662-666`, clears only the
state bits).

Current state of DWM transitions: never set. `logWindowStyle` (`window.cpp:212-221`) only reads
`DWMWA_TRANSITIONS_FORCEDISABLED`; no `DwmSetWindowAttribute` call exists in `src/` (Grep for `Dwm`).

## 5. Proposed fix (all in `Window::setBorderless`, Windows branch)

Goal: one visible state change in each direction and no DWM animation.

Documented facts used (Microsoft Learn, DWMWINDOWATTRIBUTE, page updated 2026-03-09,
https://learn.microsoft.com/en-us/windows/win32/api/dwmapi/ne-dwmapi-dwmwindowattribute):
`DWMWA_TRANSITIONS_FORCEDISABLED`: "Enables or forcibly disables DWM transitions ... TRUE to disable transitions,
or FALSE to enable transitions." Minimum client Windows Vista. `DWMWA_CLOAK`: "Cloaks the window such that it is
not visible to the user. The window is still composed by DWM", documented for the DirectComposition use case only
(Windows 8+); using it to hide a transition is not what the page describes, so it is a fallback to try, not the plan.

Plan A (recommended):
1. `DwmSetWindowAttribute(hwnd, DWMWA_TRANSITIONS_FORCEDISABLED, &TRUE, 4)` at the start of `setBorderless`
   (every direction, both callers).
2. Enter: do not call `ShowWindow(SW_SHOWNORMAL)`. Clear `WS_MAXIMIZE | WS_MINIMIZE` with `SetWindowLongPtrW`
   (the code already does it for the hidden case, `:664-666`) for all cases, so no restore happens. The
   placement is already saved at `:657-661`. Then keep the GLFW attribute call for its flag sync, but the
   window must end up with a single `SetWindowPos`: either keep `glfwSetWindowAttrib` + `glfwSetWindowPos` +
   `glfwSetWindowSize` (three changes, invisible when transitions are off and the style change comes first), or
   (better) after `glfwSetWindowAttrib(DECORATED, FALSE)` do one native `SetWindowPos(native, HWND_TOP, left, top,
   width, height + 1, SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED)` instead of the two GLFW calls (the
   +1 row trick at `:730-733` stays).
3. Leave: reorder so the frame and the final rectangle arrive together. Set the style directly
   (`SetWindowLongPtrW(GWL_STYLE, framed style)`), then one `SetWindowPlacement(savedPlacement)` (it carries
   rcNormalPosition and the maximised showCmd), then one `SetWindowPos(... SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
   SWP_NOACTIVATE | SWP_FRAMECHANGED)`. The title bar is then never shown at the monitor-sized rectangle. GLFW's
   `window->decorated` flag must still be set to TRUE, because `glfwSetWindowSize/Pos` use it
   (`win32_window.c:1690,1649`): call `glfwSetWindowAttrib(DECORATED, TRUE)` FIRST while the window is
   still borderless-sized and DWM transitions are disabled, accepting its one frame change, OR set the rectangle
   before the attribute: `SetWindowPos` to the restored client rectangle (`impl.windowedRect`) while popup, then
   `glfwSetWindowAttrib(DECORATED, TRUE)` (`updateWindowStyles` keeps the client rectangle and grows the frame
   outward, so there is no jump), then for a maximised placement a single `SetWindowPlacement` with
   `SW_SHOWMAXIMIZED`.
4. Re-enable transitions (`FALSE`) after the calls. DWM may process the state change asynchronously, so
   re-enabling in the same call could let the animation start; re-enable one or two frames later (for example at the
   next `pollEvents`) or never re-enable and instead set it once at window creation if the owner does not want
   Windows maximise animations in the game (note `logWindowStyle` is a "missing maximise animation" diagnostic, so
   the owner has looked at that before; ask).

Plan B (if A still flashes): hide around the change: `ShowWindow(SW_HIDE)` before, `ShowWindow(SW_SHOWNA)` after,
same as the startup path that already does not flash (`application.cpp:335-337`).

Rejected: GLFW `glfwSetWindowMonitor` fullscreen (changes the video mode or creates an exclusive-fullscreen
window; the code deliberately avoids that, `window.cpp:730-733`); `WS_EX_TOPMOST` toggling (GLFW sets it only for
monitor windows, `win32_window.c:70-71`).

## 6. Risks

- Minimised window: `readWin32Placement` handles it (`:182-194`); clearing `WS_MINIMIZE` by style bits on a visible
  window leaves a stale taskbar state. Keep `ShowWindow(SW_SHOWNORMAL)` for `IsIconic` only.
- Clearing `WS_MAXIMIZE` by style while visible desyncs the shell's idea of the state until the next
  `SetWindowPos`; the following SetWindowPos/FRAMECHANGED normally fixes it, hand-check taskbar and Win+Arrow.
- GLFW's `decorated` flag vs the real style: any native style edit without `glfwSetWindowAttrib` breaks later
  `glfwSetWindowSize` (frame offset wrong). Always end with the flag in sync.
- DWM async: re-enable timing may restore the animation or cut the user's own maximise animation if left
  disabled; a hand check is the only verification (no automated test: window behaviour, nothing to pin).
- High-DPI and multi-monitor: `readWin32Placement` offsets rcNormalPosition by the primary work-area origin
  (`:185-193`); leave works on rcNormalPosition directly through `SetWindowPlacement`, which is already in
  workspace coordinates, so only the saved `WINDOWPLACEMENT` should be used on exit, never `windowedRect`.
- Non-Windows branch (`:674-727`) is untouched and not buildable/testable here.

## 7. Size for the fix slice

Read beyond the spec: `window.cpp:164-222` (placement helpers, 59 lines), `:419-430` (Impl fields, 12),
`:578-734` (placement, applyPlacement, setBorderless, 157), plus `window.hpp:91-101` (11) and the GLFW excerpts
above (about 100): about 330 lines. Write: the Windows branch of `setBorderless` is rewritten (about 60 lines), plus a
small DWM helper (about 15) and the header comment (about 5): about 90 lines. No test (platform window behaviour;
CLAUDE.md lists nothing testable here). Size `330/90`. Fit: 330 + 90 lines of working set plus ~88k fixed and
~40k build is well inside the sonnet 150k budget; one slice, no split needed. Fix and hand check by the owner:
enter/leave fullscreen with a normal and a maximised window.
