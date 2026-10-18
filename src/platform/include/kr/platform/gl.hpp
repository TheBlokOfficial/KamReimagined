#pragma once

// OpenGL 4.6 core API (glad2 loader). The function pointers are loaded by Window::create() for the window's
// context, so GL may be called only after a window exists, on the thread that created it.
#include <glad/gl.h>
